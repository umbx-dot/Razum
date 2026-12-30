#!/usr/bin/env python3
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
RZC = os.path.join(ROOT, "build", "rzc")
RZ = os.path.join(ROOT, "build", "rz")
VERIFY_MACHO = os.path.join(ROOT, "scripts", "verify_macho.py")
VERIFY_BSD = os.path.join(ROOT, "scripts", "verify_bsd_elf.py")


def run(cmd, env=None, check=True):
    return subprocess.run(cmd, env=env, text=True, capture_output=True, check=check)


def test_static_linux_preserved(tmp):
    src = os.path.join(tmp, "static.rz")
    out = os.path.join(tmp, "static_bin")
    with open(src, "w", encoding="utf-8") as f:
        f.write('import (\n    stdio\n)\nfunc main() int {\n    print("static ok")\n    return 0\n}\n')
    res = run([RZC, src, "-O", "-o", out], check=False)
    assert res.returncode == 0, res.stderr
    ph = run(["readelf", "-l", out]).stdout
    assert "INTERP" not in ph, ph
    assert "DYNAMIC" not in ph, ph
    got = run([out])
    assert got.returncode == 0 and got.stdout.strip() == "static ok", (got.returncode, got.stdout, got.stderr)
    print("PASS test_static_linux_preserved")


def test_libc_and_libm_linux(tmp):
    src = os.path.join(tmp, "libc_libm.rz")
    out = os.path.join(tmp, "libc_libm_bin")
    code = (
        'import (\n    stdio\n)\n'
        'extern "libc" func abs(x i32) i32\n'
        'extern "libc" func strlen(s string) i64\n'
        'extern "libc" func atoi(s string) i32\n'
        'extern "libc" func strncmp(a string, b string, n i64) i32\n'
        'extern "libm" func sqrt(x f64) f64\n'
        'extern "libm" func floor(x f64) f64\n'
        'extern "libm" func sin(x f64) f64\n'
        'func main() int {\n'
        '    var a i32 = abs(-42)\n'
        '    var n i64 = strlen("hello rozum")\n'
        '    var p i32 = atoi("-7")\n'
        '    var c i32 = strncmp("abcde", "abcxy", 3)\n'
        '    var s f64 = sqrt(144.0)\n'
        '    var fl f64 = floor(3.9)\n'
        '    var z f64 = sin(0.0)\n'
        '    var ok int = 0\n'
        '    if a == 42 && n == 11 && p == -7 && c == 0 && s == 12.0 && fl == 3.0 && z == 0.0 {\n'
        '        ok = 1\n'
        '    }\n'
        '    print(ok)\n'
        '    return 0\n'
        '}\n'
    )
    with open(src, "w", encoding="utf-8") as f:
        f.write(code)
    res = run([RZC, src, "-O", "-o", out], check=False)
    assert res.returncode == 0, res.stderr
    dyn = run(["readelf", "-d", out]).stdout
    assert "libc.so.6" in dyn, dyn
    assert "libm.so.6" in dyn, dyn
    got = run([out])
    assert got.returncode == 0 and got.stdout.strip() == "1", (got.returncode, got.stdout, got.stderr)
    print("PASS test_libc_and_libm_linux")


