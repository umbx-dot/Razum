import sys

def read_uleb(buf, pos):
    val = 0
    shift = 0
    while True:
        b = buf[pos]
        pos += 1
        val |= (b & 0x7F) << shift
        if (b & 0x80) == 0:
            return val, pos
        shift += 7

def read_sleb(buf, pos):
    val = 0
    shift = 0
    while True:
        b = buf[pos]
        pos += 1
        val |= (b & 0x7F) << shift
        shift += 7
        if (b & 0x80) == 0:
            if b & 0x40:
                val -= 1 << shift
            return val, pos

def read_str(buf, pos):
    n, pos = read_uleb(buf, pos)
    return buf[pos:pos + n].decode("utf-8"), pos + n

def walk_core_module(data, expect_wasm64=False, expect_wasip2=False):
    assert data[:8] == b"\x00asm\x01\x00\x00\x00", "bad core wasm header"
    pos = 8
    sections = {}
    while pos < len(data):
        sid = data[pos]
        pos += 1
        slen, pos = read_uleb(data, pos)
        payload = data[pos:pos + slen]
        assert len(payload) == slen, f"truncated section {sid}"
        sections[sid] = payload
        pos += slen
    assert 1 in sections, "missing type section"
    assert 2 in sections, "missing import section"
    assert 3 in sections, "missing func section"
    assert 5 in sections, "missing memory section"
    assert 6 in sections, "missing global section"
    assert 7 in sections, "missing export section"
    assert 10 in sections, "missing code section"

    mp = sections[5]
    mc, p = read_uleb(mp, 0)
    assert mc >= 1, "no memory defined"
    flags = mp[p]
    p += 1
    if expect_wasm64:
        assert (flags & 0x04) == 0x04, f"expected Memory64 flag 0x04, got {flags:#x}"
    _, p = read_uleb(mp, p)

    gp = sections[6]
    gc, p = read_uleb(gp, 0)
    assert gc >= 2, "expected SP and HP globals"
    for i in range(2):
        vt = gp[p]
        mut = gp[p + 1]
        p += 2
        assert mut == 1, f"global {i} must be mutable"
        if expect_wasm64:
            assert vt == 0x7E, f"global {i} must be i64 in wasm64, got {vt:#x}"
            assert gp[p] == 0x42, f"global {i} init must be i64.const"
            _, p = read_sleb(gp, p + 1)
        else:
            assert vt == 0x7F, f"global {i} must be i32 in wasm32, got {vt:#x}"
            assert gp[p] == 0x41, f"global {i} init must be i32.const"
            _, p = read_sleb(gp, p + 1)
        assert gp[p] == 0x0B, f"global {i} missing end opcode"
        p += 1

    if expect_wasm64 and 11 in sections:
        dp = sections[11]
        dc, p = read_uleb(dp, 0)
        assert dc >= 1
        mode, p = read_uleb(dp, p)
        assert mode == 0
        assert dp[p] == 0x42, "data segment offset must use i64.const in wasm64"

    fc, _ = read_uleb(sections[3], 0)
    cc, _ = read_uleb(sections[10], 0)
    assert fc == cc, f"func count ({fc}) != code count ({cc})"

    ip = sections[2]
    ic, p = read_uleb(ip, 0)
    imports = []
    for _ in range(ic):
        mod, p = read_str(ip, p)
        name, p = read_str(ip, p)
        kind = ip[p]
        p += 1
        _, p = read_uleb(ip, p)
        assert kind == 0
        imports.append((mod, name))

    ep = sections[7]
    ec, p = read_uleb(ep, 0)
    exports = {}
    for _ in range(ec):
        name, p = read_str(ep, p)
        kind = ep[p]
        p += 1
        idx, p = read_uleb(ep, p)
        exports[name] = (kind, idx)

    if expect_wasip2:
        mods = {m for m, _ in imports}
        required_mods = [
            "wasi:sockets/tcp@0.2.0",
            "wasi:sockets/tcp-create-socket@0.2.0",
            "wasi:cli/stdout@0.2.0",
            "wasi:clocks/wall-clock@0.2.0",
            "wasi:filesystem/types@0.2.0",
        ]
        for rm in required_mods:
            assert rm in mods, f"missing required WASI P2 import module: {rm}"
        assert "cabi_realloc" in exports, "missing cabi_realloc export"
        assert "memory" in exports, "missing memory export"
    return fc, len(imports), list(exports.keys())

def verify_wasm64(path):
    with open(path, "rb") as f:
        data = f.read()
    fc, ic, exps = walk_core_module(data, expect_wasm64=True, expect_wasip2=False)
    print(f"OK wasm64: {path} funcs={fc} imports={ic} exports={exps}")

def verify_wasip2(path):
    with open(path, "rb") as f:
        data = f.read()
    assert data[:8] == b"\x00asm\x0d\x00\x01\x00", "bad component model header"
    pos = 8
    core = None
    has_run_export = False
    while pos < len(data):
        sid = data[pos]
        pos += 1
        slen, pos = read_uleb(data, pos)
        payload = data[pos:pos + slen]
        assert len(payload) == slen, f"truncated component section {sid}"
        if sid == 1 and core is None:
            core = payload
        if sid == 11:
            ec, p = read_uleb(payload, 0)
            for _ in range(ec):
                tag = payload[p]
                p += 1
                assert tag == 0
                name, p = read_str(payload, p)
                if name == "wasi:cli/run@0.2.0":
                    has_run_export = True
                p += 2
                _, p = read_uleb(payload, p)
                p += 1
        pos += slen
    assert core is not None, "component missing section 1 core module"
    assert has_run_export, "component missing wasi:cli/run@0.2.0 export"
    fc, ic, exps = walk_core_module(core, expect_wasm64=False, expect_wasip2=True)
    print(f"OK wasip2: {path} funcs={fc} imports={ic} exports={exps}")

def main():
    if len(sys.argv) != 3:
        print("usage: verify_wasm_next.py <wasm64|wasip2> <path>", file=sys.stderr)
        sys.exit(2)
    mode, path = sys.argv[1], sys.argv[2]
    if mode == "wasm64":
        verify_wasm64(path)
    elif mode == "wasip2":
        verify_wasip2(path)
    else:
        print(f"unknown mode: {mode}", file=sys.stderr)
        sys.exit(2)

if __name__ == "__main__":
    main()
