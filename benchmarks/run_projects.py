import argparse
import os
from pathlib import Path
import re
import shutil
import statistics
import subprocess
import tempfile
import time


ROOT = Path(__file__).resolve().parents[1]


def run(args, cwd, env=None):
    started = time.perf_counter_ns()
    process = subprocess.run(args, cwd=cwd, env=env, capture_output=True, text=True, timeout=180)
    if process.returncode != 0:
        raise RuntimeError(process.stdout + process.stderr)
    return (time.perf_counter_ns() - started) / 1e6, process.stdout


def metrics(output):
    legacy = re.findall(r"Compiling .*?\n  ([\d.]+) ms", output)
    waves = re.findall(r"  \d+ Razum target\(s\) in ([\d.]+) ms", output)
    return float(re.search(r"Dependencies: ([\d.]+) ms", output)[1]), sum(map(float, legacy + waves))


def make_csv(remote):
    shutil.copytree(ROOT / "examples/packages/csv", remote)
    run(["git", "init", "-q", "--template="], remote)
    run(["git", "add", "."], remote)
    run(["git", "-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid",
         "commit", "-qm", "CSV fixture"], remote)
    run(["git", "tag", "v0.1.0"], remote)


def measure(driver, directory, count):
    remote = directory / "csv"
    make_csv(remote)
    cold, fetch, compile_, warm = [], [], [], []
    for index in range(count):
        project = directory / f"project-{index}"
        shutil.copytree(ROOT / "examples/project_build", project, ignore=shutil.ignore_patterns("build"))
        manifest = project / "razum.toml"
        with manifest.open("a", encoding="utf-8") as file:
            file.write(f'\n[dependencies]\ncsv = {{ git = "{remote.as_uri()}", tag = "v0.1.0" }}\n')
        entry = project / "src/report/main.rz"
        source = entry.read_text(encoding="utf-8")
        entry.write_text("import csv;\n" + source.replace(
            '    print(report_message());',
            '    int cursor = 0;\n    char value[8];\n'
            '    if (csv_field("csv", &cursor, value) != 0) { return 1; }\n'
            '    print(report_message());'), encoding="utf-8")
        env = {**os.environ, "RZ_CACHE": str(directory / f"cache-{index}")}
        elapsed, output = run([driver, "build", "--profile", "release"], project, env)
        details = metrics(output)
        cold.append(elapsed)
        fetch.append(details[0])
        compile_.append(details[1])
        elapsed, output = run([driver, "build", "--profile", "release", "--offline"], project, env)
        assert "Up to date" in output
        warm.append(elapsed)
    for label, samples in zip(("Cold total", "Cold dependencies", "Cold Razum compile", "Warm total"),
                              (cold, fetch, compile_, warm)):
        print(f"{label:<23} {statistics.median(samples):.2f} ms")


def measure_native(driver, directory):
    project = directory / "native"
    shutil.copytree(ROOT / "examples/mixed_static", project, ignore=shutil.ignore_patterns("build"))
    command = [driver, "build", "--profile", "release", "--target", "integration"]
    cold, cold_output = run(command, project)
    platform = "windows-x64" if os.name == "nt" else "linux-x64"
    artifact = "integration.exe" if os.name == "nt" else "integration"
    log = project / "build" / ".cmake" / platform / "release/integration/.ninja_log"
    rows = [line.split("\t") for line in log.read_text().splitlines()[1:]]
    link_ms = [int(end) - int(start) for start, end, _, out, _ in rows if out == artifact][-1]
    warm, warm_output = run([*command, "--offline"], project)
    print(f"Native cold total       {cold:.2f} ms")
    print(f"Native Razum compile    {metrics(cold_output)[1]:.2f} ms")
    print(f"Native link             {link_ms:.2f} ms")
    print(f"Native warm total       {warm:.2f} ms")
    print("Native warm link        " + ("reused" if "no work to do" in warm_output else "rebuilt"))


