$ErrorActionPreference = 'Stop'
$src = 'examples\engine2d\Arena.sun'
$out = ".tmp\arena-$([guid]::NewGuid().ToString('N')).slb"
.\sunless.exe build $src -o $out
if ($LASTEXITCODE) { throw 'Arena compilation failed' }
try {
    .\sunless.exe verify $out
    if ($LASTEXITCODE) { throw 'Arena verify failed' }
    $result = .\sunless-vm.exe exec $out Smoke
    if ($LASTEXITCODE -or $result -ne '0') { throw "Arena physics $result" }
    $rally = .\sunless-vm.exe exec $out Rally
    if ($LASTEXITCODE -or $rally -ne '0') { throw "Arena rally $rally" }
    Write-Output 'Arena collision, score, miss, restart, mouse steering and sound cues OK'
    .\sunless.exe exec $out Timed
    if ($LASTEXITCODE -ne 5) { throw 'Arena missing permission check' }
    $timer = [Diagnostics.Stopwatch]::StartNew()
    $ms = .\sunless.exe --allow console.write exec $out Timed
    $timer.Stop()
    if ($LASTEXITCODE -or [int]$ms -lt 930 -or [int]$ms -gt 3000 -or
        [Math]::Abs($timer.ElapsedMilliseconds - [int]$ms) -gt 750) { throw "Arena timing $ms" }
    Write-Output "Arena headless physics OK, 60 frames in $ms ms"
    $app = Start-Process .\sunless.exe -ArgumentList '--allow','console.write','run',$src -NoNewWindow -PassThru
    try {
        for ($i=0; $i -lt 150; $i++) {
            Start-Sleep -Milliseconds 100
            $app.Refresh()
            if ($app.HasExited -or $app.MainWindowHandle -ne 0) { break }
        }
        if ($app.HasExited -or $app.MainWindowTitle -notlike 'Sunless Engine 2D*') { throw 'Arena window missing' }
        Start-Sleep -Milliseconds 400
        if (!$app.CloseMainWindow() -or !$app.WaitForExit(5000) -or $app.ExitCode -ne 0) { throw 'Arena close failed' }
        Write-Output 'Arena run and clean window close OK'
    } finally { if (!$app.HasExited) { $app.Kill(); $app.WaitForExit() }; $app.Dispose() }
} finally { Remove-Item -LiteralPath $out }
exit 0
