const vscode = require("vscode");
const { spawn } = require("child_process");

function makeRange(r) {
    return new vscode.Range(r.start.line, r.start.character, r.end.line, r.end.character);
}

function makeEdit(e) {
    const we = new vscode.WorkspaceEdit();
    if (!e || !e.changes) { return we; }
    for (const [uri, edits] of Object.entries(e.changes)) {
        const target = vscode.Uri.parse(uri);
        for (const ed of edits) {
            we.replace(target, makeRange(ed.range), ed.newText);
        }
    }
    return we;
}

class LspClient {
    constructor(getBinary, diagnostics) {
        this.getBinary = getBinary;
        this.diagnostics = diagnostics;
        this.proc = null;
        this.buf = Buffer.alloc(0);
        this.nextId = 1;
        this.pending = new Map();
        this.ready = false;
        this.disposed = false;
        this.restarts = 0;
        this.maxRestarts = 3;
        this.openDocs = new Map();
        this.startPromise = null;
    }

    isReady() {
        return this.ready && this.proc !== null;
    }

    start() {
        if (this.disposed) { return Promise.resolve(false); }
        if (this.ready && this.proc) { return Promise.resolve(true); }
        if (this.startPromise) { return this.startPromise; }
        this.startPromise = this._launch().finally(() => { this.startPromise = null; });
        return this.startPromise;
    }

    _launch() {
        return new Promise((resolve) => {
            let child;
            try {
                child = spawn(this.getBinary(), ["lsp"], { windowsHide: true });
            } catch (_) {
                resolve(false);
                return;
            }
            this.proc = child;
            this.buf = Buffer.alloc(0);
            let settled = false;
            const finish = (ok) => {
                if (!settled) { settled = true; resolve(ok); }
            };
            child.stdout.on("data", (chunk) => this._onData(chunk));
            child.stdin.on("error", () => {});
            child.on("error", () => {
                this._reset(false);
                finish(false);
            });
            child.on("close", () => {
                const shouldRestart = !this.disposed && this.ready && this.restarts < this.maxRestarts;
                this._reset(false);
                finish(false);
                if (shouldRestart) {
                    this.restarts++;
                    setTimeout(() => this.start(), 500);
                }
            });
            const rootUri = vscode.workspace.workspaceFolders?.[0]?.uri.toString() || null;
            this.request("initialize", { processId: process.pid, rootUri, capabilities: {} }).then((res) => {
                if (!res || !res.capabilities) { finish(false); return; }
                this.ready = true;
                this.restarts = 0;
                this.notify("initialized", {});
                for (const doc of this.openDocs.values()) {
                    this.notify("textDocument/didOpen", { textDocument: doc });
                }
                finish(true);
            }).catch(() => finish(false));
        });
    }

    _reset(dispose) {
        this.ready = false;
        this.proc = null;
        this.buf = Buffer.alloc(0);
        for (const p of this.pending.values()) { p.reject(new Error("lsp stopped")); }
        this.pending.clear();
        if (dispose) { this.disposed = true; }
    }

    _send(msg) {
        if (!this.proc || !this.proc.stdin.writable) { return; }
        const body = Buffer.from(JSON.stringify(msg), "utf8");
        const header = Buffer.from(`Content-Length: ${body.length}\r\n\r\n`, "ascii");
        this.proc.stdin.write(Buffer.concat([header, body]));
    }

    request(method, params) {
        if (!this.proc) { return Promise.reject(new Error("lsp not running")); }
        const id = this.nextId++;
        return new Promise((resolve, reject) => {
            const timer = setTimeout(() => {
                if (this.pending.delete(id)) { reject(new Error("lsp timeout")); }
            }, 8000);
            this.pending.set(id, {
                resolve: (v) => { clearTimeout(timer); resolve(v); },
                reject: (e) => { clearTimeout(timer); reject(e); },
            });
            this._send({ jsonrpc: "2.0", id, method, params });
        });
    }

    notify(method, params) {
        this._send({ jsonrpc: "2.0", method, params });
    }

    _onData(chunk) {
        this.buf = Buffer.concat([this.buf, chunk]);
        while (true) {
            const sep = this.buf.indexOf("\r\n\r\n");
            if (sep < 0) { return; }
            const header = this.buf.slice(0, sep).toString("ascii");
            const m = /Content-Length:\s*(\d+)/i.exec(header);
            if (!m) { this.buf = this.buf.slice(sep + 4); continue; }
            const len = Number(m[1]);
            const end = sep + 4 + len;
            if (this.buf.length < end) { return; }
            const raw = this.buf.slice(sep + 4, end).toString("utf8");
            this.buf = this.buf.slice(end);
            let msg;
            try { msg = JSON.parse(raw); } catch (_) { continue; }
            if (msg.id !== undefined && this.pending.has(msg.id)) {
                const entry = this.pending.get(msg.id);
                this.pending.delete(msg.id);
                if (msg.error) { entry.reject(new Error(msg.error.message || "lsp error")); }
                else { entry.resolve(msg.result); }
            } else if (msg.method === "textDocument/publishDiagnostics" && msg.params) {
                const uri = vscode.Uri.parse(msg.params.uri);
                const list = (msg.params.diagnostics || []).map((d) => {
                    const sev = d.severity === 2 ? vscode.DiagnosticSeverity.Warning : vscode.DiagnosticSeverity.Error;
                    const diag = new vscode.Diagnostic(makeRange(d.range), d.message, sev);
                    diag.source = d.source || "rzc";
                    return diag;
                });
                this.diagnostics.set(uri, list);
            }
        }
    }

    didOpen(doc) {
        const td = { uri: doc.uri.toString(), languageId: "razum", version: doc.version, text: doc.getText() };
        this.openDocs.set(td.uri, td);
        if (this.isReady()) { this.notify("textDocument/didOpen", { textDocument: td }); }
    }

    didChange(doc) {
        const td = { uri: doc.uri.toString(), languageId: "razum", version: doc.version, text: doc.getText() };
        this.openDocs.set(td.uri, td);
        if (this.isReady()) {
            this.notify("textDocument/didChange", {
                textDocument: { uri: td.uri, version: td.version },
                contentChanges: [{ text: td.text }],
            });
        }
    }

    didClose(doc) {
        const uri = doc.uri.toString();
        this.openDocs.delete(uri);
        if (this.isReady()) { this.notify("textDocument/didClose", { textDocument: { uri } }); }
    }

    dispose() {
        const proc = this.proc;
        if (this.ready && proc) {
            this.request("shutdown", null).catch(() => {}).finally(() => {
                try { this.notify("exit", null); } catch (_) {}
                try { proc.kill(); } catch (_) {}
            });
        } else if (proc) {
            try { proc.kill(); } catch (_) {}
        }
        this._reset(true);
    }
}

module.exports = { LspClient, makeEdit, makeRange };
