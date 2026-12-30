import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
RZC = os.path.join(ROOT, "build", "rzc")


def run_ok(path, opt=False):
    with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as f:
        out = f.name
    try:
        cmd = [RZC] + (["-O"] if opt else []) + [path, "-o", out]
        r = subprocess.run(cmd, capture_output=True, text=True)
        assert r.returncode == 0, f"compile failed ({cmd}): {r.stderr}"
        run = subprocess.run([out], capture_output=True, text=True)
        assert run.returncode == 0, f"run failed ({path}): {run.stderr}"
        return run.stdout.strip()
    finally:
        if os.path.exists(out):
            os.unlink(out)


def expect_compile_error(src, needle):
    with tempfile.NamedTemporaryFile(suffix=".rz", mode="w", delete=False) as f:
        f.write(src)
        path = f.name
    try:
        r = subprocess.run([RZC, "--check", path], capture_output=True, text=True)
        assert r.returncode != 0, f"expected compile error containing {needle!r}, got success"
        combined = r.stdout + r.stderr
        assert needle in combined, f"expected {needle!r} in error:\n{combined}"
    finally:
        os.unlink(path)


def main():
    for opt in (False, True):
        assert run_ok(os.path.join(ROOT, "tests/lang/test_struct_return.rz"), opt) == "STRUCT_RETURN_OK"
        assert run_ok(os.path.join(ROOT, "tests/lang/test_interfaces.rz"), opt) == "INTERFACES_OK"
        assert run_ok(os.path.join(ROOT, "tests/lang/test_tagged_unions_match.rz"), opt) == "TAGGED_UNIONS_MATCH_OK"

    expect_compile_error(
        'type P enum { A\n B(i64)\n C(string) }\nfunc main() {\n p := P.A\n match p {\n case A:\n }\n}\n',
        "not exhaustive",
    )
    expect_compile_error(
        'type C enum { Red\n Green\n Blue }\nfunc main() {\n c := C.Red\n match c {\n case Red:\n }\n}\n',
        "not exhaustive",
    )
    expect_compile_error(
        'type P enum { A\n B(i64) }\nfunc main() {\n p := P.A\n match p {\n case A:\n case A:\n case B(_):\n }\n}\n',
        "duplicate match arm",
    )
    expect_compile_error(
        'type P enum { A\n B(i64, string) }\nfunc main() {\n p := P.A\n match p {\n case A:\n case B(x):\n }\n}\n',
        "has 2 field(s), not 1",
    )
    expect_compile_error(
        'type S interface { Area() i64 }\ntype X struct { v i64 }\nfunc f(s S) {}\nfunc main() {\n x := X{1}\n f(&x)\n}\n',
        "does not implement interface 'S': missing method 'Area'",
    )
    print("V06_FEATURES_ALL_PASSED")


if __name__ == "__main__":
    main()
