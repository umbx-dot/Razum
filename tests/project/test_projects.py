import ctypes
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "encoder"))
from legacy import assemble_legacy


ROOT = Path(__file__).resolve().parents[2]
DRIVER = Path(sys.argv[1]).resolve()
WINDOWS = os.name == "nt"
SUFFIX = ".exe" if WINDOWS else ""
PLATFORM = "windows-x64" if WINDOWS else "linux-x64"


def run(*args, cwd, env=None, error=None):
    process = subprocess.run(args, cwd=cwd, env=env, text=True, capture_output=True, timeout=40)
    output = process.stdout + process.stderr
    if error is None:
        assert process.returncode == 0, (args, output)
    else:
        assert process.returncode != 0 and error in output, (args, output)
    return process.stdout


def project_builds(temp):
    project = temp / "project with spaces"
    shutil.copytree(ROOT / "examples/project_build", project, ignore=shutil.ignore_patterns("build"))
    release = project / "build" / PLATFORM / "release"
    dev = project / "build" / PLATFORM / "dev"
    output = run(DRIVER, "build", "--offline", cwd=project / "src")
    assert "Compiling report" in output
    assert run(dev / f"report{SUFFIX}", cwd=dev).strip() == "manifest build works"
    assert (dev / "report.asm").exists()
    assert "Up to date" in run(DRIVER, "build", "--offline", cwd=project)
    run(DRIVER, "build", "--profile", "release", "--target", "report", cwd=project)
    assert not (release / "report.asm").exists()
    assert run(DRIVER, "compiler-args", "--profile", "release", "--target", "report", cwd=project).splitlines()[0] == "-O"
    source = project / "src/shared/report_text.rz"
    saved = source.read_text(encoding="utf-8")
    source.write_text(saved.replace("manifest build works", "rebuilt"), encoding="utf-8")
    assert "Compiling report" in run(DRIVER, "build", "--offline", cwd=project)
    assert run(dev / f"report{SUFFIX}", cwd=dev).strip() == "rebuilt"
    prior = (dev / f"report{SUFFIX}").read_bytes()
    source.write_text("int", encoding="utf-8")
    run(DRIVER, "build", cwd=project, error="error")
    assert (dev / f"report{SUFFIX}").read_bytes() == prior
    assert not list(dev.glob(".build-*-*"))
    source.write_text(saved, encoding="utf-8")
    if WINDOWS:
        assert run(dev / "plugin-app.exe", cwd=dev).strip() == "42"
        assert (dev / "plugin.h").is_file() and (dev / "plugin.def").is_file()
    else:
        library = ctypes.CDLL(str(dev / "plugin.so"))
        library.plugin_value.argtypes = [ctypes.c_int32]
        library.plugin_value.restype = ctypes.c_int32
        assert library.plugin_value(-20) == -19 and (dev / "plugin.h").is_file()
        ctypes.c_int32.in_dll(library, "plugin_increment").value = 7
        assert library.plugin_value(-20) == -13
        run(DRIVER, "build", "--target", "plugin-app", cwd=project, error="unavailable")
    manifest = project / "razum.toml"
    original = manifest.read_text(encoding="utf-8")
    text = original.replace('import_dirs = ["src/shared"]', 'import_dirs = ["src/shared"]\ndepends_on = ["report"]')
    manifest.write_text(text, encoding="utf-8")
    run(DRIVER, "build", cwd=project, error="cycle")
    manifest.write_text(original.replace('import_dirs =', 'improt_dirs ='), encoding="utf-8")
    run(DRIVER, "build", cwd=project, error="unknown setting")
    print("ok   project targets, profile arguments, rebuilds and prior artifacts")


