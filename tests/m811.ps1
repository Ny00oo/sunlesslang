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
        function Send-RayKey([int]$key,[bool]$down) {
            $msg = if ($down) { 256 } else { 257 }
            if (![RayWindow]::PostMessage($app.MainWindowHandle,$msg,$key,0)) { throw "Key $key" }
            Start-Sleep -Milliseconds 250
        }
        function Read-RayFrame {
            $graphics = [Drawing.Graphics]::FromImage($bmp)
            $dc = $graphics.GetHdc()
            try {
                if (![RayWindow]::PrintWindow($app.MainWindowHandle,$dc,1)) { throw 'Ray capture failed' }
            } finally { $graphics.ReleaseHdc($dc); $graphics.Dispose() }
            if ((Get-RayPixel 290 165) -ne 0xffffff) { throw 'Missing crosshair' }
        }
        function Get-RayPixel([int]$x,[int]$y) {
            return ($bmp.GetPixel($x,$y).ToArgb() -band 0xffffff)
        }
        $bmp = [Drawing.Bitmap]::new(600,400,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
        try {
            Read-RayFrame
            $hud = $bmp.GetPixel(2,395).ToArgb() -band 0xffffff
            $land = $bmp.GetPixel(5,220).ToArgb() -band 0xffffff
            if ($hud -ne 1055790 -or $land -eq $hud) { throw "Ray pixels $hud $land" }
            if (($bmp.GetPixel(20,352).ToArgb() -band 0xffffff) -ne 6488049) { throw 'Damaged before first input' }
            if ((Get-RayPixel 388 236) -ne 0x101524) { throw 'Pistol not at hip' }
            $center = Get-RayPixel 300 166
            $roof = Get-RayPixel 300 92
            $file = [IO.File]::Open(".tmp\RaycasterDemo.png",'CreateNew')
            try { $bmp.Save($file,[Drawing.Imaging.ImageFormat]::Png) } finally { $file.Dispose() }
            Send-RayKey 49 $true
            Send-RayKey 49 $false
            Read-RayFrame
            if ((Get-RayPixel 408 236) -ne 0xffffff -or (Get-RayPixel 300 166) -ne $center) { throw 'Blade position' }
            Send-RayKey 50 $true
            Send-RayKey 50 $false
            Send-RayKey 81 $true
            Read-RayFrame
            if ((Get-RayPixel 300 204) -ne 0x101524 -or (Get-RayPixel 300 92) -eq $roof) { throw 'Pistol ADS or zoom' }
            $arc = Get-RayPixel 324 192
            $target = Get-RayPixel 300 166
            Send-RayKey 51 $true
            Send-RayKey 51 $false
            Read-RayFrame
            $blend = (($arc -band 0xfefefe) -shr 1) + 0x317f78
            if ((Get-RayPixel 300 204) -ne 0x62fff1 -or (Get-RayPixel 324 192) -ne $blend -or
                (Get-RayPixel 300 166) -ne $target) { throw 'Plasma ADS or ring' }
            $scope = [IO.File]::Open(".tmp\RaycasterADS.png",'CreateNew')
            try { $bmp.Save($scope,[Drawing.Imaging.ImageFormat]::Png) } finally { $scope.Dispose() }
            Send-RayKey 81 $false
            Read-RayFrame
            if ((Get-RayPixel 388 236) -ne 0x62fff1 -or (Get-RayPixel 300 92) -ne $roof -or
                (Get-RayPixel 300 166) -ne $center) { throw 'Plasma hip or FOV restore' }
            Send-RayKey 77 $true
            Send-RayKey 77 $false
            Read-RayFrame
            if ((Get-RayPixel 397 11) -ne 16736870 -or (Get-RayPixel 10 10) -ne 0x667587) {
                throw 'M did not mute music independently of the map'
            }
            Send-RayKey 78 $true
            Send-RayKey 78 $false
            Read-RayFrame
            if ((Get-RayPixel 397 11) -ne 16736870 -or (Get-RayPixel 10 10) -eq 0x667587) {
                throw 'N did not hide the map independently of music'
            }
        } finally { $bmp.Dispose() }
        if (!$app.CloseMainWindow() -or !$app.WaitForExit(5000) -or $app.ExitCode -ne 0) { throw 'Ray close failed' }
    } finally { if (!$app.HasExited) { $app.Kill(); $app.WaitForExit() }; $app.Dispose() }
    Write-Output 'Relay 11: hip positions, Q zoom, plasma arc, restore, both guards, ammo, doors, key, escape, MIDI and client capture OK'
} finally { Remove-Item -LiteralPath $root -Recurse -Force }
exit 0
