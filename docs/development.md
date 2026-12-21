# Build and develop Razum

## Build from source

You need a C17 compiler and CMake 3.20 or newer. The build uses Ninja if it is available. The source build can build its own starting compiler using a checked-in Rasm object.

On Linux, build from the repository root:

```sh
./build.sh
build/rzc --version
build/rz --version
```

On Alpine 3.25, install the build dependencies first:

```sh
apk add bash build-base cmake ninja curl-dev zip python3
./build.sh --installer
```

The resulting `build/razum-setup.sh` contains musl tools. It also includes the Alpine VS Code extension on x86-64 and ARM64. See the [installation guide](install.md#linux) for asset names.

On Windows, run this from PowerShell:

```powershell
.\build.ps1
.\build\rzc.exe --version
.\build\rz.exe --version
```

The Linux build supports x86-64, ARM64 and RISC-V64. Add `--installer` on Linux or `-Installer` on Windows to build the installer. Set `RZ_BUILD` to choose another output directory. Set `RZ_SEED` to build with an existing `rzc`, and `RZ_SEED_SHA256` to verify its digest. [Bootstrap details](codegen.md#built-in-x86-64-backend)

## Source directories

| Directory | Contents |
|---|---|
| `compiler/rzc` | Compiler, frontend, and bootstrap |
| `compiler/rz` | Project builder and package commands |
| `compiler/rasm` | x86-64, AArch64 and RISC-V64 assembler and binary writers |
| `libraries` | Bundled standard library and its native helpers |
| `installer`, `editors` | Installers and VS Code extension |
| `docs`, `website` | Reference, interactive lessons, and Playground |

## Verify a change

The private [Razum-dev repository](https://github.com/umbx-dot/Razum-dev) holds the full test suite, examples, and benchmark sources. Contributors with access can check out both repositories side by side and run this from the Razum root:

```sh
bash ../razum-dev/check.sh .
```

Use Git Bash for this command on Windows. The script runs the native build and suite in a temporary tree. NASM is used for reference comparisons. The public workflow checks that the installed toolchain can build and run a program.

Seeded builds use Razum for name lookup, type resolution, struct layout, and compatibility checks. The C recovery compiler keeps independent implementations of these rules. The suite compares both compilers on valid and invalid programs, including nested records, arrays, function types, and checked borrows.

## Run the website

From this checkout, start the site with `./website/start.sh` on Linux or `.\website\start.ps1` on Windows. The launcher rebuilds `rzc` before using it. Open the address printed by the server.
