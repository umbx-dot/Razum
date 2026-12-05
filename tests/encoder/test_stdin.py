import os
from pathlib import Path
import subprocess
import sys
import tempfile

from legacy import assemble_legacy


ROOT = Path(__file__).resolve().parents[2]
COMPILER = Path(sys.argv[1]).resolve()
WINDOWS = os.name == "nt"
WITHOUT_TOOLS = {**os.environ, "PATH": "", "RZ_NASM": "missing-nasm", "RZ_CC": "missing-cc"}
C_ABI_CHECK = """
import ctypes
import os
import sys
load = ctypes.WinDLL if os.name == "nt" else ctypes.CDLL
library = load(sys.argv[1])
read_into = library.read_into
read_into.restype = ctypes.c_bool
read_into.argtypes = (ctypes.POINTER(ctypes.c_char), ctypes.c_int64)
buffer = ctypes.create_string_buffer(b"sentinel")
assert not read_into(buffer, 0)
assert buffer.value == b"sentinel"
assert read_into(buffer, len(buffer))
assert buffer.value == b"hello"
"""


with tempfile.TemporaryDirectory(prefix="razum-encoder-input-") as directory:
    work = Path(directory)
    source = ROOT / "tests/programs/read_input.rz"
    numeric_input = source.with_suffix(".input").read_bytes()
    numeric_output = source.with_suffix(".expected").read_bytes().replace(b"\r", b"")
    text = ROOT / "tests/encoder/stdin_text.rz"
    text_input = "abcdef\r\nGrüße 🌐\n".encode()
    for fixture, contents, expected, status in (
        (source, numeric_input, numeric_output, 0), (text, text_input, b"", 47),
    ):
        executable = work / ("stdin.exe" if WINDOWS else "stdin")
        for flags in ([], ["-O"], ["-march=znver3"]):
            for compile_with, env in ((subprocess.run, WITHOUT_TOOLS), (assemble_legacy, None)):
                compile_with([COMPILER, fixture, *flags, "-o", executable], env=env, check=True)
                output = subprocess.run([executable], input=contents, capture_output=True, timeout=10)
                assert (output.returncode, output.stdout.replace(b"\r", b""), output.stderr) == (status, expected, b""), output

    library = work / ("stdin_bridge.dll" if WINDOWS else "stdin_bridge.so")
    for compile_with, env in ((subprocess.run, WITHOUT_TOOLS), (assemble_legacy, None)):
        compile_with([COMPILER, ROOT / "tests/encoder/stdin_bridge.rz", "--shared", "-O", "-o", library],
                     env=env, check=True)
        subprocess.run([sys.executable, "-c", C_ABI_CHECK, str(library)], input=b"hello\n", check=True, timeout=10)

    combined = ROOT / "tests/encoder/windows_imports/combined_library.rz"
    for index, flags in enumerate(([], ["-O"], ["-march=znver3"])):
        dll = work / f"combined-{index}.dll"
        command = [COMPILER, combined, "--target", "windows", "--shared", *flags, "-o", dll]
        subprocess.run(command, env=WITHOUT_TOOLS, check=True)
        assert dll.read_bytes().startswith(b"MZ")
        if WINDOWS:
            program = "import ctypes, sys; assert ctypes.CDLL(sys.argv[1]).read_using_heap() == 71"
            subprocess.run([sys.executable, "-c", program, str(dll)], input=b"Go\n", check=True, timeout=10)

print("standard input matches both backends, preserves empty foreign buffers, and links with the Windows heap")
