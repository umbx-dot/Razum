#!/usr/bin/env python3
import json
import os
import subprocess
import sys

RZC = os.environ.get("RZC", os.path.join(os.path.dirname(__file__), "..", "..", "build", "rzc"))


def send_msg(proc, obj):
    body = json.dumps(obj).encode("utf-8")
    header = f"Content-Length: {len(body)}\r\n\r\n".encode("ascii")
    proc.stdin.write(header + body)
    proc.stdin.flush()


def recv_msg(proc):
    length = 0
    while True:
        line = proc.stdout.readline()
        if not line:
            raise EOFError("unexpected EOF from rzc lsp")
        line = line.decode("ascii").strip()
        if line == "":
            break
        if line.lower().startswith("content-length:"):
            length = int(line.split(":", 1)[1].strip())
    data = proc.stdout.read(length)
    return json.loads(data.decode("utf-8"))


def wait_for_id(proc, req_id):
    notes = []
    while True:
        msg = recv_msg(proc)
        if msg.get("id") == req_id:
            return msg, notes
        notes.append(msg)


def wait_for_diag(proc, uri):
    while True:
        msg = recv_msg(proc)
        if msg.get("method") == "textDocument/publishDiagnostics" and msg["params"]["uri"] == uri:
            return msg["params"]["diagnostics"]


