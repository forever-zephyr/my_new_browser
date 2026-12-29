$ErrorActionPreference="Stop"
$PSNativeCommandUseErrorActionPreference=$true
$disks = @(Get-CimInstance Win32_LogicalDisk -Filter 'DriveType=3' |
    Where-Object { $_.FileSystem -eq 'NTFS' } | Sort-Object FreeSpace -Descending)
if (!$disks.Count) { throw 'No NTFS volume' }
foreach ($disk in $disks) {
    Write-Host ("{0} NTFS {1:n1} GB free" -f $disk.DeviceID, ($disk.FreeSpace / 1e9))
}
$cpu = [Environment]::ProcessorCount
$memory = (Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory
Write-Host ("CPU {0}, RAM {1:n1} GiB" -f $cpu, ($memory / 1GB))
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
& $vswhere -products '*' -requires Microsoft.VisualStudio.Component.VC.ATLMFC -property installationVersion
Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\Include" -Name
$env:ENGINE_WORK = "$($disks[0].DeviceID)\mb-$env:GITHUB_RUN_ID-$env:GITHUB_RUN_ATTEMPT"
$env:GIT_CONFIG_COUNT = '2'
$env:GIT_CONFIG_KEY_0 = 'core.autocrlf'
$env:GIT_CONFIG_VALUE_0 = 'false'
$env:GIT_CONFIG_KEY_1 = 'core.longpaths'
$env:GIT_CONFIG_VALUE_1 = 'true'
"ENGINE_WORK=$env:ENGINE_WORK" >> $env:GITHUB_ENV
python -u ci/engine_build.py prepare
