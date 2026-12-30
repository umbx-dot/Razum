import os
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RZC = ROOT / "build" / "rzc"
RZ = Path(os.environ.get("RZ_BIN", str(ROOT / "build" / "rz")))


def run_cmd(args, cwd=None, env=None, check=True):
    merged = os.environ.copy()
    if env:
        merged.update(env)
    proc = subprocess.run(
        [str(a) for a in args],
        cwd=str(cwd) if cwd else None,
        env=merged,
        text=True,
        capture_output=True,
    )
    if check and proc.returncode != 0:
        raise AssertionError(
            f"command failed ({proc.returncode}): {args}\nSTDOUT:\n{proc.stdout}\nSTDERR:\n{proc.stderr}"
        )
    return proc


def init_git_repo(repo_dir: Path, mod_name: str, source: str, tag: str):
    repo_dir.mkdir(parents=True, exist_ok=True)
    (repo_dir / f"{mod_name}.rz").write_text(source, encoding="utf-8")
    (repo_dir / "razum.toml").write_text(
        f'manifest_version = 1\n[project]\nname = "{mod_name}"\nversion = "1.0.0"\n',
        encoding="utf-8",
    )
    run_cmd(["git", "init", "-q"], cwd=repo_dir)
    run_cmd(["git", "config", "user.email", "test@example.com"], cwd=repo_dir)
    run_cmd(["git", "config", "user.name", "Test User"], cwd=repo_dir)
    run_cmd(["git", "add", "."], cwd=repo_dir)
    run_cmd(["git", "commit", "-q", "-m", "initial"], cwd=repo_dir)
    run_cmd(["git", "tag", tag], cwd=repo_dir)


