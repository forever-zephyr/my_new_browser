param([string]$Flavor, [string]$Phase)
$ErrorActionPreference="Stop"
$PSNativeCommandUseErrorActionPreference=$true
$version=if ($env:MB_TEST_VERSION) { $env:MB_TEST_VERSION } else { $env:GITHUB_REF_NAME.Substring(1) }
if ($Phase -eq "prepare") {
python ci/deps.py
New-Item -ItemType Directory out,stage | Out-Null
$options=@("-DMB_VERSION=$version")
if ($Flavor -eq "cef") {
    python -u ci/cef.py
    python tests/engine.py
    $options+=@("-DCEF_ROOT=$pwd/cef","-DUSE_SANDBOX=ON")
}
cmake -S . -B build -A x64 @options
} elseif ($Phase -eq "compile") {
if ($Flavor -eq "cef"){ cmake --build build --target win_host --config Release --parallel 3 }
} elseif ($Phase -eq "link") {
cmake --build build --config Release --parallel 3
ctest --test-dir build -C Release --output-on-failure
} elseif ($Phase -eq "package") {
Copy-Item build/Release/mb-update.exe stage
if ($Flavor -eq "cef"){
    Copy-Item cef/Resources/* stage -Recurse
    Copy-Item cef/Release/*.dll stage -Exclude "d3dcompiler_47.dll","dxil.dll","dxcompiler.dll"
    Copy-Item cef/Release/*.bin stage
    Copy-Item cef/Release/*.json stage
    Copy-Item cef/Release/bootstrap.exe stage/mybrowser.exe
    Copy-Item build/Release/mybrowser.dll stage
    Copy-Item cef/ENGINE.json stage
    Copy-Item examples stage/examples -Recurse
    Copy-Item cef/LICENSE.txt stage/LICENSE-CEF.txt
    Copy-Item vendor/nlohmann/LICENSE.MIT stage/LICENSE-json.txt
} else {
    Copy-Item build/Release/mybrowser.exe stage
    Copy-Item stage/mybrowser.exe out/mybrowser-windows-static-x64.exe
    $vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
    $dump=(Get-ChildItem "$vs\VC\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe" | Select-Object -Last 1).FullName
    $imports=& $dump /dependents stage/mybrowser.exe
    $imports
    foreach ($line in $imports){
        if ($line -match '^\s*([\w.-]+\.dll)\s*$' -and $Matches[1] -notmatch '^(KERNEL32|USER32|GDI32|SHELL32|COMCTL32|COMDLG32|CRYPT32|WINHTTP|ADVAPI32|WS2_32|ole32|OLEAUT32|SHLWAPI|bcrypt|ntdll|api-ms-win-[\w-]+)\.dll$') {
            throw "Unexpected runtime dependency: $line"
        }
    }
}
python ci/bundle.py $Flavor
python -u tests/windows_update.py $Flavor
} elseif ($Phase -eq "compact") {
    python ci/bundle.py compact
    python -u tests/windows_compact.py
    python -u tests/windows_update.py compact
    $name="mybrowser-windows-compact-x64"
    $dest=Join-Path $env:RUNNER_TEMP "Compact Browser"
    Expand-Archive -LiteralPath "out/$name.zip" -DestinationPath $dest
    $originalTemp=$env:RUNNER_TEMP
    try {
        $env:RUNNER_TEMP=$dest
        python -u tests/windows.py $version "$dest/$name" compact
        ./tests/cef_files.ps1 "$dest/$name"
        Expand-Archive -LiteralPath "out/$name.zip" -DestinationPath "$dest/search"
        python -u tests/windows_search.py "$dest/search/$name"
    } finally {
        $env:RUNNER_TEMP=$originalTemp
    }
} elseif ($Phase -eq "launch") {
$name="mybrowser-windows-$Flavor-x64"
$dest=Join-Path $env:RUNNER_TEMP "Portable Browser"
Expand-Archive -LiteralPath "out/$name.zip" -DestinationPath $dest
$failed=@()
try { python -u tests/windows.py $version "$dest/$name" $Flavor }
catch { $failed+="tabs"; Write-Warning $_ }
$another=Join-Path $env:RUNNER_TEMP "Search Browser"
Expand-Archive -LiteralPath "out/$name.zip" -DestinationPath $another
try { python -u tests/windows_search.py "$another/$name" }
catch { $failed+="search"; Write-Warning $_ }
if ($Flavor -eq "cef"){
    try { python -u tests/windows_startup.py "$another/$name" }
    catch { $failed+="startup"; Write-Warning $_ }
    try { python -u tests/windows_extensions.py "$another/$name" }
    catch { $failed+="extensions"; Write-Warning $_ }
    try { python -u tests/windows_navigation.py "$another/$name" }
    catch { $failed+="navigation"; Write-Warning $_ }
    try { python -u tests/windows_downloads.py "$another/$name" }
    catch { $failed+="downloads"; Write-Warning $_ }
}
try { python -u tests/windows_activity.py "$another/$name" }
catch { $failed+="activity"; Write-Warning $_ }
try { python -u tests/windows_tab_ux.py "$another/$name" }
catch { $failed+="tab UX"; Write-Warning $_ }
try { python -u tests/windows_local.py "$another/$name" }
catch { $failed+="local"; Write-Warning $_ }
try { python -u tests/windows_preferences.py "$another/$name" $Flavor }
catch { $failed+="preferences"; Write-Warning $_ }
try { python -u tests/windows_recent.py "$another/$name" }
catch { $failed+="selective sleep"; Write-Warning $_ }
if ($Flavor -eq "cef"){
    try { python -u tests/windows_temporary.py "$another/$name" }
    catch { $failed+="temporary"; Write-Warning $_ }
    try { python -u tests/windows_permissions.py "$another/$name" }
    catch { $failed+="permissions"; Write-Warning $_ }
}
try { python -u tests/windows_migration.py "$another/$name" }
catch { $failed+="migration"; Write-Warning $_ }
if ($failed.Count){ throw "Failed browser tests: $failed" }
if ($Flavor -eq "cef"){ ./tests/cef_files.ps1 "$dest/$name" }
}
