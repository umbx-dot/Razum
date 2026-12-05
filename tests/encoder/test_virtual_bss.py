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
WITHOUT_TOOLS = {**os.environ, "PATH": "", "RZ_NASM": "missing-nasm", "RZ_CC": "missing-cc"}
MODES = ([], ["-O"], ["-march=znver3"])


def check_pe_bss(path):
    image = path.read_bytes()
    pe, = struct.unpack_from("<I", image, 60)
    sections, = struct.unpack_from("<H", image, pe + 6)
    optional, = struct.unpack_from("<H", image, pe + 20)
    assert struct.unpack_from("<I", image, pe + 24 + 12) == ((2 << 20) + 12,)
    assert len(image) < 4096
    section_table = pe + 24 + optional
    headers = [struct.unpack_from("<8sIIII12xI", image, section_table + 40 * index) for index in range(sections)]
    storage, = [header for header in headers if header[0] == b".bss" + bytes(4)]
    _, size, rva, raw_size, file_offset, flags = storage
    assert (size, raw_size, file_offset, flags) == ((2 << 20) + 12, 0, 0, 0xC0000080)
    assert rva % 4096 == 0
    assert [entry[2] for entry in headers] == sorted(entry[2] for entry in headers)
    assert all(entry[2] + entry[1] <= rva or entry[2] >= rva + size for entry in headers if entry != storage)


