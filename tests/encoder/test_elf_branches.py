import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from legacy import assemble_legacy
from elf_sections import read_elf_sections


def branches(path):
    sections, _, contents = read_elf_sections(path)
    symbols, = [section for section in sections if section[1] == 2]
    strings = contents(sections[symbols[6]])
    entries = list(struct.iter_unpack("<IBBHQQ", contents(symbols)))
    undefined = {index: strings[name:strings.index(0, name)].decode("ascii")
                 for index, (name, info, visibility, section, value, size) in enumerate(entries)
                 if info == 0x10 and (visibility, section, value, size) == (0, 0, 0, 0)}
    assert sorted(undefined.values()) == ["rz_direct", "rz_foreign_a", "rz_foreign_b"]
    result = []
    for section in sections:
        if section[1] != 4:
            continue
        assert sections[section[6]] == symbols
        code = contents(sections[section[7]])
        for offset, info, addend in struct.iter_unpack("<QQq", contents(section)):
            symbol = info >> 32
            if symbol in undefined:
                assert code[offset:offset + 4] == bytes(4)
                opcode = code[offset - 2:offset] if code[offset - 1] == 0x85 else code[offset - 1:offset]
                result.append((undefined[symbol], info & 0xFFFFFFFF, addend, opcode.hex()))
    return result


compiler = Path(sys.argv[1]).resolve()
source = Path(__file__).with_name("elf_branches") / "library.rz"
strict = {**os.environ, "PATH": "", "RZ_NASM": "missing-nasm", "RZ_CC": "missing-cc"}
expected = [("rz_foreign_a", 4, -4, "e8"), ("rz_foreign_b", 4, -4, "0f85"),
            ("rz_foreign_a", 4, -4, "e9"), ("rz_direct", 2, -4, "e9")]

with tempfile.TemporaryDirectory(prefix="razum-elf-branches-") as directory:
    work = Path(directory)
    if os.name != "nt":
        cc = os.environ.get("RZ_CC") or "cc"
        provider = work / "provider.c"
        provider.write_text("int rz_foreign_a(int v) { return v + 2; }\n"
                            "int rz_foreign_b(void) { return 91; }\n", encoding="ascii")
        direct = work / "direct.c"
        direct.write_text('__attribute__((visibility("hidden"))) int rz_direct(int v) { return v + 3; }\n',
                          encoding="ascii")
        subprocess.run([cc, "-shared", "-fPIC", provider, "-o", work / "provider.so"], check=True, timeout=30)
        check = ("import ctypes, sys; lib = ctypes.CDLL(sys.argv[1]); "
                 "assert (lib.check_plt(), lib.check_plt(), lib.check_pc32()) == (44, 91, 23)")
    for index, opts in enumerate(([], ["-O"], ["-march=znver3"])):
        command = [compiler, source, "--target", "linux", "--object", *opts, "-o"]
        native = work / f"native-{index}.o"
        subprocess.run([*command, native], env=strict, check=True, timeout=30)
        legacy = work / f"legacy-{index}.o"
        assemble_legacy([*command, legacy])
        assert branches(native) == branches(legacy) == expected
        if os.name != "nt":
            for obj in (native, legacy):
                linked = obj.with_suffix(".so")
                subprocess.run([cc, "-shared", "-fPIC", "-Wl,--no-undefined", obj, direct,
                                work / "provider.so", "-o", linked], check=True, timeout=30)
                subprocess.run([sys.executable, "-c", check, linked], check=True, timeout=10)

print("ELF external branches match NASM relocation types and opcodes")
