#!/usr/bin/env python3
import concurrent.futures
import os
import shutil
import struct
import subprocess
import sys
import tempfile

TARGETS = [
    "linux-arm64",
    "darwin-arm64",
    "ios-arm64",
    "android-arm64",
    "windows-arm64",
    "freebsd-arm64",
    "uefi-arm64",
    "linux-riscv64",
    "linux-armv7hf",
    "windows-386",
    "linux-loong64",
    "linux-s390x",
    "linux-ppc64le",
    "linux-mips64le",
    "linux-sparc64",
    "wasip1-wasm",
    "wasip2-wasm",
    "wasm64",
]

SAMPLE_SRC = """func compute(n i32, u u32) u32 {
    var acc u32 = u * 8
    var rem u32 = u % 16
    var div u32 = u / 4
    var arr [16]i32
    var i i32 = 0
    for i < n && i < 16 {
        arr[i] = i * 4 + 0
        acc += u32(arr[i])
        i++
    }
    return (acc + rem + div) * 1 + 0
}

func main() {
    var x u32 = compute(12, 37)
    var y u32 = x ^ 0
    if y == 0 {
        return
    }
}
"""

ELF_MACH = {
    "linux-arm64": (2, 1, 183),
    "linux-riscv64": (2, 1, 243),
    "linux-armv7hf": (1, 1, 40),
    "linux-loong64": (2, 1, 258),
    "linux-s390x": (2, 2, 22),
    "linux-ppc64le": (2, 1, 21),
    "linux-mips64le": (2, 1, 8),
    "linux-sparc64": (2, 2, 43),
}


def run_cmd(cmd):
    return subprocess.run(cmd, capture_output=True, text=True, timeout=60)


def check_output_binary(target, path, root):
    if not os.path.exists(path) or os.path.getsize(path) == 0:
        return False, "missing or empty output"
    if target.startswith("android-"):
        arch = target.split("-", 1)[1]
        r = run_cmd([sys.executable, os.path.join(root, "scripts/verify_android_pie.py"), arch, path])
        return r.returncode == 0, (r.stderr or r.stdout).strip()
    if target in ("windows-arm64", "windows-386"):
        arch = "arm64" if target == "windows-arm64" else "386"
        r = run_cmd([sys.executable, os.path.join(root, "scripts/verify_pe.py"), arch, path])
        return r.returncode == 0, (r.stderr or r.stdout).strip()
    if target == "uefi-arm64":
        r = run_cmd([sys.executable, os.path.join(root, "scripts/verify_uefi_pe.py"), path, "--arm64"])
        return r.returncode == 0, (r.stderr or r.stdout).strip()
    if target in ("darwin-arm64", "ios-arm64"):
        plat = "macos" if target == "darwin-arm64" else "ios"
        r = run_cmd([sys.executable, os.path.join(root, "scripts/verify_macho.py"), path, "arm64", plat, "exe"])
        return r.returncode == 0, (r.stderr or r.stdout).strip()
    if target == "freebsd-arm64":
        r = run_cmd([sys.executable, os.path.join(root, "scripts/verify_bsd_elf.py"), path, "freebsd", "arm64"])
        return r.returncode == 0, (r.stderr or r.stdout).strip()
    if target == "wasip1-wasm":
        with open(path, "rb") as f:
            hdr = f.read(8)
        if hdr != b"\x00asm\x01\x00\x00\x00":
            return False, "bad wasm magic/version"
        return True, "ok"
    if target == "wasip2-wasm":
        r = run_cmd([sys.executable, os.path.join(root, "scripts/verify_wasm_next.py"), "wasip2", path])
        return r.returncode == 0, (r.stderr or r.stdout).strip()
    if target == "wasm64":
        r = run_cmd([sys.executable, os.path.join(root, "scripts/verify_wasm_next.py"), "wasm64", path])
        return r.returncode == 0, (r.stderr or r.stdout).strip()
    if target in ELF_MACH:
        cls, endian, mach = ELF_MACH[target]
        with open(path, "rb") as f:
            hdr = f.read(64)
        if hdr[:4] != b"\x7fELF" or hdr[4] != cls or hdr[5] != endian:
            return False, "bad ELF header"
        fmt = "<" if endian == 1 else ">"
        got = struct.unpack_from(fmt + "H", hdr, 18)[0]
        if got != mach:
            return False, f"expected e_machine={mach}, got {got}"
        return True, "ok"
    return True, "ok"


def test_target(target, rzc, root, src_path, tmpdir):
    out_o0 = os.path.join(tmpdir, f"{target}_O0.bin")
    out_opt = os.path.join(tmpdir, f"{target}_O.bin")
    r0 = run_cmd([rzc, src_path, "--target", target, "-o", out_o0])
    if r0.returncode != 0:
        return target, False, 0, 0, f"O0 failed: {(r0.stderr or r0.stdout).strip()}"
    r1 = run_cmd([rzc, src_path, "--target", target, "-O", "-o", out_opt])
    if r1.returncode != 0:
        return target, False, 0, 0, f"O failed: {(r1.stderr or r1.stdout).strip()}"
    ok0, msg0 = check_output_binary(target, out_o0, root)
    if not ok0:
        return target, False, 0, 0, f"O0 invalid: {msg0}"
    ok1, msg1 = check_output_binary(target, out_opt, root)
    if not ok1:
        return target, False, 0, 0, f"O invalid: {msg1}"
    s0 = os.path.getsize(out_o0)
    s1 = os.path.getsize(out_opt)
    emu_note = ""
    qemu_map = {"linux-arm64": "qemu-aarch64", "linux-riscv64": "qemu-riscv64", "linux-armv7hf": "qemu-arm"}
    qemu = qemu_map.get(target)
    if qemu and shutil.which(qemu):
        rq = run_cmd([qemu, out_opt])
        if rq.returncode != 0:
            return target, False, s0, s1, f"{qemu} exit {rq.returncode}"
        emu_note = f" [{qemu} ok]"
    return target, True, s0, s1, emu_note.strip() or "ok"


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    rzc = os.path.join(root, "build", "rzc")
    if not os.path.exists(rzc):
        print(f"missing {rzc}", file=sys.stderr)
        return 1
    with tempfile.TemporaryDirectory() as tmpdir:
        src_path = os.path.join(tmpdir, "sample.rz")
        with open(src_path, "w") as f:
            f.write(SAMPLE_SRC)
        failures = 0
        with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
            futs = [pool.submit(test_target, t, rzc, root, src_path, tmpdir) for t in TARGETS]
            for fut in futs:
                target, ok, s0, s1, note = fut.result()
                status = "PASS" if ok else "FAIL"
                delta = s1 - s0
                print(f"{status} {target:16s} O0={s0:7d} O={s1:7d} delta={delta:+7d} {note}")
                if not ok:
                    failures += 1
        print(f"SUMMARY: {len(TARGETS) - failures}/{len(TARGETS)} passed")
        return 1 if failures else 0


if __name__ == "__main__":
    raise SystemExit(main())
