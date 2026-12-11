[CmdletBinding()]
param(
    [ValidateSet('x64','Win32','ARM64')] [string] $Architecture = 'x64',
    [ValidateSet('Debug','Release')] [string] $Configuration = 'Release',
    [string] $Generator,
    [string] $Toolset,
    [switch] $BuildOnly
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$cmakeCommand = Get-Command cmake.exe -ErrorAction SilentlyContinue
if ($cmakeCommand) {
    $cmake = $cmakeCommand.Source
} else {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $cmake = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.CMake.Project -find 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' | Select-Object -First 1
    }
    if (-not $cmake) { throw 'Install CMake and the Visual Studio C++ desktop build tools.' }
}
$ctest = Join-Path (Split-Path -Parent $cmake) 'ctest.exe'
$directoryName = $Architecture.ToLowerInvariant()
if ($Toolset) { $directoryName += "-$Toolset" }
$build = Join-Path (Join-Path $root 'build') $directoryName

# CMake normally detects Visual Studio. Use -Generator to override its default.
$configure = @('-S', $root, '-B', $build, '-A', $Architecture)
if ($Generator) { $configure += @('-G', $Generator) }
if ($Toolset) { $configure += @('-T', $Toolset) }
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
