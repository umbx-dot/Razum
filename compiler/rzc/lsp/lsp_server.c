#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "lsp/lsp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char INIT_CAPS[] =
    "{\"capabilities\":{"
    "\"textDocumentSync\":1,"
    "\"hoverProvider\":true,"
    "\"definitionProvider\":true,"
    "\"completionProvider\":{\"triggerCharacters\":[\".\"]},"
    "\"documentSymbolProvider\":true,"
    "\"documentFormattingProvider\":true,"
    "\"inlayHintProvider\":true,"
    "\"codeActionProvider\":true,"
    "\"renameProvider\":true"
    "},\"serverInfo\":{\"name\":\"rzc-lsp\",\"version\":\"0.6.0\"}}";

static void dispatch(LspState *state, const LspReq *req) {
    if (strcmp(req->method, "initialize") == 0) {
        if (req->root_uri != NULL) {
            free(state->root_path);
            state->root_path = lsp_uri_to_path(req->root_uri);
        }
        lsp_write_result(req, INIT_CAPS);
        return;
    }
    if (strcmp(req->method, "initialized") == 0) {
        return;
    }
    if (strcmp(req->method, "shutdown") == 0) {
        state->shutdown = true;
        lsp_write_result(req, "null");
        return;
    }
    if (strcmp(req->method, "exit") == 0) {
        state->running = false;
        return;
    }
    if (strcmp(req->method, "textDocument/didOpen") == 0) {
        LspDoc *doc = lsp_doc_open(state, req->uri, req->text, req->version);
        if (doc != NULL) {
            lsp_analyze_doc(state, doc);
            lsp_publish_diagnostics(doc);
        }
        return;
    }
    if (strcmp(req->method, "textDocument/didChange") == 0) {
        LspDoc *doc = lsp_doc_update(state, req->uri, req->text, req->version);
        if (doc != NULL) {
            lsp_analyze_doc(state, doc);
            lsp_publish_diagnostics(doc);
        }
        return;
    }
    if (strcmp(req->method, "textDocument/didClose") == 0) {
        if (req->uri != NULL) {
            TextBuffer empty = {0};
            text_append(&empty, "{\"uri\":");
            lsp_json_escape(&empty, req->uri);
            text_append(&empty, ",\"diagnostics\":[]}");
            lsp_write_notify("textDocument/publishDiagnostics", empty.data);
            free(empty.data);
            lsp_doc_close(state, req->uri);
        }
        return;
    }
    LspDoc *doc = lsp_doc_find(state, req->uri);
    if (strcmp(req->method, "textDocument/hover") == 0) {
        lsp_handle_hover(req, doc);
    } else if (strcmp(req->method, "textDocument/definition") == 0) {
        lsp_handle_definition(req, doc);
    } else if (strcmp(req->method, "textDocument/completion") == 0) {
        lsp_handle_completion(req, doc);
    } else if (strcmp(req->method, "textDocument/documentSymbol") == 0) {
        lsp_handle_document_symbol(req, doc);
    } else if (strcmp(req->method, "textDocument/formatting") == 0) {
        lsp_handle_formatting(req, doc);
    } else if (strcmp(req->method, "textDocument/inlayHint") == 0) {
        lsp_handle_inlay_hint(req, doc);
    } else if (strcmp(req->method, "textDocument/codeAction") == 0) {
        lsp_handle_code_action(req, doc);
    } else if (strcmp(req->method, "textDocument/rename") == 0) {
        lsp_handle_rename(req, doc);
    } else if (req->has_id) {
        lsp_write_error(req, -32601, "method not found");
    }
}

int rzc_run_lsp(void) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    LspState state = {.running = true};
    while (state.running) {
        char *msg = lsp_read_message();
        if (msg == NULL) {
            break;
        }
        LspReq req;
        if (lsp_parse_request(msg, &req)) {
            dispatch(&state, &req);
            lsp_req_free(&req);
        }
        free(msg);
    }
    int code = state.shutdown ? 0 : 1;
    lsp_state_free(&state);
    return code;
}
