import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from legacy import assemble_legacy


COMPILER = Path(sys.argv[1]).resolve()
DRIVER = COMPILER.with_name("rz.exe" if os.name == "nt" else "rz")
PLATFORM = "windows-x64" if os.name == "nt" else "linux-x64"
SUFFIX = ".exe" if os.name == "nt" else ""


def build(project, environment):
    return subprocess.run([DRIVER, "build", "--offline"], cwd=project, env=environment,
                          check=True, capture_output=True, text=True, timeout=40).stdout


def write_code(path, value):
    path.write_bytes(b"xx\xb8" + struct.pack("<I", value) + b"unused tail")


with tempfile.TemporaryDirectory(prefix="razum-incbin-") as directory:
    project = Path(directory)
    (project / "razum.toml").write_text(
        'manifest_version = 1\n[project]\nname = "binary-inputs"\nversion = "0.1.0"\n'
        '[profile.dev]\nkeep_asm = true\n'
        '[[target]]\nname = "code"\nkind = "exe"\nsource = "code.rz"\n'
        '[[target]]\nname = "table"\nkind = "exe"\nsource = "table.rz"\n',
        encoding="ascii",
    )
    assets = project / "binary assets"
    assets.mkdir()
    code = assets / "code.bin"
    values = assets / "table.bin"
    selector = assets / "selector.inc"
    paths = assets / "paths.inc"
    selector.write_text('%InClUdE `binary assets/path\\x73.inc`\n', encoding="ascii")
    paths.write_text(
        '%StRcAt INPUT_NAME `binary assets/co\\x64e`, ".bin"\n%xdefine CODE_PATH INPUT_NAME\n'
        '%DeFiNe INPUT_NAME "unused-asset.bin"\n%UnDeF INPUT_NAME\n',
        encoding="ascii",
    )
    write_code(code, 33)
    values.write_bytes(struct.pack("<II", 20, 22))
    (project / "code.rz").write_text(
        'int main() { asm {\n %DeFiNe SELECTOR `binary\\x20assets/selector.inc`\n'
        ' %MaCrO LOAD_SELECTOR 2\n %If %2\n %IfNdEf DORMANT_PATH CODE_PATH\n'
        ' %InClUdE %1\n %EnDiF\n %EnDiF\n %EnDmAcRo\n'
        ' LOAD_SELECTOR "missing.inc", 0\n LOAD_SELECTOR SELECTOR, 1\n'
        ' LOAD_SELECTOR "missing-guarded.inc", 1\n %UnMaCrO LOAD_SELECTOR 2\n'
        ' %MaCrO EMIT_CODE 2\n %%bytes: INCBIN CODE_PATH, %1, %2\n'
        ' %EnDmAcRo\n EMIT_CODE (1 + 1), 5\n %ReP 0\n incbin "missing.bin"\n %EnDrEp\n'
        ' %UnDeF SELECTOR\n %UnDeF CODE_PATH\n } }\n',
        encoding="ascii",
    )
    (project / "table.rz").write_text("import module; int main() { return from_table(); }\n", encoding="ascii")
    assembly = project / "module/assembly"
    assembly.mkdir(parents=True)
    (assembly.parent / "bridge.rz").write_text("int from_table() { asm {\n call rz@from_table\n } }\n", encoding="ascii")
    (assets / "read_table.inc").write_text(
        'mov eax, [rel rz@mutable_table]\n mov edx, [rel rz@constant_table]\n add eax, edx\n ret\n',
        encoding="ascii",
    )
    (assembly / "table.asm").write_text(
        'section .data\nrz@mutable_table: incbin `binary assets/tabl\\x65.bin`, 0, 4\n'
        'section .rodata\nrz@constant_table: incbin \'binary assets/table.bin\', 4, 100\n'
        '%macro READ_TABLE 0\n %include "binary assets/read_table.inc"\n %endmacro\n'
        'section .text\nrz@from_table:\n READ_TABLE\n %unmacro READ_TABLE 0\n', encoding="ascii",
    )
    output = project / "build" / PLATFORM / "dev"
    environment = {**os.environ, "PATH": "", "RZC": str(COMPILER), "RZ_NASM": str(project / "missing-nasm"),
                   "RZ_CC": str(project / "missing-cc")}
    first = build(project, environment)
    assert "Compiling code" in first and "Compiling table" in first
    assert "Up to date" in build(project, environment)
    listing = (output / "code.asm").read_text(encoding="ascii")
    assert "%%bytes: INCBIN CODE_PATH" in listing and "%InClUdE %1" in listing
    for label, status in (("code", 33), ("table", 42)):
        target = output / f"{label}{SUFFIX}"
        assert subprocess.run([target], cwd=project, timeout=10).returncode == status
        legacy = project / f"legacy-{label}{SUFFIX}"
        assemble_legacy([COMPILER, project / f"{label}.rz", "-o", legacy], cwd=project)
        assert subprocess.run([legacy], cwd=project, timeout=10).returncode == status

    direct_source = project / "direct.rz"
    direct_source.write_text(
        'int main() { asm {\n jmp .bytes\n mov eax, 255\n'
        ' .bytes: incbin `binary assets/co\\x64e.bin`, 2, 5\n } }\n',
        encoding="ascii",
    )
    direct = project / f"direct{SUFFIX}"
    subprocess.run([COMPILER, direct_source, "-o", direct], cwd=project, env=environment, check=True, timeout=10)
    assert subprocess.run([direct], cwd=project, timeout=10).returncode == 33
    before_invalid_path = direct.read_bytes()
    direct_source.write_text(
        'int main() { asm {\n incbin `binary assets/code.bin\\0suffix`, 2, 5\n } }\n',
        encoding="ascii",
    )
    invalid_path = subprocess.run([COMPILER, direct_source, "-o", direct], cwd=project, env=environment,
                                  capture_output=True, timeout=10)
    assert invalid_path.returncode == 2 and direct.read_bytes() == before_invalid_path

    values.write_bytes(struct.pack("<II", 30, 22))
    updated = build(project, environment)
    assert "Compiling table" in updated and "Compiling code" not in updated
    assert subprocess.run([output / f"table{SUFFIX}"], cwd=project, timeout=10).returncode == 52

    write_code(code, 44)
    updated = build(project, environment)
    assert "Compiling code" in updated and "Compiling table" not in updated
    assert subprocess.run([output / f"code{SUFFIX}"], cwd=project, timeout=10).returncode == 44

    alternate = assets / "alternate.bin"
    write_code(alternate, 55)
    paths.write_text('%define CODE_PATH "binary assets/alternate.bin"\n', encoding="ascii")
    updated = build(project, environment)
    assert "Compiling code" in updated and "Compiling table" not in updated
    assert subprocess.run([output / f"code{SUFFIX}"], cwd=project, timeout=10).returncode == 55

    previous = (output / f"code{SUFFIX}").read_bytes()
    alternate.unlink()
    failure = subprocess.run([DRIVER, "build", "--offline"], cwd=project, env=environment,
                             capture_output=True, text=True, timeout=40)
    assert failure.returncode != 0 and (output / f"code{SUFFIX}").read_bytes() == previous

    paths.write_text('%include "binary assets/selector.inc"\n', encoding="ascii")
    cycle = subprocess.run([DRIVER, "build", "--offline"], cwd=project, env=environment,
                           capture_output=True, text=True, timeout=40)
    assert cycle.returncode != 0 and (output / f"code{SUFFIX}").read_bytes() == previous

print("Binary inclusions match NASM and rebuild only dependent project targets")
