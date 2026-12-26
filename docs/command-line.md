# Command-line reference

Use `rzc` to compile a source file and `rz` to scaffold and build projects with a [manifest](projects.md). Commands and examples apply to Windows and Linux unless a platform is named. Interactive docs and browser playground: [razum-beta.vercel.app](https://razum-beta.vercel.app).

## Compiler invocation

```text
rzc [options] FILE.rz
rzc --fmt [-w] FILE.rz
rzc --migrate-v4 FILE.rz [-o OUT.rz]
rzc --targets
rzc --source PATH
rzc --help
rzc -v
rz -v
```

`rzc` accepts one source file per invocation. Use [`import ( ... )`](language.md#modules-and-imports) to bring in standard libraries or local modules. By default the compiler writes an executable for its host platform next to the source (`.exe` on Windows, no suffix on Linux). Use `-o PATH` to override it.

| Option | Effect |
|---|---|
| `-o PATH` | Choose the output path. For modes that write sidecar files, the compiler derives their names from this path. |
| `-I DIRECTORY` | Add an import directory after the importing file's local search and the main file's directory. Repeat to add multiple directories. |
| `--target PLATFORM` | Choose any of the 30 supported targets (run `rzc --targets` to list all; see [platforms](platforms.md)). `linux` and `windows` are x86-64 aliases. |
| `-O` | Optimize for portable output on the selected target. |
| `-march=znver3` | Enable optimization and permit Zen 3 instructions (`AVX2`, `FMA`, `BMI2`, `VAES`). Use `-O` for portable binaries. [Optimizer details](optimizer.md) |
| `--run` | Compile and immediately run the executable on the host. Target OS and CPU must match the host. |
| `--check` | Parse and type-check the source and its imports without writing output. |
| `--stdin` | Read the source from standard input. `FILE.rz` still sets the name for diagnostics, output naming, and relative imports. |
| `-S` | Write assembly without assembling or running. `-o PATH` names the assembly directly when it ends in `.asm`. |
| `--asm` | Keep the assembly listing alongside the compiled output. |
| `--gui` / `--console` | Select the Windows executable subsystem, overriding a `program` declaration. |
| `--dll` | Build a Windows DLL and generate a `.def` file and C ABI header. [DLL reference](language.md#making-a-dll) |
| `--shared` | Build a shared library on the selected target (`DLL` + `.def` on Windows, `.so` on Linux) and generate a C ABI header. |
| `--object` | Build a relocatable object (`COFF .obj` on Windows, `ELF .o` on Linux) and generate a C ABI header. The source must export a symbol. |
| `--symbols` | Print declaration information in tab-separated fields for editors. |
| `--source PATH` | Print an embedded library source file (starts with `<rzc>/libraries/`). |
| `--targets` / `targets` | List all 30 supported target architectures (alias: `--show-targets`). |
| `--fmt` / `fmt` | Format a Razum `0.4` source file cleanly (preserving comments and `asm` blocks). Prints to stdout by default, or writes in place with `-w` / `-o PATH`. |
| `--migrate-v4` / `--convert-tov4` | Rewrite a Razum `0.3` source file into Razum `0.4` syntax (to stdout or `-o OUT.rz`). Idempotent on already-`0.4` files. |
| `-h`, `--help` | Print usage. |
| `-v`, `-version`, `--version` | Print the installed tool version (`rzc` and `rz`). |

`--run` requires an executable. Object and shared-library modes cannot be combined with `--gui` or `--console`. See [native ABI details](projects.md#native-abi) before linking Razum with C or C++.

## Common compiler commands

```sh
rzc hello.rz --run
rzc main.rz -I modules -O -o application
rzc main.rz --target windows-x64 -O -o app.exe
rzc main.rz --target linux-arm64 -O -o app-arm64
rzc main.rz -S -o listing.asm
rzc main.rz --check
rzc api.rz --shared
rzc --source "<rzc>/libraries/net/go_api.rz"
```

## Diagnostics and exit status

| Status | Meaning |
|---|---|
| `0` | Compilation or check succeeded. |
| `1` | Source error. Line 1 is always `file:line:column: error: message` (including inline "did you mean '...'?" and missing-import suggestions). When `stderr` is a terminal (or `RZ_DIAGNOSTICS=rich`), `rzc` also prints a colored source snippet with a line-number gutter and `^~~~` caret underline. |
| `2` | Invocation or build failure (invalid flag, unreadable file, etc.). |

With `--run`, a successful build returns the program's exit status.

## Project commands (`rz`)

By default `rz` searches upward from the current directory for `razum.toml`. Every command accepts `--manifest FILE`.

| Command | Effect |
|---|---|
| `rz init [NAME] [--lib]` | Scaffold a new project (`razum.toml`, `src/main.rz` or `src/lib.rz`, and `.gitignore`). |
| `rz fmt [PATH] [--check]` | Format all `.rz` files in a project or a single file (skipping `build/` and `.git/`). With `--check`, exits `1` if any file needs formatting without modifying files. |
| `rz --convert-tov4 [PATH] [--dry-run]` | Convert an entire Razum `0.3` project (or single file) to Razum `0.4` in place (aliases: `rz migrate`, `rz convert-v4`, `rz --migrate-v4`). Skips `build/` and `.git/`, and leaves already-`0.4` files untouched. |
| `rz targets` | List all 30 supported target architectures and platform group aliases. |
| `rz build` | Build enabled targets in parallel. Options: `--target NAME`, `--profile NAME` (`dev`/`release`), `--platform SPEC` (single target, comma-separated list, or group alias `all`, `64bit`, `linux-all`, `linux32`, `windows-all`, `android-all`), `--jobs N` (auto-detects host CPU threads by default, up to `1024`). |
| `rz fetch` | Resolve and download GitHub source dependencies without compiling. Use `--locked` to keep recorded commits. |
| `rz add OWNER/REPO[@TAG]` | Add a GitHub source package. |
| `rz update ALIAS[@TAG]` | Update a direct dependency by manifest alias. |
| `rz compiler-args` | Print package import arguments and target compiler flags (used by editor integrations). |
| `rz --help` | Print usage. |

`build`, `fetch`, and `compiler-args` accept `--locked` and `--offline`.

## Environment variables

| Variable | Used by | Effect |
|---|---|---|
| `RZ_DIAGNOSTICS` | `rzc` | `rich` forces source snippets + ANSI color even on pipes; `plain` forces single-line output even on TTYs. |
| `NO_COLOR` | `rzc` | Disables ANSI colors in terminal diagnostics while keeping source snippets. |
| `RZ_CACHE` | `rz` | Override the source package cache directory. |
| `RZ_BUILD` | Repo scripts | Override the toolchain build directory. |
