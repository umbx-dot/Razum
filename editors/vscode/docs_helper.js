const vscode = require("vscode");
const path = require("path");
const fs = require("fs");

let cachedDocs = null;

function loadStdlibDocs(extensionPath) {
    if (cachedDocs !== null) {
        return cachedDocs;
    }
    try {
        const raw = fs.readFileSync(path.join(extensionPath, "stdlib_docs.json"), "utf8");
        cachedDocs = JSON.parse(raw);
    } catch (_) {
        cachedDocs = { packages: {}, methods: {}, symbols: {} };
    }
    return cachedDocs;
}

function splitTopLevel(text, sep) {
    const out = [];
    let depth = 0;
    let start = 0;
    for (let i = 0; i < text.length; i++) {
        const ch = text[i];
        if (ch === "(" || ch === "[" || ch === "{") { depth++; }
        else if (ch === ")" || ch === "]" || ch === "}") { depth--; }
        else if (ch === sep && depth === 0) {
            const part = text.slice(start, i).trim();
            if (part) { out.push(part); }
            start = i + 1;
        }
    }
    const tail = text.slice(start).trim();
    if (tail) { out.push(tail); }
    return out;
}

function parseSignature(sig) {
    const lp = sig.indexOf("(");
    if (lp < 0) { return { params: [], returns: [] }; }
    let depth = 0;
    let rp = -1;
    for (let i = lp; i < sig.length; i++) {
        if (sig[i] === "(") { depth++; }
        else if (sig[i] === ")") {
            depth--;
            if (depth === 0) { rp = i; break; }
        }
    }
    if (rp < 0) { return { params: [], returns: [] }; }
    const params = splitTopLevel(sig.slice(lp + 1, rp), ",");
    let retText = sig.slice(rp + 1).trim();
    if (retText.startsWith("(") && retText.endsWith(")")) {
        retText = retText.slice(1, -1).trim();
    }
    const returns = retText && retText !== "void" ? splitTopLevel(retText, ",") : [];
    return { params, returns };
}

function formatReturnSummary(returns) {
    if (returns.length === 0) {
        return "**Returns:** nothing (`void`)";
    }
    if (returns.length === 1) {
        return `**Returns 1 value:** \`${returns[0]}\``;
    }
    const letters = returns.map((_, i) => (
        i === returns.length - 1 && returns[i] === "error"
            ? "err"
            : i === 1 && returns[i] === "bool"
                ? "ok"
                : String.fromCharCode(97 + i)
    ));
    return `**Returns ${returns.length} values:** \`(${returns.join(", ")})\` (unpack as \`${letters.join(", ")} := ...\`)`;
}

function buildDocMarkdown(displayName, signature, docEntry, originText) {
    const md = new vscode.MarkdownString();
    md.appendCodeblock(signature, "razum");
    if (docEntry && docEntry.desc) {
        md.appendMarkdown(`\n${docEntry.desc}\n\n`);
    }
    const parsed = docEntry && docEntry.returns ? { returns: docEntry.returns } : parseSignature(signature);
    md.appendMarkdown(`${formatReturnSummary(parsed.returns)}\n\n`);
    if (docEntry && docEntry.example) {
        md.appendMarkdown("**Example:**\n");
        md.appendCodeblock(docEntry.example, "razum");
    }
    if (originText) {
        md.appendMarkdown(`\n*${originText}*`);
    }
    return md;
}

function cleanMethodSignature(displayName, detail) {
    const m = /^func\s+[A-Za-z_]\w*\(([^)]*)\)(.*)$/.exec(detail);
    if (!m) { return detail; }
    const params = splitTopLevel(m[1], ",");
    if (displayName.includes(".") && /^[A-Z]/.test(displayName) && params.length > 0) {
        params.shift();
    }
    return `func ${displayName}(${params.join(", ")})${m[2]}`;
}

function inferVarType(document, symbols, varName, position) {
    const matches = symbols.filter((s) => s.name === varName && s.line <= position.line &&
        (s.scopeEnd < 0 || (s.scopeStart <= position.line && position.line <= s.scopeEnd)));
    if (matches.length > 0) {
        matches.sort((a, b) => b.line - a.line);
        const typeMatch = /\*?([A-Z][A-Za-z0-9_]*)/.exec(matches[0].detail);
        if (typeMatch) { return typeMatch[1]; }
    }
    const text = document.getText(new vscode.Range(new vscode.Position(0, 0), position));
    const patterns = [
        [new RegExp(`\\b${varName}\\b[^\\n]*:=\\s*net\\.(?:Listen|ListenNonBlock|ListenReusePort)\\b`), "NetListener"],
        [new RegExp(`\\b${varName}\\b[^\\n]*:=\\s*(?:net\\.Dial|net\\.DialTimeout|[A-Za-z_]\\w*\\.Accept)\\b`), "NetConn"],
        [new RegExp(`\\b${varName}\\b[^\\n]*:=\\s*net\\.ListenPacket\\b`), "NetPacketConn"],
        [new RegExp(`\\b${varName}\\b[^\\n]*:=\\s*net\\.NewPoller\\b`), "NetPoller"],
        [new RegExp(`\\b${varName}\\b[^\\n]*:=\\s*threads\\.NewStringChannel\\b`), "StringChannel"],
        [new RegExp(`\\b${varName}\\b[^\\n]*:=\\s*(?:threads\\.NewChannel|channel_new)\\b`), "Channel"],
        [new RegExp(`\\b${varName}\\b[^\\n]*:=\\s*json\\.Parse\\b`), "JsonDoc"],
        [new RegExp(`\\b${varName}\\b[^\\n]*:=\\s*http\\.(?:Get|Post)\\b`), "HttpClientResponse"],
        [new RegExp(`\\b${varName}\\s+\\*?([A-Z][A-Za-z0-9_]*)\\b`), "$1"],
    ];
    for (const [re, typeName] of patterns) {
        const hit = re.exec(text);
        if (hit) { return typeName === "$1" ? hit[1] : typeName; }
    }
    return null;
}

module.exports = { buildDocMarkdown, cleanMethodSignature, inferVarType, loadStdlibDocs, parseSignature };
