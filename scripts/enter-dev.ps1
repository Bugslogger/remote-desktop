$ErrorActionPreference = 'Stop'
$workspace = Split-Path -Parent $PSScriptRoot
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (Test-Path -LiteralPath $vswhere) {
    $installation = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
} else {
    $installation = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\2019\BuildTools'
}
$vcvars = Join-Path $installation 'VC\Auxiliary\Build\vcvars64.bat'
if (!(Test-Path -LiteralPath $vcvars)) { throw 'Install Visual Studio C++ Build Tools with Windows SDK.' }
$installerDirectory = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer'
$env:PATH = "$installerDirectory;$env:PATH"
$environmentLines = & $env:ComSpec /d /s /c "`"$vcvars`" >nul && set"
if ($LASTEXITCODE -ne 0) { throw 'Visual Studio environment initialization failed.' }
foreach ($line in $environmentLines) {
    if ($line -match '^([^=]+)=(.*)$') {
        [Environment]::SetEnvironmentVariable($matches[1], $matches[2], 'Process')
    }
}
$cmakeRoot = Join-Path $installation 'Common7\IDE\CommonExtensions\Microsoft\CMake'
$env:PATH = "$cmakeRoot\CMake\bin;$cmakeRoot\Ninja;$env:PATH"
if (Test-Path -LiteralPath (Join-Path $workspace '.tools\cargo\bin\cargo.exe')) {
    $env:CARGO_HOME = Join-Path $workspace '.tools\cargo'
    $env:RUSTUP_HOME = Join-Path $workspace '.tools\rustup'
    $env:PATH = "$env:CARGO_HOME\bin;$env:PATH"
}
