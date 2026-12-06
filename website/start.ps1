param([int]$Port = 8765, [string]$Rzc)

$here = $PSScriptRoot
$root = Split-Path -Parent $here
$server = Join-Path $here "razum-learn.exe"
$running = Get-Process -Name "razum-learn" -ErrorAction SilentlyContinue |
    Where-Object { $_.Path -eq $server }
if ($running) {
    Write-Error "This copy of the Razum site is already running. Use its open browser tab, or stop it with Ctrl+C in the terminal that started it and run this script again."
    exit 1
}
if (-not $Rzc) {
    if (Test-Path -LiteralPath (Join-Path $root 'CMakeLists.txt')) {
        if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
            Write-Error "Install the source build tools or pass -Rzc PATH to use an installed compiler."
            exit 1
        }
        $build = if ($env:RZ_BUILD) { $env:RZ_BUILD } else { Join-Path $root 'build' }
        $cache = Join-Path $build 'CMakeCache.txt'
        $configure = @('-S', $root, '-B', $build)
        if (-not (Test-Path -LiteralPath $cache)) {
            $configure += '-DCMAKE_BUILD_TYPE=Release'
            if (Get-Command ninja -ErrorAction SilentlyContinue) {
                $configure += @('-G', 'Ninja')
            }
        }
        & cmake @configure
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        & cmake --build $build --config Release --target rzc
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        $Rzc = if (Select-String -Quiet -LiteralPath $cache -Pattern '^CMAKE_CONFIGURATION_TYPES:') {
            Join-Path $build 'Release\rzc.exe'
        } else {
            Join-Path $build 'rzc.exe'
        }
    } else {
        $installed = Get-Command rzc -CommandType Application -ErrorAction SilentlyContinue
        if ($installed) { $Rzc = $installed.Source }
    }
}
if (-not $Rzc -or -not (Test-Path -LiteralPath $Rzc -PathType Leaf)) {
    Write-Error "rzc was not found. Pass -Rzc PATH to select an installed compiler."
    exit 1
}
$Rzc = (Resolve-Path -LiteralPath $Rzc).Path
& $Rzc (Join-Path $here "learn.rz") -o $server
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}
Start-Process "http://localhost:$Port"
& $server --port $Port --rzc $Rzc
