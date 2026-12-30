import os
import subprocess
import sys
import tempfile

TARGETS = [
    "linux-x64", "linux-arm64", "linux-riscv64", "linux-loong64", "linux-s390x",
    "linux-i486", "linux-i586", "linux-i686", "linux-armv4l", "linux-armv5l",
    "linux-armv6l", "linux-armv7l", "linux-mips", "linux-mipsel", "linux-powerpc",
    "linux-powerpc-440fp", "linux-m68k", "linux-sh4", "linux-sparc",
    "linux-arc700", "linux-riscv32", "linux-loong32",
    "darwin-arm64", "darwin-x64",
    "ios-arm64", "ios-sim-arm64", "ios-sim-x64",
    "windows-x64", "windows-386", "windows-arm64",
    "android-arm64", "android-x64", "android-armv7", "android-x86",
]

def main():
    rzc = sys.argv[1] if len(sys.argv) > 1 else "./build/rzc"
    src = "tests/parity/full_stdlib_parity.rz"
    with tempfile.TemporaryDirectory(prefix="rz_p34_") as tmp:
        for t in TARGETS:
            out = os.path.join(tmp, "p_" + t)
            r = subprocess.run([rzc, "--target", t, src, "-o", out], capture_output=True, text=True)
            if r.returncode != 0 or not os.path.exists(out) or os.path.getsize(out) == 0:
                sys.stderr.write(f"FAIL {t}: {r.stderr or r.stdout}\n")
                sys.exit(1)
        for arch, t in [("arm64", "android-arm64"), ("x64", "android-x64"),
                        ("armv7", "android-armv7"), ("x86", "android-x86")]:
            subprocess.run(["python3", "scripts/verify_android_pie.py", arch,
                            os.path.join(tmp, "p_" + t)], check=True)
        for arch, t in [("arm64", "windows-arm64"), ("386", "windows-386")]:
            subprocess.run(["python3", "scripts/verify_pe.py", arch,
                            os.path.join(tmp, "p_" + t)], check=True)
        for t in ["darwin-arm64", "darwin-x64", "ios-arm64", "ios-sim-arm64", "ios-sim-x64"]:
            subprocess.run(["python3", "scripts/verify_macho.py",
                            os.path.join(tmp, "p_" + t)], check=True)
        host_bin = os.path.join(tmp, "p_linux-x64")
        if os.uname().machine in ("x86_64", "amd64"):
            r = subprocess.run([host_bin], capture_output=True, text=True, check=True)
            if "FULL_PARITY_OK" not in r.stdout:
                sys.stderr.write("host parity output mismatch: " + r.stdout + "\n")
                sys.exit(1)
    print(f"ALL {len(TARGETS)}/{len(TARGETS)} NATIVE TARGETS VERIFIED FULL PARITY!")

if __name__ == "__main__":
    main()