with tempfile.TemporaryDirectory(prefix="razum-encoder-bss-") as directory:
    work = Path(directory)
    bss_source = ROOT / "tests/encoder/bss/program.rz"
    for mode, flags in enumerate(MODES):
        bss_output = work / f"bss-{mode}"
        subprocess.run([COMPILER, bss_source, "--target", "linux", *flags, "-o", bss_output],
                       env=WITHOUT_TOOLS, check=True)
        image = bss_output.read_bytes()
        loads = [struct.unpack_from("<IIQQQQQQ", image, 64 + 56 * index) for index in range(2)]
        code, data = loads
        assert code[0:2] == (1, 5) and data[0:2] == (1, 6)
        assert data[2] == len(image) < 4096 and data[5:7] == (0, (2 << 20) + 12)
        assert data[2] % 4096 == data[3] % 4096
        if HOST == "linux":
            assert subprocess.run([bss_output], timeout=10).returncode == 27
            legacy_bss = work / f"legacy-bss-{mode}"
            assemble_legacy([COMPILER, bss_source, *flags, "-o", legacy_bss])
            segment = struct.unpack_from("<IIQQQQQQ", legacy_bss.read_bytes(), 64)
            assert segment[5] < 4096 and segment[6] >= segment[5] + (2 << 20) + 12
            assert subprocess.run([legacy_bss], timeout=10).returncode == 27

    mixed_storage = work / "mixed-storage.rz"
    mixed_storage.write_text(
        "import zero_fill; int offset = 12; int main() { offset += 3; return use_zero_fill() + offset; }",
        encoding="ascii",
    )
    mixed_output = work / "mixed-storage"
    subprocess.run([COMPILER, mixed_storage, "-I", bss_source.parent, "--target", "linux", "-O", "-o", mixed_output],
                   env=WITHOUT_TOOLS, check=True)
    data = struct.unpack_from("<IIQQQQQQ", mixed_output.read_bytes(), 120)
    assert data[0:2] == (1, 6) and 0 < data[5] < 4096 and data[6] >= (2 << 20) + 12 + data[5]
    if HOST == "linux":
        assert subprocess.run([mixed_output], timeout=10).returncode == 42

    shared_sources = work / "shared"
    shared_sources.mkdir()
    shared_source = shared_sources / "storage.rz"
    shared_source.write_text(
        'import zero_fill; export int offset = 12; string message = "initialized"; '
        'export string storage_name() { return message; } '
        'export int check_storage() { return use_zero_fill() + offset; }',
        encoding="ascii",
    )
    shared_check = (
        "import ctypes, sys; lib = ctypes.CDLL(sys.argv[1]); "
        "assert (lib.check_storage(), lib.check_storage()) == (39, 66); "
        "ctypes.c_int.in_dll(lib, 'offset').value = 10; assert lib.check_storage() == 64; "
        "lib.storage_name.restype = ctypes.c_char_p; assert lib.storage_name() == b'initialized'"
    )
    for mode, flags in enumerate(MODES):
        shared_library = work / f"native-storage-{mode}.so"
        command = [COMPILER, shared_source, "-I", bss_source.parent, "--target", "linux",
                   "--shared", *flags, "-o", shared_library]
        subprocess.run(command, env=WITHOUT_TOOLS, check=True)
        image = shared_library.read_bytes()
        segment = struct.unpack_from("<IIQQQQQQ", image, 120)
        assert segment[0:2] == (1, 6) and segment[5:7] == (0, (2 << 20) + 12)
        assert len(image) < 32768
        section_table, = struct.unpack_from("<Q", image, 40)
        section_count, = struct.unpack_from("<H", image, 60)
        section = struct.unpack_from("<IIQQQQIIQQ", image, section_table + 64 * (section_count - 1))
        assert section[1:4] == (8, 3, segment[3])
        if HOST == "linux":
            subprocess.run([sys.executable, "-c", shared_check, shared_library], check=True, timeout=10)
            legacy_library = work / f"legacy-storage-{mode}.so"
            assemble_legacy([*command[:-1], legacy_library])
            subprocess.run([sys.executable, "-c", shared_check, legacy_library], check=True, timeout=10)

    for target, extension in (("linux", ".o"), ("windows", ".obj")):
        for mode, flags in enumerate(MODES):
            target_object = work / f"storage-object-{mode}{extension}"
            command = [COMPILER, shared_source, "-I", bss_source.parent, "--target", target,
                       "--object", *flags, "-o", target_object]
            subprocess.run(command, env=WITHOUT_TOOLS, check=True)
            image = target_object.read_bytes()
            assert len(image) < 4096
            if target == "linux":
                section_table, = struct.unpack_from("<Q", image, 40)
                section_count, = struct.unpack_from("<H", image, 60)
                section = struct.unpack_from("<IIQQQQIIQQ", image, section_table + 64 * (section_count - 1))
                assert section[1:4] == (8, 3, 0) and section[5] == (2 << 20) + 12
                _, _, _, _, at, size, _, _, _, _ = struct.unpack_from("<IIQQQQIIQQ", image, section_table + 192)
                assert any(symbol >> 32 == 3 and symbol & 0xFFFFFFFF == 2
                           for _, symbol, _ in struct.iter_unpack("<QQq", image[at:at + size]))
                if HOST == "linux":
                    linked = target_object.with_suffix(".so")
                    subprocess.run([os.environ.get("RZ_CC") or "cc", "-shared", "-Wl,-Bsymbolic",
                                    target_object, "-o", linked], check=True, timeout=30)
                    subprocess.run([sys.executable, "-c", shared_check, linked], check=True, timeout=10)
            else:
                assert struct.unpack_from("<HH", image) == (0x8664, 3)
                storage = struct.unpack_from("<8sIIII12xI", image, 100)
                assert storage == (b".bss" + bytes(4), 0, 0, (2 << 20) + 12, 0, 0xC0400080)
                offset, = struct.unpack_from("<I", image, 20 + 24)
                count, = struct.unpack_from("<H", image, 20 + 32)
                assert any(symbol == 2 and kind == 4 for _, symbol, kind in
                           struct.iter_unpack("<IIH", image[offset:offset + count * 10]))

    for mode, flags in enumerate(MODES):
        for imports in (False, True):
            foreign = 'extern "kernel32" uint GetCurrentProcessId(); ' if imports else ""
            prefix = "if (GetCurrentProcessId() == 0) { return 1; } " if imports else ""
            for kind, extension in (("exe", ".exe"), ("dll", ".dll")):
                source = work / f"pe-{kind}.rz"
                entry = "int main()" if kind == "exe" else "export int check_storage()"
                source.write_text(f"import zero_fill; {foreign}{entry} {{ {prefix}return use_zero_fill(); }}",
                                  encoding="ascii")
                target = work / f"pe-{kind}-{mode}-{int(imports)}{extension}"
                command = [COMPILER, source, "-I", bss_source.parent, "--target", "windows", *flags, "-o", target]
                if kind == "dll":
                    command.append("--dll")
                subprocess.run(command, env=WITHOUT_TOOLS, check=True)
                check_pe_bss(target)
                if kind == "exe" and not imports:
                    legacy = work / f"legacy-pe-{mode}.exe"
                    assemble_legacy([*command[:-1], legacy])
                    image = legacy.read_bytes()
                    pe, = struct.unpack_from("<I", image, 60)
                    assert struct.unpack_from("<I", image, pe + 24 + 12) == ((2 << 20) + 12,)
                    assert len(image) < 4096
                    if HOST == "windows":
                        assert subprocess.run([legacy], timeout=10).returncode == 27
                if HOST == "windows":
                    if kind == "exe":
                        assert subprocess.run([target], timeout=10).returncode == 27
                    else:
                        check = ("import ctypes, sys; check = ctypes.WinDLL(sys.argv[1]).check_storage; "
                                 "assert check() == 27 and check() == 54")
                        subprocess.run([sys.executable, "-c", check, target], check=True, timeout=10)

    aligned = work / "aligned"
    shutil.copytree(bss_source.parent, aligned)
    source = aligned / "program.rz"
    source.write_text(
        "import zero_fill; int offset = 12; "
        "export int check() { offset += 3; return use_zero_fill() + offset; } "
        "int main() { return check(); }",
        encoding="ascii",
    )
    unit = aligned / "zero_fill/assembly/probe.asm"
    original = unit.read_text(encoding="ascii")
    for declared, alignment in ((False, 4096), (True, 2048)):
        if declared:
            code = original.replace("section .bss", f"section .bss nobits alloc noexec write align={alignment}")
            label = "rz@zero_first"
        else:
            code = original.replace("rz@zero_buffer:", "    ALIGNB (1 << 12)\nrz@zero_buffer:")
            label = "rz@zero_buffer"
        code = code.replace("    ret", f"    lea rdx, [rel {label}]\n    and edx, {alignment - 1}\n    add eax, edx\n    ret")
        unit.write_text(code, encoding="ascii")
        bss_size = (2 << 20) + (12 if declared else 4100)

        for target, executable_suffix, object_suffix in (("linux", "", ".o"), ("windows", ".exe", ".obj")):
            executable = work / f"aligned-program{executable_suffix}"
            common = [COMPILER, source, "--target", target, "-O"]
            subprocess.run([*common, "-o", executable], env=WITHOUT_TOOLS, check=True)
            assert executable.stat().st_size < 4096
            if target == HOST:
                assert subprocess.run([executable], timeout=10).returncode == 42
                oracle = work / f"legacy-aligned{executable_suffix}"
                assemble_legacy([*common, "-o", oracle])
                assert subprocess.run([oracle], timeout=10).returncode == 42

            obj = work / f"aligned-program{object_suffix}"
            subprocess.run([*common, "--object", "-o", obj], env=WITHOUT_TOOLS, check=True)
            image = obj.read_bytes()
            if target == "linux":
                sections, = struct.unpack_from("<Q", image, 40)
                count, = struct.unpack_from("<H", image, 60)
                bss = struct.unpack_from("<IIQQQQIIQQ", image, sections + (count - 1) * 64)
                assert bss[1] == 8 and bss[5] == bss_size and bss[8] == alignment
            else:
                bss = struct.unpack_from("<8sIIII12xI", image, 100)
                flags = 0xC0000080 | (alignment.bit_length() << 20)
                assert bss == (b".bss" + bytes(4), 0, 0, bss_size, 0, flags)

print("ELF and PE images reserve writable memory without storing zeroes")
