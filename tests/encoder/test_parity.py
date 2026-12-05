import argparse
from collections import Counter
import os
from pathlib import Path
import subprocess
import tempfile

from inventory import MODES, ROOT, sources


HOST = "windows" if os.name == "nt" else "linux"
EXE = ".exe" if HOST == "windows" else ""


def fixtures():
    for source in sources(HOST):
        yield "executable", source, (), EXE
    for name in ("return_program", "scalar_program", "internal_program", "generated_program",
                 "data_program", "arguments_program", "output_program", "float_output_program", "heap_program"):
        yield "executable", ROOT / f"tests/encoder/{name}.rz", (), EXE
    yield "executable", ROOT / "tests/encoder/bundled_math.rz", (), EXE
    yield "executable", ROOT / "tests/encoder/stdin_text.rz", (), EXE
    if HOST == "linux":
        yield "executable", ROOT / "tests/encoder/linux_system_calls.rz", (), EXE
    yield "executable", ROOT / "tests/encoder/bss/program.rz", (), EXE
    yield "executable", ROOT / "tests/encoder/readonly/program.rz", (), EXE
    for name in ("inline_data", "inline_defines", "inline_labels", "inline_expressions", "inline_numbers", "inline_scalar_ops",
                 "inline_vectors", "inline_addressing", "inline_stack", "inline_string_ops", "inline_atomics",
                 "inline_bit_tests", "inline_counter_branches", "inline_conditional_ops", "inline_wide_literals", "inline_x87"):
        yield "executable", ROOT / f"tests/encoder/{name}.rz", (), EXE
    yield "executable", ROOT / "tests/modules/app.rz", (), EXE
    interop = ROOT / "examples/mixed_static/razum/parts.rz"
    sections = ROOT / "tests/encoder/sections/library.rz"
    object_suffix, shared_suffix = (".obj", ".dll") if HOST == "windows" else (".o", ".so")
    yield "object", interop, ("--object",), object_suffix
    yield "object", sections, ("--object",), object_suffix
    yield "object", ROOT / "tests/encoder/elf_branches/library.rz", ("--target", "linux", "--object"), ".o"
    yield "object", ROOT / "tests/encoder/elf_sections/library.rz", ("--target", "linux", "--object"), ".o"
    yield "object", ROOT / "tests/encoder/coff_sections/library.rz", ("--target", "windows", "--object"), ".obj"
    yield "object", ROOT / "tests/encoder/coff_branches/library.rz", ("--target", "windows", "--object"), ".obj"
    yield "shared", sections, ("--shared",), shared_suffix
    yield "shared", ROOT / "tests/encoder/stdin_bridge.rz", ("--shared",), shared_suffix
    if HOST == "windows":
        yield "executable", ROOT / "tests/dll/app.rz", (), EXE
        yield "shared", ROOT / "tests/encoder/windows_imports/combined_library.rz", ("--shared",), ".dll"
        for name in ("mathlib", "lifecycle/plugin", "reject/plugin", "imports/plugin"):
            yield "shared", ROOT / f"tests/dll/{name}.rz", ("--dll",), ".dll"
    else:
        yield "shared", interop, ("--shared",), ".so"


def main():
    parser = argparse.ArgumentParser(description="audit builds with NASM and the system linker unavailable")
    parser.add_argument("rzc", type=Path)
    parser.add_argument("--require", action="store_true", help="fail if any case requires an external tool")
    parser.add_argument("--verbose", action="store_true", help="list cases requiring external tools")
    args = parser.parse_args()
    compiler = args.rzc.resolve()
    counts = Counter()
    failures = 0
    external = 0
    with tempfile.TemporaryDirectory(prefix="razum-parity-") as directory:
        work = Path(directory)
        nasm = work / "unavailable-nasm.exe"
        strict_env = {**os.environ, "PATH": "", "RZ_NASM": str(nasm), "RZ_CC": str(work / "unavailable-cc")}
        for kind, source, artifact_flags, suffix in fixtures():
            for mode in MODES:
                case = f"{source.relative_to(ROOT)} {' '.join(artifact_flags + mode) or 'plain'}"
                for strict in (False, True):
                    with tempfile.TemporaryDirectory(dir=work) as output_dir:
                        output = Path(output_dir) / f"output{suffix}"
                        result = subprocess.run(
                            [compiler, source, *artifact_flags, *mode, "-o", output],
                            cwd=ROOT, env=strict_env if strict else None, capture_output=True, timeout=60,
                        )
                        diagnostics = result.stderr.decode(errors="replace")
                        if result.returncode == 0 and output.is_file() and output.stat().st_size > 0:
                            if strict:
                                counts[kind, "standalone"] += 1
                            continue
                        if "Rasm cannot encode" in diagnostics:
                            counts[kind, "external"] += 1
                            external += 1
                            if args.verbose:
                                print(f"Unsupported   {case}")
                        else:
                            failures += 1
                            profile = "standalone" if strict else "normal"
                            print(f"FAIL    {case} ({profile}, status {result.returncode})\n{diagnostics}")
                        break
    for kind in ("executable", "object", "shared"):
        standalone = counts[kind, "standalone"]
        fallback = counts[kind, "external"]
        print(f"{kind}: {standalone} standalone, {fallback} unsupported by Rasm")
    return int(failures > 0 or (external > 0 and args.require))


if __name__ == "__main__":
    raise SystemExit(main())
