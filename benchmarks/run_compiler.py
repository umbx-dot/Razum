import argparse
import os
from pathlib import Path
import shutil
import statistics
import subprocess
import tempfile
import time


ROOT = Path(__file__).resolve().parents[1]
EXE = ".exe" if os.name == "nt" else ""


def timed(command, environment):
    start = time.perf_counter_ns()
    subprocess.run(command, check=True, env=environment)
    return (time.perf_counter_ns() - start) / 1_000_000


def measure(compiler, assembler, source, flags, work, runs):
    environment = {**os.environ, "RZ_NASM": assembler}
    samples = {name: [] for name in ("Check", "Assembly text", "NASM", "Executable")}
    assembly = work / "program.asm"
    encoded = work / ("encoded" + EXE)
    executable = work / ("program" + EXE)
    for iteration in range(runs + 1):
        commands = (
            ("Check", [compiler, source, *flags, "--check"], None),
            ("Assembly text", [compiler, source, *flags, "-S", "-o", assembly], assembly),
            ("NASM", [assembler, "-f", "bin", assembly, "-o", encoded], encoded),
            ("Executable", [compiler, source, *flags, "-o", executable], executable),
        )
        for name, command, output in commands:
            if output is not None:
                output.unlink(missing_ok=True)
            elapsed = timed(command, environment)
            if iteration:
                samples[name].append(elapsed)
        if encoded.read_bytes() != executable.read_bytes():
            raise SystemExit(f"{source.name}: direct NASM and rzc output differ")
    return [statistics.median(values) for values in samples.values()] + [executable.stat().st_size]


def measure_internal(compiler, baseline, assembler, source, flags, work, runs):
    legacy = work / ("legacy" + EXE)
    internal = work / ("internal" + EXE)
    commands = (
        ([baseline, source, *flags, "-o", legacy], legacy, {**os.environ, "RZ_NASM": assembler}),
        ([compiler, source, *flags, "-o", internal], internal, {**os.environ, "PATH": "", "RZ_NASM": "missing-nasm"}),
    )
    samples = [[], []]
    for iteration in range(runs + 1):
        for index in (range(2) if iteration % 2 == 0 else reversed(range(2))):
            command, output, environment = commands[index]
            output.unlink(missing_ok=True)
            elapsed = timed(command, environment)
            if iteration:
                samples[index].append(elapsed)
    results = [subprocess.run([path], capture_output=True) for path in (legacy, internal)]
    if (results[0].returncode, results[0].stdout, results[0].stderr) != (results[1].returncode, results[1].stdout, results[1].stderr):
        raise SystemExit(f"{source.name}: internal executable behavior differs")
    return [statistics.median(values) for values in samples] + [legacy.stat().st_size, internal.stat().st_size]


def internal_report(compiler, baseline, assembler, runs):
    print("| Source | Mode | NASM backend (ms) | Internal backend (ms) | NASM bytes | Internal bytes |")
    print("|---|---|---:|---:|---:|---:|")
    with tempfile.TemporaryDirectory(prefix="razum-internal-bench-") as directory:
        sources = ("examples/hello.rz", "tests/encoder/internal_program.rz",
                   "tests/encoder/scalar_program.rz", "tests/encoder/generated_program.rz",
                   "tests/encoder/data_program.rz")
        for source in sources:
            for flags in ([], ["-O"]):
                old, new, old_bytes, new_bytes = measure_internal(compiler, baseline, assembler, ROOT / source, flags, Path(directory), runs)
                mode = "-O" if flags else "plain"
                print(f"| {source} | {mode} | {old:.3f} | {new:.3f} | {old_bytes} | {new_bytes} |", flush=True)


def main():
    parser = argparse.ArgumentParser(description="time fresh compiler outputs and the NASM subprocess")
    parser.add_argument("--rzc", type=Path, default=ROOT / "build" / ("rzc" + EXE))
    parser.add_argument("--nasm", default=os.environ.get("RZ_NASM", "nasm"))
    parser.add_argument("--baseline-rzc", type=Path, help="compare against a NASM-only compiler")
    parser.add_argument("--runs", type=int, default=21)
    args = parser.parse_args()
    if args.runs < 1:
        parser.error("--runs must be positive")
    assembler = shutil.which(args.nasm)
    if assembler is None:
        parser.error(f"NASM was not found: {args.nasm}")
    compiler = args.rzc.resolve()
    assembler = str(Path(assembler).resolve())
    if args.baseline_rzc:
        internal_report(compiler, args.baseline_rzc.resolve(), assembler, args.runs)
        return
    sources = ("examples/hello.rz", "benchmarks/razum/mandel.rz", "website/learn.rz")
    modes = (("plain", []), ("-O", ["-O"]), ("Zen 3", ["-march=znver3"]))
    print("| Source | Mode | Check (ms) | Assembly text (ms) | NASM (ms) | Executable (ms) | Bytes |")
    print("|---|---|---:|---:|---:|---:|---:|")
    with tempfile.TemporaryDirectory(prefix="razum-compiler-bench-") as directory:
        for filename in sources:
            for mode, flags in modes:
                *timings, size = measure(compiler, assembler, ROOT / filename, flags, Path(directory), args.runs)
                row = " | ".join(f"{elapsed:.3f}" for elapsed in timings)
                print(f"| {filename} | {mode} | {row} | {size} |", flush=True)


if __name__ == "__main__":
    main()
