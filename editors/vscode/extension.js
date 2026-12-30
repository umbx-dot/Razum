const vscode = require("vscode");
const path = require("path");
const os = require("os");
const fs = require("fs");
const { spawn } = require("child_process");
const { createProjectImports, driverPath, findManifest } = require("./project");
const { buildDocMarkdown, cleanMethodSignature, completionProvider, inferVarType, loadStdlibDocs, signatureHelpProvider } = require("./intellisense");
const { codeActionProvider } = require("./quick_fixes");
const { formattingProvider } = require("./formatter");
const { inlayHintsProvider } = require("./inlay_hints");
const { LspClient, makeEdit, makeRange } = require("./lsp_client");

const DEFAULT_CHECK_DELAY_MS = 1200;
const IMPORT_RETRY_MS = 2000;
const ERROR_LINE = /^(.*?):(\d+):(\d+): error: (.*)$/;
const LIBRARY_PREFIX = "<rzc>/";
const LIBRARY_SCHEME = "razum-library";

function compilerPath(context) {
    const configured = vscode.workspace.getConfiguration("razum").get("compilerPath");
    return configured || path.join(context.extensionPath, "bin", process.platform === "win32" ? "rzc.exe" : "rzc");
}

function samePath(left, right) {
    return path.resolve(left).toLowerCase() === path.resolve(right).toLowerCase();
}

function runCompiler(context, args, input) {
    return new Promise((resolve) => {
        const child = spawn(compilerPath(context), args, { windowsHide: true });
        let output = "";
        let errors = "";
        child.stdout.on("data", (chunk) => { output += chunk; });
        child.stderr.on("data", (chunk) => { errors += chunk; });
        child.on("error", (error) => resolve({ code: -1, output, errors: `cannot start rzc (${error.message}); set razum.compilerPath` }));
        child.on("close", (code) => resolve({ code, output, errors }));
        child.stdin.on("error", () => {});
        child.stdin.end(input === undefined ? "" : input);
    });
}

function toDiagnostics(document, output) {
    const diagnostics = [];
    for (const line of output.split(/\r?\n/)) {
        if (line.trim() === "") {
            continue;
        }
        const match = ERROR_LINE.exec(line);
        if (!match) {
            diagnostics.push(new vscode.Diagnostic(new vscode.Range(0, 0, 0, 1), line.trim(), vscode.DiagnosticSeverity.Error));
            continue;
        }
        const [, file, row, column, message] = match;
        if (samePath(file, document.fileName)) {
            const position = new vscode.Position(Number(row) - 1, Math.max(0, Number(column) - 1));
            const range = document.getWordRangeAtPosition(position) || new vscode.Range(position, position.translate(0, 1));
            diagnostics.push(new vscode.Diagnostic(range, message, vscode.DiagnosticSeverity.Error));
        } else {
            diagnostics.push(new vscode.Diagnostic(new vscode.Range(0, 0, 0, 1), `${file}:${row}:${column}: ${message}`,
                vscode.DiagnosticSeverity.Error));
        }
    }
    return diagnostics;
}

function fileArgs(document, imports) {
    const folder = vscode.workspace.getWorkspaceFolder && vscode.workspace.getWorkspaceFolder(document.uri);
    return [document.fileName, ...imports, ...(folder ? ["-I", folder.uri.fsPath] : [])];
}

function sourceArgs(document, imports, ...rest) {
    return [...fileArgs(document, imports), "--stdin", ...rest];
}

async function checkDocument(context, projects, diagnostics, document, current) {
    const version = document.version;
    const project = await projects.forDocument(document);
    if (!current() || document.version !== version) { return false; }
    const result = await runCompiler(context, sourceArgs(document, project.args, "--check"), document.getText());
    if (current() && document.version === version) {
        diagnostics.set(document.uri, result.code === 0 ? [] : toDiagnostics(document, result.errors));
    }
    return project.retry;
}

const symbolCache = new Map();

