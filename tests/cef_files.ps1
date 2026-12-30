param([string]$Folder)
$ErrorActionPreference = 'Stop'
# Compare Windows' named capability with Chromium's documented SID encoding.
$bytes = [Text.Encoding]::Unicode.GetBytes('LPACCHROMEINSTALLFILES')
$hash = [Security.Cryptography.SHA256]::HashData($bytes)
$sid = 'S-1-15-3-1024-' + ((0..7 | ForEach-Object { [BitConverter]::ToUInt32($hash,4*$_) }) -join '-')
function Get-InstallRights([string]$File) {
    $acl = Get-Acl -LiteralPath (Join-Path $Folder $File)
    $acl.GetAccessRules($true,$true,[System.Security.Principal.SecurityIdentifier]) |
      Where-Object { $_.IdentityReference.Value -eq $sid -and $_.AccessControlType -eq 'Allow' }
}
foreach ($file in @('mybrowser.exe','mybrowser.dll','libcef.dll','chrome_elf.dll','icudtl.dat','resources.pak')) {
    $rules = @(Get-InstallRights $file)
    if ($rules.Count -ne 1) { throw "Expected one capability grant on $file after two launches" }
    $expected = if ($file -match '\.(dll|exe)$') { 0x1200a9 } else { 0x120089 }
    if ([int]$rules[0].FileSystemRights -ne $expected) { throw "Unexpected rights on $file" }
}
$directory = @(Get-InstallRights '.')
if ($directory.Count -ne 1 -or $directory[0].InheritanceFlags -ne 'None' -or
    [int]$directory[0].FileSystemRights -ne 0x1200a9) { throw "Unexpected directory ACL" }
foreach ($file in @('data','data/settings.json','data/chromium','ENGINE.json')) {
    if (Get-InstallRights $file) { throw "Unexpected install permission on $file" }
}
Write-Host 'Verified AppContainer program access and separation from portable profile'
