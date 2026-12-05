import ctypes
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from legacy import assemble_legacy


ROOT = Path(__file__).resolve().parents[2]
COMPILER = Path(sys.argv[1]).resolve()
WINDOWS = os.name == "nt"
EXE = ".exe" if WINDOWS else ""
WITHOUT_NASM = {**os.environ, "PATH": "", "RZ_NASM": "missing-nasm"}
NEWLINE = "\r\n" if WINDOWS else "\n"
EXAMPLES = [
    (ROOT / "tests/encoder/return_program.rz", b"", 37),
    (ROOT / "tests/encoder/scalar_program.rz", ("Integer wrap and loops" + NEWLINE).encode(), 25),
    (ROOT / "examples/hello.rz", ("Hello from razum!" + NEWLINE).encode(), 0),
    (ROOT / "tests/encoder/internal_program.rz",
     NEWLINE.join(("First line", "", "Grüße 🌐", "Last line", "")).encode(), 37),
]

def check_pe_layout(image):
    pe, = struct.unpack_from("<I", image, 60)
    section_count, = struct.unpack_from("<H", image, pe + 6)
    optional_size, = struct.unpack_from("<H", image, pe + 20)
    optional = pe + 24
    entry, code = struct.unpack_from("<II", image, optional + 16)
    alignment, = struct.unpack_from("<I", image, optional + 32)
    image_size, header_size = struct.unpack_from("<II", image, optional + 56)
    align = lambda size: ((size + alignment - 1) // alignment) * alignment
    next_rva = align(header_size)
    assert entry == code == next_rva
    for index in range(section_count):
        section = optional + optional_size + index * 40
        virtual_size, rva = struct.unpack_from("<II", image, section + 8)
        assert virtual_size > 0 and rva == next_rva
        next_rva += align(virtual_size)
    assert image_size == next_rva


with tempfile.TemporaryDirectory(prefix="razum-internal-test-") as directory:
    work = Path(directory)
    output = work / f"native{EXE}"
    baseline = work / f"baseline{EXE}"
    for source, stdout, status in EXAMPLES:
        sizes = []
        for flags in ([], ["-O"]):
            assemble_legacy([COMPILER, source, *flags, "-o", baseline], check=True)
            normal = subprocess.run([baseline], capture_output=True)
            assert (normal.stdout, normal.returncode) == (stdout, status), normal
            baseline.with_suffix(".asm").unlink()
            run = subprocess.run(
                [COMPILER, source, *flags, "-o", output, "--run"],
                env=WITHOUT_NASM, capture_output=True,
            )
            assert (run.stdout, run.returncode, run.stderr) == (stdout, status, b""), run
            image = output.read_bytes()
            sizes.append(len(image))
            if WINDOWS:
                assert image[:2] == b"MZ" and image[64:68] == b"PE\0\0"
                assert image[88 + 16:88 + 20] == b"\0\x20\0\0"
                if stdout:
                    assert b"WriteConsoleW\0" in image and b"WriteFile\0" in image
                    wide = ("Grüße 🌐" if source.name == "internal_program.rz" else stdout.decode().strip()).encode("utf-16le")
                    offset = image.find(wide)
                    assert offset >= 0 and offset % 2 == 0
            else:
                assert len(image) < baseline.stat().st_size, source
                assert image[:4] == b"\x7fELF"
                assert image[68:72] == b"\x05\0\0\0"
            assert not list(work.glob("*.asm")) and not list(work.glob("*.tmp"))
        zen3 = work / f"zen3{EXE}"
        subprocess.run([COMPILER, source, "-march=znver3", "-o", zen3],
                       env=WITHOUT_NASM, check=True)
        assert zen3.read_bytes() == output.read_bytes()
        if not WINDOWS and status:
            assert sizes[1] < sizes[0], sizes

    generated = ROOT / "tests/encoder/generated_program.rz"
    for flags in ([], ["-O"], ["-march=znver3"]):
        assemble_legacy([COMPILER, generated, *flags, "-o", baseline], check=True)
        assembly = baseline.with_suffix(".asm").read_text()
        baseline.with_suffix(".asm").unlink()
        subprocess.run([COMPILER, generated, *flags, "-o", output], env=WITHOUT_NASM, check=True)
        if flags == ["-march=znver3"]:
            image = output.read_bytes()
            legacy = baseline.read_bytes()
            for mnemonic in ("shlx", "sarx", "shrx"):
                assert mnemonic in assembly, (mnemonic, assembly)
            for prefix in (1, 2, 3):
                patterns = [legacy[at:at + 5] for at in range(len(legacy) - 4)
                            if legacy[at] == 0xc4 and legacy[at + 1] & 0x1f == 2
                            and legacy[at + 2] & 0x87 == 0x80 | prefix and legacy[at + 3] == 0xf7]
                assert patterns and all(pattern in image for pattern in patterns), (prefix, patterns)
        else:
            for program in (baseline, output):
                run = subprocess.run([program], capture_output=True)
                assert (run.returncode, run.stdout, run.stderr) == (86, b"", b""), run

    arguments = ROOT / "tests/encoder/arguments_program.rz"
    for flags in ([], ["-O"], ["-march=znver3"]):
        assemble_legacy([COMPILER, arguments, *flags, "-o", baseline], check=True)
        baseline.with_suffix(".asm").unlink()
        subprocess.run([COMPILER, arguments, *flags, "-o", output], env=WITHOUT_NASM, check=True)
        for program in (baseline, output):
            for argv, status in (([], 12), (["", "A B", "🌐"], 47)):
                run = subprocess.run([program, *argv], capture_output=True)
                assert (run.returncode, run.stdout, run.stderr) == (status, b"", b""), run
        if WINDOWS:
            image = output.read_bytes()
            for name in (b"ExitProcess", b"GetCommandLineW", b"WideCharToMultiByte", b"VirtualAlloc"):
                assert name + bytes(1) in image, name
            assert b"GetStdHandle" + bytes(1) not in image

    buffered = ROOT / "tests/encoder/output_program.rz"
    for flags in ([], ["-O"], ["-march=znver3"]):
        assemble_legacy([COMPILER, buffered, *flags, "-o", baseline], check=True)
        baseline.with_suffix(".asm").unlink()
        subprocess.run([COMPILER, buffered, *flags, "-o", output], env=WITHOUT_NASM, check=True)
        for text in ("A B", "界" * 23000):
            expected = NEWLINE.join((f"[{text}] [Grüße 🌐]",
                                     "-9223372036854775808 18446744073709551615",
                                     "Flushed at exit 🌐")).encode()
            for program in (baseline, output):
                run = subprocess.run([program, text, "Grüße 🌐"], capture_output=True)
                assert (run.returncode, run.stdout, run.stderr) == (47, expected, b""), (
                    flags, program, len(text), run.returncode, len(run.stdout), run.stderr,
                )
        if WINDOWS:
            image = output.read_bytes()
            names = ("ExitProcess", "GetCommandLineW", "WideCharToMultiByte", "VirtualAlloc", "GetStdHandle",
                     "GetConsoleMode", "WriteFile", "WriteConsoleW", "MultiByteToWideChar")
            assert all(name.encode() + bytes(1) in image for name in names)
            assert struct.unpack_from("<I", image, 88 + 212)[0] == (len(names) + 1) * 8

    floating_output = ROOT / "tests/encoder/float_output_program.rz"
    for flags in ([], ["-O"], ["-march=znver3"]):
        assemble_legacy([COMPILER, floating_output, *flags, "-o", baseline], check=True)
        baseline.with_suffix(".asm").unlink()
        subprocess.run([COMPILER, floating_output, *flags, "-o", output], env=WITHOUT_NASM, check=True)
        expected = NEWLINE.join(("12.125", "-1.25e-6", "9.5e20", "0.0", "inf", "nan",
                                 "0.03125", "42.0", "-42", "")).encode()
        for program in (baseline, output):
            run = subprocess.run([program], capture_output=True)
            assert (run.returncode, run.stdout, run.stderr) == (47, expected, b""), run

    object_source = ROOT / "examples/mixed_static/razum/parts.rz"
    for source, flags, name in (
        (EXAMPLES[0][0], [], f"keep-scalar{EXE}"),
        (generated, ["-O"], f"keep-generated{EXE}"),
        (object_source, ["--target", "linux", "--object"], "keep-object.o"),
        (object_source, ["--target", "linux", "--shared"], "keep-shared.so"),
        (ROOT / "tests/dll/mathlib.rz", ["--target", "windows", "--dll"], "keep-library.dll"),
    ):
        kept = work / name
        args = [COMPILER, source, *flags, "-o", kept]
        strict = {**WITHOUT_NASM, "RZ_CC": "missing-cc"}
        subprocess.run(args, env=strict, check=True)
        expected = kept.read_bytes()
        subprocess.run([*args, "--asm"], env=strict, check=True)
        assert kept.read_bytes() == expected
        assert "bits 64" in kept.with_suffix(".asm").read_text()
        kept.with_suffix(".asm").unlink()

    suffix = ".obj" if WINDOWS else ".o"
    for flags in ([], ["-O"], ["-march=znver3"]):
        native_object = work / f"native-parts{suffix}"
        legacy_object = work / f"legacy-parts{suffix}"
        assemble_legacy([COMPILER, object_source, *flags, "--object", "-o", legacy_object], check=True)
        legacy_object.with_suffix(".asm").unlink()
        subprocess.run([COMPILER, object_source, *flags, "--object", "-o", native_object],
                       env=WITHOUT_NASM, check=True)
        assert native_object.with_suffix(".h").read_bytes() == legacy_object.with_suffix(".h").read_bytes()
        image = native_object.read_bytes()
        if WINDOWS:
            machine, section_count, _, symbol_table, symbol_count = struct.unpack_from("<HHIII", image)
            assert (machine, section_count, symbol_count) == (0x8664, 2, 7)
            assert image[symbol_table:symbol_table + 8] == b".text" + bytes(3)
            assert struct.unpack_from("<H", image, 20 + 32)[0] > 0
            assert struct.unpack_from("<H", image, 60 + 32)[0] == 1
        else:
            assert image[:7] == b"\x7fELF\x02\x01\x01"
            assert struct.unpack_from("<HH", image, 16) == (1, 62)
            sections, = struct.unpack_from("<Q", image, 40)
            assert struct.unpack_from("<Q", image, sections + 3 * 64 + 32)[0] > 0
            assert struct.unpack_from("<Q", image, sections + 4 * 64 + 32)[0] == 24
            assert b".note.GNU-stack" in image

    encoder_start = ROOT / "toolchain/encoder/bridge/native.rz"
    subprocess.run([COMPILER, encoder_start, "-I", ROOT / "toolchain/encoder", "--object", "-O",
                    "-o", work / f"standalone-encoder{suffix}"], env=WITHOUT_NASM, check=True)

    source = ROOT / "tests/encoder/output_program.rz"
    cross = "linux" if WINDOWS else "windows"
    magic = b"\x7fELF" if WINDOWS else b"MZ"
    cross_output = work / ("other" if WINDOWS else "other.exe")
    cross_object = work / ("other-object.o" if WINDOWS else "other-object.obj")
    target_flags = (f"--target={cross}", "-O")
    for compile_with, env in ((subprocess.run, WITHOUT_NASM), (assemble_legacy, None)):
        compile_with([COMPILER, source, *target_flags, "-o", cross_output], env=env, check=True)
        assert cross_output.read_bytes().startswith(magic)
        compile_with([COMPILER, object_source, *target_flags, "--object", "-o", cross_object], env=env, check=True)
        assert cross_object.read_bytes().startswith(b"\x7fELF" if WINDOWS else b"d\x86")
    run = subprocess.run([COMPILER, source, "--target", cross, "--run", "-o", work / "run-target"],
                         env=WITHOUT_NASM, capture_output=True)
    assert run.returncode == 2 and b"--run requires the host target" in run.stderr
    assert not (work / "run-target").exists()
    windows_only = ROOT / "tests/programs/windows_library.rz"
    subprocess.run([COMPILER, windows_only, "--target", "windows", "--check"], check=True)
    check = subprocess.run([COMPILER, windows_only, "--target", "linux", "--check"], capture_output=True)
    assert check.returncode == 1 and b"windows" in check.stderr

    for flags in ([], ["-O"], ["-march=znver3"]):
        library = work / f"native-shared-{len(flags)}-{''.join(flags)}.so"
        linkerless = {**WITHOUT_NASM, "RZ_CC": str(work / "missing-cc")}
        subprocess.run([COMPILER, object_source, "--target", "linux", "--shared", *flags, "-o", library],
                       env=linkerless, check=True)
        if not WINDOWS:
            assert library.with_suffix(".h").read_bytes() == native_object.with_suffix(".h").read_bytes()
        image = library.read_bytes()
        assert image[:7] == b"\x7fELF\x02\x01\x01"
        assert struct.unpack_from("<HH", image, 16) == (3, 62)
        assert (library.name.encode() + bytes(1)) in image
        data_flags, = struct.unpack_from("<I", image, 120 + 4)
        assert data_flags == 6
        if not WINDOWS:
            shared = ctypes.CDLL(str(library))
            shared.razum_name.restype = ctypes.c_char_p
            assert shared.razum_name() == b"Razum"
            value = ctypes.c_int32.in_dll(shared, "shift")
            value.value = 7
            marker = ctypes.c_uint8()
            assert shared.razum_step(35, ctypes.byref(marker)) == 42 and marker.value == 35

    for index, flags in enumerate(([], ["-O"], ["-march=znver3"])):
        for name, source in (("mathlib", "mathlib"), ("lifecycle", "lifecycle/plugin"), ("reject", "reject/plugin")):
            dll = work / f"{name}-{index}.dll"
            subprocess.run([COMPILER, ROOT / f"tests/dll/{source}.rz", "--target", "windows", "--dll", *flags, "-o", dll],
                           env=WITHOUT_NASM, check=True)
            image = dll.read_bytes()
            assert image.startswith(b"MZ") and struct.unpack_from("<H", image, 64 + 22)[0] & 0x2000
            assert struct.unpack_from("<H", image, 88 + 70)[0] & 0x140 == 0x140
            assert struct.unpack_from("<I", image, 88 + 156)[0] > 0
            assert dll.with_suffix(".h").is_file() and dll.with_suffix(".def").is_file()
    if WINDOWS:
        libraries = []
        try:
            for index in (0, 1):
                libraries.append(ctypes.WinDLL(str(work / f"mathlib-{index}.dll")))
            assert libraries[0]._handle != libraries[1]._handle
            for lib in libraries:
                lib.describe.restype = ctypes.c_char_p
                assert lib.describe() == b"hello from a razum DLL"
        finally:
            for lib in libraries:
                assert ctypes.windll.kernel32.FreeLibrary(ctypes.c_void_p(lib._handle))

    heap = ROOT / "tests/encoder/heap_program.rz"
    for flags in ([], ["-O"], ["-march=znver3"]):
        assemble_legacy([COMPILER, heap, *flags, "-o", baseline], check=True)
        baseline.with_suffix(".asm").unlink()
        subprocess.run([COMPILER, heap, *flags, "-o", output], env=WITHOUT_NASM, check=True)
        for program in (baseline, output):
            run = subprocess.run([program], capture_output=True)
            assert (run.returncode, run.stdout, run.stderr) == (47, b"", b""), run

    imports_app = work / "imports-client.exe"
    caller = ROOT / "tests/dll/app.rz"
    plug = work / "imports-plugin.dll"
    for flags in ([], ["-O"], ["-march=znver3"]):
        subprocess.run([COMPILER, caller, "--target", "windows", *flags, "-o", imports_app],
                       env=WITHOUT_NASM, check=True)
        executable = imports_app.read_bytes()
        check_pe_layout(executable)
        assert b"kernel32.dll" + bytes(1) in executable and b"mathlib.dll" + bytes(1) in executable
        subprocess.run([COMPILER, ROOT / "tests/dll/imports/plugin.rz", "--target", "windows", "--dll",
                        *flags, "-o", plug], env=WITHOUT_NASM, check=True)
        library = plug.read_bytes()
        check_pe_layout(library)
        assert b"GetCurrentProcessId" + bytes(1) in library and b"user32.dll" + bytes(1) in library
    if WINDOWS:
        subprocess.run([COMPILER, ROOT / "tests/dll/mathlib.rz", "--dll", "-o", work / "mathlib.dll"],
                       env=WITHOUT_NASM, check=True)
        expected = (ROOT / "tests/dll/app.expected").read_bytes()
        run = subprocess.run([imports_app], capture_output=True)
        assert run.returncode == 0 and run.stdout.replace(b"\r", b"") == expected.replace(b"\r", b"") and not run.stderr
        imported = ctypes.WinDLL(str(plug))
        try:
            assert imported.imported_status() == 47
            imported.imported_message.restype = ctypes.c_char_p
            assert imported.imported_message() == b"imported operations"
        finally:
            assert ctypes.windll.kernel32.FreeLibrary(ctypes.c_void_p(imported._handle))

    data_program = ROOT / "tests/encoder/data_program.rz"
    for flags in ([], ["-O"], ["-march=znver3"]):
        assemble_legacy([COMPILER, data_program, *flags, "-o", baseline], check=True)
        assembly = baseline.with_suffix(".asm").read_text()
        baseline.with_suffix(".asm").unlink()
        subprocess.run([COMPILER, data_program, *flags, "-o", output], env=WITHOUT_NASM, check=True)
        image = output.read_bytes()
        if WINDOWS:
            assert struct.unpack_from("<H", image, 70)[0] == 3
            sections = [struct.unpack_from("<8sIIII12xI", image, 328 + 40 * index) for index in range(3)]
            assert [section[0].rstrip(b"\0") for section in sections] == [b".idata", b".text", b".data"]
            assert sections[1][-1] == 0x60000020 and sections[2][-1] == 0xc0000040
            assert sections[2][2] % 4096 == 0 and sections[2][4] % 512 == 0
            data = image[sections[2][4]:sections[2][4] + sections[2][1]]
        else:
            assert struct.unpack_from("<H", image, 56)[0] == 3
            segments = [struct.unpack_from("<IIQQQQQQ", image, 64 + 56 * index) for index in range(3)]
            assert [(segment[0], segment[1]) for segment in segments] == [(1, 5), (1, 6), (0x6474e551, 6)]
            _, _, data_offset, data_address, _, data_size, _, alignment = segments[1]
            code_end = segments[0][5]
            assert code_end <= data_offset < code_end + 8 and data_offset % 8 == 0
            assert alignment == 4096 and data_address % alignment == data_offset % alignment
            assert data_address // alignment > (segments[0][3] + code_end - 1) // alignment
            assert data_offset + data_size == len(image)
            data = image[segments[1][2]:segments[1][2] + segments[1][5]]
        assert b"\x00" * 4800 in data and "A;`Z\t🌐\0ignored\0".encode() in data
        if flags == ["-march=znver3"]:
            assert "vmulsd" in assembly
            assert bytes.fromhex("c5 cb 59 05") in image and bytes.fromhex("c5 cb 59 05") in baseline.read_bytes()
        else:
            for program in (baseline, output):
                run = subprocess.run([program], capture_output=True)
                assert (run.returncode, run.stdout, run.stderr) == (39, b"", b""), run

    if WINDOWS:
        for literal in (b"a" * 8190, b"a" * 8191, "🌐".encode() * 8192, bytes([0xff])):
            run = subprocess.run(
                [COMPILER, work / "literal.rz", "--stdin", "-o", work / "literal.exe", "--run"],
                env=WITHOUT_NASM, input=b'import stdio; int main() { print("' + literal + b'"); return 0; }',
                capture_output=True,
            )
            assert (run.returncode, run.stdout, run.stderr) == (0, literal + b"\r\n", b""), (
                len(literal), run.returncode, run.stdout[:80], run.stderr,
            )

    gui_root = work / "gui_subsystem"
    gui_root.mkdir()
    gui_source = gui_root / "app.rz"
    for extern in (False, True):
        header = 'extern "kernel32" uint GetCurrentProcessId(); ' if extern else ""
        value = "GetCurrentProcessId() == 0 ? 1 : 47" if extern else "47"
        for declaration, flags, subsystem in (
            ("program gui; ", [], 2),
            ("program gui; ", ["--console"], 3),
            ("", ["--gui"], 2),
        ):
            gui_source.write_text(declaration + header + f"int main() {{ return {value}; }}", encoding="ascii")
            gui = gui_root / "app.exe"
            subprocess.run([COMPILER, gui_source, "--target", "windows", *flags, "-O", "-o", gui],
                           env=WITHOUT_NASM, check=True)
            image = gui.read_bytes()
            pe, = struct.unpack_from("<I", image, 60)
            assert struct.unpack_from("<H", image, pe + 24 + 68) == (subsystem,)
            if WINDOWS:
                result = subprocess.run([gui], capture_output=True, timeout=10)
                assert (result.returncode, result.stdout, result.stderr) == (47, b"", b""), result
        gui_source.write_text("program gui; " + header + f"export int gui_value() {{ return {value}; }}", encoding="ascii")
        library = gui_root / "app.dll"
        subprocess.run([COMPILER, gui_source, "--target", "windows", "--dll", "-O", "-o", library],
                       env=WITHOUT_NASM, check=True)
        image = library.read_bytes()
        pe, = struct.unpack_from("<I", image, 60)
        assert struct.unpack_from("<H", image, pe + 24 + 68) == (2,)

    defines = ROOT / "tests/encoder/inline_defines.rz"
    for flags in ([], ["-O"], ["-march=znver3"]):
        assemble_legacy([COMPILER, defines, *flags, "-o", baseline], check=True)
        listing = baseline.with_suffix(".asm")
        assert "%define RZ_TEST_VALUE 0x20" in listing.read_text()
        listing.unlink()
        subprocess.run([COMPILER, defines, *flags, "-o", output], env=WITHOUT_NASM, check=True)
        for program in (baseline, output):
            run = subprocess.run([program], capture_output=True)
            assert (run.returncode, run.stdout, run.stderr) == (35, b"", b""), run
            assert b"%1;quoted" in program.read_bytes()
            assert b"string-macrosA\0Bxy\nzBxyy\nab" in program.read_bytes()
            assert (b"defstr-valuesmov r8d,[rsp + 25]|add r8d,25|7+25|hello world|" +
                    br"'onetwo'|`\0007`|`A\0B`|%$unexpanded") in program.read_bytes()
            assert b"deftok-valuesliteral;string|a b" in program.read_bytes()
            assert b"alias-valuesALIAS_DESTINATION(8)|ALIAS_BARE" in program.read_bytes()
            assert bytes.fromhex(
                "83 c0 02 83 c0 02 83 c0 01 83 c0 03 83 c0 04 83 c0 02 "
                "83 c0 04 83 c0 02 83 c0 04 83 c0 05 83 c0 01 83 c0 e2"
            ) in program.read_bytes()

    x87 = ROOT / "tests/encoder/inline_x87.rz"
    for flags in ([], ["-O"], ["-march=znver3"]):
        assemble_legacy([COMPILER, x87, *flags, "-o", baseline], check=True)
        baseline.with_suffix(".asm").unlink()
        subprocess.run([COMPILER, x87, *flags, "-o", output], env=WITHOUT_NASM, check=True)
        for program in (baseline, output):
            assert subprocess.run([program], timeout=10).returncode == 42
            data = program.read_bytes()
            assert bytes.fromhex("9b db e3 d9 e8 d9 e8 de c1") in data
            assert bytes.fromhex("db 3c 24 db 2c 24") in data
            assert bytes.fromhex("9b df e0 db e2 9b db e2") in data

    inline_data = ROOT / "tests/encoder/inline_data.rz"
    payload = bytes.fromhex("b8 29 00 00 00 66 90 83 c0 02") + b"\x90" * 9
    for flags in ([], ["-O"], ["-march=znver3"]):
        assemble_legacy([COMPILER, inline_data, *flags, "-o", baseline], check=True)
        baseline.with_suffix(".asm").unlink()
        subprocess.run([COMPILER, inline_data, *flags, "-o", output], env=WITHOUT_NASM, check=True)
        for program in (baseline, output):
            assert program.read_bytes().count(payload) == 1
            assert b"a;b,q,\n\0" * 2 + bytes.fromhex(
                "02 7f 2a 2b 30 03 01 0a 14 03 01 02 14 03 01 02 03 41 42 43 44 55 31 33 63 62 61 03 25 2b"
            ) in program.read_bytes()
            assert b"operandsingle,;lit;,multi,;default;arg" in program.read_bytes()
            assert b"times-op" + bytes.fromhex("90 90 90 e2 fe e2 fc 7d") in program.read_bytes()
            assert bytes.fromhex("83 c0 01 83 c0 01 83 c0 01 83 e8 03") in program.read_bytes()
            assert program.read_bytes().count(bytes.fromhex("b8 07 00 00 00 c3")) == 1
            run = subprocess.run([program], capture_output=True)
            assert (run.returncode, run.stdout, run.stderr) == (50, b"", b""), run

    for fixture, status in (("inline_labels.rz", 24), ("inline_numbers.rz", 264 if WINDOWS else 8), ("inline_expressions.rz", 42),
                            ("inline_scalar_ops.rz", 35), ("inline_vectors.rz", 16), ("inline_addressing.rz", 58),
                            ("inline_stack.rz", 42), ("inline_string_ops.rz", 57), ("inline_atomics.rz", 43),
                            ("inline_bit_tests.rz", 51), ("inline_counter_branches.rz", 47),
                            ("inline_conditional_ops.rz", 42), ("inline_wide_literals.rz", 42)):
        source = ROOT / "tests/encoder" / fixture
        for flags in ([], ["-O"], ["-march=znver3"]):
            assembled = assemble_legacy([COMPILER, source, *flags, "-o", baseline], capture_output=True)
            assert assembled.returncode == 0, assembled
            baseline.with_suffix(".asm").unlink()
            subprocess.run([COMPILER, source, *flags, "-o", output], env=WITHOUT_NASM, check=True)
            for program in (baseline, output):
                if fixture == "inline_wide_literals.rz":
                    assert bytes.fromhex("b8 61 2c 62 00") in program.read_bytes()
                    assert bytes.fromhex("b8 42 01 00 00") in program.read_bytes()
                    expected = b"wide-textabcde\0f\0-\0a\n\0\0B\0\0\0a,b" + bytes(5) + bytes.fromhex("e2 98 80 00") * 2
                    assert expected in program.read_bytes()
                    assert b"escape-bytes" + bytes.fromhex(
                        "07 08 0b 0c 0d 0a 09 1b 3f 22 27 60 5c 00 0a 3f 41 e2 98 83 00 f0 9f 8c 90"
                    ) in program.read_bytes()
                if fixture == "inline_conditional_ops.rz":
                    image = program.read_bytes()
                    for encoding in ("0f 94 04 24", "0f 95 44 24 01", "66 0f 45 c2", "66 0f 44 44 24 08", "66 44 0f 44 c2",
                                     "66 0f be c2", "66 0f b6 04 24", "66 44 0f b7 04 24", "66 63 c2",
                                     "67 66 8d 44 90 07", "44 63 c8"):
                        assert bytes.fromhex(encoding) in image, encoding
                if fixture == "inline_counter_branches.rz":
                    image = program.read_bytes()
                    for encoding in ("ff c0 e2 fc", "e1 fe", "e0 fe", "e2 fe", "67 e2 fd", "67 e3 7f", "e2 80"):
                        assert bytes.fromhex(encoding) in image, encoding
                if fixture == "inline_bit_tests.rz":
                    image = program.read_bytes()
                    for encoding in ("f0 4c 0f ab 0c 24", "48 0f ba 24 24 07", "f0 48 0f ba 3c 24 07",
                                     "66 0f ba 24 24 0f", "41 0f b3 c8", "f0 48 0f ab 0c 24", "48 0f ba 64 24 08 01"):
                        assert bytes.fromhex(encoding) in image, encoding
                if fixture == "inline_atomics.rz":
                    image = program.read_bytes()
                    for encoding in ("f0 66 0f c1 04 24", "f0 66 0f b1 14 24", "f0 66 ff 04 24",
                                     "f0 66 f7 1c 24 f0 66 f7 14 24", "0f b0 14 24", "f0 fe 04 24 86 14 24",
                                     "f0 0f c7 0c 24 f0 48 0f c7 0c 24", "66 41 0f c1 c4 87 ca 66 41 94 87 c0",
                                     "f0 80 04 24 ff", "f0 66 83 0c 24 ff f0 66 81 24 24 00 01", "f0 66 11 04 24",
                                     "f0 48 81 04 24 80 00 00 00 f0 83 34 24 ff", "f0 44 28 0c 24", "f0 83 1c 24 ff"):
                        assert bytes.fromhex(encoding) in image, encoding
                if fixture == "inline_string_ops.rz":
                    image = program.read_bytes()
                    for encoding in ("66 f3 ab", "66 f3 a7", "66 f2 af", "66 ad", "f3 48 a5", "66 6d f3 6f"):
                        assert bytes.fromhex(encoding) in image, encoding
                if fixture == "inline_stack.rz":
                    image = program.read_bytes()
                    for encoding in ("ff 34 24 5a", "6a 80 8f 44 24 08", "68 80 00 00 00 58",
                                     "66 68 00 80 66 41 5c 66 41 54 66 58",
                                     "66 68 01 00 66 8f 04 24 66 ff 34 24 66 5a", "68 2a 00 00 00 8f 44 24 08"):
                        assert bytes.fromhex(encoding) in image, encoding
                if fixture == "inline_addressing.rz":
                    image = program.read_bytes()
                    for encoding in ("4c 8d 04 85 07 00 00 00", "4c 8d 0c 85 07 00 00 00", "48 8d 14 45 00 00 00 00",
                                     "4c 8d 0c 24", "4d 8d 0c 24",
                                     "4c 8d 5c 40 ff", "4e 8d 04 e5 f9 ff ff ff", "48 8d 0c 25 00 00 00 80",
                                     "4c 8d 04 14", "4c 8d 0c 14", "4c 8d 04 82",
                                     "4c 8d 40 00", "4c 8d 88 00 00 00 00", "4d 8d 5c 24 7f", "4d 8d 54 24 80",
                                     "4c 8d 04 45 00 00 00 00", "4c 8d 84 82 00 00 00 00",
                                     "67 4f 8d 44 a2 08", "67 4e 8d 04 a5 08 00 00 00", "67 4d 8d 42 ff",
                                     "67 4d 8d 82 00 00 00 00", "67 4d 8d 82 00 00 00 80",
                                     "67 66 41 8b 04 24", "67 f0 66 83 04 24 01", "67 f3 0f 6f 00", "67 c5 fe 6f 00"):
                        assert bytes.fromhex(encoding) in image, encoding
                if fixture == "inline_labels.rz":
                    image = program.read_bytes()
                    assert bytes.fromhex("e9 04 00 00 00 cc c5 d6 e7 eb 02 a2 b3") in image
                    assert bytes.fromhex("ff e0") in image and bytes.fromhex("ff 64 24 08") in image
                if fixture == "inline_numbers.rz":
                    assert struct.pack("<QQQ", 1, (1 << 64) - 1, 1) in program.read_bytes()
                if fixture == "inline_expressions.rz":
                    assert struct.pack("<5q", 1, 2, -2, ~0x12, 1) in program.read_bytes()
                if fixture == "inline_scalar_ops.rz":
                    image = program.read_bytes()
                    assert bytes.fromhex("c2 20 00") in image
                    assert bytes.fromhex("66 98 98 48 98") in image
                    assert bytes.fromhex("f9 9c f8 9d f5") in image
                    for encoding in ("b4 81 0f be cc", "40 b5 06 44 0f b6 cd", "66 0f b6 c4", "f0 40 0f c0 34 24",
                                     "40 0f 94 c7", "40 88 e2", "40 8a 2d", "67 f0 40 00 2c 48", "41 8a 2c 89 41 88 e0",
                                     "0f c8", "49 0f ca", "86 cd", "41 0f ca 86 c4 86 d6 86 df",
                                     "67 66 44 0f 38 f0 54 48 0b", "47 0f 38 f1 94 68 80 00 00 00",
                                     "4d 0f 38 f0 17 48 0f 38 f1 45 00", "0f 01 f9 0f ae e8 0f ae f0 0f ae f8",
                                     "c4 e2 f3 f5 c2", "c4 62 2a f5 8c 24 80 00 00 00", "c4 42 a8 f5 07",
                                     "c4 42 ab f6 59 01", "67 c4 62 21 f7 54 48 0b", "c4 42 83 f7 08",
                                     "c4 e2 72 f7 d3", "c4 03 7b f0 94 68 80 00 00 00 07",
                                     "f2 0f 38 f0 c5 f2 0f 38 f0 c4 f2 40 0f 38 f0 c4", "f2 45 0f 38 f0 c8",
                                     "f2 44 0f 38 f0 cf 66 f2 44 0f 38 f1 cf", "67 66 f2 0f 38 f1 00",
                                     "66 f2 46 0f 38 f1 4c 70 0b", "f2 0f 38 f0 10 f2 45 0f 38 f0 0f",
                                     "f2 4d 0f 38 f1 0f f2 48 0f 38 f1 c1"):
                        assert bytes.fromhex(encoding) in image, encoding
                if fixture == "inline_vectors.rz":
                    image = program.read_bytes()
                    assert bytes.fromhex("c5 f3 58 c2 c5 f5 fe c2") in image
                    assert bytes.fromhex("d9 e8 d9 e8 de c1") in image
                run = subprocess.run([program], capture_output=True)
                assert (run.returncode, run.stdout, run.stderr) == (status, b"", b""), (fixture, flags, run)

    escapes = work / "extended_assembly_escapes.rz"
    escapes.write_text(
        'int main() { asm {\n jmp .done\n db "new-escape-bytes"\n'
        r" db `\o{102}\d{67}\x{44}\^G\^?\q\8\777`" "\n"
        r" dw `\u{2603}`, `\U{1f310}`" "\n"
        ".done: xor eax, eax\n } }\n",
        encoding="ascii",
    )
    subprocess.run([COMPILER, escapes, "-o", output], env=WITHOUT_NASM, check=True)
    assert b"new-escape-bytes" + bytes.fromhex("42 43 44 07 7f 71 38 ff e2 98 83 00 f0 9f 8c 90") in output.read_bytes()
    assert subprocess.run([output], timeout=10).returncode == 0

    too_far = work / "short_too_far.rz"
    too_far.write_text("int main() { asm {\n jmp short .end\n align 4096, db 0\n .end:\n } return 0; }")
    prior = output.read_bytes()
    failure = subprocess.run([COMPILER, too_far, "-o", output], env=WITHOUT_NASM, capture_output=True)
    assert failure.returncode == 2 and output.read_bytes() == prior
    for branch in ("loop", "jecxz"):
        too_far.write_text(f"int main() {{ asm {{\n {branch} .end\n times 128 db 0x90\n .end:\n }} return 0; }}")
        failure = subprocess.run([COMPILER, too_far, "-o", output], env=WITHOUT_NASM, capture_output=True)
        assert failure.returncode == 2 and output.read_bytes() == prior
    for statement in ("times -1 nop", "times 0 invalid_instruction", "times 0 jmp .missing"):
        too_far.write_text(f"int main() {{ asm {{\n {statement}\n }} return 0; }}")
        failure = subprocess.run([COMPILER, too_far, "-o", output], env=WITHOUT_NASM, capture_output=True)
        assert failure.returncode == 2 and output.read_bytes() == prior

    mixed_address = work / "mixed_address_widths.rz"
    mixed_address.write_text("int main() { asm {\n lea rax, [eax + rcx]\n } return 0; }")
    failure = subprocess.run([COMPILER, mixed_address, "-o", output], env=WITHOUT_NASM, capture_output=True)
    assert failure.returncode == 2 and output.read_bytes() == prior

    invalid_byte = work / "invalid_byte_operands.rz"
    for statement in ("mov ah, spl", "mov r8b, ch", "movzx rax, bh", "movsx r8d, dh",
                      "mov ah, [r8]", "cmp byte [rax + r12 * 2], bh", "lock xadd [r8d], dh", "xchg bpl, ch",
                      "bswap r8w", "bswap al", "movbe eax, ecx", "movbe byte [rsp], eax",
                      "pdep ax, cx, dx", "pext eax, [rsp], ecx", "mulx r11, r10d, [rsp]",
                      "shlx eax, ecx, cl", "rorx rax, dword [rsp], 7",
                      "crc32 r9, ah", "crc32 ax, dl", "crc32 [rsp], ecx"):
        invalid_byte.write_text(f"int main() {{ asm {{\n {statement}\n }} return 0; }}")
        failure = subprocess.run([COMPILER, invalid_byte, "-o", output], env=WITHOUT_NASM, capture_output=True)
        assert failure.returncode == 2 and output.read_bytes() == prior, statement

    invalid_context = work / "missing_assembly_context.rz"
    invalid_context.write_text("int main() { asm {\n %push child\n jmp %$$parent\n %pop child\n } return 0; }")
    failure = subprocess.run([COMPILER, invalid_context, "-o", output], env=WITHOUT_NASM, capture_output=True)
    assert failure.returncode == 2 and output.read_bytes() == prior

    label_collision = work / "label_collision.rz"
    label_collision.write_text("int main() { int value = 1;\n asm {\n .value:\n nop\n } return value; }\n")
    for env in (None, WITHOUT_NASM):
        run = subprocess.run([COMPILER, label_collision, "-o", work / f"collision{EXE}"],
                             env=env, capture_output=True)
        assert run.returncode == 2, run

    source = work / "fallback.rz"
    source.write_text("int main() {\n    asm {\n        nop\n    }\n    return 7;\n}\n")
    prior = output.read_bytes()
    encoded = subprocess.run([COMPILER, source, "-o", baseline, "--run"], env=WITHOUT_NASM, capture_output=True)
    assert encoded.returncode == 7 and not encoded.stdout and not encoded.stderr, encoded
    assert output.read_bytes() == prior

    source.write_text("int main() { asm {\n %define v 27\n mov eax, v\n } }\n")
    for flags in ([], ["-O"], ["-march=znver3"]):
        compile_with = [COMPILER, source, *flags, "-o", baseline]
        subprocess.run(compile_with, env=WITHOUT_NASM, check=True)
        assert subprocess.run([baseline], timeout=10).returncode == 27
        assemble_legacy(compile_with)
        assert subprocess.run([baseline], timeout=10).returncode == 27
    assert output.read_bytes() == prior

    for definition in ("%define ret", "%idefine RET"):
        source.write_text(f'import stdio; int main() {{ asm {{\n {definition} db 0xc3\n }} print("scope"); return 0; }}\n')
        overlapping_macro = subprocess.run([COMPILER, source, "-o", output], env=WITHOUT_NASM, capture_output=True)
        assert overlapping_macro.returncode == 2 and output.read_bytes() == prior, overlapping_macro

    for escape in (r"\0", r"\n", r"\r"):
        source.write_text(f"int main() {{ asm {{\n %deftok INVALID `a{escape}b`\n }} return 7; }}\n")
        malformed = subprocess.run([COMPILER, source, "-o", output], env=WITHOUT_NASM, capture_output=True)
        assert malformed.returncode == 2 and output.read_bytes() == prior, malformed

    source.write_text("int main() { asm {\n %defalias FIRST SECOND\n %defalias SECOND FIRST\n mov eax, FIRST\n } }\n")
    cyclic = subprocess.run([COMPILER, source, "-o", output], env=WITHOUT_NASM, capture_output=True, timeout=10)
    assert cyclic.returncode == 2 and output.read_bytes() == prior, cyclic

    source.write_text("int main() { asm {\n %line 11+1 fallback.asm\n } return 7; }\n")
    for environment in (None, WITHOUT_NASM):
        rejected = subprocess.run([COMPILER, source, "-o", output, "--asm"], env=environment, capture_output=True)
        assert rejected.returncode == 2 and b"Rasm cannot encode" in rejected.stderr, rejected
        assert output.read_bytes() == prior and not list(work.glob("*.tmp")) and not output.with_suffix(".asm").exists()
    subprocess.run([COMPILER, source, "-S", "-o", baseline], env=WITHOUT_NASM, check=True)
    listing = baseline.with_suffix(".asm")
    assert "%line 11+1 fallback.asm" in listing.read_text()
    listing.unlink()

    original = source.read_bytes()
    collision = subprocess.run(
        [COMPILER, source, "--stdin", "-o", source],
        input=b"int main() { return 0; }", env=WITHOUT_NASM, capture_output=True,
    )
    assert collision.returncode == 2 and source.read_bytes() == original, collision

    stdin = subprocess.run(
        [COMPILER, work / "stdin.rz", "--stdin", "-o", output, "--run"],
        input=b"int main() { return 17; }", env=WITHOUT_NASM, capture_output=True,
    )
    assert stdin.returncode == 17 and not stdin.stdout and not stdin.stderr, stdin

print("Rasm: matched stdout and exit codes; unsupported assembly preserves prior output")
