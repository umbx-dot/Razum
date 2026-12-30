import concurrent.futures
import os
import struct
import subprocess
import sys
import tempfile

TARGETS_FULL = [
    "linux-x64", "linux-arm64", "linux-riscv64", "linux-loong64", "linux-s390x",
    "linux-ppc64", "linux-ppc64le", "linux-mips64", "linux-mips64le", "linux-sparc64",
    "linux-i486", "linux-i586", "linux-i686", "linux-armv4l", "linux-armv5l",
    "linux-armv6l", "linux-armv7l", "linux-armv7hf", "linux-mips", "linux-mipsel",
    "linux-powerpc", "linux-powerpc-440fp", "linux-m68k", "linux-sh4", "linux-sparc",
    "linux-arc700", "linux-riscv32", "linux-loong32",
    "darwin-arm64", "darwin-x64", "ios-arm64", "ios-sim-arm64", "ios-sim-x64",
    "tvos-arm64", "tvos-sim-arm64", "tvos-sim-x64",
    "watchos-arm64", "watchos-sim-arm64", "watchos-sim-x64",
    "visionos-arm64", "visionos-sim-arm64",
    "freebsd-x64", "freebsd-arm64", "freebsd-riscv64",
    "openbsd-x64", "openbsd-arm64", "netbsd-x64", "netbsd-arm64",
    "uefi-x64", "uefi-arm64",
    "windows-x64", "windows-386", "windows-arm64",
    "android-arm64", "android-x64", "android-armv7", "android-x86",
    "wasip2-wasm", "wasm64",
]

GUI_TARGETS = [
    "linux-x64", "windows-x64", "darwin-arm64", "darwin-x64",
    "ios-arm64", "ios-sim-arm64",
    "android-arm64", "android-x64", "android-armv7", "android-x86",
]

ELF64_CHECK = {
    "linux-ppc64": (2, 21, 2),
    "linux-ppc64le": (1, 21, 2),
    "linux-mips64": (2, 8, None),
    "linux-mips64le": (1, 8, None),
    "linux-sparc64": (2, 43, 0),
}


def run_cmd(cmd):
    return subprocess.run(cmd, capture_output=True, text=True, timeout=60)


def validate_binary(target, path, root):
    if target.startswith("android-"):
        arch = target.split("-", 1)[1]
        r = run_cmd([sys.executable, os.path.join(root, "scripts/verify_android_pie.py"), arch, path])
        return r.returncode == 0, r.stderr or r.stdout
    if target in ("windows-arm64", "windows-386"):
        arch = "arm64" if target == "windows-arm64" else "386"
        r = run_cmd([sys.executable, os.path.join(root, "scripts/verify_pe.py"), arch, path])
        return r.returncode == 0, r.stderr or r.stdout
    if target in ("uefi-x64", "uefi-arm64"):
        flag = "--x64" if target == "uefi-x64" else "--arm64"
        r = run_cmd([sys.executable, os.path.join(root, "scripts/verify_uefi_pe.py"), path, flag])
        return r.returncode == 0, r.stderr or r.stdout
    if any(target.startswith(p) for p in ("darwin-", "ios-", "tvos-", "watchos-", "visionos-")):
        parts = target.rsplit("-", 1)
        plat = "macos" if parts[0] == "darwin" else parts[0]
        arch = parts[1]
        r = run_cmd([sys.executable, os.path.join(root, "scripts/verify_macho.py"), path, arch, plat, "exe"])
        return r.returncode == 0, r.stderr or r.stdout
    if any(target.startswith(p) for p in ("freebsd-", "openbsd-", "netbsd-")):
        os_name, arch = target.split("-", 1)
        r = run_cmd([sys.executable, os.path.join(root, "scripts/verify_bsd_elf.py"), path, os_name, arch])
        return r.returncode == 0, r.stderr or r.stdout
    if target == "wasip2-wasm":
        r = run_cmd([sys.executable, os.path.join(root, "scripts/verify_wasm_next.py"), "wasip2", path])
        return r.returncode == 0, r.stderr or r.stdout
    if target == "wasm64":
        r = run_cmd([sys.executable, os.path.join(root, "scripts/verify_wasm_next.py"), "wasm64", path])
        return r.returncode == 0, r.stderr or r.stdout
    if target == "linux-armv7hf":
        with open(path, "rb") as f:
            hdr = f.read(52)
        if hdr[:4] != b"\x7fELF" or hdr[4] != 1 or hdr[5] != 1:
            return False, "bad ELF32 header"
        mach = struct.unpack_from("<H", hdr, 18)[0]
        flags = struct.unpack_from("<I", hdr, 36)[0]
        if mach != 40 or flags != 0x05000400:
            return False, f"expected EM_ARM(40) + 0x05000400, got mach={mach} flags=0x{flags:08x}"
        return True, "ok"
    if target in ELF64_CHECK:
        endian, exp_mach, exp_flags = ELF64_CHECK[target]
        with open(path, "rb") as f:
            hdr = f.read(64)
        if hdr[:4] != b"\x7fELF" or hdr[4] != 2 or hdr[5] != endian:
            return False, f"bad ELF64 endian={hdr[5]} expected={endian}"
        fmt = "<" if endian == 1 else ">"
        mach = struct.unpack_from(fmt + "H", hdr, 18)[0]
        flags = struct.unpack_from(fmt + "I", hdr, 48)[0]
        if mach != exp_mach:
            return False, f"expected mach={exp_mach}, got {mach}"
        if exp_flags is not None and flags != exp_flags:
            return False, f"expected flags=0x{exp_flags:x}, got 0x{flags:x}"
        return True, "ok"
    return os.path.getsize(path) > 0, "ok"


