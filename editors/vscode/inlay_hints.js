const vscode = require("vscode");
const path = require("path");

const LIBRARY_PREFIX = "<rzc>/";
const DECL_RE = /^(\s*)(?:(?:if|for)\s+)?([A-Za-z_]\w*(?:\s*,\s*[A-Za-z_]\w*)*)\s*:=\s*(.+)$/;
const TRIVIAL_LITERAL_RES = [
    /^-?\d+(?:\.\d+)?$/,
    /^"(?:\\.|[^"\\])*"$/,
    /^'(?:\\.|[^'\\])'$/,
    /^(?:true|false|null|nil)$/,
];

function samePath(left, right) {
    return path.resolve(left).toLowerCase() === path.resolve(right).toLowerCase();
}

function isTrivialLiteral(rhs) {
    const expr = rhs.split(";")[0].trim();
    return TRIVIAL_LITERAL_RES.some((re) => re.test(expr));
}

function cleanTypeDetail(detail, name) {
    if (!detail) {
        return null;
    }
    let text = detail.trim();
    const varPrefix = new RegExp(`^var\\s+${name}\\s+`);
    if (varPrefix.test(text)) {
        text = text.replace(varPrefix, "").trim();
    }
    const nameSuffix = new RegExp(`\\s+${name}$`);
    if (nameSuffix.test(text)) {
        text = text.replace(nameSuffix, "").trim();
    }
    if (!text || text === name) {
        return null;
    }
    return text;
}

function indexLineSymbols(symbols, document) {
    const byLine = new Map();
    for (const sym of symbols) {
        if (sym.kind !== "variable" && sym.kind !== "local") {
            continue;
        }
        if (sym.file.startsWith(LIBRARY_PREFIX) || !samePath(sym.file, document.fileName)) {
            continue;
        }
        const type = cleanTypeDetail(sym.detail, sym.name);
        if (!type) {
            continue;
        }
        let lineMap = byLine.get(sym.line);
        if (!lineMap) {
            lineMap = new Map();
            byLine.set(sym.line, lineMap);
        }
        lineMap.set(sym.name, type);
    }
    return byLine;
}

function inlayHintsProvider(context, projects, symbolsOf) {
    return {
        async provideInlayHints(document, range) {
            if (!vscode.workspace.getConfiguration("razum").get("inlayHints.enabled", true)) {
                return [];
            }
            if (document.lineCount === 0) {
                return [];
            }
            const symbols = await symbolsOf(context, projects, document);
            const byLine = indexLineSymbols(symbols, document);
            const hints = [];
            const startLine = Math.max(0, range.start.line);
            const endLine = Math.min(document.lineCount - 1, range.end.line);
            for (let lineIndex = startLine; lineIndex <= endLine; lineIndex++) {
                const lineSymbols = byLine.get(lineIndex);
                if (!lineSymbols) {
                    continue;
                }
                const lineText = document.lineAt(lineIndex).text;
                if (!lineText.includes(":=")) {
                    continue;
                }
                const match = DECL_RE.exec(lineText);
                if (!match || isTrivialLiteral(match[3])) {
                    continue;
                }
                const lhsStart = lineText.indexOf(match[2], match[1].length);
                const idRe = /[A-Za-z_]\w*/g;
                let idMatch;
                while ((idMatch = idRe.exec(match[2])) !== null) {
                    const name = idMatch[0];
                    if (name === "_") {
                        continue;
                    }
                    const type = lineSymbols.get(name);
                    if (!type) {
                        continue;
                    }
                    const endCol = lhsStart + idMatch.index + name.length;
                    const hint = new vscode.InlayHint(new vscode.Position(lineIndex, endCol), `: ${type}`, vscode.InlayHintKind.Type);
                    hint.paddingLeft = false;
                    hints.push(hint);
                }
            }
            return hints;
        },
    };
}

module.exports = { inlayHintsProvider };