function parseSymbols(output) {
    const symbols = [];
    for (const line of output.split(/\r?\n/)) {
        const fields = line.split("\t");
        if (fields.length < 8) {
            continue;
        }
        const [kind, name, detail, file, row, column, scopeStart, scopeEnd] = fields;
        symbols.push({ kind, name, detail, file, line: Number(row) - 1, column: Number(column) - 1,
            scopeStart: Number(scopeStart) - 1, scopeEnd: Number(scopeEnd) - 1 });
    }
    return symbols;
}

async function symbolsOf(context, projects, document) {
    const key = document.uri.toString();
    const { args } = await projects.forDocument(document);
    const imports = args.join("\0");
    const version = document.version;
    const cached = symbolCache.get(key);
    if (cached && cached.version === version && cached.imports === imports) {
        return cached.symbols;
    }
    const result = await runCompiler(context, sourceArgs(document, args, "--symbols"), document.getText());
    const symbols = parseSymbols(result.output);
    symbolCache.set(key, { version, imports, symbols });
    return symbols;
}

function isHere(symbol, document) {
    return !symbol.file.startsWith(LIBRARY_PREFIX) && samePath(symbol.file, document.fileName);
}

function resolveSymbol(symbols, document, position) {
    const range = document.getWordRangeAtPosition(position, /[A-Za-z_]\w*/);
    if (!range) {
        return [];
    }
    const word = document.getText(range);
    const before = document.lineAt(range.start.line).text.slice(0, range.start.character);
    const owner = /([A-Za-z_]\w*)\s*(?:\.|->)\s*$/.exec(before);
    if (owner) {
        const pkgFn = symbols.filter((symbol) => symbol.kind === "function" && symbol.name === `${owner[1]}__${word}`);
        if (pkgFn.length > 0) {
            return pkgFn.map((s) => ({ ...s, displayName: `${owner[1]}.${word}` }));
        }
        const varType = inferVarType(document, symbols, owner[1], position);
        if (varType) {
            const methodFn = symbols.filter((symbol) => symbol.kind === "function" && symbol.name === `${varType}__${word}`);
            if (methodFn.length > 0) {
                return methodFn.map((s) => ({ ...s, displayName: `${varType}.${word}` }));
            }
        }
        const members = symbols.filter((symbol) => symbol.kind === "member" && symbol.name === word && symbol.detail.startsWith(`${owner[1]}.`));
        if (members.length > 0) {
            return members;
        }
        return symbols.filter((symbol) => symbol.kind === "field" && symbol.name === word);
    }
    const scoped = symbols.filter((symbol) => symbol.name === word && symbol.scopeEnd >= 0 && isHere(symbol, document) &&
        symbol.scopeStart <= position.line && position.line <= symbol.scopeEnd && symbol.line <= position.line);
    if (scoped.length > 0) {
        scoped.sort((left, right) => right.line - left.line || right.column - left.column);
        return [scoped[0]];
    }
    const global = symbols.filter((symbol) => symbol.name === word && symbol.scopeEnd < 0 && symbol.kind !== "member" && symbol.kind !== "field");
    global.sort((left, right) => Number(isHere(right, document)) - Number(isHere(left, document)));
    return global.slice(0, 1);
}

function locationOf(symbol) {
    const uri = symbol.file.startsWith(LIBRARY_PREFIX)
        ? vscode.Uri.from({ scheme: LIBRARY_SCHEME, path: `/${symbol.file.slice(LIBRARY_PREFIX.length)}` })
        : vscode.Uri.file(path.resolve(symbol.file));
    return new vscode.Location(uri, new vscode.Position(Math.max(0, symbol.line), Math.max(0, symbol.column)));
}

function describeOrigin(symbol, document) {
    if (symbol.kind === "builtin") {
        return "built into the language";
    }
    if (symbol.file.startsWith(LIBRARY_PREFIX)) {
        return `library \`${symbol.file.slice(LIBRARY_PREFIX.length)}\`, line ${symbol.line + 1}`;
    }
    if (isHere(symbol, document)) {
        return `line ${symbol.line + 1}`;
    }
    return `\`${path.basename(symbol.file)}\`, line ${symbol.line + 1}`;
}

