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
$image.Dispose()
