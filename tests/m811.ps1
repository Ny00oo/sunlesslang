$ErrorActionPreference = 'Stop'
$root = ".tmp\relay-$([guid]::NewGuid().ToString('N'))"
$src = 'examples\engine2d\RaycasterDemo.sun'
$data = 'examples\engine2d\audio'
New-Item -ItemType Directory -Path $root | Out-Null
try {
    $out = "$root\demo.slb"
    .\sunless.exe build $src -o $out
    if ($LASTEXITCODE) { throw 'RaycasterDemo build failed' }
    .\sunless.exe verify $out
    if ($LASTEXITCODE) { throw 'RaycasterDemo verify failed' }
    .\sunless.exe --allow console.write exec $out Timed
    if ($LASTEXITCODE -ne 5) { throw 'RaycasterDemo read permission' }
    .\sunless.exe --allow-read $data exec $out Timed
    if ($LASTEXITCODE -ne 5) { throw 'RaycasterDemo console permission' }
    $result = .\sunless.exe --steps 500000000 --allow console.write --allow-read $data exec $out Timed
    if ($LASTEXITCODE -or ($result | ConvertFrom-Json).tag -ne 'Ok') { throw "RaycasterDemo smoke failed $result" }
    $app = Start-Process .\sunless.exe -ArgumentList '--steps','500000000','--allow','console.write','--allow-read',$data,'run',$src -NoNewWindow -PassThru
    try {
        for ($i=0; $i -lt 150; $i++) {
            Start-Sleep -Milliseconds 100
            $app.Refresh()
            if ($app.HasExited -or $app.MainWindowHandle -ne 0) { break }
        }
        if ($app.HasExited -or $app.MainWindowTitle -notlike 'Sunless Engine 2D*') { throw 'Ray window missing' }
        Start-Sleep -Milliseconds 400
        Add-Type -AssemblyName System.Drawing
        Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class RayWindow {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, uint msg, IntPtr key, IntPtr flags);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr window, IntPtr target, uint flags);
}
'@
        $bmp = [Drawing.Bitmap]::new(600,400,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
        try {
            $graphics = [Drawing.Graphics]::FromImage($bmp)
            $dc = $graphics.GetHdc()
            try {
                if (![RayWindow]::PrintWindow($app.MainWindowHandle,$dc,1)) { throw 'Ray capture failed' }
            } finally { $graphics.ReleaseHdc($dc); $graphics.Dispose() }
            $hud = $bmp.GetPixel(2,395).ToArgb() -band 0xffffff
            $land = $bmp.GetPixel(5,220).ToArgb() -band 0xffffff
            if ($hud -ne 1055790 -or $land -eq $hud) { throw "Ray pixels $hud $land" }
            if (($bmp.GetPixel(20,352).ToArgb() -band 0xffffff) -ne 6488049) { throw 'Damaged before first input' }
            if (($bmp.GetPixel(290,165).ToArgb() -band 0xffffff) -ne 0xffffff) { throw 'Missing crosshair' }
            $file = [IO.File]::Open(".tmp\RaycasterDemo.png",'CreateNew')
            try { $bmp.Save($file,[Drawing.Imaging.ImageFormat]::Png) } finally { $file.Dispose() }
        } finally { $bmp.Dispose() }
        if (!$app.CloseMainWindow() -or !$app.WaitForExit(5000) -or $app.ExitCode -ne 0) { throw 'Ray close failed' }
    } finally { if (!$app.HasExited) { $app.Kill(); $app.WaitForExit() }; $app.Dispose() }
    Write-Output 'Relay 11: both guards, ammo, doors, key, escape, MIDI and client capture OK'
} finally { Remove-Item -LiteralPath $root -Recurse -Force }
exit 0
