from collections import Counter
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

from legacy import assemble_legacy


ROOT = Path(__file__).resolve().parents[2]
COMPILER = Path(sys.argv[1]).resolve()
HOST = "windows" if os.name == "nt" else "linux"
WITHOUT_NASM = {**os.environ, "PATH": "", "RZ_NASM": "missing-nasm"}

with tempfile.TemporaryDirectory(prefix="razum-encoder-adapters-") as directory:
    work = Path(directory)
    for name, target in (("bundled_math", HOST), ("linux_system_calls", "linux")):
        source = ROOT / f"tests/encoder/{name}.rz"
        suffix = ".exe" if target == "windows" else ""
        legacy = work / f"legacy{suffix}"
        direct = work / f"direct{suffix}"
        for flags in ([], ["-O"], ["-march=znver3"]):
            assemble_legacy([COMPILER, source, "--target", target, *flags, "-o", legacy], check=True)
            subprocess.run([COMPILER, source, "--target", target, *flags, "-o", direct],
                           env=WITHOUT_NASM, check=True)
            assert direct.read_bytes().startswith(b"MZ" if target == "windows" else b"\x7fELF")
            if target == HOST:
                for program in (legacy, direct):
                    run = subprocess.run([program], capture_output=True)
                    assert (run.returncode, run.stdout, run.stderr) == (47, b"", b""), run

    modes = ([], ["-O"], ["-march=znver3"])
    optimized = (["-O"], ["-march=znver3"])
    platform_files = "filesystem_library" if HOST == "windows" else "files_linux_details"
    platform_gui = "gui_offscreen" if HOST == "windows" else "gui_linux_offscreen"
    target_cases = ("gcm_hardware_linux",) if HOST == "linux" else ("callbacks", "asm_blocks", "extern_calls")
    for fixture, arguments, case_modes in (
        ("tests/modules/app.rz", [], modes),
        ("tests/programs/packed_double_loops.rz", [], modes),
        ("tests/programs/arrays_and_structs.rz", [], modes),
        ("tests/programs/optimizer_semantics.rz", [], modes),
        ("benchmarks/razum/fib.rz", ["38"], modes),
        ("tests/programs/loop_optimization.rz", [], optimized),
        ("benchmarks/razum/loop.rz", [], optimized),
        ("benchmarks/razum/mandel.rz", [], optimized),
        ("tests/programs/text_library.rz", [], modes),
        ("tests/programs/json_library.rz", [], modes),
        ("tests/programs/binary_file_buffers.rz", [], modes),
        ("tests/programs/files_portable.rz", [], modes),
        (f"tests/programs/{platform_files}.rz", [], modes),
        ("tests/programs/threads_and_channels.rz", [], modes),
        ("tests/programs/crypto_library.rz", [], modes),
        ("tests/programs/pfx_load.rz", [], modes),
        *((f"tests/programs/{case}.rz", [], modes) for case in target_cases),
        ("tests/programs/ed25519_signatures.rz", [], modes),
        ("tests/programs/net_dns_local.rz", [], modes),
        (f"tests/programs/{platform_gui}.rz", [], modes),
    ):
        for flags in case_modes:
            outputs = []
            for name, compile_with, env in (("native", subprocess.run, WITHOUT_NASM), ("legacy", assemble_legacy, None)):
                program = work / (name + (".exe" if HOST == "windows" else ""))
                compile_with([COMPILER, ROOT / fixture, *flags, "-o", program], env=env, check=True)
                directory = ROOT if Path(fixture).stem == "pfx_load" else work
                output = subprocess.run([program, *arguments], cwd=directory, capture_output=True, timeout=10)
                expected_status = 9 if Path(fixture).stem == "asm_blocks" else 0
                assert output.returncode == expected_status, output
                outputs.append((output.stdout, output.stderr))
            assert outputs[0] == outputs[1], (fixture, flags, outputs)

    parallel_print = ROOT / "tests/threads/parallel_print.rz"
    expected_lines = {f"thread {index}".encode(): 5000 for index in range(8)}
    program = work / ("parallel_print.exe" if HOST == "windows" else "parallel_print")
    subprocess.run([COMPILER, parallel_print, "-O", "-o", program], env=WITHOUT_NASM, check=True)
    output = subprocess.run([program], cwd=work, capture_output=True, check=True, timeout=30)
    assert Counter(output.stdout.splitlines()) == expected_lines and not output.stderr

    if HOST == "linux":
        env_sources = work / "environment_source"
        env_sources.mkdir()
        fixture = env_sources / "environment_value.rz"
        for main in ("int main()", "int main(string args[])"):
            argument_check = 'if (args.length != 2 || !equals(args[1], "argument")) return 1;' if "args" in main else ""
            fixture.write_text(
                f'import linux; import text; {main} {{ {argument_check} char buffer[32]; '
                'if (environment_value("RZ_ENCODER_ENV", buffer) != 8) return 2; '
                'return equals(buffer, "verified") ? 0 : 3; }',
                encoding="ascii",
            )
            program = work / "environment"
            subprocess.run([COMPILER, fixture, "-O", "-o", program], env=WITHOUT_NASM, check=True)
            subprocess.run([program, "argument"], cwd=work, env={"RZ_ENCODER_ENV": "verified"}, check=True, timeout=10)
        fixture.write_text(
            'import linux; export long get_env_size() { char buffer[32]; '
            'return environment_value("RZ_ENCODER_ENV", buffer); }',
            encoding="ascii",
        )
        response = subprocess.run([COMPILER, fixture, "--shared", "-o", work / "environment.so"],
                                  env=WITHOUT_NASM, capture_output=True, timeout=10)
        assert response.returncode != 0 and b"standalone Linux runtime entry point" in response.stderr, response

    bridge = ROOT / "tests/encoder/heap_library/heap_bridge.rz"
    suffix = ".dll" if HOST == "windows" else ".so"
    without_tools = {**WITHOUT_NASM, "RZ_CC": "missing-cc"}
    for index, flags in enumerate(([], ["-O"], ["-march=znver3"])):
        for name, compile_with, env in (("native", subprocess.run, without_tools), ("legacy", assemble_legacy, None)):
            library = work / f"heap-{name}-{index}{suffix}"
            compile_with([COMPILER, bridge, "--shared", *flags, "-o", library], env=env, check=True)
            subprocess.run(
                [sys.executable, "-c",
                 "import ctypes, sys; lib = ctypes.CDLL(sys.argv[1]); "
                 "assert [lib.heap_round_trip(i) for i in range(47, 57)] == list(range(47, 57))", str(library)],
                check=True, timeout=10,
            )

    vector = work / "vector_sum.rz"
    vector.write_text(
        "export long vector_sum(long count) { long total = 0; "
        "for (long i = 0; i < count; i++) { total += (i * i) ^ (i >> 3); } return total; }",
        encoding="ascii",
    )
    for target, suffix in (("linux", ".o"), ("windows", ".obj")):
        obj = work / f"vector_sum{suffix}"
        subprocess.run([COMPILER, vector, "--target", target, "--object", "-march=znver3", "-o", obj],
                       env=WITHOUT_NASM, check=True)
        image = obj.read_bytes()
        if target == "linux":
            sections, = struct.unpack_from("<Q", image, 40)
            assert struct.unpack_from("<Q", image, sections + 64 + 48) == (32,)
        else:
            flags, = struct.unpack_from("<I", image, 56)
            assert flags & 0x00F00000 == 0x00600000
    library = work / ("vector_sum.dll" if HOST == "windows" else "vector_sum.so")
    subprocess.run([COMPILER, vector, "--shared", "-march=znver3", "-o", library], env=WITHOUT_NASM, check=True)
    subprocess.run(
        [sys.executable, "-c",
         "import ctypes, sys; vector_sum = ctypes.CDLL(sys.argv[1]).vector_sum; "
         "vector_sum.restype = ctypes.c_int64; vector_sum.argtypes = [ctypes.c_int64]; "
         "assert all(vector_sum(n) == sum((i*i) ^ (i >> 3) for i in range(n)) for n in range(80))",
         str(library)], check=True, timeout=10,
    )

    sections = ROOT / "tests/encoder/sections/library.rz"
    repeated_bytes = bytes.fromhex("43 28") * 4 + b"semi;comma,backslash\\raw.\0xyz\0line\n\0\0\0\1\0\0\0"
    section_check = (
        "import ctypes, sys; update = ctypes.CDLL(sys.argv[1]).section_increment; "
        "update.restype = ctypes.c_int64; assert [update(), update(), update()] == [43, 44, 45]"
    )
    for mode, flags in enumerate(modes):
        library = work / (f"sections-{mode}.dll" if HOST == "windows" else f"sections-{mode}.so")
        command = [COMPILER, sections, "--shared", *flags, "-o", library]
        subprocess.run(command, env=without_tools, check=True)
        assert repeated_bytes in library.read_bytes()
        subprocess.run([sys.executable, "-c", section_check, library], check=True, timeout=10)
        if HOST == "linux":
            assemble_legacy(command)
            assert repeated_bytes in library.read_bytes()
            subprocess.run([sys.executable, "-c", section_check, library], check=True, timeout=10)
    for target, suffix in (("linux", ".o"), ("windows", ".obj")):
        obj = work / f"sections{suffix}"
        command = [COMPILER, sections, "--target", target, "--object", "-O", "-o", obj]
        for compile_with, env in ((subprocess.run, without_tools), (assemble_legacy, None)):
            compile_with(command, env=env, check=True)
            image = obj.read_bytes()
            assert struct.pack("<Q", (1 << 63) | 42) + repeated_bytes in image
            bit_update = image.index(bytes.fromhex("f0 48 0f ba 35"))
            assert image[bit_update + 9] == 63
            movbe_operand = image.index(bytes.fromhex("0f 38 f0 05")) + 4
            rorx_operand = image.index(bytes.fromhex("c4 e3 7b f0 05")) + 5
            crc_operand = image.index(bytes.fromhex("66 f2 0f 38 f1 15")) + 6
            x87_operand = image.index(bytes.fromhex("9b d9 3d")) + 3
            assert image[rorx_operand + 4] == 3
            if target == "linux":
                table, = struct.unpack_from("<Q", image, 40)
                count, = struct.unpack_from("<H", image, 60)
                section_headers = list(struct.iter_unpack("<IIQQQQIIQQ", image[table:table + 64 * count]))
                code_index, code = next((index, section) for index, section in enumerate(section_headers)
                                        if section[1:3] == (1, 6))
                assert code[8] == 256
                assert any(section[1:3] == (1, 3) and section[8] == 512 for section in section_headers)
                relocations = next(section for section in section_headers if section[1] == 4 and section[7] == code_index)
                data = image[relocations[4]:relocations[4] + relocations[5]]
                entries = {(offset, info & 0xFFFFFFFF, addend) for offset, info, addend in struct.iter_unpack("<QQq", data)}
                assert (movbe_operand - code[4], 2, -4) in entries
                assert (rorx_operand - code[4], 2, -5) in entries
                assert (crc_operand - code[4], 2, -4) in entries
                assert (x87_operand - code[4], 2, -4) in entries
            else:
                code_offset, relocations = struct.unpack_from("<II", image, 20 + 20)
                count, = struct.unpack_from("<H", image, 20 + 32)
                entries = {offset: kind for offset, _, kind in
                           struct.iter_unpack("<IIH", image[relocations:relocations + 10 * count])}
                assert entries[movbe_operand - code_offset] == 4
                assert entries[crc_operand - code_offset] == 4
                assert entries[x87_operand - code_offset] == 4
                rorx_kind = entries[rorx_operand - code_offset]
                rorx_addend, = struct.unpack_from("<i", image, rorx_operand)
                assert rorx_kind in (4, 5) and rorx_addend - (rorx_kind - 4) == -1
                code_flags, = struct.unpack_from("<I", image, 20 + 36)
                data_flags, = struct.unpack_from("<I", image, 60 + 36)
                assert code_flags & 0x00F00000 == 0x00900000
                assert data_flags & 0x00F00000 == 0x00A00000

    invalid_sections = work / "invalid-sections"
    shutil.copytree(sections.parent, invalid_sections)
    unit = invalid_sections / "section_payload/assembly/payload.asm"
    unit.write_text("rz@section_increment:\n jmp .done\nsection .data\nrz@section_value:\n dq 42\n"
                    "section .text\n.done:\n ret\n", encoding="ascii")
    invalid = subprocess.run([COMPILER, invalid_sections / "library.rz", "--object", "-o", work / "invalid.o"],
                             env=without_tools, capture_output=True, timeout=10)
    assert invalid.returncode == 2 and b"Rasm cannot encode" in invalid.stderr, invalid

    prior = obj.read_bytes()
    for declaration, value in ((".text noexec", "dq 42"), (".data nobits", "dq 42"), (".bss progbits", "resq 1"),
                               (".rodata write", "dq 42"), (".data align=32 align=64", "dq 42")):
        unit.write_text(f"section {declaration}\nrz@section_value: {value}\nsection .text\n"
                        "rz@section_increment: mov eax, [rel rz@section_value]\n ret\n", encoding="ascii")
        failed = subprocess.run([COMPILER, invalid_sections / "library.rz", "--object", "-o", obj],
                                env=without_tools, capture_output=True, timeout=10)
        assert failed.returncode == 2 and obj.read_bytes() == prior, declaration

print("Generated packed loops and embedded adapters match NASM output")
