import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from coff_object import read_coff_object
from legacy import assemble_legacy


def read_external_branches(obj):
    image, sections, symbols, count, strings = read_coff_object(obj)
    undefined = {}
    index = 0
    while index < count:
        raw_name, value, section, kind, storage, aux = struct.unpack_from("<8sIhHBB", image, symbols + 18 * index)
        if section == 0 and storage == 2:
            assert value == 0 and kind == 0 and aux == 0
            if raw_name.startswith(bytes(4)):
                offset, = struct.unpack_from("<I", raw_name, 4)
                name = image[strings + offset:image.index(0, strings + offset)]
            else:
                name = raw_name.rstrip(bytes(1))
            undefined[index] = name.decode("ascii")
        index += 1 + aux
    assert sorted(undefined.values()) == ["foreign_add_two", "foreign_alternate", "foreign_zero_times"]
    result = []
    for name, size, offset, relocations, number, _ in sections:
        for at, index, kind in struct.iter_unpack("<IIH", image[relocations:relocations + 10 * number]):
            if index not in undefined:
                continue
            assert name == ".text$foreign" and 0 < at <= size - 4
            position = offset + at
            assert image[position:position + 4] == bytes(4)
            opcode = image[position - 2:position] if image[position - 1] == 0x85 else image[position - 1:position]
            result.append((undefined[index], kind, opcode.hex()))
    return result


compiler = Path(sys.argv[1]).resolve()
source = Path(__file__).with_name("coff_branches") / "library.rz"
strict = {**os.environ, "PATH": "", "RZ_NASM": "missing-nasm", "RZ_CC": "missing-cc"}
expected = [("foreign_add_two", 4, "e8"), ("foreign_alternate", 4, "0f85"), ("foreign_add_two", 4, "e9")]

with tempfile.TemporaryDirectory(prefix="razum-coff-branches-") as directory:
    work = Path(directory)
    if os.name == "nt":
        cc = os.environ.get("RZ_CC") or "cc"
        consumer = work / "consumer.c"
        consumer.write_text("int check_branches(void);\n"
                            "int foreign_add_two(int n) { return n + 2; }\n"
                            "int foreign_alternate(void) { return 91; }\n"
                            "int foreign_zero_times(void) { return 0; }\n"
                            "int main(void) { int first = check_branches(); int second = check_branches();\n"
                            "return first == 44 && second == 91 ? 0 : 1; }\n", encoding="ascii")
    for flags in ([], ["-O"], ["-march=znver3"]):
        native = work / "native.obj"
        legacy = work / "legacy.obj"
        command = [compiler, source, "--target", "windows", "--object", *flags]
        subprocess.run([*command, "-o", native], env=strict, check=True, timeout=30)
        assemble_legacy([*command, "-o", legacy])
        assert read_external_branches(native) == read_external_branches(legacy) == expected
        if os.name == "nt":
            for obj in (native, legacy):
                executable = obj.with_suffix(".exe")
                subprocess.run([cc, consumer, obj, "-o", executable], check=True, timeout=30)
                subprocess.run([executable], check=True, timeout=10)

print("COFF external branches match NASM undefined symbols, relocation types and opcodes")
