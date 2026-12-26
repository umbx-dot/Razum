# Install Razum

Razum `0.4.0` runs on x86-64 Windows 10 and 11 and on x86-64, ARM64 and RISC-V64 Linux, and cross-compiles to all 30 targets with zero external tools. The installers include the compiler (`rzc`) and project builder (`rz`). [Live docs & playground](https://razum-beta.vercel.app) · [Download v0.4.0](https://github.com/umbx-dot/Razum/releases/tag/v0.4.0) · [Latest release](https://github.com/umbx-dot/Razum/releases/latest)

## Windows

Download `razum-setup.exe` and `SHA256SUMS` from the same release. Compare the hash before starting setup.

```powershell
Get-FileHash .\razum-setup.exe -Algorithm SHA256
.\razum-setup.exe
```

Select the PATH, file association, CMake, and VS Code options you want. Setup installs per user under `%LOCALAPPDATA%\Programs\razum`. Open a new PowerShell window when it finishes.

Run setup again to upgrade. Use **Settings → Apps → Installed apps** to remove it. For scripting, setup accepts `--quiet`, `--no-path`, `--no-file-association`, `--no-cmake`, `--no-vscode`, and `--uninstall`.

## Linux

The installer selects the package for your CPU and C library and checks its release checksum. It installs the tools under `~/.local/bin`.

| System | Installer |
|---|---|
| x86-64 Linux with glibc 2.35 or later | `razum-setup.sh` |
| x86-64 Alpine Linux 3.25 with musl | `razum-setup-musl.sh` |
| ARM64 Linux with glibc (built on Ubuntu 24.04) | `razum-setup-linux-arm64.sh` |
| ARM64 Alpine Linux 3.25 with musl | `razum-setup-musl-arm64.sh` |
| RISC-V64 Linux with glibc (built on Debian 13) | `razum-setup-linux-riscv64.sh` |
| RISC-V64 Alpine Linux 3.25 with musl | `razum-setup-musl-riscv64.sh` |

ARM64 installers are available from v0.3.5 and RISC-V64 installers from v0.3.6. To build an installer from source, run `./build.sh --installer` and launch `build/razum-setup.sh`. [Build from source](development.md#build-from-source)

```sh
curl -fsSL https://raw.githubusercontent.com/umbx-dot/Razum/main/installer/linux/install.sh | sh
```

Run it again to upgrade. To install `v0.4.0` explicitly, pass `RAZUM_INSTALL_VERSION=v0.4.0` to `sh`. To uninstall, use `| sh -s -- --uninstall`. Tags through v0.3.3 contain only the glibc Linux package. See [building from source](development.md#build-from-source) for Alpine build commands.

For an interactive install or to add the VS Code extension on x86-64 or ARM64, download the installer for your system and `SHA256SUMS`. Set `installer` to the filename in the table for your system.

```sh
installer=razum-setup.sh
grep -F "  $installer" SHA256SUMS | sha256sum -c
sh "$installer"
```

Use `--prefix DIRECTORY` to install elsewhere. Use the same prefix when uninstalling.

## Verify the installation

Open a new terminal and run:

```sh
rzc --version
rz --version
```

[Run your first program](tutorial.md#print-a-line) · [Build from source](development.md#build-from-source)
