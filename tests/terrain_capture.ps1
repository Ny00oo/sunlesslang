param([string]$ModulePath)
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
$app = Start-Process .\sunless.exe -ArgumentList '--steps','500000000','--allow','console.write','exec',$ModulePath,'Main' -NoNewWindow -PassThru
$bmp = [Drawing.Bitmap]::new(600,400,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
try {
    $ready = $null
    for ($i=0; $i -lt 100; $i++) {
        Start-Sleep -Milliseconds 100
        $app.Refresh()
        if ($app.HasExited) { throw 'Sanctum exited before capture' }
        if (!$app.MainWindowHandle) { continue }
        $g = [Drawing.Graphics]::FromImage($bmp)
        $dc = $g.GetHdc()
        try {
            if (![TerrainWindow]::PrintWindow($app.MainWindowHandle,$dc,1)) { throw 'PrintWindow failed' }
        } finally { $g.ReleaseHdc($dc); $g.Dispose() }
        if (($bmp.GetPixel(2,395).ToArgb() -band 0xffffff) -eq 1121843) {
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
    $file = [IO.File]::Open(".tmp\SanctumTerrain.png",'CreateNew')
    try { $bmp.Save($file,[Drawing.Imaging.ImageFormat]::Png) } finally { $file.Dispose() }
    foreach ($key in 67,87,82,27) {
        [void][TerrainWindow]::PostMessage($app.MainWindowHandle,256,$key,0)
        Start-Sleep -Milliseconds 180
        if (!$app.HasExited) { [void][TerrainWindow]::PostMessage($app.MainWindowHandle,257,$key,0) }
    }
    if (!$app.WaitForExit(5000) -or $app.ExitCode) { throw 'Sanctum exit failed' }
    Write-Output "Sanctum live frame OK ($($colors.Count) sampled colors)"
} finally {
    $bmp.Dispose()
    if (!$app.HasExited) { $app.Kill(); $app.WaitForExit() }
    $app.Dispose()
}
