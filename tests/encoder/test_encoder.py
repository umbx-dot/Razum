import os
from pathlib import Path
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parents[2]
REGISTERS = (
    "rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi",
    "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15",
)
REGISTERS32 = (
    "eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi",
    "r8d", "r9d", "r10d", "r11d", "r12d", "r13d", "r14d", "r15d",
)
IMMEDIATES = (0, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF, 0x100000000,
              0xFFFFFFFF7FFFFFFF, 0xFFFFFFFF80000000, 0xFFFFFFFFFFFFFFFF)
OFFSETS = (-2147483648, -129, -128, -1, 0, 1, 127, 128, 2147483647)


def reference():
    yield "bits 64"
    for dest, dest32 in zip(REGISTERS, REGISTERS32):
        yield f"push {dest}"
        yield f"pop {dest}"
        yield f"call {dest}"
        yield f"imul {dest}, r13"
        yield f"mov {dest32}, [rsp+40]"
        yield f"lea {dest}, [rsp+40]"
        yield f"mov {dest}, [rel $ - 9]"
        yield f"mov {dest}, strict qword 0xfedcba9876543210"
        for value in IMMEDIATES:
            yield f"mov {dest}, {value:#x}"
        for source, source32 in zip(REGISTERS, REGISTERS32):
            yield f"imul {dest32}, {source32}"
            for operation in ("mov", "add", "sub", "xor", "cmp", "test"):
                yield f"{operation} {dest32}, {source32}"
                yield f"{operation} {dest}, {source}"
            for offset in OFFSETS:
                address = f"[{source}{offset:+d}]"
                yield f"mov {dest}, {address}"
                yield f"mov {address}, {dest}"
    yield from (
        "sub rsp, 40", "add rsp, 48", "sub rsp, 127", "add rsp, 128",
        "start:", "call callee", "jmp near finish", "callee:", "ret",
        "finish:", "jmp near start",
        "jmp short $ - 126", "jmp short $ + 129", "jmp near $ - 127", "jmp near $ + 130",
    )


def check(compiler, nasm, probe, reference, work):
    expected = work / "reference.bin"
    actual = work / "encoder.bin"
    program = work / ("encoder.exe" if os.name == "nt" else "encoder")
    subprocess.run([nasm, "-f", "bin", "-o", expected, reference], check=True)
    environment = {**os.environ, "PATH": "", "RZ_NASM": str(work / "missing-nasm")}
    want = expected.read_bytes()
    for flags in ([], ["-O"]):
        subprocess.run([
            compiler, ROOT / "tests/encoder" / probe, "-I", ROOT / "toolchain/encoder",
            *flags, "-o", program,
        ], check=True)
        subprocess.run([program, actual], env=environment, check=True)
        got = actual.read_bytes()
        if got != want:
            offset = next((i for i, (a, b) in enumerate(zip(got, want)) if a != b), min(len(got), len(want)))
            raise SystemExit(
                f"{probe} {flags}: first difference at {offset}, "
                f"got {got[offset:offset + 8].hex()} ({len(got)} bytes), "
                f"expected {want[offset:offset + 8].hex()} ({len(want)} bytes)"
            )
    print(f"{probe} matched NASM for {len(want)} bytes in both build modes")
    return actual


with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    source = work / "reference.asm"
    source.write_text("\n".join(reference()) + "\n", encoding="ascii")
    nasm = os.environ.get("RZ_NASM", "nasm")
    check(sys.argv[1], nasm, "probe.rz", source, work)
    source.write_text(
        "bits 64\nstart:\nlea r9, [rel literal]\njle short done\ncall start\ndone:\nret\nliteral: db 42\n",
        encoding="ascii",
    )
    check(sys.argv[1], nasm, "payload_probe.rz", source, work)
    elf = check(sys.argv[1], nasm, "elf_probe.rz", ROOT / "tests/encoder/elf.asm", work)
    if sys.platform == "linux":
        elf.chmod(0o700)
        result = subprocess.run([elf], env={}, capture_output=True, check=True)
        if result.stdout != b"Hello from the Razum encoder!\n":
            raise SystemExit(f"unexpected ELF output: {result.stdout!r}")
        print("ELF fixture printed its message with an empty environment")

    generator = work / ("pe-probe.exe" if os.name == "nt" else "pe-probe")
    pe = work / "encoded-pe.exe"
    reference_pe = None
    for flags in ([], ["-O"]):
        subprocess.run([
            sys.argv[1], ROOT / "tests/encoder/pe_probe.rz", "-I", ROOT / "toolchain/encoder",
            *flags, "-o", generator,
        ], check=True)
        subprocess.run([generator, pe], env={**os.environ, "PATH": "", "RZ_NASM": "missing-nasm"}, check=True)
        image = pe.read_bytes()
        assert len(image) == 1536 and image[:2] == b"MZ" and image[64:68] == b"PE\0\0"
        assert image[328:336] == b".idata\0\0" and image[368:376] == b".text\0\0\0"
        assert b"ExitProcess\0kernel32.dll\0" in image
        if reference_pe is not None:
            assert image == reference_pe
        reference_pe = image
    if os.name == "nt":
        assert subprocess.run([pe], env={**os.environ, "PATH": ""}).returncode == 37
    print("PE fixture has identical bytes in both build modes")