def test_one(rzc, src, target, out_dir, root):
    out = os.path.join(out_dir, f"parity_{target}")
    r = run_cmd([rzc, src, "--target", target, "-O", "-o", out])
    if r.returncode != 0:
        return target, False, (r.stderr or r.stdout).strip()[:400]
    ok, msg = validate_binary(target, out, root)
    if not ok:
        return target, False, f"VERIFY FAIL: {msg.strip()[:400]}"
    return target, True, f"{os.path.getsize(out)} B"


def test_gui(rzc, demo, target, out_dir):
    base = os.path.splitext(os.path.basename(demo))[0]
    out = os.path.join(out_dir, f"{base}_{target}")
    r = run_cmd([rzc, demo, "--target", target, "-o", out])
    if r.returncode != 0:
        return f"{base}@{target}", False, (r.stderr or r.stdout).strip()[:400]
    return f"{base}@{target}", True, f"{os.path.getsize(out)} B"


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    rzc = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "build/rzc")
    parity_src = os.path.join(root, "tests/parity/full_stdlib_parity.rz")
    failures = []
    with tempfile.TemporaryDirectory() as tmp:
        with concurrent.futures.ThreadPoolExecutor(max_workers=8) as ex:
            futs = [ex.submit(test_one, rzc, parity_src, t, tmp, root) for t in TARGETS_FULL]
            for f in concurrent.futures.as_completed(futs):
                t, ok, msg = f.result()
                if not ok:
                    failures.append((t, msg))
                    print(f"FAIL {t}: {msg}")
        wasi_src = os.path.join(tmp, "wasi_smoke.rz")
        with open(wasi_src, "w") as f:
            f.write('import (\n    "stdio"\n)\nfunc main() {\n    print("ok")\n}\n')
        t, ok, msg = test_one(rzc, wasi_src, "wasip1-wasm", tmp, root)
        if not ok:
            failures.append((t, msg))
            print(f"FAIL {t}: {msg}")
        print(f"PARITY: {len(TARGETS_FULL) + 1 - len(failures)}/{len(TARGETS_FULL) + 1} targets passed")

        demos = [
            os.path.join(root, "tests/gui/native_gui_demo.rz"),
            os.path.join(root, "tests/gui/full_media_gui_demo.rz"),
            os.path.join(root, "tests/gui/glass_demo.rz"),
            os.path.join(root, "tests/gui/gpu_glass_demo.rz"),
            os.path.join(root, "tests/gui/hw_media_demo.rz"),
            os.path.join(root, "tests/gui/imgui_suite_demo.rz"),
            os.path.join(root, "tests/gui/desktop_app_demo.rz"),
        ]
        demos = [d for d in demos if os.path.exists(d)]
        gui_fail = []
        with concurrent.futures.ThreadPoolExecutor(max_workers=8) as ex:
            futs = [ex.submit(test_gui, rzc, d, gt, tmp) for d in demos for gt in GUI_TARGETS]
            for f in concurrent.futures.as_completed(futs):
                name, ok, msg = f.result()
                if not ok:
                    gui_fail.append((name, msg))
                    print(f"GUI FAIL {name}: {msg}")
        total_gui = len(demos) * len(GUI_TARGETS)
        print(f"GUI: {total_gui - len(gui_fail)}/{total_gui} builds passed")
        failures.extend(gui_fail)

    if failures:
        sys.exit(1)
    print("ALL 60/60 TARGETS AND ALL CROSS-PLATFORM GUI BUILDS PASSED!")


if __name__ == "__main__":
    main()