function hoverProvider(context, projects) {
    return {
        async provideHover(document, position) {
            const docs = loadStdlibDocs(context.extensionPath);
            const symbols = await symbolsOf(context, projects, document);
            const found = resolveSymbol(symbols, document, position);
            if (found.length === 0) {
                const range = document.getWordRangeAtPosition(position, /[A-Za-z_]\w*/);
                if (!range) { return null; }
                const word = document.getText(range);
                const before = document.lineAt(range.start.line).text.slice(0, range.start.character);
                const owner = /([A-Za-z_]\w*)\.\s*$/.exec(before);
                const key = owner ? `${owner[1]}.${word}` : word;
                if (docs.symbols[key]) {
                    const e = docs.symbols[key];
                    return new vscode.Hover(buildDocMarkdown(e.name, e.sig, e, `stdlib package \`${e.pkg}\``));
                }
                return null;
            }
            const markdown = new vscode.MarkdownString();
            for (const symbol of found) {
                const dn = symbol.displayName || symbol.name;
                const entry = docs.symbols[dn] || null;
                const sig = entry ? entry.sig : cleanMethodSignature(dn, symbol.detail);
                if (symbol.kind === "function" || entry) {
                    const md = buildDocMarkdown(dn, sig, entry, `${symbol.kind} · ${describeOrigin(symbol, document)}`);
                    return new vscode.Hover(md);
                }
                markdown.appendCodeblock(symbol.detail, "razum");
                markdown.appendMarkdown(`*${symbol.kind}* · ${describeOrigin(symbol, document)}\n\n`);
            }
            return new vscode.Hover(markdown);
        },
    };
}

function definitionProvider(context, projects) {
    return {
        async provideDefinition(document, position) {
            return resolveSymbol(await symbolsOf(context, projects, document), document, position)
                .filter((symbol) => symbol.kind !== "builtin")
                .map(locationOf);
        },
    };
}

function libraryContentProvider(context) {
    return {
        async provideTextDocumentContent(uri) {
            const result = await runCompiler(context, ["--source", `${LIBRARY_PREFIX}${uri.path.replace(/^\//, "")}`]);
            return result.code === 0 ? result.output : result.errors;
        },
    };
}

function toolTerminal(name, command, args, cwd, env) {
    const options = { name, cwd, env };
    if (process.platform === "win32") {
        const words = [command, ...args].map((word) => `'${word.replace(/'/g, "''")}'`);
        const script = `& ${words.join(" ")}; Write-Host "Exit code: $LASTEXITCODE"`;
        options.shellPath = "powershell.exe";
        options.shellArgs = ["-NoLogo", "-NoProfile", "-NoExit", "-EncodedCommand", Buffer.from(script, "utf16le").toString("base64")];
    } else {
        options.shellPath = "/bin/sh";
        options.shellArgs = ["-c", '"$@"; status=$?; printf "\\nExit code: %s\\n" "$status"; if [ -t 0 ]; then exec /bin/sh -i; fi; exit "$status"',
            "razum", command, ...args];
    }
    vscode.window.createTerminal(options).show();
}

async function runFile(context, projects) {
    const document = vscode.window.activeTextEditor?.document;
    if (!document || document.languageId !== "razum" || vscode.workspace.isTrusted === false) {
        return;
    }
    if (!(await document.save()) || document.uri.scheme !== "file") {
        return;
    }
    const { args } = await projects.forDocument(document);
    const folder = vscode.workspace.getWorkspaceFolder(document.uri);
    const workingDirectory = folder?.uri.fsPath ?? path.dirname(document.fileName);
    toolTerminal("Razum Run", compilerPath(context), [...fileArgs(document, args), "--run"], workingDirectory);
}

async function buildProject(context) {
    const document = vscode.window.activeTextEditor?.document;
    if (document?.uri.scheme !== "file" || vscode.workspace.isTrusted === false) {
        return;
    }
    const manifest = await findManifest(document.fileName);
    if (!manifest) {
        vscode.window.showErrorMessage("No razum.toml was found above the active file.");
        return;
    }
    if (await vscode.workspace.saveAll()) {
        toolTerminal("Razum Build", driverPath(context), ["build", "--manifest", manifest], path.dirname(manifest),
            { RZC: compilerPath(context) });
    }
}

