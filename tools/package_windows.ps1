# Makes a portable Windows build of eSheep Shepard.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools/package_windows.ps1
#
# 1. Builds the Release configuration in build/cmake/release
#    (CMake preset "windows-release").
# 2. Stages build/cmake/package/eSheepShepard/ with the app, the audio helper,
#    the Qt libraries, plugins and QML modules (windeployqt), the MinGW
#    runtime and the SQLite driver.
# 3. Writes build/cmake/package/eSheepShepard-<version>-win64.zip.
#
# It changes PATH for this process only and deletes nothing outside
# build/cmake/package. Check the result with tools/check_package.ps1.
param(
    [string]$QtDir = "C:\Qt\6.8.3\mingw_64",
    [string]$QtTools = "C:\Qt\Tools"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$mingwBin = Join-Path $QtTools "mingw1310_64\bin"
$env:PATH = "$QtTools\CMake_64\bin;$QtTools\Ninja;$mingwBin;$QtDir\bin;" + $env:PATH

foreach ($tool in @("$QtDir\bin\windeployqt.exe", "$mingwBin\g++.exe", "$QtTools\CMake_64\bin\cmake.exe")) {
    if (-not (Test-Path $tool)) { throw "Not found: $tool. Pass -QtDir / -QtTools for your Qt install." }
}

$packageRoot = Join-Path $root "build\cmake\package"
$stage = Join-Path $packageRoot "eSheepShepard"

Push-Location $root
try {
    Write-Host "== Release build"
    cmake --preset windows-release
    if ($LASTEXITCODE -ne 0) { throw "configure failed" }
    cmake --build --preset windows-release --target eSheepShepard eSheepAudio eSheepHandoff
    if ($LASTEXITCODE -ne 0) { throw "build failed" }

    $release = Join-Path $root "build\cmake\release"
    $version = (Select-String -Path (Join-Path $root "CMakeLists.txt") -Pattern 'project\(eSheepShepard VERSION ([0-9.]+)').Matches[0].Groups[1].Value

    Write-Host "== Staging $stage"
    # Only ever remove our own staging folder, and only inside build/cmake.
    $expected = [IO.Path]::GetFullPath((Join-Path $root "build\cmake\package\eSheepShepard"))
    if ((Test-Path $stage) -and ([IO.Path]::GetFullPath($stage) -eq $expected)) {
        cmd /c rmdir /s /q "$stage"
    }
    New-Item -ItemType Directory -Force -Path $stage | Out-Null
    Copy-Item (Join-Path $release "eSheepShepard.exe") $stage
    Copy-Item (Join-Path $release "eSheepAudio.exe") $stage
    Copy-Item (Join-Path $release "esheep-handoff.exe") $stage

    Write-Host "== windeployqt"
    & "$QtDir\bin\windeployqt.exe" --release --qmldir (Join-Path $root "src\ui") --compiler-runtime `
        --no-translations --no-system-d3d-compiler --no-opengl-sw (Join-Path $stage "eSheepShepard.exe")
    if ($LASTEXITCODE -ne 0) { throw "windeployqt failed" }

    # Make sure the pieces this app cannot run without are there.
    foreach ($dll in @("libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll")) {
        if (-not (Test-Path (Join-Path $stage $dll))) {
            Write-Host "copying $dll from MinGW"
            Copy-Item (Join-Path $mingwBin $dll) $stage
        }
    }
    $sqlite = Join-Path $stage "sqldrivers\qsqlite.dll"
    if (-not (Test-Path $sqlite)) {
        Write-Host "copying the SQLite driver"
        New-Item -ItemType Directory -Force -Path (Join-Path $stage "sqldrivers") | Out-Null
        Copy-Item "$QtDir\plugins\sqldrivers\qsqlite.dll" $sqlite
    }
    # Other SQL drivers are not used; leave them out.
    Get-ChildItem (Join-Path $stage "sqldrivers") -Filter *.dll | Where-Object { $_.Name -ne "qsqlite.dll" } |
        Remove-Item
    $required = @(
        "eSheepShepard.exe", "eSheepAudio.exe", "esheep-handoff.exe", "Qt6Core.dll", "Qt6Gui.dll", "Qt6Qml.dll", "Qt6Quick.dll",
        "Qt6Sql.dll", "platforms\qwindows.dll", "sqldrivers\qsqlite.dll", "qml\QtQuick", "qml\QtQuick\Dialogs",
        "qml\QtQuick\Window", "libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll"
    )
    $missing = $required | Where-Object { -not (Test-Path (Join-Path $stage $_)) }
    if ($missing) { throw "The package is missing: $($missing -join ', ')" }

    Copy-Item (Join-Path $root "LICENSE") (Join-Path $stage "LICENSE.txt")
    Copy-Item (Join-Path $root "README.md") (Join-Path $stage "README.md")

    $zip = Join-Path $packageRoot "eSheepShepard-$version-win64.zip"
    if (Test-Path $zip) { Remove-Item $zip }
    Compress-Archive -Path $stage -DestinationPath $zip
    $files = (Get-ChildItem -Recurse -File $stage).Count
    $mb = [math]::Round(((Get-ChildItem -Recurse -File $stage | Measure-Object Length -Sum).Sum / 1MB), 1)
    Write-Host "PACKAGE_OK $stage ($files files, $mb MB)"
    Write-Host "ZIP $zip"
} finally {
    Pop-Location
}