def manifest_reader(temp):
    project = temp / "manifest reader"
    (project / "src").mkdir(parents=True)
    manifest = project / "razum.toml"
    command = (DRIVER, "compiler-args", "--offline")
    valid = (
        'manifest_version = 0x1\r\n'
        'project . name = \'portable\'\r\n'
        'project.version = """\r\nfirst \\\r\n  second \\xE9"""\r\n'
        'profile."release".optimize = true\r\n'
        'target = [\r\n'
        '  { name = "t\\u006fol", # Unicode escape in the selected name\r\n'
        '    kind = \'exe\', source = \'main.rz\', import_dirs = [\'src\',], keep_asm = true, },\r\n'
        ']\r\n'
    )
    manifest.write_bytes(b"\xef\xbb\xbf" + valid.encode())
    arguments = run(*command, "--profile", "release", "--target", "tool", cwd=project).splitlines()
    assert arguments[:3] == ["-O", "--asm", "-I"] and Path(arguments[3]) == project / "src", arguments
    valid_top = b'manifest_version = 1\nproject = { name = "portable" }\n'
    cases = (
        (b"", "missing or invalid 'manifest_version'"),
        (valid_top + b'[project]\nname = "second"\n', "duplicate or conflicting TOML key"),
        (b'manifest_version = 1\n[project]\nname = "first"\n"n\\u0061me" = "second"\n',
         "duplicate or conflicting TOML key"),
        (valid_top + b'target = [{name = "x" kind = "exe"}]\n', "invalid TOML syntax"),
        (valid_top + b'# invalid UTF-8: \xc0\xaf\n', "invalid TOML text or UTF-8"),
        (valid_top + b'profile = { release = { cpu = "\\uD800" } }\n', "invalid TOML string"),
        (valid_top + b'profile = { release = { optimize = 9223372036854775808 } }\n', "invalid TOML integer"),
        (valid_top + b'profile = { release = { optimize = 1.0 } }\n', "unsupported TOML value"),
        (valid_top + b'target = ' + b'[' * 160 + b']' * 160 + b'\n', "nested too deeply"),
    )
    for data, error in cases:
        manifest.write_bytes(data)
        run(*command, cwd=project, error=error)
    print("ok   Razum TOML reader handles manifest syntax and rejects malformed input")


def assemblerless_build(temp):
    compiler = Path(os.environ.get("RZC") or DRIVER.with_name(f"rzc{SUFFIX}")).resolve()
    if not compiler.is_file() or "Built-in encoder enabled" not in run(compiler, "--help", cwd=temp):
        return
    project = temp / "encoder project"
    project.mkdir()
    (project / "razum.toml").write_text(
        'manifest_version = 1\n[project]\nname = "encoder"\nversion = "0.1.0"\n'
        '[[target]]\nname = "program"\nkind = "exe"\nsource = "main.rz"\n',
        encoding="ascii",
    )
    source = project / "main.rz"
    source.write_text("int main() { return 0; }\n", encoding="ascii")
    output = project / "build" / PLATFORM / "dev" / f"program{SUFFIX}"
    environment = {**os.environ, "RZC": str(compiler), "RZ_NASM": str(project / "missing-nasm"), "PATH": ""}
    assert "Compiling program" in run(DRIVER, "build", "--offline", cwd=project, env=environment)
    assert "Up to date" in run(DRIVER, "build", "--offline", cwd=project, env=environment)
    old = output.read_bytes()
    (project / "unused.asm").write_text("rz@unused:\n    ret\n", encoding="ascii")
    assert "Up to date" in run(DRIVER, "build", "--offline", cwd=project, env=environment)
    assert output.read_bytes() == old
    shutil.copyfile(ROOT / "tests/encoder/data_program.rz", source)
    assert "Compiling program" in run(DRIVER, "build", "--offline", cwd=project, env=environment)
    assert subprocess.run([output], cwd=project, env=environment, timeout=10).returncode == 39
    assert "Up to date" in run(DRIVER, "build", "--offline", cwd=project, env=environment)
    source.write_text("int main() { asm {\n %define v 42\n mov eax, v\n } }\n", encoding="ascii")
    assert "Compiling program" in run(DRIVER, "build", "--offline", cwd=project, env=environment)
    assert subprocess.run([output], cwd=project, env=environment, timeout=10).returncode == 42
    assert "Up to date" in run(DRIVER, "build", "--offline", cwd=project, env=environment)
    generated = output.read_bytes()
    source.write_text("int main() { asm {\n %line 11+1 fallback.asm\n } return 7; }\n", encoding="ascii")
    run(DRIVER, "build", "--offline", cwd=project, env=environment, error="Rasm cannot encode")
    assert output.read_bytes() == generated
    print("ok   assembler-free project reuses builds and preserves output on unsupported assembly")

    source.write_text("int main() { return 7; }\n", encoding="ascii")
    cross = "linux" if WINDOWS else "windows"
    cross_platform = "linux-x64" if WINDOWS else "windows-x64"
    cross_output = project / "build" / cross_platform / "dev" / ("program" if WINDOWS else "program.exe")
    cross_build = (DRIVER, "build", "--offline", "--platform", cross)
    assert "Compiling program" in run(*cross_build, cwd=project, env=environment)
    assert cross_output.read_bytes().startswith(b"\x7fELF" if WINDOWS else b"MZ")
    assert output.read_bytes() == generated
    assert "Up to date" in run(*cross_build, cwd=project, env=environment)
    flags = run(DRIVER, "compiler-args", "--target", "program", "--platform", cross, cwd=project, env=environment)
    assert flags.splitlines()[:2] == ["--target", cross]
    run(DRIVER, "build", "--platform", "arm", cwd=project, env=environment, error="--platform needs windows or linux")
    print("ok   cross-target project output and cache are separate from the host build")

    manifest = project / "razum.toml"
    manifest.write_text(manifest.read_text(encoding="ascii") +
                        '\n[[target]]\nname = "plugin"\nkind = "shared"\nsource = "module/plugin.rz"\nplatforms = ["linux"]\n',
                        encoding="ascii")
    module = project / "module"
    module.mkdir()
    (module / "plugin.rz").write_text("export int value() { return sibling(); }\n", encoding="ascii")
    sibling = module / "sibling.rz"
    sibling.write_text("int sibling() { return 73; }\n", encoding="ascii")
    strict = {**environment, "RZ_CC": str(project / "missing-cc")}
    args = (DRIVER, "build", "--platform", "linux", "--target", "plugin", "--offline")
    assert "Compiling plugin" in run(*args, cwd=project, env=strict)
    library_path = project / "build/linux-x64/dev/plugin.so"
    assert library_path.read_bytes().startswith(b"\x7fELF")
    assert "Up to date" in run(*args, cwd=project, env=strict)
    source.write_text("int main() { return 11; }\n", encoding="ascii")
    assert "Up to date" in run(*args, cwd=project, env=strict)
    sibling.write_text("int sibling() { return 77; }\n", encoding="ascii")
    assert "Compiling plugin" in run(*args, cwd=project, env=strict)
    if not WINDOWS:
        assert ctypes.CDLL(str(library_path)).value() == 77
    print("ok   shared target tracks its module siblings and builds without external tools")



