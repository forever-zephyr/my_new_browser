# Use a reserved test domain for the local fixture on a disposable Windows runner.
# Do not change DNS for public sites or add switches to either browser.
$ErrorActionPreference = "Stop"
$PSNativeCommandUseErrorActionPreference = $true
if ($env:WORKLOAD -notin @("domain","reuse","cross","versions")) {
    python -u tests/windows_compare.py
    return
}
if ($env:GITHUB_ACTIONS -ne "true" -or $env:RUNNER_ENVIRONMENT -ne "github-hosted") {
    throw "Test domain requires an isolated GitHub-hosted Windows runner"
}
$hostsPath = Join-Path $env:SystemRoot "System32/drivers/etc/hosts"
$original = [IO.File]::ReadAllBytes($hostsPath)
$domains = @("articles.browser.test")
if ($env:WORKLOAD -eq "versions") {
    $name="mybrowser-windows-cef-x64.zip"
    $expected="b293dc1952f437fed81d96ec057a86c87758230ce359a5242be1be0e29b8c763"
    gh release download v1.0.2 --pattern $name --dir baseline
    if ((Get-FileHash "baseline/$name").Hash -ne $expected) { throw "Baseline SHA-256 mismatch" }
    if ((Get-FileHash $name).Hash -eq $expected) { throw "Select a newer candidate" }
    Remove-Item Env:GH_TOKEN
}
if ($env:WORKLOAD -in @("cross","versions")) {
    $domains = @(0..9 | ForEach-Object { "mb-site$_.test" })
}
$entries = foreach ($domain in $domains) {
    if ([Text.Encoding]::ASCII.GetString($original) -match [regex]::Escape($domain)) {
        throw "Test domain already in use"
    }
    "127.0.0.1 $domain"
}
try {
    [IO.File]::AppendAllLines($hostsPath, [string[]](@("") + $entries), [Text.Encoding]::ASCII)
    python -u tests/windows_compare.py
} finally {
    [IO.File]::WriteAllBytes($hostsPath,$original)
}
