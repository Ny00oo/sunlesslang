param([string]$ModulePath, [switch]$Desert)
$name = if ($Desert) { 'Azarisz3D' } else { 'SanctumTerrain' }
$hud = if ($Desert) { 658965 } else { 1121843 }
$keys = if ($Desert) { 70,32,87,27,0,27,0,82,0,27,0,38,0,13,0,39,0,13 } else { 67,87,82,27 }
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class TerrainWindow {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, uint msg, IntPtr key, IntPtr flags);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr window, IntPtr target, uint flags);
}
'@
$options = @('--steps','500000000','--allow','console.write')
if ($Desert) { $options += @('--allow-read','examples/engine2d/audio') }
$options += @('exec',$ModulePath,'Main')
$app = Start-Process .\sunless.exe -ArgumentList $options -NoNewWindow -PassThru
$bmp = [Drawing.Bitmap]::new(600,400,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
try {
    $ready = $null
    for ($i=0; $i -lt 100; $i++) {
        Start-Sleep -Milliseconds 100
        $app.Refresh()
        if ($app.HasExited) { throw "$name exited before capture" }
        if (!$app.MainWindowHandle) { continue }
        if ($Desert -and !$ready) {
            [void][TerrainWindow]::PostMessage($app.MainWindowHandle,256,50,0)
            Start-Sleep -Milliseconds 120
            [void][TerrainWindow]::PostMessage($app.MainWindowHandle,257,50,0)
        }
        $g = [Drawing.Graphics]::FromImage($bmp)
        $dc = $g.GetHdc()
        try {
            if (![TerrainWindow]::PrintWindow($app.MainWindowHandle,$dc,1)) { throw 'PrintWindow failed' }
        } finally { $g.ReleaseHdc($dc); $g.Dispose() }
        if (($bmp.GetPixel(2,395).ToArgb() -band 0xffffff) -eq $hud) {
            if (!$ready) { $ready = [Diagnostics.Stopwatch]::StartNew() }
            if ($ready.ElapsedMilliseconds -ge 900) { break }
        }
    }
    if ($i -eq 100) { throw 'Missing terrain HUD' }
    $colors = [Collections.Generic.HashSet[int]]::new()
    for ($x=0; $x -lt 600; $x+=8) {
        for ($y=0; $y -lt 360; $y+=8) { [void]$colors.Add($bmp.GetPixel($x,$y).ToArgb()) }
    }
    if ($colors.Count -lt 60) { throw 'Missing geometry' }
    $file = [IO.File]::Open(".tmp\$name.png",'CreateNew')
    try { $bmp.Save($file,[Drawing.Imaging.ImageFormat]::Png) } finally { $file.Dispose() }
    foreach ($key in $keys) {
        if (!$key) { Start-Sleep -Milliseconds 150; continue }
        [void][TerrainWindow]::PostMessage($app.MainWindowHandle,256,$key,0)
        Start-Sleep -Milliseconds 180
        if (!$app.HasExited) { [void][TerrainWindow]::PostMessage($app.MainWindowHandle,257,$key,0) }
    }
    if (!$app.WaitForExit(5000) -or $app.ExitCode) { throw "$name exit failed" }
    Write-Output "$name live frame OK ($($colors.Count) sampled colors)"
} finally {
    $bmp.Dispose()
    if (!$app.HasExited) { $app.Kill(); $app.WaitForExit() }
    $app.Dispose()
}
