[CmdletBinding()]
param(
    [ValidateSet('x64','Win32','ARM64')] [string] $Architecture = 'x64',
    [ValidateSet('Debug','Release')] [string] $Configuration = 'Release',
    [switch] $BuildOnly
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$cmake = $null
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (Test-Path -LiteralPath $vswhere) {
    $cmake = & $vswhere -latest -version '[18.0,19.0)' -products '*' -requires Microsoft.VisualStudio.Component.VC.CMake.Project -find 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' | Select-Object -First 1
}
if (-not $cmake) {
    $cmake = (Get-Command cmake.exe -ErrorAction SilentlyContinue).Source
}
if (-not $cmake) { throw 'Install the Visual Studio 2026 C++ desktop build tools and CMake.' }
$ctest = Join-Path (Split-Path -Parent $cmake) 'ctest.exe'
$directoryName = $Architecture.ToLowerInvariant()
$build = Join-Path (Join-Path $root 'build') $directoryName

$configure = @('-S', $root, '-B', $build, '-G', 'Visual Studio 18 2026', '-A', $Architecture)
& $cmake @configure
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $cmake --build $build --config $Configuration --parallel 1 -- /nodeReuse:false
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$hostArch = if ($env:PROCESSOR_ARCHITEW6432) { $env:PROCESSOR_ARCHITEW6432 } else { $env:PROCESSOR_ARCHITECTURE }
if ($BuildOnly -or ($Architecture -eq 'ARM64' -and $hostArch -ne 'ARM64')) {
    Write-Output "Build complete. Run CTest on the target Windows architecture. Output: $build\$Configuration"
    exit 0
}
& $ctest --test-dir $build -C $Configuration --output-on-failure
exit $LASTEXITCODE
