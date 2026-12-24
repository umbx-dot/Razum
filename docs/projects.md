# Projects and packages

Use `rz` to build a project from `razum.toml`. Use `rzc` to compile one file.

## Build a project

Save the [first program](tutorial.md#print-a-line) as `hello.rz`. Put this manifest beside it.

```toml
manifest_version = 1

[project]
name = "hello"

[[target]]
name = "hello"
kind = "exe"
source = "hello.rz"
```

```sh
rz build
rz build --profile release
```

The first command puts the executable in `build/linux-x64/dev/` or `build/windows-x64/dev/`. The release command uses the `release` folder and enables optimization. Use `rz build --target hello` when the manifest defines other targets.

### Cross-compilation

Use `rz build --platform windows-x64`, `rz build --platform linux-x64`, or `rz build --platform linux-arm64`. The driver selects output suffixes and keeps build state in a separate directory for each OS and CPU. Linux ARM64 supports executables, objects, and shared libraries. A manifest entry with `platforms = ["linux"]` applies to Linux targets. Use `--manifest PATH` to select a manifest outside the current project. [Linux ARM64](platforms.md#linux-arm64)

Use `rz build --platform linux-riscv64` to target RISC-V Linux, or any of the 15 32-bit Linux targets (`linux-i486`..`linux-arc700`, supporting executables, objects, and shared libraries). Each target keeps its output and build cache in `build/<platform>/`. [Linux RISC-V64](platforms.md#linux-risc-v64) · [32-bit Linux targets](platforms.md#32-bit-linux-targets)

### Incremental builds

`rz` reuses up-to-date outputs. It tracks imported files, project settings, locked dependencies, and the compiler. If a target fails, its previous output stays available. [Project build measurements](benchmarks.md#parallel-project-compilation)

### Manifest fields

`rz` reads `razum.toml` and `razum.lock` with its built-in Razum parser. It accepts strings, booleans, signed 64-bit integers, arrays, regular and inline tables, and arrays of tables. It accepts quoted and dotted keys, multiline strings, comments, and UTF-8 files with LF or CRLF line endings and an optional BOM. Floating-point values and date/time literals are outside the project format. Use a quoted string for either when writing metadata such as `project.version`. [TOML syntax](https://toml.io/en/v1.1.0)

| Table or field | Purpose |
|---|---|
| `manifest_version = 1` | Selects the manifest format. |
| `[project]` | Requires `name`. Accepts a `version` string. |
| `[profile.dev]`, `[profile.release]` | Select compiler settings. `dev` is the default. Release starts with optimization enabled. Add a table for each custom profile. |
| `optimize`, `keep_asm`, `cpu` | Map to `-O`, `--asm` and `-march=znver3`. The portable CPU is the default. Zen 3 requires optimization to be enabled in the profile or target. |
| `[[target]]` | Define `name`, `kind`, and `source`. Options on the target override the profile. |
| `kind = "exe"` | Build a native executable. On Windows, `subsystem = "console"` or `"gui"` can override the source. |
| `kind = "dll"` | Build a Windows-only DLL, its C ABI header and a module definition file. |
| `kind = "shared"` | Build a DLL on Windows or an `.so` on Linux, with a C ABI header. Pure Razum targets use Rasm. |
| `kind = "object"` | Build a COFF `.obj` on Windows or an ELF `.o` on Linux, with a C ABI header. |
| `platforms` | Select `"windows"`, `"linux"`, or both where supported. A build of all targets skips excluded targets. A direct request for one reports an error. |
| `depends_on` | List local target names that must build first. An executable uses an `extern` declaration to call a DLL at run time. |
| `import_dirs` | Additional project-relative `-I` directories. |
| `[dependencies]` | Source package aliases with `git` and `tag` fields. |

The build tools use `build/` for outputs and state. Keep project sources and import roots outside that folder. Names and settings are validated, so typos and dependency cycles fail before compilation.

For pure Razum targets, `rz` checks the manifest, locked dependencies, source contents, and the relevant build tools before reusing outputs. A project with native CMake targets lets CMake and its build tool track their own inputs. Unchanged Razum artifacts keep their timestamps when handed to CMake.

## Parallel builds

`rz build` compiles independent stale targets together and starts dependents after the prerequisites have completed. The default is up to eight compiler processes, bounded by the host CPU count. Use `rz build --jobs 1` for one process at a time or `--jobs N` for a different limit from 1 to 64. CMake continues to manage concurrency inside its own native targets.

When `rz` and `rzc` are installed together, a worker can compile up to eight targets and reuse tokens from shared imports. Each target still resolves imports, checks types and produces its own dependency receipt. A custom `RZC` can compile in parallel through the regular compiler command line.

The driver keeps outputs in a staging directory. A failed worker causes the driver to wait for active workers and discard the staged outputs. Previously published programs and input receipts remain available. [Measurements](benchmarks.md#parallel-project-compilation)

## Install a source package

```text
rz add OWNER/REPO
rz update ALIAS
rz fetch --locked
rz build --offline
```

`rz add OWNER/REPO` selects the highest stable tag. A repository name beginning with `razum-` uses the rest of that name as its import alias. Use `rz add OWNER/REPO@TAG` to pin an exact tag. For other Git servers or an absolute local `file:///` repository, write the dependency directly in `razum.toml`.

`rz update ALIAS` moves a direct dependency to the highest newer stable tag. Both commands compare numeric `MAJOR.MINOR.PATCH` tags, with an optional `v` prefix, and skip prereleases. Use `rz update ALIAS@TAG` for an exact upgrade, downgrade, or prerelease. An existing lock pin stays fixed when the requested tag is already selected. A failed resolution leaves the manifest and lockfile as they were.

```toml
[dependencies]
csv = { git = "https://example.org/owner/razum-csv.git", tag = "v0.1.0" }
```

A source package supplies `csv.rz` or `csv/` at its root for the alias `csv`. Its own `razum.toml` may declare further source packages. Resolution checks that all requests for an alias agree on the source and tag. The compiler uses the existing shared import namespace, so package authors should prefix public helper names.

Commit `razum.lock` together with the manifest. The lockfile records the peeled Git commit of each exact tag, including transitive dependencies. `fetch --locked` fills an empty cache from those commits. `build --offline` requires matching pins and cached sources. Package downloads require Git. On Windows, use Git for Windows for `file:///` repositories with drive-letter paths. Set `RZ_CACHE` to override the cache directory. `rzc` reads local source paths and runs without package resolution.

VS Code extension 0.2.3 and later uses the nearest `razum.toml` to resolve cached package imports for live diagnostics, hover and Go to Definition. `rz compiler-args --offline` prints the package import flags for the project. Pass `--target NAME` to include that target's flags and local import directories. Pass `--platform windows` or `--platform linux` to resolve the selected target platform's settings. If you use a custom `RZ_CACHE`, start VS Code with the same cache path as your builds.

Try `rz add umbx-dot/razum-csv` for a CSV field reader or `rz add umbx-dot/razum-discord` for a Discord bot library. [Discord bot guide](discord.md)

## C and C++ builds

CMake projects can pass `MANIFEST razum.toml PROFILE release` to `add_razum_library` and `add_razum_executable`. `MANIFEST_TARGET` selects a different manifest target when the CMake target name differs. The functions use the same compiler flag and package resolution code as `rz` and track imported files. The native build still declares its own link dependencies. [CMake examples](cmake.md)

To build a native artifact from `rz`, declare a target with `kind = "cmake"` and point `source` at the CMake project. The default artifact is the platform's executable for the target name. Set `artifact` to override that path, relative to the CMake build tree. Set `cmake_target` when the CMake target name differs, and `preset` to select a configure preset. `depends_on` lists the input artifacts. CMake receives the path to those inputs through `RAZUM_ARTIFACT_DIR`. The native project controls downloads in its custom commands.

## Build and call a shared library

Save this as `triple.rz`. `export` makes `triple` a native symbol that a C program can call.

```c
export int triple(int value) {
    return value * 3;
}
```

Run `rzc triple.rz --shared`. This produces `triple.so` on Linux or `triple.dll` and `triple.def` on Windows. Both builds generate `triple.h`. Use the generated header to get the correct native declaration.

Save this as `caller.c` in the same directory.

```c
#include <stdio.h>
#include "triple.h"

int main(void) {
    printf("%d\n", triple(7));
    return 0;
}
```

On Linux, link the shared object and keep it beside the finished application. The runpath tells the loader to look in the executable's directory.

```sh
cc -o caller caller.c ./triple.so -Wl,-rpath,'$ORIGIN'
./caller
```

On Windows, use an x64 Developer PowerShell for Visual Studio. The module definition file produces an import library that the linker consumes. Keep `triple.dll` beside `caller.exe` at runtime.

```powershell
lib /DEF:triple.def /MACHINE:X64 /OUT:triple.lib
cl /nologo caller.c triple.lib /Fe:caller.exe
.\caller.exe
```

Both commands should print `21`. For exported data and callback conventions, see [Native ABI](#native-abi). For DLL startup and shutdown callbacks, see [Making a DLL](language.md#making-a-dll).

## Native ABI

`rzc module.rz --object` emits `module.obj` or `module.o` with `module.h`. Objects support exported C ABI functions and globals, local calls and relocated data. Use the generated header for function and callback declarations. Linux x86-64 uses System V, Linux ARM64 uses AAPCS64, and Windows x86-64 uses the Microsoft x64 ABI.

Access exported ELF data with `dlsym` or compile the caller with `-fPIC`. [NASM ELF symbol visibility](https://www.nasm.us/doc/nasm09.html#section-9.10.5)

Supply the entry point in the native host. Windows objects cannot use the PE imports required by libraries such as `stdio`. On Linux, libraries that rely on the standalone entry point or embedded HTTPS image need a standalone executable. Windows DLL hooks and direct `extern` DLL calls remain Windows features. Use a native host to load and call Linux shared libraries. Keep exceptions on their own side of the ABI boundary.
