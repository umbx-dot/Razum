param(
    [switch]$Test,
    [switch]$Installer,
    [switch]$Install,
    [switch]$Help
)

$ErrorActionPreference = 'Stop'

if ($Help) {
    @'
Usage: .\build.ps1 [-Test] [-Installer] [-Install]

Builds rzc.exe into .\build (or $env:RZ_BUILD) with CMake.

  -Test        run the test suite from the adjacent Razum-dev checkout (Git Bash)
  -Installer   also build build\installer\razum-setup.exe
  -Install     build the installer and install razum for this user (no administrator rights)

Needs a C17 compiler (GCC from MSYS2 UCRT64, or MSVC from a Developer PowerShell),
CMake 3.20+ and Ninja. Set RZ_SEED to an existing rzc.exe that can emit encoder
objects itself. Set RZ_SEED_SHA256 to verify a pinned seed. A fresh build uses
the checked-in encoder snapshot. Tests comparing with the legacy path use NASM.
'@
    exit 0
}

$root = $PSScriptRoot
$build = if ($env:RZ_BUILD) { $env:RZ_BUILD } else { Join-Path $root 'build' }

$missing = @()
foreach ($tool in @('cmake', 'ninja')) {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) { $missing += $tool }
}
if (-not (Get-Command gcc -ErrorAction SilentlyContinue) -and -not (Get-Command cl -ErrorAction SilentlyContinue)) {
    $missing += 'gcc or cl'
}
if ($missing.Count -gt 0) {
    Write-Error ("build.ps1: missing: " + ($missing -join ', ') + ". Run .\build.ps1 -Help for what to install.")
}

function Invoke-Checked([string]$Program, [string[]]$Arguments) {
    $ErrorActionPreference = 'Continue'
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$Program $($Arguments -join ' ') failed with exit code $LASTEXITCODE"
    }
}

$build = [System.IO.Path]::GetFullPath($build)
$cache = Join-Path $build 'CMakeCache.txt'
$seed = $env:RZ_SEED
if ($env:RZ_SEED_SHA256 -and -not $seed) {
    throw 'RZ_SEED_SHA256 requires RZ_SEED.'
}
if (-not $seed -and (Test-Path -LiteralPath $cache)) {
    $record = Get-Content -LiteralPath $cache |
        Where-Object { $_ -match '^RAZUM_ENCODER_BOOTSTRAP:[^=]+=' } |
        Select-Object -First 1
    if ($record) { $seed = $record.Substring($record.IndexOf('=') + 1) }
}
if ($env:RZ_SEED -and -not (Test-Path -LiteralPath $seed -PathType Leaf)) {
    throw "RZ_SEED is not a compiler file: $seed"
}
$recovery = Join-Path $build '.bootstrap'
$recoverySeed = Join-Path $recovery 'rzc.exe'
if (-not $seed -or $seed -eq $recoverySeed -or -not (Test-Path -LiteralPath $seed -PathType Leaf)) {
    Invoke-Checked cmake @('-S', $root, '-B', $recovery, '-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release',
        '-DRAZUM_ENCODER_BOOTSTRAP=', '-DRAZUM_ENCODER_BOOTSTRAP_SHA256=')
    Invoke-Checked cmake @('--build', $recovery, '--target', 'rzc')
    $seed = $recoverySeed
} else {
    $seed = (Resolve-Path -LiteralPath $seed).Path
}
if ($seed -eq (Join-Path $build 'rzc.exe')) {
    $recovery = Join-Path $build '.bootstrap'
    New-Item -ItemType Directory -Force -Path $recovery | Out-Null
    $copy = Join-Path $recovery 'seed-rzc.exe'
    Copy-Item -LiteralPath $seed -Destination $copy
    $seed = $copy
}
$configure = @('-S', $root, '-B', $build, '-DCMAKE_BUILD_TYPE=Release', "-DRAZUM_ENCODER_BOOTSTRAP=$seed")
if ($env:RZ_SEED_SHA256) { $configure += "-DRAZUM_ENCODER_BOOTSTRAP_SHA256=$env:RZ_SEED_SHA256" }
if (-not (Test-Path -LiteralPath $cache)) { $configure += @('-G', 'Ninja') }
Invoke-Checked cmake $configure
Invoke-Checked cmake @('--build', $build)
Write-Host "built $(Join-Path $build 'rzc.exe')"

if ($Test) {
    $bash = Get-Command bash -ErrorAction SilentlyContinue
    if (-not $bash) { throw 'build.ps1: -Test needs Git Bash (bash) on PATH' }
    $suite = Join-Path $root 'tests/run_all.sh'
    if (Test-Path $suite) {
        $env:RZ_BUILD = $build
        Invoke-Checked $bash.Source @($suite)
    } else {
        $companion = if ($env:RZ_DEV) { $env:RZ_DEV } else { Join-Path $root '../razum-dev' }
        Invoke-Checked $bash.Source @((Join-Path $companion 'check.sh'), $root)
    }
}
if ($Installer -or $Install) {
    Invoke-Checked cmake @('--build', $build, '--target', 'razum-setup')
    Write-Host "built $(Join-Path $build 'installer\razum-setup.exe')"
}
if ($Install) {
    $setup = Join-Path $build 'installer\razum-setup.exe'
    $process = Start-Process -FilePath $setup -ArgumentList '--quiet' -Wait -PassThru -NoNewWindow
    if ($process.ExitCode -ne 0) { throw "razum-setup.exe failed with exit code $($process.ExitCode)" }
    Write-Host 'installed; open a new terminal and run: rzc --help'
}