def measure_large(driver, compiler, directory, count, jobs):
    target_count = 64
    module_count = 1024
    shared_count = 16
    imports = "".join(f"import module_{index};\n" for index in range(shared_count))
    samples = [[], [], []]
    rebuild_counts = set()
    environment = {**os.environ, "RZC": str(compiler)}
    command = [driver, "build", "--profile", "release", "--offline"]
    if jobs is not None:
        command.extend(["--jobs", str(jobs)])
    for iteration in range(count + 1):
        project = directory / f"large-{iteration}"
        sources = project / "src"
        sources.mkdir(parents=True)
        for index in range(module_count):
            (sources / f"module_{index}.rz").write_text("".join(
                f"int value_{index}_{function}() {{ return {function}; }}\n" for function in range(12)
            ), encoding="ascii")
        manifest = ['manifest_version = 1', '[project]', 'name = "large-benchmark"',
                    'version = "0.1.0"', '[profile.release]', 'optimize = true']
        for index in range(target_count):
            (sources / f"main_{index}.rz").write_text(
                imports + f"int main() {{ return {index}; }}\n", encoding="ascii",
            )
            manifest.extend(('', '[[target]]', f'name = "tool-{index}"', 'kind = "exe"', f'source = "src/main_{index}.rz"'))
        (project / "razum.toml").write_text("\n".join(manifest) + "\n", encoding="ascii")
        cold, cold_output = run(command, project, environment)
        warm, warm_output = run(command, project, environment)
        if cold_output.count("Compiling ") != target_count or "Up to date" not in warm_output or "Compiling " in warm_output:
            raise RuntimeError(cold_output + warm_output)
        (sources / "main_0.rz").write_text(imports + "int main() { return 73; }\n", encoding="ascii")
        changed, changed_output = run(command, project, environment)
        rebuilt = changed_output.count("Compiling ")
        if rebuilt != 1 or "Compiling tool-0" not in changed_output:
            raise RuntimeError(changed_output)
        platform = "windows-x64" if os.name == "nt" else "linux-x64"
        executable = project / "build" / platform / "release" / ("tool-0.exe" if os.name == "nt" else "tool-0")
        if subprocess.run([executable], check=False).returncode != 73:
            raise RuntimeError("one-file rebuild did not update tool-0")
        if iteration:
            rebuild_counts.add(rebuilt)
            for bucket, elapsed in zip(samples, (cold, warm, changed)):
                bucket.append(elapsed)
    print(f"{target_count} executable targets, {module_count} module files, {shared_count} common imports per target")
    print("Targets rebuilt after the edit: " + ", ".join(map(str, sorted(rebuild_counts))))
    for label, values in zip(("Cold build", "No-op rebuild", "One-file rebuild"), samples):
        print(f"{label:<23} {statistics.median(values):.2f} ms")


def measure_manifest_args(driver, directory, count, runs):
    rows = ['manifest_version = 1', 'project.name = "manifest-benchmark"']
    for index in range(count):
        rows.extend(("", "[[target]]", f'name = "tool-{index}"',
                     'kind = "exe"', f'source = "src/tool_{index}.rz"'))
    (directory / "razum.toml").write_text("\n".join(rows) + "\n", encoding="ascii")
    command = [driver, "compiler-args", "--target", f"tool-{count - 1}", "--profile", "release", "--offline"]
    samples = []
    for index in range(runs + 1):
        elapsed, output = run(command, directory)
        if output.splitlines() != ["-O"]:
            raise RuntimeError(output)
        if index:
            samples.append(elapsed)
    print(f"{count} target manifest with compiler-args: {statistics.median(samples):.3f} ms")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("driver", type=Path)
    parser.add_argument("--runs", type=int, default=5)
    workload = parser.add_mutually_exclusive_group()
    workload.add_argument("--native", action="store_true")
    workload.add_argument("--large", action="store_true", help="measure a synthetic multi-target Razum project")
    workload.add_argument("--manifest-args", type=int, metavar="TARGETS",
                          help="time loading a manifest and printing arguments without building")
    parser.add_argument("--jobs", type=int, help="override compiler concurrency for the large-project workload")
    parser.add_argument("--compiler", type=Path, help="rzc used by the large-project workload")
    args = parser.parse_args()
    if args.runs < 1:
        parser.error("use a positive number of runs")
    if args.manifest_args is not None and args.manifest_args < 1:
        parser.error("--manifest-args needs a positive target count")
    with tempfile.TemporaryDirectory(prefix="razum-project-bench-") as directory:
        temp = Path(directory)
        if args.manifest_args is not None:
            measure_manifest_args(args.driver.resolve(), temp, args.manifest_args, args.runs)
            return
        if args.large:
            compiler = args.compiler or (args.driver.parent / ("rzc.exe" if os.name == "nt" else "rzc"))
            measure_large(args.driver.resolve(), compiler.resolve(), temp, args.runs, args.jobs)
            return
        measure(args.driver.resolve(), temp, args.runs)
        if args.native:
            measure_native(args.driver.resolve(), temp)


if __name__ == "__main__":
    main()