async function showAsm(context, projects) {
    const editor = vscode.window.activeTextEditor;
    if (!editor || editor.document.languageId !== "razum") {
        return;
    }
    const folder = fs.mkdtempSync(path.join(os.tmpdir(), "razum-"));
    const name = path.basename(editor.document.fileName, ".rz");
    const exePath = path.join(folder, `${name}.exe`);
    const { args } = await projects.forDocument(editor.document);
    const result = await runCompiler(context, sourceArgs(editor.document, args, "-S", "-o", exePath), editor.document.getText());
    if (result.code !== 0) {
        vscode.window.showErrorMessage(result.errors.trim() || `rzc failed with exit code ${result.code}`);
        return;
    }
    const asmDocument = await vscode.workspace.openTextDocument(path.join(folder, `${name}.asm`));
    await vscode.window.showTextDocument(asmDocument, vscode.ViewColumn.Beside, true);
}

function checkOnTypeEnabled() {
    return Boolean(vscode.workspace.getConfiguration("razum").get("checkOnType", false));
}

function checkDelayMs() {
    const value = Number(vscode.workspace.getConfiguration("razum").get("checkDelayMs", DEFAULT_CHECK_DELAY_MS));
    return Number.isFinite(value) && value >= 0 ? value : DEFAULT_CHECK_DELAY_MS;
}

function clearEditedLineDiagnostics(diagnostics, event) {
    const existing = diagnostics.get(event.document.uri);
    if (!existing || existing.length === 0 || event.contentChanges.length === 0) {
        return;
    }
    const remaining = existing.filter((item) => !event.contentChanges.some((change) => {
        const startLine = change.range.start.line;
        const endLine = change.range.end.line + (change.text.split("\n").length - 1);
        return item.range.start.line <= endLine && item.range.end.line >= startLine;
    }));
    if (remaining.length !== existing.length) {
        diagnostics.set(event.document.uri, remaining);
    }
}

