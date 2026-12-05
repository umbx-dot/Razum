# Install Razum

Use the released installer to get the compiler (`rzc`) and project driver (`rz`) on x86-64 Windows or Linux. Download the installer and `SHA256SUMS` from the same [release](https://github.com/umbx-dot/Razum/releases). The v0.2.0 installers predate Rasm and checked memory. [Build from source](#build-from-source) to use the current features.

## Windows

Razum 0.2.0 supports Windows 10 and 11 on x86-64. Download `razum-setup.exe` and compare its SHA-256 hash with the entry in `SHA256SUMS`.

```powershell
Get-FileHash .\razum-setup.exe -Algorithm SHA256
.\razum-setup.exe
```

The installer adds `%LOCALAPPDATA%\Programs\razum\bin` to your user PATH. It offers to install the VS Code extension if VS Code is present. Open a new PowerShell terminal and run `rzc --help` and `rz --help`.

For a quiet install without the editor extension, run `.\razum-setup.exe --quiet --no-vscode | Out-Host`. To remove the installation, use **Settings → Apps → Installed apps**, or run `.\razum-setup.exe --uninstall --quiet | Out-Host`.

## Linux

The Razum 0.2.0 Linux release runs on x86-64 with glibc 2.34 or later.

```sh
sha256sum --ignore-missing --check SHA256SUMS
bash razum-setup.sh
```

The default executable directory is `~/.local/bin`. Open a new login shell or add that directory to your current PATH, then run `rzc --help` and `rz --help`.

Use `--prefix DIRECTORY` to choose a different install root, `--quiet` for noninteractive installation and `--no-vscode` to skip the editor extension. Run `bash razum-setup.sh --uninstall` to remove a default installation. Pass the same prefix to uninstall a custom installation.

## Verify the installation

Save the following as `hello.rz`.

```rz
import stdio;

int main() {
    print("Hello from Razum");
    return 0;
}
```

Run `rzc hello.rz --run`. The program prints `Hello from Razum`. The executable is `hello.exe` on Windows and `hello` on Linux. For diagnostics and output options, see the [command-line reference](command-line.md).

## Build from source

Use a C17 compiler and CMake 3.20 or later. A fresh x86-64 build bootstraps offline from the checked-in encoder object without NASM. To use an existing encoder-enabled compiler as the seed, set `RZ_SEED` and its expected checksum in `RZ_SEED_SHA256`. On Windows, put Ninja and either MSVC or the MSYS2 UCRT64 GCC toolchain on PATH. Linux can use Ninja or Make with GCC or Clang. Other programs are needed for particular [test suites](platforms.md#tests-per-platform) or [native projects](projects.md#c-and-c-builds). See the [encoder bootstrap details](codegen.md#built-in-x86-64-backend).

From the repository root on Linux:

```sh
./build.sh
./build/rzc examples/hello.rz --run
```

From a developer PowerShell terminal on Windows:

```powershell
.\build.ps1
.\build\rzc.exe examples\hello.rz --run
```

Both scripts write to `build/` by default. To select another build directory, set `RZ_BUILD` before invoking the script. See the [platform guide](platforms.md) for which programs, libraries and runtime dependencies are supported on each system.

Installers built from this checkout include Rasm in `rzc`.
