param([long]$Handle, [string]$Name="new-tab")
$ErrorActionPreference="Stop"
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class Capture {
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint flags);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out System.Drawing.Rectangle r);
}
"@ -ReferencedAssemblies System.Drawing
$rect = New-Object System.Drawing.Rectangle
[Capture]::GetClientRect([IntPtr]$Handle,[ref]$rect) | Out-Null
$image = New-Object System.Drawing.Bitmap $rect.Width,$rect.Height
$graphics = [System.Drawing.Graphics]::FromImage($image)
$dc=$graphics.GetHdc()
try { if (![Capture]::PrintWindow([IntPtr]$Handle,$dc,3)) {throw "PrintWindow failed"} }
finally {$graphics.ReleaseHdc($dc)}
$image.Save("$env:RUNNER_TEMP\$Name.png",[System.Drawing.Imaging.ImageFormat]::Png)
$graphics.Dispose()
if ($Name -in @("preferences","settings-night","performance")) {
    $rail=$image.GetPixel(6,6)
    $content=$image.GetPixel($image.Width-6,6)
    $night=$Name -eq "settings-night"
    $expectedRail=if ($night) { "18,26,41" } else { "241,247,255" }
    $expectedContent=if ($night) { "29,40,58" } else { "255,255,255" }
    if ("$($rail.R),$($rail.G),$($rail.B)" -ne $expectedRail -or
        "$($content.R),$($content.G),$($content.B)" -ne $expectedContent) {
        throw "Settings theme mismatch in $Name. Sidebar $rail and panel $content"
    }
}
if ($Name -eq "night") {
    $sky=$image.GetPixel(20,130)
    if ($sky.R -ne 18 -or $sky.G -ne 28 -or $sky.B -ne 46) { throw "Unexpected night sky: $sky" }
}
if ($Name -in @("extension-action","site-icon")) {
    $match=0
    $limit=if ($Name -eq "site-icon") { 43 } else { 170 }
    for ($y=0; $y -lt [Math]::Min($limit,$image.Height); $y++) {
        for ($x=0; $x -lt $image.Width; $x++) {
            $pixel=$image.GetPixel($x,$y)
            if ($pixel.R -eq 181 -and $pixel.G -eq 17 -and $pixel.B -eq 206) { $match++ }
        }
    }
    if ($match -lt 100) { throw "Missing decoded $Name icon ($match matching pixels)" }
}
$image.Dispose()