def per_target_builds(temp):
    compiler = Path(os.environ.get("RZC") or DRIVER.with_name(f"rzc{SUFFIX}")).resolve()
    if not compiler.is_file() or "Built-in encoder enabled" not in run(compiler, "--help", cwd=temp):
        return
    project = temp / "target inputs"
    (project / "one").mkdir(parents=True)
    (project / "shared").mkdir()
    (project / "razum.toml").write_text(
        'manifest_version = 1\n[project]\nname = "inputs"\nversion = "0.1.0"\n'
        '[[target]]\nname = "one"\nkind = "exe"\nsource = "one/main.rz"\nimport_dirs = ["shared"]\n'
        '[[target]]\nname = "two"\nkind = "exe"\nsource = "two.rz"\n', encoding="ascii",
    )
    (project / "one/main.rz").write_text("import helper; int main() { return answer(); }\n")
    (project / "shared/helper.rz").write_text("import leaf; int answer() { return value(); }\n")
    leaf = project / "shared/leaf.rz"
    leaf.write_text("int value() { return 11; }\n")
    unrelated = project / "two.rz"
    unrelated.write_text("int main() { return 20; }\n")
    env = {**os.environ, "RZC": str(compiler), "RZ_NASM": "missing-nasm", "PATH": ""}
    outputs = project / "build" / PLATFORM / "dev"
    build = (DRIVER, "build", "--offline")
    assert run(*build, cwd=project, env=env).count("Compiling ") == 2
    assert "Up to date" in run(*build, "--target", "one", cwd=project, env=env)

    leaf.write_text("int value() { return 13; }\n")
    changed = run(*build, cwd=project, env=env)
    assert "Compiling one" in changed and "Compiling two" not in changed
    assert subprocess.run([outputs / f"one{SUFFIX}"]).returncode == 13

    directory = project / "one/helper"
    directory.mkdir()
    part = directory / "part.rz"
    part.write_text("int answer() { return 15; }\n")
    changed = run(*build, cwd=project, env=env)
    assert "Compiling one" in changed and "Compiling two" not in changed
    assert subprocess.run([outputs / f"one{SUFFIX}"]).returncode == 15

    part.write_text("int answer() { return 16; }\n", encoding="ascii")
    changed = run(*build, cwd=project, env=env)
    assert "Compiling one" in changed and "Compiling two" not in changed
    assert subprocess.run([outputs / f"one{SUFFIX}"]).returncode == 16

    extra = directory / "extra.asm"
    extra.write_text("rz@unreferenced:\n    ret\n", encoding="ascii")
    changed = run(*build, cwd=project, env=env)
    assert "Compiling one" in changed and "Compiling two" not in changed
    assert "Up to date" in run(*build, cwd=project, env=env)
    extra.unlink()
    changed = run(*build, cwd=project, env=env)
    assert "Compiling one" in changed and "Compiling two" not in changed
    part.unlink()
    directory.rmdir()

    shadow = project / "one/helper.rz"
    shadow.write_text("int answer() { return 17; }\n")
    changed = run(*build, cwd=project, env=env)
    assert "Compiling one" in changed and "Compiling two" not in changed
    assert subprocess.run([outputs / f"one{SUFFIX}"]).returncode == 17

    shadow.write_text("int answer() { return 19; }\n")
    unrelated.write_text("int", encoding="ascii")
    run(*build, cwd=project, env=env, error="error")
    assert subprocess.run([outputs / f"one{SUFFIX}"]).returncode == 17
    assert not list(outputs.glob(".build-*-*"))

    unrelated.write_text("int main() { return 20; }\n")
    changed = run(*build, cwd=project, env=env)
    assert "Compiling one" in changed and "Compiling two" not in changed
    assert subprocess.run([outputs / f"one{SUFFIX}"]).returncode == 19
    assert "Up to date" in run(*build, cwd=project, env=env)
    print("ok   per-target inputs, transitive edits, import shadowing, scope reuse and rollback")