def test_custom_so_via_bindgen(tmp):
    hdr = os.path.join(tmp, "razum_ffi_test.h")
    csrc = os.path.join(tmp, "razum_ffi_test.c")
    so = "/tmp/librazum_ffi_test.so"
    with open(hdr, "w", encoding="utf-8") as f:
        f.write(
            "struct FfiPair { int a; int b; };\n"
            "int ffi_add_pair(struct FfiPair *p);\n"
            "double ffi_mix(int a, double b, float c, int d, int e, int f, int g, int h);\n"
            "int ffi_str_eq(const char *s, const char *t);\n"
        )
    with open(csrc, "w", encoding="utf-8") as f:
        f.write(
            '#include <string.h>\n'
            'struct FfiPair { int a; int b; };\n'
            'int ffi_add_pair(struct FfiPair *p) { return p->a + p->b; }\n'
            'double ffi_mix(int a, double b, float c, int d, int e, int f, int g, int h) {\n'
            '    return (double)(a + d + e + f + g + h) + b + (double)c;\n'
            '}\n'
            'int ffi_str_eq(const char *s, const char *t) { return strcmp(s, t) == 0 ? 1 : 0; }\n'
        )
    run(["cc", "-shared", "-fPIC", "-O2", csrc, "-o", so])
    bindings = os.path.join(tmp, "ffi_bind.rz")
    bg = run([RZ, "bindgen", hdr, "--lib", "razum_ffi_test", "-o", bindings], check=False)
    assert bg.returncode == 0, bg.stderr
    with open(bindings, "r", encoding="utf-8") as f:
        btxt = f.read()
    assert 'extern "razum_ffi_test"' in btxt, btxt
    src = os.path.join(tmp, "use_bind.rz")
    out = os.path.join(tmp, "use_bind_bin")
    with open(src, "w", encoding="utf-8") as f:
        f.write(
            'import (\n    stdio\n)\n'
            + btxt
            + "\nfunc main() int {\n"
            + "    var p FfiPair = FfiPair{19, 23}\n"
            + "    var sum i32 = ffi_add_pair(&p)\n"
            + "    var mix f64 = ffi_mix(1, 2.5, f32(1.5), 2, 3, 4, 5, 6)\n"
            + '    var s1 string = "razum"\n'
            + '    var s2 string = "other"\n'
            + '    var eq i32 = ffi_str_eq((*u8)(&s1[0]), (*u8)(&s1[0]))\n'
            + '    var ne i32 = ffi_str_eq((*u8)(&s1[0]), (*u8)(&s2[0]))\n'
            + "    var ok int = 0\n"
            + "    if sum == 42 && mix == 25.0 && eq == 1 && ne == 0 {\n"
            + "        ok = 1\n"
            + "    }\n"
            + '    print(ok)\n'
            + "    return 0\n"
            + "}\n"
        )
    res = run([RZC, src, "-O", "-o", out], check=False)
    assert res.returncode == 0, res.stderr
    env = dict(os.environ)
    env["LD_LIBRARY_PATH"] = "/tmp" + (":" + env["LD_LIBRARY_PATH"] if env.get("LD_LIBRARY_PATH") else "")
    got = run([out], env=env)
    assert got.returncode == 0 and got.stdout.strip() == "1", (got.returncode, got.stdout, got.stderr)
    os.remove(so)
    print("PASS test_custom_so_via_bindgen")


def test_cross_compile_targets(tmp):
    src = os.path.join(tmp, "cross_ffi.rz")
    with open(src, "w", encoding="utf-8") as f:
        f.write(
            'extern "libc" func abs(x i32) i32\n'
            'extern "libm" func sqrt(x f64) f64\n'
            'func main() int {\n'
            '    var a i32 = abs(-9)\n'
            '    var b f64 = sqrt(16.0)\n'
            '    return a == 9 && b == 4.0 ? 0 : 1\n'
            '}\n'
        )
    macho_targets = [
        ("macos-x64", "x64", "macos"),
        ("macos-arm64", "arm64", "macos"),
    ]
    for tgt, arch, plat in macho_targets:
        out = os.path.join(tmp, tgt)
        res = run([RZC, "--target", tgt, src, "-o", out], check=False)
        assert res.returncode == 0, (tgt, res.stderr)
        v = run([sys.executable, VERIFY_MACHO, out, arch, plat], check=False)
        assert v.returncode == 0, (tgt, v.stdout, v.stderr)
    bsd_targets = [
        ("freebsd-x64", "freebsd", "x64"),
        ("freebsd-arm64", "freebsd", "arm64"),
        ("openbsd-x64", "openbsd", "x64"),
    ]
    for tgt, osname, arch in bsd_targets:
        out = os.path.join(tmp, tgt)
        res = run([RZC, "--target", tgt, src, "-o", out], check=False)
        assert res.returncode == 0, (tgt, res.stderr)
        v = run([sys.executable, VERIFY_BSD, out, osname, arch], check=False)
        assert v.returncode == 0, (tgt, v.stdout, v.stderr)
        dyn = run(["readelf", "-d", out]).stdout
        assert "libm.so" in dyn, (tgt, dyn)
    print("PASS test_cross_compile_targets")


def check_no_comments():
    files = [os.path.join(ROOT, "tests", "ffi", "test_dynamic_ffi.py")]
    for path in files:
        with open(path, "r", encoding="utf-8") as f:
            lines = f.read().splitlines()
        assert len(lines) <= 200, (path, len(lines))
        for i, line in enumerate(lines[1:], 2):
            assert not re.match(r"^\s*#", line), (path, i, line)


def main():
    check_no_comments()
    with tempfile.TemporaryDirectory() as tmp:
        test_static_linux_preserved(tmp)
        test_libc_and_libm_linux(tmp)
        test_custom_so_via_bindgen(tmp)
        test_cross_compile_targets(tmp)
    print("ALL DYNAMIC FFI TESTS PASSED")


if __name__ == "__main__":
    main()
