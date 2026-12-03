# Checks the portable package from tools/package_windows.ps1 as far as is
# possible without a second, clean machine and without opening the GUI.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools/check_package.ps1
#
#  1. Imports: every .exe and .dll in the package may only need DLLs that are
#     in the package or are part of Windows (read with MinGW objdump).
#  2. No Qt or MinGW on PATH: the audio helper starts and exits, and a Release
#     tst_database, run from a scratch copy of the package, passes and loads
#     the SQLite driver from the package rather than from the Qt install.
#
# The scratch copy is build/cmake/package-check; nothing else is written.
param(
    [string]$QtDir = "C:\Qt\6.8.3\mingw_64",
    [string]$QtTools = "C:\Qt\Tools"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$stage = Join-Path $root "build\cmake\package\eSheepShepard"
$objdump = Join-Path $QtTools "mingw1310_64\bin\objdump.exe"
if (-not (Test-Path (Join-Path $stage "eSheepShepard.exe"))) { throw "No package. Run tools/package_windows.ps1 first." }
$failures = @()
function Check([bool]$ok, [string]$what) {
    if ($ok) { Write-Host "PASS  $what" } else { Write-Host "FAIL  $what"; $script:failures += $what }
}

# ---- 1. imports ---------------------------------------------------------------
$binaries = Get-ChildItem -Recurse -File $stage | Where-Object { $_.Extension -in ".exe", ".dll" }
$inPackage = @{}
$binaries | ForEach-Object { $inPackage[$_.Name.ToLower()] = $true }
$system32 = Join-Path $env:SystemRoot "System32"
$unresolved = @{}
foreach ($b in $binaries) {
    $imports = & $objdump -p $b.FullName | Select-String -Pattern '^\s*DLL Name:\s*(\S+)' |
        ForEach-Object { $_.Matches[0].Groups[1].Value.ToLower() }
    foreach ($dll in $imports) {
        if ($inPackage.ContainsKey($dll)) { continue }
        # api-ms-win-* and ext-ms-* are Windows API sets, resolved by the loader.
        if ($dll -like "api-ms-win-*" -or $dll -like "ext-ms-*") { continue }
        if (Test-Path (Join-Path $system32 $dll)) { continue }
        $unresolved["$dll (needed by $($b.Name))"] = $true
    }
}
Check ($unresolved.Count -eq 0) "all $($binaries.Count) binaries import only packaged or Windows DLLs $(if ($unresolved.Count) { '- missing: ' + ($unresolved.Keys -join '; ') })"
$qtImports = $binaries | ForEach-Object { & $objdump -p $_.FullName } | Select-String -Pattern 'DLL Name:\s*(Qt6\w+d\.dll)'
Check (-not $qtImports) "no debug Qt DLLs are needed"

# ---- 2. run without Qt or MinGW on PATH ----------------------------------------
$cleanPath = "$system32;$env:SystemRoot;$system32\Wbem"
$check = Join-Path $root "build\cmake\package-check"
$expected = [IO.Path]::GetFullPath((Join-Path $root "build\cmake\package-check"))
if ((Test-Path $check) -and ([IO.Path]::GetFullPath($check) -eq $expected)) { cmd /c rmdir /s /q "$check" }
Copy-Item -Recurse $stage $check

# Release build of one database test, to run against the packaged Qt.
$env:PATH = "$QtTools\CMake_64\bin;$QtTools\Ninja;$QtTools\mingw1310_64\bin;$QtDir\bin;" + $env:PATH
Push-Location $root
cmake --build --preset windows-release --target tst_database | Out-Null
$built = $LASTEXITCODE
Pop-Location
Check ($built -eq 0) "Release tst_database builds"
$tst = Get-ChildItem -Recurse (Join-Path $root "build\cmake\release") -Filter tst_database.exe | Select-Object -First 1
Copy-Item $tst.FullName $check
# The test also needs Qt Test, which the app does not ship. Add only the DLLs
# it needs that the package lacks, and say which they are.
$extra = & $objdump -p $tst.FullName | Select-String -Pattern '^\s*DLL Name:\s*(\S+)' |
    ForEach-Object { $_.Matches[0].Groups[1].Value } |
    Where-Object { -not (Test-Path (Join-Path $check $_)) -and (Test-Path (Join-Path "$QtDir\bin" $_)) }
foreach ($dll in $extra) { Copy-Item (Join-Path "$QtDir\bin" $dll) $check }
Write-Host "added for the test only: $(if ($extra) { $extra -join ', ' } else { 'nothing' })"

function Run-Clean([string]$exe, [string[]]$arguments, [hashtable]$extraEnv) {
    # Output goes through files: reading the pipes directly lost Qt Test's output.
    $name = [IO.Path]::GetFileNameWithoutExtension($exe)
    $outFile = Join-Path $check "$name.out.txt"
    $errFile = Join-Path $check "$name.err.txt"
    $saved = @{}
    $vars = @("PATH", "QT_PLUGIN_PATH", "QML_IMPORT_PATH", "QML2_IMPORT_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH")
    if ($extraEnv) { $vars += $extraEnv.Keys }
    foreach ($k in $vars) { $saved[$k] = [Environment]::GetEnvironmentVariable($k, "Process") }
    try {
        foreach ($k in $vars) { [Environment]::SetEnvironmentVariable($k, $null, "Process") }
        [Environment]::SetEnvironmentVariable("PATH", $cleanPath, "Process")
        if ($extraEnv) { foreach ($k in $extraEnv.Keys) { [Environment]::SetEnvironmentVariable($k, $extraEnv[$k], "Process") } }
        $startArgs = @{
            FilePath = $exe; WorkingDirectory = $check; NoNewWindow = $true; PassThru = $true
            RedirectStandardOutput = $outFile; RedirectStandardError = $errFile; RedirectStandardInput = $nulFile
        }
        if ($arguments -and $arguments.Count) { $startArgs.ArgumentList = $arguments }
        $p = Start-Process @startArgs
        $null = $p.Handle
        if (-not $p.WaitForExit(60000)) { $p.Kill(); $code = -999 } else { $code = $p.ExitCode }
    } finally {
        foreach ($k in $saved.Keys) { [Environment]::SetEnvironmentVariable($k, $saved[$k], "Process") }
    }
    return @{ code = $code; out = (Get-Content -Raw $outFile); err = (Get-Content -Raw $errFile) }
}
$nulFile = Join-Path $check "empty-stdin.txt"
Set-Content -Path $nulFile -Value "" -NoNewline

# The helper analyses a WAV file that does not exist, so it never listens to
# the speakers: it must start, report the error as JSON and exit.
$audio = Run-Clean (Join-Path $check "eSheepAudio.exe") @("--wav", "no-such-file.wav", "--seconds", "1") @{}
Check ($audio.code -ne -1073741515 -and $audio.code -ne -999) "audio helper starts without MinGW on PATH (exit $($audio.code))"
Check ($audio.out -match '"t"\s*:\s*"(error|hello)"') "audio helper prints its JSON lines"

# The handoff tool must start without Qt on PATH and refuse a database that is not there.
$ho = Run-Clean (Join-Path $check "esheep-handoff.exe") @("--db", "no-such.sqlite") @{}
Check ($ho.code -eq 1 -and $ho.err -match "No eSheep database") "esheep-handoff starts without Qt on PATH and reports a missing database (exit $($ho.code))"
$db = Run-Clean (Join-Path $check "tst_database.exe") @() @{ QT_DEBUG_PLUGINS = "1" }
Check ($db.code -eq 0) "tst_database passes with only the packaged Qt (exit $($db.code))"
$all = $db.out + $db.err
$loaded = ([regex]::Matches($all, '(?i)[^\s"]*qsqlite\.dll') | ForEach-Object { $_.Value }) | Select-Object -Unique
$fromPackage = $loaded | Where-Object { $_.Replace('\', '/') -like ($check.Replace('\', '/') + '*') }
$fromQt = $loaded | Where-Object { $_.Replace('\', '/') -like ($QtDir.Replace('\', '/') + '*') }
Check ([bool]$fromPackage) "qsqlite.dll is found in the package ($($fromPackage -join ', '))"
Check (-not $fromQt) "qsqlite.dll is not taken from $QtDir"
Write-Host "logs: $check\*.out.txt, *.err.txt"

Write-Host ""
if ($failures.Count) { Write-Host "RESULT: $($failures.Count) FAILED"; exit 1 }
Write-Host "RESULT: ALL PASSED"
Write-Host "Not checked here: opening the GUI on a machine without Qt (run eSheepShepard.exe there by hand)."
