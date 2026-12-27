const vscode = require("vscode");
const {
    buildDocMarkdown,
    cleanMethodSignature,
    inferVarType,
    loadStdlibDocs,
    parseSignature,
} = require("./docs_helper");

function makeCompletionItem(name, sig, docEntry, kind, rank) {
    const item = new vscode.CompletionItem(name, kind);
    const parsed = docEntry && docEntry.returns ? docEntry : parseSignature(sig);
    const retStr = parsed.returns.length === 0 ? "void" : parsed.returns.length === 1 ? parsed.returns[0] : `(${parsed.returns.join(", ")})`;
    item.detail = `${retStr}${docEntry && docEntry.desc ? " - " + docEntry.desc : ""}`;
    item.documentation = buildDocMarkdown(docEntry ? docEntry.name : name, sig, docEntry, null);
    item.sortText = `${rank}_${name.toLowerCase()}`;
    return item;
}

function addPrefixedCompletions(items, seen, symbols, docs, owner, kind) {
    const prefix = `${owner}__`;
    for (const s of symbols) {
        if (s.kind === "function" && s.name.startsWith(prefix)) {
            const shortName = s.name.slice(prefix.length);
            if (!seen.has(shortName)) {
                seen.add(shortName);
                const dn = `${owner}.${shortName}`;
                items.push(makeCompletionItem(shortName, cleanMethodSignature(dn, s.detail), docs.symbols[dn], kind, "1"));
            }
        } else if (kind === vscode.CompletionItemKind.Method && s.kind === "field" && s.detail.startsWith(`${owner}.`) && !seen.has(s.name)) {
            seen.add(s.name);
            const fi = new vscode.CompletionItem(s.name, vscode.CompletionItemKind.Field);
            fi.detail = s.detail;
            fi.sortText = `2_${s.name}`;
            items.push(fi);
        }
    }
}

function completionProvider(context, projects, symbolsOf) {
    return {
        async provideCompletionItems(document, position) {
            const docs = loadStdlibDocs(context.extensionPath);
            const before = document.lineAt(position.line).text.slice(0, position.character);
            const dot = /([A-Za-z_]\w*)\.\s*([A-Za-z_]\w*)?$/.exec(before);
            const symbols = await symbolsOf(context, projects, document);
            if (dot) {
                const owner = dot[1];
                const items = [];
                const seen = new Set();
                if (docs.packages[owner]) {
                    for (const entry of docs.packages[owner]) {
                        const shortName = entry.name.includes(".") ? entry.name.split(".")[1] : entry.name;
                        seen.add(shortName);
                        items.push(makeCompletionItem(shortName, entry.sig, entry, vscode.CompletionItemKind.Function, entry.primary ? "0" : "1"));
                    }
                }
                addPrefixedCompletions(items, seen, symbols, docs, owner, vscode.CompletionItemKind.Function);
                if (items.length > 0) { return items; }
                const varType = inferVarType(document, symbols, owner, position);
                if (varType) {
                    if (docs.methods[varType]) {
                        for (const entry of docs.methods[varType]) {
                            const shortName = entry.name.split(".")[1];
                            seen.add(shortName);
                            items.push(makeCompletionItem(shortName, entry.sig, entry, vscode.CompletionItemKind.Method, entry.primary ? "0" : "1"));
                        }
                    }
                    addPrefixedCompletions(items, seen, symbols, docs, varType, vscode.CompletionItemKind.Method);
                    return items;
                }
                return [];
            }
            const items = [];
            for (const pkg of Object.keys(docs.packages)) {
                const pi = new vscode.CompletionItem(pkg, vscode.CompletionItemKind.Module);
                pi.detail = `Razum standard library package '${pkg}'`;
                pi.sortText = `0_${pkg}`;
                items.push(pi);
            }
            return items;
        },
    };
}

function signatureHelpProvider(context, projects, symbolsOf) {
    return {
        async provideSignatureHelp(document, position) {
            const before = document.lineAt(position.line).text.slice(0, position.character);
            let depth = 0;
            let openAt = -1;
            let commas = 0;
            for (let i = before.length - 1; i >= 0; i--) {
                const ch = before[i];
                if (ch === ")") { depth++; }
                else if (ch === "(") {
                    if (depth === 0) { openAt = i; break; }
                    depth--;
                } else if (ch === "," && depth === 0) { commas++; }
            }
            if (openAt < 0) { return null; }
            const m = /(?:([A-Za-z_]\w*)\.)?([A-Za-z_]\w*)$/.exec(before.slice(0, openAt).trim());
            if (!m) { return null; }
            const owner = m[1];
            const name = m[2];
            const docs = loadStdlibDocs(context.extensionPath);
            const symbols = await symbolsOf(context, projects, document);
            let entry = null;
            let sig = null;
            if (owner) {
                const key = `${owner}.${name}`;
                if (docs.symbols[key]) {
                    entry = docs.symbols[key];
                    sig = entry.sig;
                } else {
                    const varType = inferVarType(document, symbols, owner, position);
                    if (varType && docs.symbols[`${varType}.${name}`]) {
                        entry = docs.symbols[`${varType}.${name}`];
                        sig = entry.sig;
                    } else {
                        const raw = symbols.find((s) => s.name === `${owner}__${name}` || (varType && s.name === `${varType}__${name}`));
                        if (raw) { sig = cleanMethodSignature(varType ? `${varType}.${name}` : key, raw.detail); }
                    }
                }
            } else {
                entry = docs.symbols[name] || null;
                if (entry) { sig = entry.sig; }
                else {
                    const raw = symbols.find((s) => s.name === name && s.kind === "function");
                    if (raw) { sig = raw.detail; }
                }
            }
            if (!sig) { return null; }
            const parsed = parseSignature(sig);
            const help = new vscode.SignatureHelp();
            const info = new vscode.SignatureInformation(sig, buildDocMarkdown(entry ? entry.name : name, sig, entry, null));
            info.parameters = parsed.params.map((p) => new vscode.ParameterInformation(p));
            help.signatures = [info];
            help.activeSignature = 0;
            help.activeParameter = Math.min(commas, Math.max(0, parsed.params.length - 1));
            return help;
        },
    };
}

module.exports = { buildDocMarkdown, cleanMethodSignature, completionProvider, inferVarType, loadStdlibDocs, signatureHelpProvider };
