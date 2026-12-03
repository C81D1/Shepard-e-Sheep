# Configures, builds and runs every CTest suite in build/cmake.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools/run_tests.ps1
#
# Used by the Kiro hook in .kiro/hooks/run-tests-on-save.json. PATH is changed
# for this process only. The full log goes to build/cmake/last-test-run.log;
# the exit code is 0 only if the build and all tests pass. If another run is
# still going (the lock file is younger than 15 minutes), this one is skipped.
param(
    [string]$QtDir = "C:\Qt\6.8.3\mingw_64",
    [string]$QtTools = "C:\Qt\Tools"
)

$root = Split-Path -Parent $PSScriptRoot
$env:PATH = "$QtTools\CMake_64\bin;$QtTools\Ninja;$QtTools\mingw1310_64\bin;$QtDir\bin;" + $env:PATH
$buildDir = Join-Path $root "build\cmake"
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
$lock = Join-Path $buildDir "test-run.lock"
if ((Test-Path $lock) -and ((Get-Item $lock).LastWriteTime -gt (Get-Date).AddMinutes(-15))) {
    Write-Host "A test run is already in progress; skipped."
    exit 0
}
Set-Content $lock $PID
$log = Join-Path $buildDir "last-test-run.log"
Push-Location $root
try {
    "== configure $(Get-Date -Format s)" | Out-File $log
    cmake --preset windows *>> $log
    if ($LASTEXITCODE -ne 0) { Write-Host "CONFIGURE FAILED (see $log)"; exit 1 }
    "== build" | Out-File $log -Append
    cmake --build --preset windows *>> $log
    if ($LASTEXITCODE -ne 0) { Write-Host "BUILD FAILED (see $log)"; exit 1 }
    "== ctest" | Out-File $log -Append
    ctest --preset windows --timeout 60 *>> $log
    $code = $LASTEXITCODE
    $summary = Select-String -Path $log -Pattern 'tests passed' | Select-Object -Last 1
    Write-Host $(if ($summary) { $summary.Line } else { "no ctest summary (see $log)" })
    exit $code
} finally {
    Pop-Location
    Remove-Item $lock -ErrorAction SilentlyContinue
}
