# Builds the audio helper and its tests with the MSYS2 UCRT64 g++ compiler.
#
#   powershell -File tools/build_audio.ps1 [-Test]
#
# Output goes to build/audio. Everything is linked statically, so the helper
# runs without any MinGW DLLs on PATH. The CMake build produces the same
# executables for the full app; this script exists for machines that do not
# have Qt installed.
param([switch]$Test)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$gpp = "C:\msys64\ucrt64\bin\g++.exe"
if (-not (Test-Path $gpp)) {
    $cmd = Get-Command g++ -ErrorAction SilentlyContinue
    if (-not $cmd) { throw "g++ not found. Install MSYS2 (UCRT64) or run the CMake build instead." }
    $gpp = $cmd.Source
}

$out = Join-Path $root "build\audio"
New-Item -ItemType Directory -Force -Path $out | Out-Null
$common = @("-std=c++20", "-O2", "-Wall", "-Wextra", "-static", "-static-libgcc", "-static-libstdc++")

Push-Location $root
try {
    & $gpp @common -o "$out\eSheepAudioTests.exe" -I src/audio tests/audio/test_analyzer.cpp src/audio/BeatAnalyzer.cpp
    if ($LASTEXITCODE -ne 0) { throw "tests failed to compile" }

    if (Test-Path "src\audio\audio_probe.cpp") {
        & $gpp @common -o "$out\eSheepAudio.exe" -I src/audio src/audio/audio_probe.cpp src/audio/BeatAnalyzer.cpp src/audio/LoopbackCapture.cpp -lole32 -luuid
        if ($LASTEXITCODE -ne 0) { throw "eSheepAudio failed to compile" }
    }

    Write-Host "built into $out"
    if ($Test) {
        & "$out\eSheepAudioTests.exe"
        exit $LASTEXITCODE
    }
} finally {
    Pop-Location
}
