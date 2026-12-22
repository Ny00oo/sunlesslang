$ErrorActionPreference = 'Stop'
$root = ".tmp\shooter-$([guid]::NewGuid().ToString('N'))"
$src = 'examples\engine2d\ShooterDemo.sun'
$save = "$root\save"
New-Item -ItemType Directory -Path $save -Force | Out-Null
try {
    $out = "$root\demo.slb"
    .\sunless.exe build $src -o $out
    if ($LASTEXITCODE) { throw 'Shooter build failed' }
    .\sunless.exe verify $out
    if ($LASTEXITCODE) { throw 'Shooter verify failed' }
    $physics = .\sunless.exe exec $out Smoke
    if ($LASTEXITCODE -or $physics -ne '0') { throw "Boss, upgrades or rankings failed $physics" }
    $opts = @('--steps','500000000','--allow','console.write','--allow-read',$root,'--allow-write',$save)
    foreach ($n in 1..3) {
        $result = .\sunless.exe @opts exec $out CheckScores
        if ($LASTEXITCODE -or $result -ne '0') { throw "Score round $n failed $result" }
    }
    $path = "$save\highscore.dat"
    $bytes = [IO.File]::ReadAllBytes($path)
    if ($bytes.Length -ne 72 -or [BitConverter]::ToUInt32($bytes,52) -ne 67004 -or [BitConverter]::ToUInt32($bytes,56) -ne 54003) { throw 'Score mismatch' }
    # A writable sibling must not serve as the journal read from save/.
    $other = New-Item -ItemType Directory -Path "$root\other"
    [IO.File]::WriteAllBytes($path,$bytes[0..47])
    Copy-Item $path $other.FullName
    $denied = .\sunless.exe --allow-read $root --allow-write "$root\other" exec $out CheckScores
    if ($LASTEXITCODE -or $denied -ne '4' -or (Get-Item "$root\other\highscore.dat").Length -ne 48) { throw 'Wrong root accepted' }
    [IO.File]::WriteAllText($path,'wrong file')
    $bad = .\sunless.exe @opts exec $out CheckScores
    if ($LASTEXITCODE -or $bad -ne '2' -or [IO.File]::ReadAllText($path) -ne 'wrong file') { throw 'Corrupt save changed' }
    Remove-Item -LiteralPath $path
    Copy-Item examples\engine2d\audio "$root\audio" -Recurse
    .\sunless.exe --allow console.write --allow-read $root exec $out Timed
    if ($LASTEXITCODE -ne 5) { throw 'Missing write permission' }
    .\sunless.exe --allow console.write --allow-write $save exec $out Timed
    if ($LASTEXITCODE -ne 5) { throw 'Missing read permission' }
    $run = .\sunless.exe @opts exec $out Timed
    if ($LASTEXITCODE -or ($run | ConvertFrom-Json).tag -ne 'Ok') { throw "GameOver failed $run" }
    $snapshot = [IO.File]::ReadAllBytes($path)
    if ($snapshot.Length -ne 48 -or [BitConverter]::ToUInt32($snapshot,28) -lt 100001) { throw 'GameOver save' }
    $app = Start-Process .\sunless.exe -ArgumentList ($opts + @('run',$src)) -NoNewWindow -PassThru
    try {
        for ($i=0; $i -lt 150; $i++) {
            Start-Sleep -Milliseconds 100
            $app.Refresh()
            if ($app.HasExited -or $app.MainWindowHandle -ne 0) { break }
        }
        if ($app.HasExited -or $app.MainWindowTitle -notlike 'Sunless Engine 2D*') { throw 'Shooter window missing' }
        Start-Sleep -Milliseconds 400
        Add-Type -AssemblyName System.Drawing
        Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class ShooterWindow {
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, uint msg, IntPtr key, IntPtr flags);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr window, IntPtr target, uint flags);
}
'@
        function Send-ShooterKey([int]$key,[bool]$down) {
            $msg = if ($down) { 256 } else { 257 }
            if (![ShooterWindow]::PostMessage($app.MainWindowHandle,$msg,$key,0)) { throw "Key $key" }
            Start-Sleep -Milliseconds 250
        }
        function Read-ShooterFrame {
            $graphics = [Drawing.Graphics]::FromImage($bmp)
            $dc = $graphics.GetHdc()
            try {
                if (![ShooterWindow]::PrintWindow($app.MainWindowHandle,$dc,1)) { throw 'Shooter capture failed' }
            } finally { $graphics.ReleaseHdc($dc); $graphics.Dispose() }
        }
        function Get-ShooterPixel([int]$x,[int]$y) {
            return ($bmp.GetPixel($x,$y).ToArgb() -band 0xffffff)
        }
        $bmp = [Drawing.Bitmap]::new(600,400,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
        try {
            Read-ShooterFrame
            if ((Get-ShooterPixel 148 57) -ne 6549730) { throw 'Missing title' }
            Send-ShooterKey 32 $true
            Start-Sleep -Milliseconds 850
            Read-ShooterFrame
            if ((Get-ShooterPixel 78 13) -ne 5364684 -or (Get-ShooterPixel 300 348) -notin @(6287598,16767312)) { throw 'Missing hull or fighter' }
            $file = [IO.File]::Open(".tmp\ShooterDemo.png",'CreateNew')
            try { $bmp.Save($file,[Drawing.Imaging.ImageFormat]::Png) } finally { $file.Dispose() }
            Send-ShooterKey 32 $false
            Send-ShooterKey 80 $true
            Send-ShooterKey 80 $false
            Read-ShooterFrame
            if ((Get-ShooterPixel 148 57) -ne 6549730) { throw 'Pause failed' }
        } finally { $bmp.Dispose() }
        if (!$app.CloseMainWindow() -or !$app.WaitForExit(5000) -or $app.ExitCode -ne 0) { throw 'Shooter close failed' }
    } finally { if (!$app.HasExited) { $app.Kill(); $app.WaitForExit() }; $app.Dispose() }
    # Reuse the client capture helpers against a deterministic, live encounter.
    $app = Start-Process .\sunless.exe -ArgumentList ($opts + @('exec',$out,'BossRun')) -RedirectStandardOutput "$root\boss.txt" -NoNewWindow -PassThru
    try {
        $bmp = [Drawing.Bitmap]::new(600,400,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
        $expected = @(0,16767312,6549730,11499760)
        $stage = 1
        $deadline = [DateTime]::UtcNow.AddSeconds(35)
        while (!$app.HasExited -and [DateTime]::UtcNow -lt $deadline) {
            Start-Sleep -Milliseconds 50
            $app.Refresh()
            if ($app.HasExited -or !$app.MainWindowHandle -or $stage -gt 3) { continue }
            Read-ShooterFrame
            if ((Get-ShooterPixel 7 42) -ne $expected[$stage]) { continue }
            if ($stage -eq 1) { Start-Sleep -Milliseconds 1150 }
            else { Start-Sleep -Milliseconds 380 }
            Read-ShooterFrame
            if ((Get-ShooterPixel 7 42) -ne $expected[$stage]) { throw "Skipped phase $stage" }
            if ($stage -eq 2 -and (Get-ShooterPixel 45 342) -ne 8054763) { throw 'Side horizon' }
            if ($stage -eq 3 -and (Get-ShooterPixel 45 146) -ne 16746396) { throw 'Chase horizon' }
            $file = [IO.File]::Open(".tmp\Boss$stage.png",'CreateNew')
            try { $bmp.Save($file,[Drawing.Imaging.ImageFormat]::Png) } finally { $file.Dispose() }
            $stage++
        }
        if (!$app.WaitForExit(3000) -or $app.ExitCode -ne 0 -or $stage -ne 4) { throw "Boss encounter failed at $stage" }
        if ((Get-Content "$root\boss.txt" -Raw).Trim() -ne '0') { throw 'BossRun did not finish both encounters' }
        Write-Output 'Orbit: weapons, Warden and Mantis patterns, deck, flank, chase and boss kill OK'
    } finally {
        $bmp.Dispose()
        if (!$app.HasExited) { $app.Kill(); $app.WaitForExit() }
        $app.Dispose()
    }
    Write-Output 'Shooter: play, pause, GameOver, reload, malformed file and permissions OK'
    Write-Output 'Shooter: create, append twice and read back OK'
} finally { Remove-Item -LiteralPath $root -Recurse -Force }
exit 0