def git(folder, *args):
    return run("git", *args, cwd=folder)


def package_builds(temp):
    template = ROOT / "examples/packages/csv"
    remote = temp / "csv-publisher"
    shutil.copytree(template, remote)
    git(remote, "init", "-q", "-b", "main", "--template=")
    git(remote, "add", ".")
    git(remote, "-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid", "commit", "-qm", "Publish CSV")
    git(remote, "-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid",
        "tag", "-a", "v0.1.0", "-m", "Version 0.1.0")
    revision = git(remote, "rev-parse", "HEAD").strip()
    bare = temp / "published.git"
    git(temp, "clone", "-q", "--bare", str(remote), str(bare))
    project = temp / "consumer"
    project.mkdir()
    (project / "shared").mkdir()
    (project / "razum.toml").write_text(
        'manifest_version = 1\n[project]\nname = "consumer"\n'
        '[[target]]\nname = "check-csv"\nkind = "exe"\nsource = "main.rz"\n'
        'import_dirs = ["shared"]\n', encoding="utf-8")
    (project / "main.rz").write_text(
        'import csv;\nimport stdio;\n'
        'int main() {\n'
        '    int cursor = 0;\n'
        '    char value[24];\n'
        '    if (csv_field("one,\\\"two,2\\\",\\\"a\\\"\\\"b\\\",", &cursor, value) != 1) { return 1; }\n'
        '    print(value);\n'
        '    if (csv_field("one,\\\"two,2\\\",\\\"a\\\"\\\"b\\\",", &cursor, value) != 1) { return 2; }\n'
        '    print(value);\n'
        '    if (csv_field("one,\\\"two,2\\\",\\\"a\\\"\\\"b\\\",", &cursor, value) != 1) { return 3; }\n'
        '    print(value);\n'
        '    return csv_field("one,\\\"two,2\\\",\\\"a\\\"\\\"b\\\",", &cursor, value);\n'
        '}\n', encoding="utf-8")
    env = {**os.environ, "RZ_CACHE": str(temp / "packages"), "GIT_TERMINAL_PROMPT": "0",
           "GIT_CONFIG_COUNT": "1", "GIT_CONFIG_KEY_0": f"url.{bare.as_uri()}.insteadOf",
           "GIT_CONFIG_VALUE_0": "https://github.com/test-owner/razum-csv"}
    run(DRIVER, "add", "test-owner/razum-csv@v0.1.0", cwd=project, env=env)
    lock = project / "razum.lock"
    assert revision in lock.read_text(encoding="utf-8")
    (remote / "csv.rz").write_text("int broken;\n", encoding="utf-8")
    git(remote, "add", "csv.rz")
    git(remote, "-c", "user.name=Fixture", "-c", "user.email=fixture@example.invalid", "commit", "-qm", "New revision")
    git(bare, "fetch", "-q", str(remote), "HEAD")
    git(bare, "tag", "-f", "v0.1.0", "FETCH_HEAD")
    replacement = git(remote, "rev-parse", "HEAD").strip()
    git(bare, "tag", "v0.2.0", replacement)
    git(bare, "tag", "v0.10.0", revision)
    git(bare, "tag", "v999.0.0-rc.1", replacement)

    run(DRIVER, "update", "csv@v0.1.0", cwd=project, env=env)
    assert revision in lock.read_text(encoding="utf-8")
    package_updates(temp, env, revision, replacement)

    fresh = {**env, "RZ_CACHE": str(temp / "fresh packages")}
    run(DRIVER, "fetch", "--locked", cwd=project, env=fresh)
    assert revision in lock.read_text(encoding="utf-8")
    bare.rename(temp / "offline.git")
    run(DRIVER, "build", "--offline", cwd=project, env=fresh)
    flags = run(DRIVER, "compiler-args", "--target", "check-csv", "--offline", cwd=project, env=fresh).splitlines()
    assert flags[::2] == ["-I", "-I"] and Path(flags[1]) == project / "shared"
    executable = project / "build" / PLATFORM / "dev" / f"check-csv{SUFFIX}"
    assert run(executable, cwd=project).splitlines() == ["one", "two,2", 'a"b']
    run(DRIVER, "build", "--offline", cwd=project, env={**env, "RZ_CACHE": str(temp / "empty")},
        error="missing from cache")
    print("ok   published CSV tag, commit pin, locked refetch and offline build")


