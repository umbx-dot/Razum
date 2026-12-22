const KEYWORDS = new Set([
    "if", "else", "while", "for", "do", "switch", "case", "default", "return", "break", "continue",
    "import", "struct", "enum", "const", "extern", "export", "new", "sizeof", "fn", "asm",
]);
const TYPES = new Set([
    "void", "bool", "char", "byte", "sbyte", "short", "ushort", "int", "uint", "long", "ulong", "float", "double", "string",
]);
const LITERALS = new Set(["true", "false", "null"]);
const BUILT_IN = new Set(["print", "printf", "free", "input", "try_input", "has_key", "shrink_array", "range", "slice"]);
const TOKEN = /\/\/[^\n]*|\/\*[\s\S]*?(?:\*\/|$)|"(?:[^"\\\n]|\\.)*"?|'(?:[^'\\\n]|\\.)*'?|0[xX][0-9a-fA-F]+|\d+(?:\.\d*)?(?:[eE][+-]?\d+)?|\.\d+|[A-Za-z_]\w*|\s+|[\s\S]/gy;

export function escapeHtml(text) {
    return text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
}

const SHELL = /(?<comment>^[ \t]*#[^\n]*)|(?<string>"(?:\\.|[^"\\\n])*"|'[^'\n]*')|(?<constant>\$(?:\{[^}\n]+\}|\w+(?::\w+)?))|(?<function>^[ \t]*(?:(?:\$|PS>) +)?[.\w][\w./\\-]*)(?=[ \t]|$)|(?<keyword>(?<![\w./-])--?[A-Za-z][\w-]*)|(?<operator>[|&><]+)/gm;
const SETTINGS = /(?<comment>#[^\n]*)|(?<string>"(?:\\.|[^"\\\n])*"|'[^'\n]*')|(?<type>^[ \t]*\[{1,2}[\w.-]+\]{1,2})|(?<function>[\w.-]+(?=\s*[=(]))|(?<number>\b\d+(?:\.\d+)?\b)|(?<literal>\b(?:true|false|null)\b)/gm;
const ASSEMBLY = /(?<comment>;[^\n]*)|(?<string>"[^"\n]*"|'[^'\n]*')|(?<keyword>^[ \t]*[.%]?[a-zA-Z][\w.$]*)(?=[ \t]|:|$)|(?<type>\b(?:r(?:[a-z]{2}|\d+[dwb]?)|e[a-z]{2}|[abcd][hlx]|xmm\d+|ymm\d+)\b)|(?<number>\b(?:0x[0-9a-fA-F]+|\d+)\b)/gm;

export function highlightFence(text, language) {
    if (language === "rz" || language === "razum" || language === "c" || language === "cpp") {
        return highlight(text);
    }
    const pattern = ["sh", "bash", "shell", "powershell", "ps1", "console"].includes(language) ? SHELL
        : ["toml", "json", "cmake"].includes(language) ? SETTINGS
        : ["asm", "nasm"].includes(language) ? ASSEMBLY : null;
    if (!pattern) { return escapeHtml(text); }

    const parts = [];
    let end = 0;
    for (const match of text.matchAll(pattern)) {
        const kind = Object.keys(match.groups).find((key) => match.groups[key] !== undefined);
        parts.push(escapeHtml(text.slice(end, match.index)), '<span class="tok-' + kind + '">' + escapeHtml(match[0]) + "</span>");
        end = match.index + match[0].length;
    }
    return parts.join("") + escapeHtml(text.slice(end));
}

function classify(token, code, end) {
    const first = token[0];
    if (token.startsWith("//") || token.startsWith("/*")) {
        return "comment";
    }
    if (first === '"') {
        return "string";
    }
    if (first === "'") {
        return "char";
    }
    if (/[0-9.]/.test(first) && /\d/.test(token)) {
        return "number";
    }
    if (/[A-Za-z_]/.test(first)) {
        const tail = code.slice(end);
        if (KEYWORDS.has(token) ||
            (token === "in" && /\bfor\s+[A-Za-z_]\w*(?:\s*,\s*[A-Za-z_]\w*)?\s+$/.test(code.slice(0, end - 2))) ||
            (token === "unsafe" && /^\s*\{/.test(tail)) ||
            (token === "checked" && /^(?:\s*;|\s+\w+\s+\w+)/.test(tail)) ||
            (token === "from" && /^\s+[A-Za-z_]\w*\s*(?:[;{]|$)/.test(tail) && /\)\s*$/.test(code.slice(0, end - token.length)))) {
            return "keyword";
        }
        if (TYPES.has(token) || ((token === "local" || token === "localconst") && /^\s+[A-Za-z_]\w*\s*=/.test(tail)) ||
            (token === "local" && /^\s+[A-Za-z_]\w*\s*\(/.test(tail)) ||
            ((token === "owned" || token === "borrow" || token === "borrow_mut") && /^\s+[A-Za-z_]\w*\s*(?:\*|\[\s*\])/.test(tail))) {
            return "type";
        }
        if (LITERALS.has(token)) {
            return "literal";
        }
        const rest = tail.match(/^\s*(.)/);
        if (rest && rest[1] === "(") {
            return BUILT_IN.has(token) ? "builtin" : "function";
        }
        if (/^[A-Z][a-z]/.test(token)) {
            return "type-name";
        }
        if (/^[A-Z][A-Z0-9_]+$/.test(token)) {
            return "constant";
        }
        return null;
    }
    if (/[{}()[\];,.]/.test(first)) {
        return "punctuation";
    }
    if (/\S/.test(first)) {
        return "operator";
    }
    return null;
}

function formatEnd(code, at) {
    const lexer = new RegExp(TOKEN.source, "gy");
    let depth = 1;
    lexer.lastIndex = at;
    for (let match; (match = lexer.exec(code));) {
        if (match[0] === "{") { depth++; }
        if (match[0] === "}" && --depth === 0) { return match.index; }
    }
    return -1;
}

function formattedText(code, start) {
    let html = "";
    let literal = start;
    for (let index = start + 2; index < code.length && code[index] !== "\n"; index++) {
        const character = code[index];
        if (character === "\\" || ((character === "{" || character === "}") && code[index + 1] === character)) {
            index++;
        } else if (character === "{") {
            const end = formatEnd(code, index + 1);
            if (end < 0) { break; }
            html += `<span class="tok-string">${escapeHtml(code.slice(literal, index))}</span>`;
            html += `<span class="tok-punctuation">{</span>${highlight(code.slice(index + 1, end))}<span class="tok-punctuation">}</span>`;
            literal = end + 1;
            index = end;
        } else if (character === '"') {
            html += `<span class="tok-string">${escapeHtml(code.slice(literal, index + 1))}</span>`;
            return { html, end: index + 1 };
        }
    }
    const end = code.indexOf("\n", literal);
    const limit = end < 0 ? code.length : end;
    return { html: html + `<span class="tok-string">${escapeHtml(code.slice(literal, limit))}</span>`, end: limit };
}

export function highlight(code) {
    let html = "";
    const lexer = new RegExp(TOKEN.source, "gy");
    let match;
    while (lexer.lastIndex < code.length && (match = lexer.exec(code))) {
        const token = match[0];
        if (token === "f" && code[lexer.lastIndex] === '"') {
            const format = formattedText(code, match.index);
            html += format.html;
            lexer.lastIndex = format.end;
            continue;
        }
        const kind = classify(token, code, lexer.lastIndex);
        const escaped = escapeHtml(token);
        html += kind ? `<span class="tok-${kind}">${escaped}</span>` : escaped;
    }
    return html;
}
