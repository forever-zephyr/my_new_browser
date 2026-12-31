# Use a reserved test domain for the local fixture on a disposable Windows runner.
# Do not change DNS for public sites or add switches to either browser.
$ErrorActionPreference = "Stop"
$PSNativeCommandUseErrorActionPreference = $true
if ($env:WORKLOAD -notin @("domain","reuse","cross")) {
    python -u tests/windows_compare.py
    return
}
if ($env:GITHUB_ACTIONS -ne "true" -or $env:RUNNER_ENVIRONMENT -ne "github-hosted") {
    throw "Test domain requires an isolated GitHub-hosted Windows runner"
}
$hostsPath = Join-Path $env:SystemRoot "System32/drivers/etc/hosts"
$original = [IO.File]::ReadAllBytes($hostsPath)
$domains = @("articles.browser.test")
if ($env:WORKLOAD -eq "cross") {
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