function activate(context) {
    const diagnostics = vscode.languages.createDiagnosticCollection("razum");
    const lsp = new LspClient(() => compilerPath(context), diagnostics);
    const timers = new Map();
    const schedule = (document, delay = 0) => {
        if (document.languageId !== "razum" || document.uri.scheme !== "file" || lsp.isReady()) { return; }
        const key = document.uri.toString();
        clearTimeout(timers.get(key));
        const timer = setTimeout(async () => {
            const current = () => timers.get(key) === timer;
            const retry = await checkDocument(context, projects, diagnostics, document, current);
            if (current()) {
                timers.delete(key);
                if (retry && !document.isDirty && vscode.window.visibleTextEditors.some((editor) => editor.document === document)) {
                    schedule(document, IMPORT_RETRY_MS);
                }
            }
        }, delay);
        timers.set(key, timer);
    };
    const projects = createProjectImports(context, (folder) => {
        for (const document of vscode.workspace.textDocuments) {
            if (document.isDirty && !checkOnTypeEnabled()) { continue; }
            const relative = path.relative(folder, document.fileName);
            if (!path.isAbsolute(relative) && !relative.split(path.sep).includes("..")) { schedule(document); }
        }
    });
    const fallbackHover = hoverProvider(context, projects);
    const fallbackCompletion = completionProvider(context, projects, symbolsOf);
    const fallbackDefinition = definitionProvider(context, projects);
    const fallbackActions = codeActionProvider(context);
    const fallbackFormat = formattingProvider(context, runCompiler);
    const fallbackHints = inlayHintsProvider(context, projects, symbolsOf);
    const selector = [{ language: "razum", scheme: "file" }, { language: "razum", scheme: LIBRARY_SCHEME }];
    const lspHover = {
        async provideHover(document, position, token) {
            if (lsp.isReady()) {
                try {
                    const res = await lsp.request("textDocument/hover", { textDocument: { uri: document.uri.toString() }, position: { line: position.line, character: position.character } });
                    if (res && res.contents) {
                        const md = new vscode.MarkdownString(typeof res.contents === "string" ? res.contents : res.contents.value);
                        return new vscode.Hover(md);
                    }
                    return null;
                } catch (_) {}
            }
            return fallbackHover.provideHover(document, position, token);
        },
    };
    const lspCompletion = {
        async provideCompletionItems(document, position, token, ctx) {
            if (lsp.isReady()) {
                try {
                    const res = await lsp.request("textDocument/completion", { textDocument: { uri: document.uri.toString() }, position: { line: position.line, character: position.character } });
                    if (Array.isArray(res)) {
                        return res.map((i) => {
                            const item = new vscode.CompletionItem(i.label, i.kind);
                            if (i.detail) { item.detail = i.detail; }
                            if (i.documentation) { item.documentation = new vscode.MarkdownString(typeof i.documentation === "string" ? i.documentation : i.documentation.value); }
                            return item;
                        });
                    }
                } catch (_) {}
            }
            return fallbackCompletion.provideCompletionItems(document, position, token, ctx);
        },
    };
    const lspDefinition = {
        async provideDefinition(document, position, token) {
            if (lsp.isReady()) {
                try {
                    const res = await lsp.request("textDocument/definition", { textDocument: { uri: document.uri.toString() }, position: { line: position.line, character: position.character } });
                    if (res && res.uri) { return new vscode.Location(vscode.Uri.parse(res.uri), makeRange(res.range)); }
                    return null;
                } catch (_) {}
            }
            return fallbackDefinition.provideDefinition(document, position, token);
        },
    };
    const lspDocSymbols = {
        async provideDocumentSymbols(document) {
            if (!lsp.isReady()) { return []; }
            try {
                const res = await lsp.request("textDocument/documentSymbol", { textDocument: { uri: document.uri.toString() } });
                if (!Array.isArray(res)) { return []; }
                return res.map((s) => new vscode.DocumentSymbol(s.name, s.detail || "", s.kind, makeRange(s.range), makeRange(s.selectionRange)));
            } catch (_) { return []; }
        },
    };
    const lspFormat = {
        async provideDocumentFormattingEdits(document, options, token) {
            if (lsp.isReady()) {
                try {
                    const res = await lsp.request("textDocument/formatting", { textDocument: { uri: document.uri.toString() }, options });
                    if (Array.isArray(res)) { return res.map((e) => vscode.TextEdit.replace(makeRange(e.range), e.newText)); }
                } catch (_) {}
            }
            return fallbackFormat.provideDocumentFormattingEdits(document, options, token);
        },
    };
    const lspHints = {
        async provideInlayHints(document, range, token) {
            if (!vscode.workspace.getConfiguration("razum").get("inlayHints.enabled", true)) { return []; }
            if (lsp.isReady()) {
                try {
                    const res = await lsp.request("textDocument/inlayHint", { textDocument: { uri: document.uri.toString() }, range: { start: { line: range.start.line, character: range.start.character }, end: { line: range.end.line, character: range.end.character } } });
                    if (Array.isArray(res)) {
                        return res.map((h) => {
                            const hint = new vscode.InlayHint(new vscode.Position(h.position.line, h.position.character), h.label, h.kind || vscode.InlayHintKind.Type);
                            hint.paddingLeft = Boolean(h.paddingLeft);
                            return hint;
                        });
                    }
                } catch (_) {}
            }
            return fallbackHints.provideInlayHints(document, range, token);
        },
    };
    const lspActions = {
        async provideCodeActions(document, range, actionContext, token) {
            if (lsp.isReady()) {
                try {
                    const res = await lsp.request("textDocument/codeAction", {
                        textDocument: { uri: document.uri.toString() },
                        range: { start: { line: range.start.line, character: range.start.character }, end: { line: range.end.line, character: range.end.character } },
                        context: { diagnostics: (actionContext.diagnostics || []).map((d) => ({ message: d.message })) },
                    });
                    if (Array.isArray(res)) {
                        return res.map((a) => {
                            const act = new vscode.CodeAction(a.title, vscode.CodeActionKind.QuickFix);
                            act.edit = makeEdit(a.edit);
                            act.isPreferred = true;
                            return act;
                        });
                    }
                } catch (_) {}
            }
            return fallbackActions.provideCodeActions(document, range, actionContext, token);
        },
    };
    const lspRename = {
        async provideRenameEdits(document, position, newName) {
            if (!lsp.isReady()) { return null; }
            try {
                const res = await lsp.request("textDocument/rename", { textDocument: { uri: document.uri.toString() }, position: { line: position.line, character: position.character }, newName });
                return res ? makeEdit(res) : null;
            } catch (_) { return null; }
        },
    };
    context.subscriptions.push(
        diagnostics,
        projects,
        lsp,
        { dispose: () => { for (const timer of timers.values()) { clearTimeout(timer); } timers.clear(); } },
        vscode.workspace.onDidOpenTextDocument((document) => {
            if (document.languageId === "razum" && document.uri.scheme === "file") { lsp.didOpen(document); }
            schedule(document, 0);
        }),
        vscode.workspace.onDidSaveTextDocument((document) => {
            if (document.languageId === "razum" && document.uri.scheme === "file" && lsp.isReady()) { lsp.didChange(document); }
            schedule(document, 0);
        }),
        vscode.workspace.onDidChangeTextDocument((event) => {
            if (event.document.languageId !== "razum" || event.document.uri.scheme !== "file") {
                return;
            }
            if (lsp.isReady()) {
                lsp.didChange(event.document);
                return;
            }
            if (checkOnTypeEnabled()) {
                schedule(event.document, checkDelayMs());
            } else {
                const key = event.document.uri.toString();
                clearTimeout(timers.get(key));
                timers.delete(key);
                clearEditedLineDiagnostics(diagnostics, event);
            }
        }),
        vscode.workspace.onDidCloseTextDocument((document) => {
            const key = document.uri.toString();
            clearTimeout(timers.get(key));
            timers.delete(key);
            if (document.languageId === "razum" && document.uri.scheme === "file") { lsp.didClose(document); }
            diagnostics.delete(document.uri);
            symbolCache.delete(key);
        }),
        vscode.window.onDidChangeVisibleTextEditors((editors) => editors.forEach(({ document }) => {
            if (!document.isDirty || checkOnTypeEnabled()) {
                schedule(document, 0);
            }
        })),
        vscode.languages.registerHoverProvider(selector, lspHover),
        vscode.languages.registerCompletionItemProvider(selector, lspCompletion, "."),
        vscode.languages.registerSignatureHelpProvider(selector, signatureHelpProvider(context, projects, symbolsOf), "(", ","),
        vscode.languages.registerDefinitionProvider(selector, lspDefinition),
        vscode.languages.registerDocumentSymbolProvider({ language: "razum" }, lspDocSymbols),
        vscode.languages.registerCodeActionsProvider({ language: "razum" }, lspActions, { providedCodeActionKinds: [vscode.CodeActionKind.QuickFix] }),
        vscode.languages.registerDocumentFormattingEditProvider({ language: "razum" }, lspFormat),
        vscode.languages.registerInlayHintsProvider({ language: "razum" }, lspHints),
        vscode.languages.registerRenameProvider({ language: "razum" }, lspRename),
        vscode.workspace.registerTextDocumentContentProvider(LIBRARY_SCHEME, libraryContentProvider(context)),
        vscode.commands.registerCommand("razum.run", () => runFile(context, projects)),
        vscode.commands.registerCommand("razum.buildProject", () => buildProject(context)),
        vscode.commands.registerCommand("razum.showAsm", () => showAsm(context, projects)),
    );
    vscode.workspace.textDocuments.forEach((document) => {
        if (document.languageId === "razum" && document.uri.scheme === "file") { lsp.didOpen(document); }
        if (!document.isDirty || checkOnTypeEnabled()) {
            schedule(document, 0);
        }
    });
    lsp.start().then((ok) => {
        if (!ok) {
            vscode.workspace.textDocuments.forEach((document) => {
                if (!document.isDirty || checkOnTypeEnabled()) { schedule(document, 0); }
            });
        }
    });
}

function deactivate() {}

module.exports = { activate, deactivate, buildProject, parseSymbols, resolveSymbol, runFile, sourceArgs, toDiagnostics };
