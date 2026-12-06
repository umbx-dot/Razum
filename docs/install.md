# Install Razum

Use the released installer to get the compiler (`rzc`) and project driver (`rz`) on x86-64 Windows or Linux. Download the installer and `SHA256SUMS` from the same [release](https://github.com/umbx-dot/Razum/releases).

## Windows

Razum supports Windows 10 and 11 on x86-64. Download `razum-setup.exe` and compare its SHA-256 hash with the entry in `SHA256SUMS`.

```powershell
Get-FileHash .\razum-setup.exe -Algorithm SHA256
.\razum-setup.exe
```

The setup window shows the per-user destination and offers separate checkboxes for PATH, the `.rz` file type, CMake registration and the VS Code extension. The compiler and project driver install under `%LOCALAPPDATA%\Programs\razum\bin`. Choose **Add Razum to the user PATH** to run them by name. Open a new PowerShell terminal and run `rzc --help` and `rz --help`.

Quiet mode also accepts `--no-path`, `--no-file-association` and `--no-cmake`. For a quiet install without the editor extension, run `.\razum-setup.exe --quiet --no-vscode | Out-Host`. To remove the installation, use **Settings → Apps → Installed apps**, or run `.\razum-setup.exe --uninstall --quiet | Out-Host`.

Run Windows setup again to update an existing per-user installation. Close running Razum tools before running setup. To check the installed version, run `rzc -v` and `rz -v`.

## Linux

The Razum Linux package runs on x86-64 with glibc 2.35 or later. This command downloads the release installer, checks its SHA-256 hash against the release manifest, and installs it for the current user without root. Run it again with the same prefix to install the latest release over the existing installation. Use `RAZUM_INSTALL_VERSION=v0.3.2 sh` after the pipe to select a release tag.

```sh
curl -fsSL https://raw.githubusercontent.com/umbx-dot/Razum/main/installer/linux/install.sh | sh
```

The one-liner skips the VS Code extension. For a manual or interactive installation, download the shell installer and checksum from the release.

```sh
sha256sum --ignore-missing --check SHA256SUMS
bash razum-setup.sh
```

The default executable directory is `~/.local/bin`. Open a new login shell or add that directory to your current PATH, then run `rzc --help` and `rz --help`.

Use `--prefix DIRECTORY` to choose a different install root, `--quiet` for noninteractive installation and `--no-vscode` to skip the editor extension. Run `bash razum-setup.sh --uninstall` to remove a default installation. Pass the same prefix to uninstall a custom installation. With the curl command, replace `| sh` with `| sh -s -- --uninstall`.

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
