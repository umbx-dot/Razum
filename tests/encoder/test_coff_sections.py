import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from legacy import assemble_legacy
from coff_object import read_coff_object


def read_named_sections(obj):
    image, sections, symbols, _, _ = read_coff_object(obj)
    by_name = {}
    names = [None]
    for name, *header in sections:
        assert name not in by_name
        names.append(name)
        by_name[name] = header

    expected = {".text$hot": 0x60800020, ".cold": 0x60400020,
                ".data$counter": 0xc0500040, ".rdata$values": 0x40600040}
    payloads = {}
    relocations = {}
    for name in (".text", ".data", *expected):
        size, offset, reloc, count, flags = by_name[name]
        payload = bytearray(image[offset:offset + size])
        if name in expected:
            assert flags == expected[name]
        records = {}
        for at, index, kind in struct.iter_unpack("<IIH", image[reloc:reloc + 10 * count]):
            value, section, _, storage = struct.unpack_from("<IhHB", image, symbols + 18 * index + 8)
            assert value == 0 and storage == 3
            width = 8 if kind == 1 else 4
            addend = int.from_bytes(payload[at:at + width], "little", signed=True)
            if 4 <= kind <= 9:
                addend -= kind - 4
                kind = 4
            records[(names[section], kind, at)] = addend
            payload[at:at + width] = bytes(width)
        payloads[name] = bytes(payload)
        relocations[name] = records

    jump_offset = relocations[".text$hot"].pop((".text", 4, 25))
    assert payloads.pop(".text")[jump_offset:jump_offset + 2] == bytes.fromhex("2b 05")
    assert (".text$hot", 4) in [edge[:2] for edge in relocations.pop(".text")]
    assert relocations[".text$hot"] == {(".data", 4, 3): 0, (".data$counter", 4, 18): -1,
                                      (".data$counter", 4, 31): -4, (".bss", 4, 41): 0, (".cold", 4, 46): 0}
    assert relocations[".data"] == {(".rdata$values", 1, 0): 0}
    assert relocations[".cold"] == {(".bss", 4, 2): 0}
    assert payloads[".rdata$values"] == bytes.fromhex("28 00 00 00 aa")
    assert payloads[".data$counter"] == bytes.fromhex("03 00 00 00")
    return payloads, relocations


compiler = Path(sys.argv[1]).resolve()
source = Path(__file__).with_name("coff_sections") / "library.rz"
strict = {**os.environ, "PATH": "", "RZ_NASM": "missing-nasm", "RZ_CC": "missing-cc"}

with tempfile.TemporaryDirectory(prefix="razum-coff-sections-") as directory:
    work = Path(directory)
    if os.name == "nt":
        cc = os.environ.get("RZ_CC") or "cc"
        consumer = work / "consumer.c"
        consumer.write_text("int check_sections(void);\n"
                            "int main(void) { int first = check_sections(); int second = check_sections();\n"
                            "return first == 42 && second == 11 ? 0 : 1; }\n", encoding="ascii")
    for flags in ([], ["-O"], ["-march=znver3"]):
        command = [compiler, source, "--target", "windows", "--object", *flags]
        native = work / "native.obj"
        legacy = work / "legacy.obj"
        subprocess.run([*command, "-o", native], env=strict, check=True, timeout=30)
        assemble_legacy([*command, "-o", legacy])
        assert read_named_sections(native) == read_named_sections(legacy)
        if os.name == "nt":
            for obj in (native, legacy):
                executable = obj.with_suffix(".exe")
                subprocess.run([cc, consumer, obj, "-o", executable], check=True, timeout=30)
                subprocess.run([executable], check=True, timeout=10)

print("Named COFF sections match NASM byte payloads, characteristics, alignment and relocations")