def assembly_include_builds(temp):
    compiler = Path(os.environ.get("RZC") or DRIVER.with_name(f"rzc{SUFFIX}")).resolve()
    if "Built-in encoder enabled" not in run(compiler, "--help", cwd=temp):
        return
    project = temp / "assembly includes"
    project.mkdir()
    (project / "razum.toml").write_text(
        'manifest_version = 1\n[project]\nname = "includes"\nversion = "0.1.0"\n[profile.dev]\nkeep_asm = true\n'
        '[[target]]\nname = "program"\nkind = "exe"\nsource = "main.rz"\n'
        '[[target]]\nname = "module-app"\nkind = "exe"\nsource = "module_app.rz"\n'
        '[[target]]\nname = "unrelated"\nkind = "exe"\nsource = "other.rz"\n',
        encoding="ascii",
    )
    (project / "other.rz").write_text("int main() { return 0; }\n", encoding="ascii")
    (project / "main.rz").write_text(
        'int main() {\n    asm {\n'
        '        %ifdef MISSING_FEATURE MISSING_ALTERNATE\n'
        '        call rz@unsupported_inactive_entry\n'
        '        %include "inactive.inc"\n'
        '        %elifndef MISSING_ALTERNATE MISSING_FEATURE\n'
        '        %include "asm parts/outer.inc"\n'
        '        %include "asm parts/outer.inc"\n'
        '        %else\n'
        '        mov eax, 255\n'
        '        %endif\n'
        '    }\n}\n',
        encoding="ascii",
    )
    folder = project / "asm parts"
    folder.mkdir()
    outer = folder / "outer.inc"
    outer.write_bytes(b'%ifndef DISABLED_GUARD OUTER_GUARD\r\n%define OUTER_GUARD\r\n%include \'values.inc\'\r\n'
                      b'%if SUM(2, 3) == 5 && SUM(1) == 1\r\nmov RESULT_REGISTER, SUM(SCALE(RETURN_ALIAS), 1)\r\n%endif\r\n%endif')
    values = project / "values.inc"
    value_macros = (
        "%define RESULT_REGISTER eax\n"
        "%define RETURN_ALIAS (RETURN_VALUE + 1)\n"
        "%define SUM(a, b) ((a) + (b))\n"
        "%define SUM(a) (a)\n"
        "%define SCALE(value) ((value) * 2)\n"
        "; iat@not_an_import and rz@not_a_library_label\n"
    )
    values.write_text("%define RETURN_VALUE 12\n" + value_macros, encoding="ascii")
    (project / "module_app.rz").write_text("import module; int main() { return from_assembly(); }\n", encoding="ascii")
    assembly = project / "module" / "assembly"
    assembly.mkdir(parents=True)
    (assembly.parent / "bridge.rz").write_text("int from_assembly() { asm {\n call rz@include_entry\n } }\n", encoding="ascii")
    (assembly / "entry.asm").write_text(
        'rz@include_entry:\n %push MODULE_CONTEXT\n %include "asm parts/entry.inc"\n ret\n', encoding="ascii",
    )
    (assembly / "value.asm").write_text(
        'rz@include_value:\n %ifnctx module_context\n call rz@unsupported_context_entry\n %endif\n'
        ' jmp %$apply\n mov eax, 255\n%$apply:\n %include "asm parts/module-guard.inc"\n'
        ' MODULE_APPLY eax, MODULE_BIAS, 9\n %pop module_context\n ret\n', encoding="ascii",
    )
    (folder / "module-guard.inc").write_text(
        '%ifndef UNUSED_MODULE_GUARD MODULE_GUARD\n%define MODULE_GUARD\n%define MODULE_ADD(reg, x, y) add reg, ((x) + (y))\n'
        '%macro MODULE_APPLY 3\n%if %3 != 9\n call rz@unsupported_macro_entry\n%else\n'
        ' jmp %%body\n mov %1, 255\n%%body:\n MODULE_ADD(%1, %2, %3)\n%endif\n%endmacro\n'
        'add eax, 100\n%endif\n', encoding="ascii",
    )
    (folder / "entry.inc").write_text(
        '%define ENTRY_CHOICE\n%ifdef UNUSED_ENTRY_CHOICE ENTRY_CHOICE\n%include "module-value.inc"\n%elifdef ENTRY_CHOICE\n'
        'call rz@unsupported_inactive_module_entry\n%endif\n%undef ENTRY_CHOICE\n'
        '%if 1\n%define MODULE_BIAS 8\n%endif\njmp .done\nmov eax, 255\n.done:\n', encoding="ascii",
    )
    module_value = project / "module-value.inc"
    module_value.write_text('xor eax, eax\n%include "asm parts/module-guard.inc"\ncall rz@include_value\nadd eax, 4\n', encoding="ascii")
    target = project / "build" / PLATFORM / "dev" / f"program{SUFFIX}"
    module_target = target.with_name(f"module-app{SUFFIX}")
    strict = {**os.environ, "RZC": str(compiler), "RZ_NASM": str(project / "missing-nasm"), "PATH": ""}
    args = (DRIVER, "build", "--offline")
    initial = run(*args, cwd=project, env=strict)
    assert all(f"Compiling {target}" in initial for target in ("program", "module-app", "unrelated"))
    assert '%include "asm parts/outer.inc"' in target.with_suffix(".asm").read_text(encoding="ascii")
    assert subprocess.run([target], cwd=project, env=strict, timeout=10).returncode == 27
    assert subprocess.run([module_target], cwd=project, env=strict, timeout=10).returncode == 121
    assert "Up to date" in run(*args, cwd=project, env=strict)
    assert "Up to date" in run(*args, cwd=folder, env=strict)
    (project / "inactive.inc").write_text("mov eax, 255\n", encoding="ascii")
    assert "Up to date" in run(*args, cwd=project, env=strict)

    baseline = project / f"legacy{SUFFIX}"
    assemble_legacy([compiler, "main.rz", "-o", baseline], cwd=project)
    assert '%include "asm parts/outer.inc"' in baseline.with_suffix(".asm").read_text(encoding="ascii")
    assert subprocess.run([baseline], cwd=project, timeout=10).returncode == 27
    assemble_legacy([compiler, "module_app.rz", "-o", baseline], cwd=project)
    assert '%include "asm parts/entry.inc"' in baseline.with_suffix(".asm").read_text(encoding="ascii")
    assert subprocess.run([baseline], cwd=project, timeout=10).returncode == 121
    saved = values.read_bytes()
    run(compiler, "main.rz", "-o", values, cwd=project, env=strict, error="overwrite an assembly include")
    assert values.read_bytes() == saved

    values.write_text("%define RETURN_VALUE 25\n" + value_macros, encoding="ascii")
    rebuilt = run(*args, cwd=project / "asm parts", env=strict)
    assert "Compiling program" in rebuilt and "Compiling module-app" not in rebuilt and "Compiling unrelated" not in rebuilt
    assert subprocess.run([target], cwd=project, env=strict, timeout=10).returncode == 53
    module_value.write_text('xor eax, eax\n%include "asm parts/module-guard.inc"\ncall rz@include_value\nadd eax, 9\n', encoding="ascii")
    rebuilt = run(*args, cwd=project, env=strict)
    assert "Compiling module-app" in rebuilt and "Compiling program" not in rebuilt and "Compiling unrelated" not in rebuilt
    assert subprocess.run([module_target], cwd=project, env=strict, timeout=10).returncode == 126
    previous = target.read_bytes()
    main = project / "main.rz"
    main.write_text(main.read_text(encoding="ascii").replace("call rz@unsupported_inactive_entry", "nop"), encoding="ascii")
    values.write_text('%include "values.inc"\n', encoding="ascii")
    run(*args, cwd=project, env=strict, error="Rasm cannot encode")
    assert target.read_bytes() == previous
    values.unlink()
    run(*args, cwd=project, env=strict, error="Rasm cannot encode")
    assert target.read_bytes() == previous
    print("ok   assembly includes, guards and parameterized macros match NASM, invalidate only dependent targets and preserve old outputs")


