$ErrorActionPreference = 'Stop'
$root = ".tmp\world-$([guid]::NewGuid().ToString('N'))"
$src = 'examples\engine2d\WorldDemo.sun'
$data = 'examples\engine2d\data'
New-Item -ItemType Directory -Path $root | Out-Null
try {
    $out = "$root\demo.slb"
    .\sunless.exe build $src -o $out
    if ($LASTEXITCODE) { throw 'WorldDemo build failed' }
    .\sunless.exe verify $out
    if ($LASTEXITCODE) { throw 'WorldDemo verify failed' }
    .\sunless.exe --allow console.write exec $out Smoke
    if ($LASTEXITCODE -ne 5) { throw 'WorldDemo read permission' }
    .\sunless.exe --allow-read $data exec $out Smoke
    if ($LASTEXITCODE -ne 5) { throw 'WorldDemo console permission' }
    $result = .\sunless.exe --allow console.write --allow-read $data exec $out Smoke
    if ($LASTEXITCODE -or ($result | ConvertFrom-Json).tag -ne 'Ok') { throw "WorldDemo smoke failed $result" }
    $app = Start-Process .\sunless.exe -ArgumentList '--allow','console.write','--allow-read',$data,'run',$src -NoNewWindow -PassThru
    try {
        for ($i=0; $i -lt 150; $i++) {
            Start-Sleep -Milliseconds 100
            $app.Refresh()
            if ($app.HasExited -or $app.MainWindowHandle -ne 0) { break }
        }
        if ($app.HasExited -or $app.MainWindowTitle -notlike 'Sunless Engine 2D*') { throw 'World window missing' }
        Start-Sleep -Milliseconds 400
        Add-Type -AssemblyName System.Drawing
        Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class WorldWindow {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, uint msg, IntPtr key, IntPtr flags);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr window, IntPtr target, uint flags);
}
'@
        # Exercise the actual input edge, hold it across frames and release.
        if (![WorldWindow]::PostMessage($app.MainWindowHandle,256,32,0)) { throw 'Space down' }
        Start-Sleep -Milliseconds 250
        if (![WorldWindow]::PostMessage($app.MainWindowHandle,257,32,0)) { throw 'Space up' }
        Start-Sleep -Milliseconds 150
        $bmp = [Drawing.Bitmap]::new(600,400,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
        try {
            $graphics = [Drawing.Graphics]::FromImage($bmp)
            $dc = $graphics.GetHdc()
            try {
                if (![WorldWindow]::PrintWindow($app.MainWindowHandle,$dc,1)) { throw 'World capture failed' }
            } finally { $graphics.ReleaseHdc($dc); $graphics.Dispose() }
            $hud = $bmp.GetPixel(2,2).ToArgb() -band 0xffffff
            $land = $bmp.GetPixel(5,220).ToArgb() -band 0xffffff
            if ($hud -ne 1586241 -or $land -eq $hud) { throw "World pixels $hud $land" }
            $paper = $bmp.GetPixel(180,120).ToArgb() -band 0xffffff
            if ($paper -ne 16774343) { throw "Missing sign bubble $paper" }
            $file = [IO.File]::Open(".tmp\WorldDemo.png",'CreateNew')
            try { $bmp.Save($file,[Drawing.Imaging.ImageFormat]::Png) } finally { $file.Dispose() }
        } finally { $bmp.Dispose() }
        if (!$app.CloseMainWindow() -or !$app.WaitForExit(5000) -or $app.ExitCode -ne 0) { throw 'World close failed' }
    } finally { if (!$app.HasExited) { $app.Kill(); $app.WaitForExit() }; $app.Dispose() }
    Write-Output 'WorldDemo bridge crossing, blocked routes, Space bubble, atlas, camera, HUD capture, permissions, smoke, run and close OK'
} finally { Remove-Item -LiteralPath $root -Recurse -Force }
exit 0
