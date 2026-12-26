#include "codegen/win32/arm64/wa64_internal.h"

WA64IdataLayout wa64_build_idata(const WA64Ctx *ctx, uint32_t rdata_rva, const char *dll_name) {
    static const char *const IMPORTS[WIN_IAT_COUNT] = {
        "ExitProcess", "GetStdHandle", "WriteFile", "GetProcessHeap", "HeapAlloc", "HeapFree", "Sleep",
        "GetCommandLineA", "GetCurrentProcessId", "GetTickCount64", "DeleteFileA", "CreateDirectoryA",
        "CreateFileA", "ReadFile", "CloseHandle", "GetFileAttributesA", "GetFileSize", "MoveFileA",
        "RemoveDirectoryA", "GetCurrentDirectoryA", "SetCurrentDirectoryA", "GetEnvironmentVariableA",
        "CreateThread", "SetFilePointer",
    };

    WA64IdataLayout il = {0};
    il.idt_size = 40;
    uint32_t ilt_off = 48;
    il.iat_off = ilt_off + (WIN_IAT_COUNT + 1) * 8;
    uint32_t dll_off = il.iat_off + (WIN_IAT_COUNT + 1) * 8;
    for (uint32_t i = 0; i < dll_off; i++) {
        wa64_b1(&il.idata, 0);
    }
    text_append_bytes(&il.idata, "kernel32.dll", 13);
    if ((il.idata.length & 1) != 0) {
        wa64_b1(&il.idata, 0);
    }
    uint64_t hint_rvas[WIN_IAT_COUNT];
    for (int i = 0; i < WIN_IAT_COUNT; i++) {
        hint_rvas[i] = rdata_rva + (uint64_t)il.idata.length;
        wa64_b2(&il.idata, 0);
        text_append_bytes(&il.idata, IMPORTS[i], strlen(IMPORTS[i]) + 1);
        if ((il.idata.length & 1) != 0) {
            wa64_b1(&il.idata, 0);
        }
    }
    while ((il.idata.length & 15) != 0) {
        wa64_b1(&il.idata, 0);
    }
    il.rdata_payload_off = (uint32_t)il.idata.length;
    if (ctx->rdata.length > 0) {
        text_append_bytes(&il.idata, ctx->rdata.data, ctx->rdata.length);
    }
    wa64_put4(il.idata.data + 0, rdata_rva + ilt_off);
    wa64_put4(il.idata.data + 12, rdata_rva + dll_off);
    wa64_put4(il.idata.data + 16, rdata_rva + il.iat_off);
    for (int i = 0; i < WIN_IAT_COUNT; i++) {
        wa64_put8(il.idata.data + ilt_off + (uint32_t)(i * 8), hint_rvas[i]);
        wa64_put8(il.idata.data + il.iat_off + (uint32_t)(i * 8), hint_rvas[i]);
    }

    if (dll_name != NULL) {
        int exp_count = 0;
        for (int i = 0; i < ctx->func_count; i++) {
            if (ctx->funcs[i].function->is_exported) {
                exp_count++;
            }
        }
        if (exp_count > 0) {
            while ((il.idata.length & 3) != 0) {
                wa64_b1(&il.idata, 0);
            }
            uint32_t ed_off = (uint32_t)il.idata.length;
            il.exp_rva = rdata_rva + ed_off;
            for (int k = 0; k < 40; k++) {
                wa64_b1(&il.idata, 0);
            }
            uint32_t eat_off = (uint32_t)il.idata.length;
            for (int i = 0; i < ctx->func_count; i++) {
                if (ctx->funcs[i].function->is_exported) {
                    wa64_b4(&il.idata, WA64_TEXT_RVA + (uint32_t)ctx->labels[ctx->funcs[i].label]);
                }
            }
            uint32_t npt_off = (uint32_t)il.idata.length;
            for (int i = 0; i < exp_count; i++) {
                wa64_b4(&il.idata, 0);
            }
            uint32_t ord_off = (uint32_t)il.idata.length;
            for (int i = 0; i < exp_count; i++) {
                wa64_b2(&il.idata, (uint16_t)i);
            }
            uint32_t dname_rva = rdata_rva + (uint32_t)il.idata.length;
            text_append_bytes(&il.idata, dll_name, strlen(dll_name) + 1);
            int idx = 0;
            for (int i = 0; i < ctx->func_count; i++) {
                if (ctx->funcs[i].function->is_exported) {
                    uint32_t nrva = rdata_rva + (uint32_t)il.idata.length;
                    text_append_bytes(&il.idata, ctx->funcs[i].function->name,
                                      strlen(ctx->funcs[i].function->name) + 1);
                    wa64_put4(il.idata.data + npt_off + (uint32_t)(idx * 4), nrva);
                    idx++;
                }
            }
            il.exp_size = (uint32_t)il.idata.length - ed_off;
            wa64_put4(il.idata.data + ed_off + 12, dname_rva);
            wa64_put4(il.idata.data + ed_off + 16, 1);
            wa64_put4(il.idata.data + ed_off + 20, (uint32_t)exp_count);
            wa64_put4(il.idata.data + ed_off + 24, (uint32_t)exp_count);
            wa64_put4(il.idata.data + ed_off + 28, rdata_rva + eat_off);
            wa64_put4(il.idata.data + ed_off + 32, rdata_rva + npt_off);
            wa64_put4(il.idata.data + ed_off + 36, rdata_rva + ord_off);
        }
    }
    return il;
}