def assembler_fingerprint(temp):
    compiler = Path(os.environ.get("RZC") or DRIVER.with_name(f"rzc{SUFFIX}")).resolve()
    if "Built-in encoder enabled" not in run(compiler, "--help", cwd=temp):
        return
    project = temp / "assembler fingerprint"
    project.mkdir()
    (project / "razum.toml").write_text(
        'manifest_version = 1\n[project]\nname = "fingerprint"\nversion = "0.1.0"\n'
        '[[target]]\nname = "native"\nkind = "exe"\nsource = "native.rz"\n'
        '[[target]]\nname = "shared"\nkind = "shared"\nsource = "shared.rz"\n',
        encoding="ascii",
    )
    (project / "native.rz").write_text("int main() { return 31; }\n", encoding="ascii")
    (project / "shared.rz").write_text("export int answer() { return 27; }\n", encoding="ascii")
    original = {**os.environ, "RZC": str(compiler), "RZ_NASM": str(project / "missing-nasm")}
    args = (DRIVER, "build", "--offline")
    run(*args, cwd=project, env=original)
    assert "Up to date" in run(*args, cwd=project, env=original)

    changed = {**original, "RZ_NASM": str(project / "another-missing-nasm")}
    status = run(*args, cwd=project, env=changed)
    assert "Up to date" in status and "Compiling " not in status, status
    print("ok   external assembler settings leave the Rasm build cache valid")


