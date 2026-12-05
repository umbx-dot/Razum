import os
from pathlib import Path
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
PAYLOAD = struct.pack("<601Q", 12, *([0x1234] * 599), 30)
TABLE_BYTE_LOAD = bytes.fromhex("56 40 8a 35")


def check_pe(path, mixed):
    image = path.read_bytes()
    assert TABLE_BYTE_LOAD in image
    pe, = struct.unpack_from("<I", image, 60)
    sections, = struct.unpack_from("<H", image, pe + 6)
    optional, = struct.unpack_from("<H", image, pe + 20)
    section_table = pe + 24 + optional
    assert (sections, optional) == ((5, 224) if mixed else (3, 240))
    headers = [struct.unpack_from("<8sIIII12xI", image, section_table + 40 * index) for index in range(sections)]
    readonly, = [header for header in headers if header[0] == b".rdata" + bytes(2)]
    _, size, rva, raw_size, file_offset, flags = readonly
    assert size == len(PAYLOAD) and raw_size == 5120 and flags == 0x40000040
    assert rva % 4096 == 0 and file_offset % 512 == 0
    assert image[file_offset:file_offset + size] == PAYLOAD
    assert all(header[2] + header[1] <= rva or header[2] >= rva + size for header in headers if header != readonly)


with tempfile.TemporaryDirectory(prefix="razum-encoder-readonly-") as directory:
    work = Path(directory)
    bss = ROOT / "tests/encoder/bss"
    readonly = ROOT / "tests/encoder/readonly"
    for mode, flags in enumerate(MODES):
        protected = work / f"readonly-{mode}"
        command = [COMPILER, readonly / "program.rz", "--target", "linux", *flags, "-o", protected]
        subprocess.run(command, env=WITHOUT_TOOLS, check=True)
        image = protected.read_bytes()
        code, data = [struct.unpack_from("<IIQQQQQQ", image, offset) for offset in (64, 120)]
        assert code[0:2] == (1, 5) and data[0:2] == (1, 4)
        assert code[5] <= data[2] < code[5] + 128 and data[5:7] == (4808, 4808) and len(image) == data[2] + data[5]
        assert data[3] % 128 == 0
        assert TABLE_BYTE_LOAD in image[:data[2]]
        table = image[data[2]:]
        assert table == PAYLOAD
        if HOST == "linux":
            assert subprocess.run([protected], timeout=10).returncode == 42
            legacy = work / f"legacy-readonly-{mode}"
            assemble_legacy([*command[:-1], legacy])
            assert table in legacy.read_bytes()
            assert subprocess.run([legacy], timeout=10).returncode == 42

    protected_mixed = work / "protected-mixed.rz"
    protected_mixed.write_text(
        "import zero_fill; import constant_table; int offset = 12; "
        "int main() { offset += 3; return use_zero_fill() + table_result() + offset; }",
        encoding="ascii",
    )
    mixed = work / "protected-mixed"
    subprocess.run([COMPILER, protected_mixed, "-I", bss, "-I", readonly,
                    "--target", "linux", "-O", "-o", mixed], env=WITHOUT_TOOLS, check=True)
    image = mixed.read_bytes()
    read, write = [struct.unpack_from("<IIQQQQQQ", image, offset) for offset in (120, 176)]
    assert read[0:2] == (1, 4) and write[0:2] == (1, 6)
    assert read[3] + read[6] <= write[3] and write[6] >= (2 << 20) + 12 + write[5]
    if HOST == "linux":
        assert subprocess.run([mixed], timeout=10).returncode == 84

    for mode, flags in enumerate(MODES):
        protected = work / f"readonly-{mode}.exe"
        command = [COMPILER, readonly / "program.rz", "--target", "windows", *flags, "-o", protected]
        subprocess.run(command, env=WITHOUT_TOOLS, check=True)
        check_pe(protected, False)
        legacy = work / f"legacy-readonly-{mode}.exe"
        assemble_legacy([*command[:-1], legacy])
        assert PAYLOAD in legacy.read_bytes()
        if HOST == "windows":
            for output in (protected, legacy):
                assert subprocess.run([output], timeout=10).returncode == 42

        for kind, extension in (("exe", ".exe"), ("dll", ".dll")):
            for imports in (False, True):
                foreign = 'extern "kernel32" uint GetCurrentProcessId(); ' if imports else ""
                check = "if (GetCurrentProcessId() == 0) { return 1; } " if imports else ""
                source = work / f"mixed-pe-{kind}.rz"
                entry = "int main()" if kind == "exe" else "export int check_storage()"
                source.write_text(
                    f"import zero_fill; import constant_table; int offset = 12; {foreign}"
                    f"{entry} {{ offset += 3; {check} return use_zero_fill() + table_result() + offset; }}",
                    encoding="ascii",
                )
                target = work / f"mixed-pe-{kind}-{mode}-{int(imports)}{extension}"
                command = [COMPILER, source, "-I", bss, "-I", readonly, "--target", "windows", *flags, "-o", target]
                if kind == "dll":
                    command.append("--dll")
                subprocess.run(command, env=WITHOUT_TOOLS, check=True)
                check_pe(target, True)
                if HOST == "windows":
                    if kind == "exe":
                        assert subprocess.run([target], timeout=10).returncode == 84
                    else:
                        check = ("import ctypes, sys; check = ctypes.WinDLL(sys.argv[1]).check_storage; "
                                 "assert check() == 84 and check() == 114")
                        subprocess.run([sys.executable, "-c", check, target], check=True, timeout=10)

    link_sources = work / "link"
    link_sources.mkdir()
    source = link_sources / "storage.rz"
    library_check = (
        "import ctypes, sys; lib = ctypes.CDLL(sys.argv[1]); "
        "assert (lib.check_storage(), lib.check_storage()) == (81, 108); "
        "lib.storage_name.restype = ctypes.c_char_p; assert lib.storage_name() == b'initialized'"
    )
    for flags in MODES:
        source.write_text(
            'import constant_table; import zero_fill; export int offset = 12; string text = "initialized"; '
            'export string storage_name() { return text; } '
            'export int check_storage() { return table_result() + use_zero_fill() + offset; }',
            encoding="ascii",
        )
        common = [COMPILER, source, "-I", readonly, "-I", bss, *flags]
        lib = work / "table.so"
        shared = [*common, "--target", "linux", "--shared", "-o", lib]
        subprocess.run(shared, env=WITHOUT_TOOLS, check=True)
        image = lib.read_bytes()
        segment = struct.unpack_from("<IIQQQQQQ", image, 120)
        assert segment[0:2] == (1, 4)
        assert image[segment[2]:segment[2] + segment[5]] == PAYLOAD
        if HOST == "linux":
            subprocess.run([sys.executable, "-c", library_check, lib], check=True, timeout=10)
            legacy_lib = work / "legacy-table.so"
            assemble_legacy([*shared[:-1], legacy_lib])
            subprocess.run([sys.executable, "-c", library_check, legacy_lib], check=True, timeout=10)

        for mixed in (True, False):
            if not mixed:
                source.write_text("import constant_table; export int check_storage() { return table_result(); }",
                                  encoding="ascii")
            for target, suffix in (("linux", ".o"), ("windows", ".obj")):
                obj = work / f"table{suffix}"
                subprocess.run([*common, "--target", target, "--object", "-o", obj], env=WITHOUT_TOOLS, check=True)
                image = obj.read_bytes()
                assert TABLE_BYTE_LOAD in image
                if target == "linux":
                    section_table, = struct.unpack_from("<Q", image, 40)
                    section_count, = struct.unpack_from("<H", image, 60)
                    section = struct.unpack_from("<IIQQQQIIQQ", image, section_table + 64 * (section_count - 1))
                    assert section[1:4] == (1, 2, 0) and section[8] == 128
                    assert image[section[4]:section[4] + section[5]] == PAYLOAD
                    _, _, _, _, at, size, _, _, _, _ = struct.unpack_from("<IIQQQQIIQQ", image, section_table + 192)
                    assert any(symbol >> 32 == (4 if mixed else 3) and symbol & 0xFFFFFFFF == 2
                               for _, symbol, _ in struct.iter_unpack("<QQq", image[at:at + size]))
                    if mixed and HOST == "linux":
                        linked = work / "linked-table.so"
                        subprocess.run([os.environ.get("RZ_CC") or "cc", "-shared", "-Wl,-Bsymbolic",
                                        obj, "-o", linked], check=True, timeout=30)
                        subprocess.run([sys.executable, "-c", library_check, linked], check=True, timeout=10)
                else:
                    sections, = struct.unpack_from("<H", image, 2)
                    assert sections == (4 if mixed else 3)
                    name, _, _, size, offset, characteristics = struct.unpack_from("<8sIIII12xI", image, 20 + (sections - 1) * 40)
                    assert name == b".rdata" + bytes(2) and characteristics == 0x40800040
                    assert image[offset:offset + size] == PAYLOAD
                    offset, = struct.unpack_from("<I", image, 20 + 24)
                    count, = struct.unpack_from("<H", image, 20 + 32)
                    assert any(symbol == (3 if mixed else 2) and kind == 4 for _, symbol, kind in
                               struct.iter_unpack("<IIH", image[offset:offset + count * 10]))

print("ELF and PE outputs map read-only integer tables and preserve initialized and zero-fill data")
