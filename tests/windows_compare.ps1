# Use a reserved test domain for the local fixture on a disposable Windows runner.
# Do not change DNS for public sites or add switches to either browser.
$ErrorActionPreference = "Stop"
$PSNativeCommandUseErrorActionPreference = $true
if ($env:WORKLOAD -notin @("domain","reuse")) {
    python -u tests/windows_compare.py
    return
}
if ($env:GITHUB_ACTIONS -ne "true" -or $env:RUNNER_ENVIRONMENT -ne "github-hosted") {
    throw "Test domain requires an isolated GitHub-hosted Windows runner"
}
$hostsPath = Join-Path $env:SystemRoot "System32/drivers/etc/hosts"
$original = [IO.File]::ReadAllBytes($hostsPath)
if ([Text.Encoding]::ASCII.GetString($original) -match 'articles\.browser\.test') {
    throw "Test domain already in use"
}
try {
    [IO.File]::AppendAllText($hostsPath, "`r`n127.0.0.1 articles.browser.test`r`n", [Text.Encoding]::ASCII)
    python -u tests/windows_compare.py
} finally {
    [IO.File]::WriteAllBytes($hostsPath,$original)
}
