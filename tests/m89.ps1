$ErrorActionPreference = 'Stop'
$root = ".tmp\platform-$([guid]::NewGuid().ToString('N'))"
$src = 'examples\engine2d\PlatformerDemo.sun'
$data = 'examples\engine2d\audio'
New-Item -ItemType Directory -Path $root | Out-Null
try {
    $out = "$root\demo.slb"
    .\sunless.exe build $src -o $out
    if ($LASTEXITCODE) { throw 'PlatformerDemo build failed' }
    .\sunless.exe verify $out
    if ($LASTEXITCODE) { throw 'PlatformerDemo verify failed' }
    $physics = .\sunless.exe --steps 500000000 exec $out Smoke
    if ($LASTEXITCODE -or $physics -ne '0') { throw "Physics failed $physics" }
    .\sunless.exe --allow console.write exec $out Timed
    if ($LASTEXITCODE -ne 5) { throw 'PlatformerDemo read permission' }
    .\sunless.exe --allow-read $data exec $out Timed
    if ($LASTEXITCODE -ne 5) { throw 'PlatformerDemo console permission' }
    $result = .\sunless.exe --steps 500000000 --allow console.write --allow-read $data exec $out Timed
    if ($LASTEXITCODE -or ($result | ConvertFrom-Json).tag -ne 'Ok') { throw "PlatformerDemo smoke failed $result" }
    $app = Start-Process .\sunless.exe -ArgumentList '--steps','500000000','--allow','console.write','--allow-read',$data,'run',$src -NoNewWindow -PassThru
    try {
        for ($i=0; $i -lt 150; $i++) {
            Start-Sleep -Milliseconds 100
            $app.Refresh()
            if ($app.HasExited -or $app.MainWindowHandle -ne 0) { break }
        }
        if ($app.HasExited -or $app.MainWindowTitle -notlike 'Sunless Engine 2D*') { throw 'Platform window missing' }
        Start-Sleep -Milliseconds 400
        Add-Type -AssemblyName System.Drawing
        Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class PlatformWindow {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, uint msg, IntPtr key, IntPtr flags);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr window, IntPtr target, uint flags);
}
'@
        # Exercise the actual input edge, hold it across frames and release.
        if (![PlatformWindow]::PostMessage($app.MainWindowHandle,256,32,0)) { throw 'Space down' }
        Start-Sleep -Milliseconds 250
        if (![PlatformWindow]::PostMessage($app.MainWindowHandle,257,32,0)) { throw 'Space up' }
        Start-Sleep -Milliseconds 150
        $bmp = [Drawing.Bitmap]::new(600,400,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
        try {
            $graphics = [Drawing.Graphics]::FromImage($bmp)
            $dc = $graphics.GetHdc()
            try {
                if (![PlatformWindow]::PrintWindow($app.MainWindowHandle,$dc,1)) { throw 'Platform capture failed' }
            } finally { $graphics.ReleaseHdc($dc); $graphics.Dispose() }
            $hud = $bmp.GetPixel(2,2).ToArgb() -band 0xffffff
            $land = $bmp.GetPixel(5,220).ToArgb() -band 0xffffff
            if ($hud -ne 1055790 -or $land -eq $hud) { throw "Platform pixels $hud $land" }
            if (($bmp.GetPixel(300,213).ToArgb() -band 0xffffff) -eq 5828566) { throw 'Still on menu' }
            $file = [IO.File]::Open(".tmp\PlatformerDemo.png",'CreateNew')
            try { $bmp.Save($file,[Drawing.Imaging.ImageFormat]::Png) } finally { $file.Dispose() }
        } finally { $bmp.Dispose() }
        if (!$app.CloseMainWindow() -or !$app.WaitForExit(5000) -or $app.ExitCode -ne 0) { throw 'Platform close failed' }
    } finally { if (!$app.HasExited) { $app.Kill(); $app.WaitForExit() }; $app.Dispose() }
    Write-Output 'Platformer: jump height, AABB, pause, spikes, restart, three levels, moving decks, enemy patrols, nine gems, victory, MIDI, fullscreen API and live capture OK'
} finally { Remove-Item -LiteralPath $root -Recurse -Force }
exit 0
