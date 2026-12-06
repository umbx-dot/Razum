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

The Linux package requires glibc 2.35 or later. This checks the release checksum and installs the tools under `~/.local/bin`.

```sh
curl -fsSL https://raw.githubusercontent.com/umbx-dot/Razum/main/installer/linux/install.sh | sh
```

Run it again to upgrade. To install a specific release, replace `| sh` with `| RAZUM_INSTALL_VERSION=v0.3.3 sh`. To uninstall, use `| sh -s -- --uninstall`.

For an interactive install or to add the VS Code extension, download `razum-setup.sh` and `SHA256SUMS`.

```sh
sha256sum --ignore-missing --check SHA256SUMS
bash razum-setup.sh
```

Use `--prefix DIRECTORY` to install elsewhere. Use the same prefix when uninstalling.

## Verify the installation

Open a new terminal and run:

```sh
rzc --version
rz --version
```

[Run your first program](tutorial.md#print-a-line) · [Build from source](development.md#build-from-source)
