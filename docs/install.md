# Install Razum

Razum runs on x86-64 Windows 10 and 11 and x86-64 Linux. The installers include the compiler (`rzc`) and project builder (`rz`). [Download the latest release](https://github.com/umbx-dot/Razum/releases/latest)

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

For the Linux ARM64 preview, run `./build.sh --installer` from source and launch `build/razum-setup.sh`. The ARM64 packaging workflow names its glibc and musl assets `razum-setup-linux-arm64.sh` and `razum-setup-musl-arm64.sh`. [Build from source](development.md#build-from-source)

```sh
curl -fsSL https://raw.githubusercontent.com/umbx-dot/Razum/main/installer/linux/install.sh | sh
```

Run it again to upgrade. To install a specific release, pass its tag as `RAZUM_INSTALL_VERSION` to `sh`. To uninstall, use `| sh -s -- --uninstall`. Tags through v0.3.3 contain only the glibc Linux package. See [building from source](development.md#build-from-source) for Alpine build commands.

For an interactive install or to add the VS Code extension, download the installer for your system and `SHA256SUMS`. On Alpine, use `razum-setup-musl.sh` in the command below.

```sh
grep '  razum-setup.sh$' SHA256SUMS | sha256sum -c
sh razum-setup.sh
```

Use `--prefix DIRECTORY` to install elsewhere. Use the same prefix when uninstalling.

## Verify the installation

Open a new terminal and run:

```sh
rzc --version
rz --version
```

[Run your first program](tutorial.md#print-a-line) · [Build from source](development.md#build-from-source)