def run_tests():
    proc = subprocess.Popen(
        [RZC, "lsp"],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )
    try:
        send_msg(proc, {"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"rootUri": "file:///tmp"}})
        init, _ = wait_for_id(proc, 1)
        caps = init["result"]["capabilities"]
        for key in ("hoverProvider", "definitionProvider", "completionProvider", "documentSymbolProvider",
                    "documentFormattingProvider", "inlayHintProvider", "codeActionProvider", "renameProvider"):
            assert caps.get(key), f"missing capability {key}"
        send_msg(proc, {"jsonrpc": "2.0", "method": "initialized", "params": {}})

        uri = "file:///tmp/lsp_sample.rz"
        valid = (
            "import (\n"
            "    \"os\"\n"
            "    \"stdio\"\n"
            ")\n\n"
            "func helper(a int, b int) int {\n"
            "    return a + b\n"
            "}\n\n"
            "func main() {\n"
            "    sum := helper(2, 3)\n"
            "    data, _ := os.ReadFile(\"x\")\n"
            "    print(sum, len(data))\n"
            "}\n"
        )
        send_msg(proc, {"jsonrpc": "2.0", "method": "textDocument/didOpen",
                        "params": {"textDocument": {"uri": uri, "languageId": "razum", "version": 1, "text": valid}}})
        diags = wait_for_diag(proc, uri)
        assert diags == [], f"expected no diagnostics, got {diags}"

        broken = "func main() {\n    var x int = \"oops\"\n}\n"
        send_msg(proc, {"jsonrpc": "2.0", "method": "textDocument/didChange",
                        "params": {"textDocument": {"uri": uri, "version": 2}, "contentChanges": [{"text": broken}]}})
        diags = wait_for_diag(proc, uri)
        assert len(diags) > 0, "expected diagnostics for broken code"

        send_msg(proc, {"jsonrpc": "2.0", "method": "textDocument/didChange",
                        "params": {"textDocument": {"uri": uri, "version": 3}, "contentChanges": [{"text": valid}]}})
        diags = wait_for_diag(proc, uri)
        assert diags == [], f"expected diagnostics to clear, got {diags}"

        send_msg(proc, {"jsonrpc": "2.0", "id": 2, "method": "textDocument/hover",
                        "params": {"textDocument": {"uri": uri}, "position": {"line": 10, "character": 14}}})
        hov, _ = wait_for_id(proc, 2)
        assert hov["result"] and "helper" in hov["result"]["contents"]["value"], f"bad hover: {hov}"

        send_msg(proc, {"jsonrpc": "2.0", "id": 3, "method": "textDocument/hover",
                        "params": {"textDocument": {"uri": uri}, "position": {"line": 11, "character": 20}}})
        hov2, _ = wait_for_id(proc, 3)
        assert hov2["result"] and "ReadFile" in hov2["result"]["contents"]["value"], f"bad stdlib hover: {hov2}"

        send_msg(proc, {"jsonrpc": "2.0", "id": 4, "method": "textDocument/definition",
                        "params": {"textDocument": {"uri": uri}, "position": {"line": 10, "character": 14}}})
        defn, _ = wait_for_id(proc, 4)
        assert defn["result"] and defn["result"]["range"]["start"]["line"] == 5, f"bad definition: {defn}"

        send_msg(proc, {"jsonrpc": "2.0", "id": 5, "method": "textDocument/completion",
                        "params": {"textDocument": {"uri": uri}, "position": {"line": 12, "character": 4}}})
        comp, _ = wait_for_id(proc, 5)
        labels = {c["label"] for c in comp["result"]}
        assert "helper" in labels and "os" in labels and "func" in labels, f"missing completions: {sorted(labels)[:20]}"

        send_msg(proc, {"jsonrpc": "2.0", "id": 6, "method": "textDocument/documentSymbol",
                        "params": {"textDocument": {"uri": uri}}})
        syms, _ = wait_for_id(proc, 6)
        snames = {s["name"] for s in syms["result"]}
        assert "helper" in snames and "main" in snames, f"bad symbols: {snames}"

        messy_uri = "file:///tmp/lsp_fmt.rz"
        messy = "func   main(){\nprint(1)\n}\n"
        send_msg(proc, {"jsonrpc": "2.0", "method": "textDocument/didOpen",
                        "params": {"textDocument": {"uri": messy_uri, "languageId": "razum", "version": 1, "text": messy}}})
        wait_for_diag(proc, messy_uri)
        send_msg(proc, {"jsonrpc": "2.0", "id": 7, "method": "textDocument/formatting",
                        "params": {"textDocument": {"uri": messy_uri}}})
        fmt, _ = wait_for_id(proc, 7)
        assert len(fmt["result"]) == 1 and "    print(1)" in fmt["result"][0]["newText"], f"bad format: {fmt}"

        send_msg(proc, {"jsonrpc": "2.0", "id": 8, "method": "textDocument/inlayHint",
                        "params": {"textDocument": {"uri": uri},
                                   "range": {"start": {"line": 0, "character": 0}, "end": {"line": 15, "character": 0}}}})
        hints, _ = wait_for_id(proc, 8)
        assert any("int" in h["label"] for h in hints["result"]), f"bad inlay hints: {hints}"

        imp_uri = "file:///tmp/lsp_imp.rz"
        imp_src = "func main() {\n    _, _ := os.ReadFile(\"a\")\n}\n"
        send_msg(proc, {"jsonrpc": "2.0", "method": "textDocument/didOpen",
                        "params": {"textDocument": {"uri": imp_uri, "languageId": "razum", "version": 1, "text": imp_src}}})
        wait_for_diag(proc, imp_uri)
        send_msg(proc, {"jsonrpc": "2.0", "id": 9, "method": "textDocument/codeAction",
                        "params": {"textDocument": {"uri": imp_uri},
                                   "range": {"start": {"line": 1, "character": 12}, "end": {"line": 1, "character": 14}},
                                   "context": {"diagnostics": []}}})
        acts, _ = wait_for_id(proc, 9)
        assert any("os" in a["title"] for a in acts["result"]), f"bad codeAction: {acts}"

        send_msg(proc, {"jsonrpc": "2.0", "id": 10, "method": "textDocument/rename",
                        "params": {"textDocument": {"uri": uri}, "position": {"line": 5, "character": 6}, "newName": "sum2"}})
        ren, _ = wait_for_id(proc, 10)
        assert len(ren["result"]["changes"][uri]) == 2, f"bad rename: {ren}"

        send_msg(proc, {"jsonrpc": "2.0", "id": 11, "method": "shutdown", "params": None})
        wait_for_id(proc, 11)
        send_msg(proc, {"jsonrpc": "2.0", "method": "exit", "params": None})
        rc = proc.wait(timeout=5)
        assert rc == 0, f"expected exit 0, got {rc}"
        print("PASS: all LSP end-to-end tests passed")
    finally:
        if proc.poll() is None:
            proc.kill()


if __name__ == "__main__":
    run_tests()