def package_updates(temp, env, revision, replacement):
    project = temp / "updates"
    project.mkdir()
    manifest = project / "razum.toml"
    lock = project / "razum.lock"
    header = b'\xef\xbb\xbfdependencies = {} # keep this\r\nmanifest_version = 1\r\n[project]\r\nname = "updates"\r\n'
    manifest.write_bytes(header)
    assert "Added csv@v0.10.0" in run(DRIVER, "add", "test-owner/razum-csv", cwd=project, env=env)
    assert revision in lock.read_text(encoding="utf-8")
    run(DRIVER, "add", "test-owner/razum-csv", cwd=project, env=env, error="use rz update csv")
    literal = b"'''\r\nv0.10.0'''"
    source = manifest.read_bytes().replace(b'"v0.10.0"', literal)
    manifest.write_bytes(source)
    assert header[header.index(b'} #'):] in source
    assert "v0.10.0 -> v0.2.0" in run(DRIVER, "update", "csv@v0.2.0", cwd=project, env=env)
    assert replacement in lock.read_text(encoding="utf-8")
    assert manifest.read_bytes() == source.replace(literal, b'"v0.2.0"')
    assert "v0.2.0 -> v0.10.0" in run(DRIVER, "update", "csv", cwd=project, env=env)
    assert revision in lock.read_text(encoding="utf-8")
    original = (manifest.read_bytes(), lock.read_bytes())
    assert "pinned to v0.10.0" in run(DRIVER, "update", "csv", cwd=project, env=env)
    run(DRIVER, "update", "csv@v99.0.0", cwd=project, env=env, error="exited with status")
    assert (manifest.read_bytes(), lock.read_bytes()) == original
    print("ok   latest stable tags, exact upgrades, inline manifests and failed update rollback")


with tempfile.TemporaryDirectory(prefix="razum-project-tests-") as folder:
    project_builds(Path(folder))
    manifest_reader(Path(folder))
    assemblerless_build(Path(folder))
    assembly_include_builds(Path(folder))
    assembler_fingerprint(Path(folder))
    per_target_builds(Path(folder))
    package_builds(Path(folder))
