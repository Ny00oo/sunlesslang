$ErrorActionPreference = 'Stop'
$root = ".tmp\vale-$([guid]::NewGuid().ToString('N'))"
$src = 'examples\engine2d\SurvivorDemo.sun'
$audio = 'examples\engine2d\audio'
New-Item -ItemType Directory -Path $root | Out-Null
try {
    $out = "$root\demo.slb"
    .\sunless.exe build $src -o $out
    if ($LASTEXITCODE) { throw 'Survivor build failed' }
    .\sunless.exe verify $out
    if ($LASTEXITCODE) { throw 'Survivor verify failed' }
    $logic = .\sunless.exe --steps 500000000 exec $out Smoke
    if ($LASTEXITCODE -or $logic -ne '0') { throw "Combat smoke failed $logic" }
    .\sunless.exe --allow console.write exec $out Timed
    if ($LASTEXITCODE -ne 5) { throw 'Missing read permission' }
    .\sunless.exe --allow-read $audio exec $out Timed
    if ($LASTEXITCODE -ne 5) { throw 'Missing console permission' }
    $opts = @('--steps','500000000','--allow','console.write','--allow-read',$audio)
    $result = .\sunless.exe @opts exec $out Timed
    if ($LASTEXITCODE -or ($result | ConvertFrom-Json).tag -ne 'Ok') { throw "Timed failed $result" }
    Add-Type -AssemblyName System.Drawing
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class ValeWindow {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, uint msg, IntPtr key, IntPtr flags);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr window, IntPtr target, uint flags);
}
'@
    function Send-ValeKey([int]$key,[bool]$down) {
        $msg = if ($down) { 256 } else { 257 }
        if (![ValeWindow]::PostMessage($app.MainWindowHandle,$msg,$key,0)) { throw "Key $key" }
        Start-Sleep -Milliseconds 95
    }
    function Read-ValeFrame {
        $graphics = [Drawing.Graphics]::FromImage($bmp)
        $dc = $graphics.GetHdc()
        try {
            if (![ValeWindow]::PrintWindow($app.MainWindowHandle,$dc,1)) { throw 'Vale capture failed' }
        } finally { $graphics.ReleaseHdc($dc); $graphics.Dispose() }
    }
    function Get-ValePixel([int]$x,[int]$y) {
        return ($bmp.GetPixel($x,$y).ToArgb() -band 0xffffff)
    }
    foreach ($method in 'arrows','number','mouse') {
        $app = Start-Process .\sunless.exe -ArgumentList ($opts + @('run',$src)) -NoNewWindow -PassThru
        try {
            for ($i=0; $i -lt 150; $i++) {
                Start-Sleep -Milliseconds 100
                $app.Refresh()
                if ($app.HasExited -or $app.MainWindowHandle -ne 0) { break }
            }
            if ($app.HasExited -or $app.MainWindowTitle -notlike 'Sunless Engine 2D*') { throw 'Vale window missing' }
            Start-Sleep -Milliseconds 400
            $bmp = [Drawing.Bitmap]::new(600,400,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
            try {
                Read-ValeFrame
                if ((Get-ValePixel 145 116) -ne 16764251) { throw 'Title missing' }
                if ($method -eq 'arrows') {
                    $on = 5037265
                    $off = 16736870
                    foreach ($mode in 0,1,2,3,4) {
                        if ($mode) { Send-ValeKey 77 $true }
                        Read-ValeFrame
                        $music = if ($mode -in 1,2) { $off } else { $on }
                        $sfx = if ($mode -in 2,3) { $off } else { $on }
                        if ((Get-ValePixel 397 383) -ne $music -or (Get-ValePixel 397 391) -ne $sfx) {
                            throw "Incorrect M audio mode $mode"
                        }
                        if ($mode) { Send-ValeKey 77 $false }
                    }
                    Write-Output 'Ember Vale: M music and SFX cycle OK'
                }
                Send-ValeKey 32 $true
                Send-ValeKey 32 $false
                Read-ValeFrame
                if ((Get-ValePixel 265 14) -ne 16736870 -or (Get-ValePixel 300 216) -eq 726054) { throw 'Player or HUD missing' }
                function Save-ValeFrame([string]$name) {
                    $file = [IO.File]::Open(".tmp\$name.png",'CreateNew')
                    try { $bmp.Save($file,[Drawing.Imaging.ImageFormat]::Png) } finally { $file.Dispose() }
                }
                if ($method -eq 'arrows') { Save-ValeFrame 'SurvivorDemo' }
                for ($i=0; $i -lt 65; $i++) {
                    Start-Sleep -Milliseconds 60
                    Read-ValeFrame
                    if ((Get-ValePixel 18 115) -eq 16771205) { break }
                }
                if ($i -eq 65 -or (Get-ValePixel 590 39) -ne 5037265) { throw 'Draft or XP missing' }
                if ($method -eq 'arrows') {
                    Save-ValeFrame 'LevelUp'
                    Send-ValeKey 39 $true
                    Send-ValeKey 39 $false
                    Read-ValeFrame
                    if ((Get-ValePixel 208 115) -ne 16771205) { throw 'Card focus failed' }
                    Send-ValeKey 13 $true
                    Send-ValeKey 13 $false
                } elseif ($method -eq 'number') {
                    Send-ValeKey 51 $true
                    Send-ValeKey 51 $false
                } else {
                    $point = (185 -shl 16) + 92
                    if (![ValeWindow]::PostMessage($app.MainWindowHandle,513,1,$point)) { throw 'Click down' }
                    Start-Sleep -Milliseconds 120
                    if (![ValeWindow]::PostMessage($app.MainWindowHandle,514,0,$point)) { throw 'Click up' }
                    Start-Sleep -Milliseconds 120
                }
                Read-ValeFrame
                if ((Get-ValePixel 590 39) -eq 5037265) { throw 'XP not consumed' }
                Send-ValeKey 80 $true
                Send-ValeKey 80 $false
                Read-ValeFrame
                if ((Get-ValePixel 145 116) -ne 16764251) { throw 'Pause failed' }
            } finally { $bmp.Dispose() }
            if (!$app.CloseMainWindow() -or !$app.WaitForExit(5000) -or $app.ExitCode -ne 0) { throw 'Window close failed' }
        } finally { if (!$app.HasExited) { $app.Kill(); $app.WaitForExit() }; $app.Dispose() }
    }
    Write-Output 'Survivor: combat, crystals, draft freeze, arrows, number keys, mouse, pause, MIDI and capture OK'
} finally { Remove-Item -LiteralPath $root -Recurse -Force }
exit 0
