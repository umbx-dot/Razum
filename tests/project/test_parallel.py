import os
from pathlib import Path
import subprocess
import sys
import tempfile


DRIVER = Path(sys.argv[1]).resolve()
ROOT = Path(__file__).resolve().parent
SUFFIX = ".exe" if os.name == "nt" else ""
PLATFORM = "windows-x64" if os.name == "nt" else "linux-x64"
COMPILER = DRIVER.with_name(f"rzc{SUFFIX}")
HEADER = 'manifest_version = 1\n[project]\nname = "parallel"\nversion = "0.1.0"\n'


def run(*arguments, project, env, fail=False):
    result = subprocess.run(arguments, cwd=project, env=env, text=True, capture_output=True, timeout=30)
    assert (result.returncode != 0) == fail, result
    return result.stdout + result.stderr


def project_text(name, imports="", needs=""):
    return f'\n[[target]]\nname = "{name}"\nkind = "exe"\nsource = "{name}.rz"\n{imports}{needs}'


with tempfile.TemporaryDirectory(prefix="razum parallel ") as folder:
    project = Path(folder)
    env = {**os.environ, "RZC": str(COMPILER)}
    output = project / "build" / PLATFORM / "dev"
    source = "import choice; import common; int main() { return selected() + offset(); }"
    for index, name in enumerate(("left", "right", "dependent")):
        (project / name).mkdir()
        (project / name / "choice.rz").write_text(f"int selected() {{ return {index}; }}", encoding="ascii")
        (project / f"{name}.rz").write_text(source, encoding="ascii")
    (project / "common.rz").write_text("int offset() { return 7; }", encoding="ascii")
    manifest = project / "razum.toml"
    manifest.write_text(HEADER + "".join(project_text(name, f'import_dirs = ["{name}"]\n')
                                         for name in ("left", "right", "dependent")), encoding="ascii")
    args = (DRIVER, "build", "--jobs", "1")
    assert run(*args, project=project, env=env).count("Compiling ") == 3
    for index, name in enumerate(("left", "right", "dependent")):
        image = output / f"{name}{SUFFIX}"
        result = subprocess.run([image], cwd=project, env=env, timeout=10)
        assert result.returncode == 7 + index, (name, result)
    assert "Up to date" in run(*args, project=project, env=env)
    prior = {file: file.read_bytes() for file in output.glob("*") if file.is_file()}
    (project / "common.rz").write_text("int offset() { return 20; }", encoding="ascii")
    (project / "right.rz").write_text("int main() { return missing(); }", encoding="ascii")
    assert "function 'missing' is not declared" in run(*args, project=project, env=env, fail=True)
    assert all(file.read_bytes() == contents for file, contents in prior.items())
    assert not list(output.glob(".build-*-*"))
    print("ok   compiler batches isolate imports, cache shared source, and keep prior outputs on failure")

    proxy = project / f"proxy{SUFFIX}"
    run(COMPILER, ROOT / "parallel_compiler.rz", "-o", proxy, project=project, env=env)
    manifest.write_text(HEADER + project_text("left") +
                        project_text("dependent", needs='depends_on = ["left", "right"]\n') +
                        project_text("right"), encoding="ascii")
    env["RZC"] = str(proxy)
    output_log = run(DRIVER, "build", "--jobs", "2", project=project, env=env)
    assert output_log.index("Compiling dependent") > max(output_log.index("Compiling left"), output_log.index("Compiling right"))
    assert (output / f"dependent{SUFFIX}").read_text(encoding="ascii") == "linked"
    assert "Up to date" in run(DRIVER, "build", "--jobs", "2", project=project, env=env)
    previous = {file: file.read_bytes() for file in output.glob("*") if file.is_file()}
    for marker in project.glob("*.started"):
        marker.unlink()
    for marker in project.glob("*.done"):
        marker.unlink()
    (project / "fail.left").touch()
    (project / "left.rz").write_text(source + "\n", encoding="ascii")
    failed = run(DRIVER, "build", "--jobs", "2", project=project, env=env, fail=True)
    assert "Compiling dependent" not in failed
    assert (project / "right.done").is_file()
    assert all(file.read_bytes() == contents for file, contents in previous.items())
    assert not list(output.glob(".build-*-*"))
    print("ok   independent targets overlap and their dependent waits for both")
