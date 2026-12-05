import os
from pathlib import Path
import subprocess
import sys
import tempfile

from legacy import assemble_legacy


ROOT = Path(__file__).resolve().parents[2]
COMPILER = Path(sys.argv[1]).resolve()
TARGET = "linux" if os.name == "nt" else "windows"
ARCHIVE = Path(sys.argv[2]).read_bytes()
CASES = [(ROOT / "tests/archive/probe.rz", ARCHIVE)]
if len(sys.argv) > 3:
    CASES.append((ROOT / "tests/https/https_client.rz", Path(sys.argv[3]).read_bytes()))

with tempfile.TemporaryDirectory(prefix="razum-cross-payloads-") as directory:
    for source, payload in CASES:
        for compile_with, env in (
            (subprocess.run, {**os.environ, "PATH": "", "RZ_NASM": "missing-nasm"}),
            (assemble_legacy, os.environ),
        ):
            target = Path(directory) / ("probe.exe" if TARGET == "windows" else "probe")
            compile_with([COMPILER, source, "--target", TARGET, "-O", "-o", target],
                           env=env, check=True, timeout=60)
            image = target.read_bytes()
            assert image.startswith(b"MZ" if TARGET == "windows" else bytes.fromhex("7f454c46"))
            assert image.count(payload) == 1, (source, TARGET, compile_with.__name__)
            target.unlink()
        print(f"ok   embedded {TARGET} helper for {source.stem}")