class TestPkgAndBindgen(unittest.TestCase):
    def test_package_manager_path_git_lock_remove(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            env = {"RZ_CACHE": str(base / "cache"), "RZC": str(RZC)}

            local_pkg = base / "local_math"
            local_pkg.mkdir()
            (local_pkg / "local_math.rz").write_text(
                "func lm_add(a i32, b i32) i32 {\n    return a + b\n}\n",
                encoding="utf-8",
            )

            git_pkg = base / "git_calc"
            init_git_repo(
                git_pkg,
                "git_calc",
                "func gc_mul(a i32, b i32) i32 {\n    return a * b\n}\n",
                "v1.0.0",
            )

            app = base / "myapp"
            run_cmd([RZ, "init", "myapp"], cwd=base, env=env)
            run_cmd([RZ, "add", "../local_math"], cwd=app, env=env)
            run_cmd([RZ, "add", f"file://{git_pkg}@v1.0.0"], cwd=app, env=env)

            deps_out = run_cmd([RZ, "deps"], cwd=app, env=env).stdout
            self.assertIn("local_math", deps_out)
            self.assertIn("git_calc", deps_out)
            self.assertIn("v1.0.0", deps_out)
            self.assertEqual(deps_out, run_cmd([RZ, "list"], cwd=app, env=env).stdout)

            lock_text = (app / "razum.lock").read_text(encoding="utf-8")
            self.assertIn("[package.local_math]", lock_text)
            self.assertIn('path = "../local_math"', lock_text)
            self.assertIn("[package.git_calc]", lock_text)
            self.assertRegex(lock_text, r'commit = "[0-9a-f]{40}"')
            checksums = re.findall(r'checksum = "([0-9a-f]{64})"', lock_text)
            self.assertEqual(len(checksums), 2)

            (app / "src" / "main.rz").write_text(
                "import (\n    stdio\n    local_math\n    git_calc\n)\n\n"
                "func main() i32 {\n    var s i32 = lm_add(19, 23)\n"
                '    var p i32 = gc_mul(6, 7)\n    print(f"{s} {p}")\n    return 0\n}\n',
                encoding="utf-8",
            )
            run_cmd([RZ, "build"], cwd=app, env=env)
            exe = app / "build" / "linux-x64" / "dev" / "myapp"
            self.assertEqual(run_cmd([exe], cwd=app).stdout.strip(), "42 42")

            (app / "razum.lock").write_text(lock_text.replace(checksums[0], "0" * 64), encoding="utf-8")
            tamper = run_cmd([RZ, "build", "--locked"], cwd=app, env=env, check=False)
            self.assertNotEqual(tamper.returncode, 0)
            self.assertIn("checksum mismatch", tamper.stdout + tamper.stderr)

            self.assertNotEqual(run_cmd([RZ, "remove", "nope"], cwd=app, env=env, check=False).returncode, 0)
            run_cmd([RZ, "remove", "local_math"], cwd=app, env=env)
            run_cmd([RZ, "remove", "git_calc"], cwd=app, env=env)
            self.assertNotIn("local_math", (app / "razum.toml").read_text(encoding="utf-8"))
            self.assertNotIn("git_calc", (app / "razum.toml").read_text(encoding="utf-8"))
            self.assertNotIn("local_math", (app / "razum.lock").read_text(encoding="utf-8"))
            self.assertEqual(run_cmd([RZ, "deps"], cwd=app, env=env).stdout.strip(), "No dependencies.")

    def test_bindgen_complex_header_check(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            header = base / "demo.h"
            out_rz = base / "demo.rz"
            header.write_text(
                "#ifndef DEMO_H\n#define DEMO_H\n#include <stdint.h>\n"
                "#define DEMO_VERSION 3\n#define DEMO_FLAGS 0x10\n#define DEMO_NEG -4\n"
                '#define DEMO_MASK (1 << 4)\n#define DEMO_NAME "demo"\n#define DEMO_MACRO(x) ((x) + 1)\n'
                "enum DemoMode { DEMO_OFF = 0, DEMO_ON, DEMO_AUTO = 16 };\n"
                "typedef enum { DEMO_ERR = -1, DEMO_OK = 0 } demo_status_t;\n"
                "typedef struct demo_ctx demo_ctx_t;\n"
                "typedef uint32_t demo_id_t;\n"
                "typedef void (*demo_cb_t)(int code, void *user);\n"
                "typedef struct demo_point {\n"
                "    float x;\n    double y;\n    uint8_t tag[8];\n"
                "    unsigned int bits : 4;\n    demo_cb_t cb;\n    struct demo_point *next;\n"
                "} demo_point_t;\n"
                "static inline int demo_helper(int v) { return v * 2; }\n"
                "extern void demo_init(void);\n"
                "extern demo_status_t demo_process(\n"
                "    demo_ctx_t *ctx,\n    const char *label,\n    demo_point_t *pt,\n"
                "    size_t count,\n    demo_id_t type\n"
                ") __attribute__((nonnull(1)));\n"
                "extern int demo_printf(const char *fmt, ...);\n#endif\n",
                encoding="utf-8",
            )
            run_cmd([RZ, "bindgen", header, "-o", out_rz, "--lib", "libdemo.so.1", "--prefix", "DEMO_"])
            generated = out_rz.read_text(encoding="utf-8")
            self.assertIn('extern "libdemo" func demo_init()', generated)
            self.assertIn("const VERSION i32 = 3", generated)
            self.assertIn("const MASK i32 = (1 << 4)", generated)
            self.assertIn("type demo_ctx_t struct", generated)
            self.assertIn("_opaque u8", generated)
            self.assertIn("next *demo_point_t", generated)
            self.assertIn("type_ u32", generated)
            self.assertNotIn("demo_helper", generated)
            self.assertNotIn("demo_printf", generated)
            run_cmd([RZC, "--check", out_rz])
            self.assertIn('extern "demo" func demo_init()', run_cmd([RZ, "bindgen", header, "--lib", "demo"]).stdout)

    def test_bindgen_libc_and_windows_ffi(self):
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            header = base / "mini_c.h"
            bindings = base / "mini_c.rz"
            win_bindings = base / "msvcrt_c.rz"
            main_rz = base / "main.rz"
            header.write_text(
                "#include <stddef.h>\nint abs(int x);\nsize_t strlen(const char *s);\nint atoi(const char *s);\n",
                encoding="utf-8",
            )
            run_cmd([RZ, "bindgen", header, "-o", bindings, "--lib", "libc.so.6"])
            text = bindings.read_text(encoding="utf-8")
            self.assertIn('extern "libc" func abs(x i32) i32', text)
            self.assertIn('extern "libc" func strlen(s *u8) u64', text)
            self.assertIn('extern "libc" func atoi(s *u8) i32', text)
            run_cmd([RZC, "--check", bindings])

            run_cmd([RZ, "bindgen", header, "-o", win_bindings, "--lib", "msvcrt"])
            main_rz.write_text(
                "import (\n    msvcrt_c\n)\n\n"
                "func main() i32 {\n    var a i32 = abs(-42)\n"
                '    var n u64 = strlen((*u8)("hello"))\n    var v i32 = atoi((*u8)("123"))\n'
                "    return a + i32(n) + v\n}\n",
                encoding="utf-8",
            )
            run_cmd([RZC, "--check", main_rz, "-I", base])
            out_exe = base / "ffi_test.exe"
            run_cmd([RZC, main_rz, "-I", base, "--target", "windows", "-o", out_exe])
            self.assertTrue(out_exe.exists())
            self.assertGreater(out_exe.stat().st_size, 0)
            if shutil.which("wine"):
                res = run_cmd(["wine", out_exe], check=False)
                self.assertEqual(res.returncode, 170)


if __name__ == "__main__":
    unittest.main()
