const vscode = require("vscode");
const { loadStdlibDocs } = require("./docs_helper");

let cachedIndex = null;

function getStdlibIndex(extensionPath) {
    if (cachedIndex !== null) {
        return cachedIndex;
    }
    const docs = loadStdlibDocs(extensionPath);
    const packages = new Set(Object.keys(docs.packages || {}));
    const symbolToPkg = new Map();
    const symbols = docs.symbols || {};
    for (const [key, entry] of Object.entries(symbols)) {
        if (!entry || !entry.pkg) {
            continue;
        }
        packages.add(entry.pkg);
        if (!key.includes(".") && !symbolToPkg.has(key)) {
            symbolToPkg.set(key, entry.pkg);
        }
    }
    cachedIndex = { packages, symbolToPkg };
    return cachedIndex;
}

function findImports(text) {
    const lines = text.split(/\r?\n/);
    const imported = new Set();
    let block = null;
    for (let i = 0; i < lines.length; i++) {
        const line = lines[i];
        const single = /^import\s+(?:"([^"]+)"|([A-Za-z_][\w.]*))\s*;?\s*$/.exec(line);
        if (single) {
            imported.add(single[1] || single[2]);
            continue;
        }
        if (block === null) {
            const open = /^import\s*\((.*)$/.exec(line);
            if (!open) {
                continue;
            }
            const rest = open[1];
            const closeCol = rest.indexOf(")");
            if (closeCol >= 0) {
                const inside = rest.slice(0, closeCol);
                const entries = [];
                const itemRe = /"([^"]+)"|([A-Za-z_][\w.]*)/g;
                let m;
                while ((m = itemRe.exec(inside)) !== null) {
                    const name = m[1] || m[2];
                    imported.add(name);
                    entries.push({ name, line: i });
                }
                block = { openLine: i, closeLine: i, singleLine: true, entries };
                continue;
            }
            block = { openLine: i, closeLine: -1, singleLine: false, entries: [] };
            continue;
        }
        if (block.closeLine >= 0) {
            continue;
        }
        const closeIdx = line.indexOf(")");
        const segment = closeIdx >= 0 ? line.slice(0, closeIdx) : line;
        const itemRe = /"([^"]+)"|([A-Za-z_][\w.]*)/g;
        let m;
        while ((m = itemRe.exec(segment)) !== null) {
            const name = m[1] || m[2];
            imported.add(name);
            block.entries.push({ name, line: i });
        }
        if (closeIdx >= 0) {
            block.closeLine = i;
        }
    }
    if (block && block.closeLine < 0) {
        block = null;
    }
    return { imported, block };
}

function collectMissingPackages(document, range, context, index, imported) {
    const candidates = new Set();
    const matchedDiagnostics = [];
    const add = (pkg, diagnostic) => {
        if (pkg && index.packages.has(pkg) && !imported.has(pkg)) {
            candidates.add(pkg);
            if (diagnostic) {
                matchedDiagnostics.push(diagnostic);
            }
        }
    };
    for (const diagnostic of context.diagnostics || []) {
        if (!diagnostic.range.intersection(range)) {
            continue;
        }
        const msg = diagnostic.message || "";
        const forgot = /did you forget 'import (?:"?)([A-Za-z_][\w.]*)(?:"?)'/.exec(msg);
        if (forgot) {
            add(forgot[1], diagnostic);
        }
        const pkgRef = /package '([A-Za-z_][\w.]*)'/.exec(msg);
        if (pkgRef) {
            add(pkgRef[1], diagnostic);
        }
        const notDecl = /'([A-Za-z_]\w*)' is not declared/.exec(msg);
        if (notDecl) {
            add(notDecl[1], diagnostic);
        }
        const fnNotDecl = /function '([A-Za-z_]\w*)' is not declared/.exec(msg);
        if (fnNotDecl && index.symbolToPkg.has(fnNotDecl[1])) {
            add(index.symbolToPkg.get(fnNotDecl[1]), diagnostic);
        }
    }
    const lineText = document.lineAt(range.start.line).text;
    const qualRe = /\b([A-Za-z_]\w*)\.[A-Za-z_]\w*\b/g;
    let m;
    while ((m = qualRe.exec(lineText)) !== null) {
        const start = m.index;
        const end = m.index + m[0].length;
        const touches = range.end.line > range.start.line || (range.start.character <= end && range.end.character >= start);
        if (touches) {
            add(m[1], null);
        }
    }
    return { packages: Array.from(candidates), matchedDiagnostics };
}

function buildImportEdit(document, info, pkg) {
    const edit = new vscode.WorkspaceEdit();
    if (!info.block) {
        edit.insert(document.uri, new vscode.Position(0, 0), `import (\n    "${pkg}"\n)\n\n`);
        return edit;
    }
    if (info.block.singleLine) {
        const names = info.block.entries.map((e) => e.name);
        names.push(pkg);
        names.sort((a, b) => (a < b ? -1 : a > b ? 1 : 0));
        const body = names.map((name) => `    "${name}"`).join("\n");
        const lineRange = document.lineAt(info.block.openLine).range;
        edit.replace(document.uri, lineRange, `import (\n${body}\n)`);
        return edit;
    }
    const before = info.block.entries.find((entry) => pkg < entry.name);
    const insertLine = before ? before.line : info.block.closeLine;
    edit.insert(document.uri, new vscode.Position(insertLine, 0), `    "${pkg}"\n`);
    return edit;
}

function codeActionProvider(context) {
    return {
        provideCodeActions(document, range, actionContext) {
            const index = getStdlibIndex(context.extensionPath);
            const info = findImports(document.getText());
            const { packages, matchedDiagnostics } = collectMissingPackages(document, range, actionContext, index, info.imported);
            return packages.map((pkg) => {
                const action = new vscode.CodeAction(`Import "${pkg}"`, vscode.CodeActionKind.QuickFix);
                action.edit = buildImportEdit(document, info, pkg);
                action.isPreferred = true;
                if (matchedDiagnostics.length > 0) {
                    action.diagnostics = matchedDiagnostics;
                }
                return action;
            });
        },
    };
}

module.exports = { codeActionProvider };
