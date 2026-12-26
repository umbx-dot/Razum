#include "codegen/wasm/wasm.h"

void wasm_emit_load(TextBuffer *code, ValueType t, uint32_t offset) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE:
            wasm_byte(code, 0x2D);
            wasm_u32(code, 0);
            wasm_u32(code, offset);
            break;
        case TYPE_SBYTE:
            wasm_byte(code, 0x2C);
            wasm_u32(code, 0);
            wasm_u32(code, offset);
            break;
        case TYPE_SHORT:
            wasm_byte(code, 0x2E);
            wasm_u32(code, 1);
            wasm_u32(code, offset);
            break;
        case TYPE_USHORT:
            wasm_byte(code, 0x2F);
            wasm_u32(code, 1);
            wasm_u32(code, offset);
            break;
        case TYPE_LONG:
        case TYPE_ULONG:
            wasm_byte(code, 0x29);
            wasm_u32(code, 3);
            wasm_u32(code, offset);
            break;
        case TYPE_FLOAT:
            wasm_byte(code, 0x2A);
            wasm_u32(code, 2);
            wasm_u32(code, offset);
            break;
        case TYPE_DOUBLE:
            wasm_byte(code, 0x2B);
            wasm_u32(code, 3);
            wasm_u32(code, offset);
            break;
        default:
            wasm_byte(code, 0x28);
            wasm_u32(code, 2);
            wasm_u32(code, offset);
            break;
    }
}

void wasm_emit_store(TextBuffer *code, ValueType t, uint32_t offset) {
    switch (t) {
        case TYPE_BOOL:
        case TYPE_CHAR:
        case TYPE_BYTE:
        case TYPE_SBYTE:
            wasm_byte(code, 0x3A);
            wasm_u32(code, 0);
            wasm_u32(code, offset);
            break;
        case TYPE_SHORT:
        case TYPE_USHORT:
            wasm_byte(code, 0x3B);
            wasm_u32(code, 1);
            wasm_u32(code, offset);
            break;
        case TYPE_LONG:
        case TYPE_ULONG:
            wasm_byte(code, 0x37);
            wasm_u32(code, 3);
            wasm_u32(code, offset);
            break;
        case TYPE_FLOAT:
            wasm_byte(code, 0x38);
            wasm_u32(code, 2);
            wasm_u32(code, offset);
            break;
        case TYPE_DOUBLE:
            wasm_byte(code, 0x39);
            wasm_u32(code, 3);
            wasm_u32(code, offset);
            break;
        default:
            wasm_byte(code, 0x36);
            wasm_u32(code, 2);
            wasm_u32(code, offset);
            break;
    }
}

void wasm_emit_cast(TextBuffer *code, ValueType from, ValueType to) {
    if (from == to) {
        return;
    }
    uint8_t wf = wasm_val_type(from);
    uint8_t wt = wasm_val_type(to);
    bool fu = wasm_is_unsigned_type(from);
    bool tu = wasm_is_unsigned_type(to);
    if (wf == wt) {
        if (wt == WASM_I32) {
            if (to == TYPE_BOOL) {
                wasm_byte(code, 0x41);
                wasm_s32(code, 0);
                wasm_byte(code, 0x47);
            } else if (to == TYPE_BYTE || to == TYPE_CHAR) {
                wasm_byte(code, 0x41);
                wasm_s32(code, 255);
                wasm_byte(code, 0x71);
            } else if (to == TYPE_SBYTE) {
                wasm_byte(code, 0x41);
                wasm_s32(code, 24);
                wasm_byte(code, 0x74);
                wasm_byte(code, 0x41);
                wasm_s32(code, 24);
                wasm_byte(code, 0x75);
            } else if (to == TYPE_USHORT) {
                wasm_byte(code, 0x41);
                wasm_s32(code, 65535);
                wasm_byte(code, 0x71);
            } else if (to == TYPE_SHORT) {
                wasm_byte(code, 0x41);
                wasm_s32(code, 16);
                wasm_byte(code, 0x74);
                wasm_byte(code, 0x41);
                wasm_s32(code, 16);
                wasm_byte(code, 0x75);
            }
        }
        return;
    }
    if (wf == WASM_I32 && wt == WASM_I64) {
        wasm_byte(code, fu ? 0xAD : 0xAC);
    } else if (wf == WASM_I64 && wt == WASM_I32) {
        wasm_byte(code, 0xA7);
        if (to == TYPE_BOOL || to == TYPE_BYTE || to == TYPE_CHAR || to == TYPE_SBYTE || to == TYPE_SHORT || to == TYPE_USHORT) {
            wasm_emit_cast(code, TYPE_INT, to);
        }
    } else if (wf == WASM_I32 && wt == WASM_F32) {
        wasm_byte(code, fu ? 0xB3 : 0xB2);
    } else if (wf == WASM_I32 && wt == WASM_F64) {
        wasm_byte(code, fu ? 0xB8 : 0xB7);
    } else if (wf == WASM_I64 && wt == WASM_F32) {
        wasm_byte(code, fu ? 0xB5 : 0xB4);
    } else if (wf == WASM_I64 && wt == WASM_F64) {
        wasm_byte(code, fu ? 0xBA : 0xB9);
    } else if (wf == WASM_F32 && wt == WASM_I32) {
        wasm_byte(code, tu ? 0xA9 : 0xA8);
    } else if (wf == WASM_F64 && wt == WASM_I32) {
        wasm_byte(code, tu ? 0xAB : 0xAA);
    } else if (wf == WASM_F32 && wt == WASM_I64) {
        wasm_byte(code, tu ? 0xAF : 0xAE);
    } else if (wf == WASM_F64 && wt == WASM_I64) {
        wasm_byte(code, tu ? 0xB1 : 0xB0);
    } else if (wf == WASM_F32 && wt == WASM_F64) {
        wasm_byte(code, 0xBB);
    } else if (wf == WASM_F64 && wt == WASM_F32) {
        wasm_byte(code, 0xB6);
    }
}
