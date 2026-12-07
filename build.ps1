$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$Qt = "C:\Qt\6.10.1\mingw_64"
$Mingw = "C:\Qt\Tools\mingw1310_64"
$Ninja = "C:\Qt\Tools\Ninja\ninja.exe"

if (-not (Test-Path "$Qt\bin\qmake.exe")) {
    throw "Qt was not found at $Qt. Install Qt 6.10 MinGW and update the path in build.ps1."
}

$env:PATH = "$Mingw\bin;$Qt\bin;" + $env:PATH
cmake -S $Root -B "$Root\build" -G Ninja `
    -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_PREFIX_PATH="$Qt" `
    -DCMAKE_MAKE_PROGRAM="$Ninja" `
    -DCMAKE_CXX_COMPILER="$Mingw\bin\g++.exe"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

cmake --build "$Root\build"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& "$Qt\bin\windeployqt.exe" --compiler-runtime "$Root\build\notegit.exe"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Built $Root\build\notegit.exe"
