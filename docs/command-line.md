# Command-line reference

Use `rzc` to compile a source file and `rz` to build a project with a [manifest](projects.md). Commands and examples apply to Windows and Linux unless a platform is named.

## Compiler invocation

```text
rzc [options] FILE.rz
rzc --source PATH
rzc --help
rzc -v
rz -v
```

`rzc` accepts one source file per invocation. Use [imports](language.md#modules-and-import) to bring in other source files. By default the compiler writes an executable for its host platform next to the source. The output has an `.exe` suffix on Windows and no suffix on Linux. Use `-o PATH` to override it.

| Option | Effect |
|---|---|
| `-o PATH` | Choose the output path. For modes that write sidecar files, the compiler derives their names from this path. |
| `-I DIRECTORY` | Add an import directory after the importing file's local search and the main file's directory. Repeat the option to add multiple directories. |
| `--target PLATFORM` | Choose `linux-x64`, `windows-x64`, `linux-arm64`, `linux-riscv64`, or any of the 15 32-bit Linux targets (`linux-i486`..`linux-arc700`; see [platforms](platforms.md#32-bit-linux-targets)). `linux` and `windows` are x86-64 aliases. |
| `-O` | Optimize for portable x86-64. |
| `-march=znver3` | Enable optimization and permit Zen 3 instructions. Use `-O` for portable binaries. [Optimizer details](optimizer.md) |
| `--run` | Run the generated executable on the host. The target OS and CPU must both match. |
| `--check` | Check the source and its imports without writing output. |
| `--stdin` | Read the source from standard input. `FILE.rz` still determines its name for diagnostics, output naming and import resolution. |
| `-S` | Write assembly without assembling or running. `-o PATH` names the assembly directly when it ends in `.asm`. |
| `--asm` | Keep the assembly listing alongside the compiled output using the normal encoder selection. |
| `--gui` / `--console` | Select the Windows executable subsystem, overriding a `program` declaration. |
| `--dll` | Build a Windows DLL and generate a `.def` file and C ABI header. [DLL reference](language.md#making-a-dll) |
| `--shared` | Build a shared library on the host and generate a C ABI header. Windows produces a DLL and `.def`. Linux produces an `.so`. |
| `--object` | Build a Windows COFF `.obj` or Linux ELF `.o` and generate a C ABI header. The source must export a native symbol. |
| `--symbols` | Print declaration information in tab-separated fields for editors. [Symbol format](language.md#errors) |
| `--source PATH` | Print an embedded library source file. The path starts with `<rzc>/libraries/`. Quote it to protect shell metacharacters. |
| `-h`, `--help` | Print usage. |
| `-v`, `-version`, `--version` | Print the installed tool version. All three forms work with both `rzc` and `rz`. |

`--run` requires an executable. Object and shared-library modes cannot be combined with `--gui` or `--console`. See [native ABI details](projects.md#native-abi) before linking Razum with another toolchain.

## Common compiler commands

```text
rzc hello.rz --run
rzc main.rz -I modules -O -o application
rzc main.rz -S -o listing.asm
rzc main.rz --check
rzc api.rz --shared
rzc --source "<rzc>/libraries/stdio/output/print_long.rz"
```

Rasm writes native executables, objects, and shared libraries. See [platforms](platforms.md#linux-arm64) for the ARM64 output modes.

## Diagnostics and exit status

| Status | Meaning |
|---|---|
| `0` | Compilation or the requested check succeeded. |
| `1` | The compiler reported a source error. Diagnostics use `file:line:column: error: message`. |
| `2` | Invocation or build failure, such as an invalid flag, unreadable source or unavailable build tool. |

With `--run`, a successful build returns the program's exit status. Use `$?` in Bash or `$LASTEXITCODE` in PowerShell. A compiler failure still reports diagnostics and returns its own status.

## Project commands

By default `rz` uses the nearest `razum.toml` above the current directory. Every project command accepts `--manifest FILE` to select one explicitly.

| Command | Effect |
|---|---|
| `rz build` | Build the enabled targets for the host. Select a target with `--target NAME` and a profile with `--profile NAME`. Use `--jobs N` to select the maximum number of concurrent Razum compiler processes. The default profile is `dev`. |
| `rz fetch` | Resolve and download source dependencies without compiling targets. Use `--locked` to keep the recorded commits. |
| `rz add OWNER/REPO[@TAG]` | Add a GitHub source package. Omit the tag to select the newest stable version. |
| `rz update ALIAS[@TAG]` | Update a direct dependency by its manifest alias. Omit the tag to select the newest eligible stable version. |
| `rz compiler-args` | Print package import arguments, one argument per line. With `--target NAME`, include the target's compiler settings and import directories. Accepts `--profile NAME`. |
| `rz --help` | Print usage. |

`build`, `fetch` and `compiler-args` accept `--locked` or `--offline`. Locked mode can download pinned sources but does not change the lock. Offline mode also disallows downloading and requires the pinned sources to be in the local cache. See the [package workflow](projects.md#install-a-source-package) for setup and recovery commands.

## Environment variables

| Variable | Used by | Effect |
|---|---|---|
| `RZ_CACHE` | `rz` | Set the source package cache directory. |
| `RZ_BUILD` | Repository build and test scripts | Set the toolchain's own build directory. Project builds use the paths described in the [manifest guide](projects.md#build-a-project). |
