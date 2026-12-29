param([string]$Flavor)
$ErrorActionPreference="Stop"
$PSNativeCommandUseErrorActionPreference=$true
$version=$env:GITHUB_REF_NAME.Substring(1)
python ci/deps.py
New-Item -ItemType Directory out,stage | Out-Null
$options=@("-DMB_VERSION=$version")
if ($Flavor -eq "cef") {
    $package="cef_binary_150.0.26+g3457369+chromium-150.0.7871.323_windows64_minimal"
    $uri="https://cef-builds.spotifycdn.com/"+[uri]::EscapeDataString($package)+".tar.xz"
    curl.exe --fail --retry 3 -L $uri -o cef.tar.xz
    if ((Get-FileHash cef.tar.xz -Algorithm SHA1).Hash -ne "1aaa6f741402f2abea0f6a7d36779fec3c734398") {throw "CEF archive mismatch"}
    New-Item -ItemType Directory cef | Out-Null
    tar -xf cef.tar.xz -C cef --strip-components=1
    $options+=@("-DCEF_ROOT=$pwd/cef","-DUSE_SANDBOX=ON")
}
cmake -S . -B build -A x64 @options
cmake --build build --config Release --parallel 3
ctest --test-dir build -C Release --output-on-failure
if ($Flavor -eq "cef"){
    Copy-Item cef/Resources/* stage -Recurse
    Copy-Item cef/Release/*.dll stage -Exclude "d3dcompiler_47.dll","dxil.dll","dxcompiler.dll"
    Copy-Item cef/Release/*.bin stage
    Copy-Item cef/Release/*.json stage
    Copy-Item cef/Release/bootstrap.exe stage/mybrowser.exe
    Copy-Item build/Release/mybrowser.dll stage
    Copy-Item cef/LICENSE.txt stage/LICENSE-CEF.txt
    Copy-Item vendor/nlohmann/LICENSE.MIT stage/LICENSE-json.txt
    icacls stage /grant "*S-1-15-2-2:(OI)(CI)(RX)"
    Compress-Archive -Path stage/* -DestinationPath out/mybrowser-windows-cef-x64.zip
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
python tests/windows.py $version
