import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from elf_sections import read_elf_sections
from legacy import assemble_legacy


def read_named_sections(obj):
    sections, names, contents = read_elf_sections(obj)
    expected = {".text.hot": (6, 128), ".text.cold": (6, 8),
                ".data.counter": (3, 16), ".constants.sums": (2, 32)}
    payloads = {}
    for name, (flags, alignment) in expected.items():
        section = sections[names.index(name)]
        assert section[1:4] == (1, flags, 0) and section[8] == alignment
        payloads[name] = contents(section)
    assert payloads[".constants.sums"] == bytes.fromhex("28 00 00 00 aa")
    assert payloads[".data.counter"] == bytes.fromhex("03 00 00 00")

    saved = {}
    for name in (".text", ".data", ".text.hot", ".text.cold"):
        relocations = sections[names.index(".rela" + name)]
        assert names[relocations[6]] == ".symtab" and names[relocations[7]] == name
        symtab = list(struct.iter_unpack("<IBBHQQ", contents(sections[relocations[6]])))
        symbols = {}
        for offset, info, addend in struct.iter_unpack("<QQq", contents(relocations)):
            _, kind, _, section, value, _ = symtab[info >> 32]
            assert kind == 3 and value == 0
            target = names[section]
            symbols[(target, info & 0xFFFFFFFF, offset)] = addend
        saved[name] = symbols

    assert list(saved[".text"].items())[0][0][:2] == (".text.hot", 2)
    assert list(saved[".text"].values())[0] == -4
    jump_offset = saved[".text.hot"].pop((".text", 2, 25)) + 4
    assert contents(sections[names.index(".text")])[jump_offset:jump_offset + 2] == bytes.fromhex("2b 05")
    del saved[".text"]
    assert saved[".data"] == {(".constants.sums", 1, 0): 0}
    assert saved[".text.cold"] == {(".bss", 2, 2): -4}
    assert saved[".text.hot"] == {(".data", 2, 3): -4, (".data.counter", 2, 18): -5,
                                 (".data.counter", 2, 31): -8, (".bss", 2, 41): -4, (".text.cold", 2, 46): -4}
    return payloads, saved


compiler = Path(sys.argv[1]).resolve()
source = Path(__file__).with_name("elf_sections") / "library.rz"
strict = {**os.environ, "PATH": "", "RZ_NASM": "missing-nasm", "RZ_CC": "missing-cc"}

with tempfile.TemporaryDirectory(prefix="razum-elf-sections-") as directory:
    work = Path(directory)
    for flags in ([], ["-O"], ["-march=znver3"]):
        command = [compiler, source, "--target", "linux", "--object", *flags]
        native = work / "native.o"
        legacy = work / "legacy.o"
        subprocess.run([*command, "-o", native], env=strict, check=True, timeout=30)
        assemble_legacy([*command, "-o", legacy])
        assert read_named_sections(native) == read_named_sections(legacy)
        if os.name != "nt":
            cc = os.environ.get("RZ_CC") or "cc"
            check = ("import ctypes, sys; lib = ctypes.CDLL(sys.argv[1]); "
                     "assert (lib.check_sections(), lib.check_sections()) == (42, 11)")
            for obj in (native, legacy):
                linked = obj.with_suffix(".so")
                subprocess.run([cc, "-shared", "-Wl,--no-undefined", obj, "-o", linked], check=True, timeout=30)
                subprocess.run([sys.executable, "-c", check, linked], check=True, timeout=10)

print("Named ELF sections match NASM byte payloads, permissions, alignment and relocations")
