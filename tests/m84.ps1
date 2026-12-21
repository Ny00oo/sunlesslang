$ErrorActionPreference = 'Stop'
$root = ".tmp\audio-$([guid]::NewGuid().ToString('N'))"
$src = 'examples\engine2d\AudioDemo.sun'
$data = 'examples\engine2d\audio'
New-Item -ItemType Directory -Path $root | Out-Null
try {
    $out = "$root\demo.slb"
    .\sunless.exe build $src -o $out
    if ($LASTEXITCODE) { throw 'AudioDemo build failed' }
    .\sunless.exe verify $out
    if ($LASTEXITCODE) { throw 'AudioDemo verify failed' }
    .\sunless.exe --allow console.write exec $out Smoke
    if ($LASTEXITCODE -ne 5) { throw 'AudioDemo read permission' }
    .\sunless.exe --allow-read $data exec $out Smoke
    if ($LASTEXITCODE -ne 5) { throw 'AudioDemo console permission' }
    $result = .\sunless.exe --allow console.write --allow-read $data exec $out Smoke
    if ($LASTEXITCODE -or ($result | ConvertFrom-Json).tag -ne 'Ok') { throw "AudioDemo failed $result" }
    Copy-Item "$data\bell.wav" "$root\bell.wav"
    Copy-Item "$data\orbit.mid" "$root\orbit.mid"
    'not an ogg' | Out-File "$root\chime.ogg" -NoClobber
    $result = .\sunless.exe --allow console.write --allow-read $root exec $out Smoke
    if ($LASTEXITCODE -or ($result | ConvertFrom-Json).tag -ne 'Err') { throw 'Bad OGG accepted' }
    Remove-Item -LiteralPath "$root\chime.ogg","$root\orbit.mid"
    Copy-Item "$data\chime.ogg" "$root\chime.ogg"
    # PPQN=1 stretches the demo beyond 8 MiB of rendered PCM.
    $long = [IO.File]::ReadAllBytes("$data\orbit.mid")
    $long[13] = 1
    $file = [IO.File]::Open("$root\orbit.mid", 'CreateNew')
    try { $file.Write($long,0,$long.Length) } finally { $file.Dispose() }
    $result = .\sunless.exe --allow console.write --allow-read $root exec $out Smoke
    if ($LASTEXITCODE -or ($result | ConvertFrom-Json).tag -ne 'Err') { throw 'Oversize MIDI accepted' }
    Remove-Item -LiteralPath "$root\orbit.mid"
    'MThd' | Out-File "$root\orbit.mid" -NoClobber
    $result = .\sunless.exe --allow console.write --allow-read $root exec $out Smoke
    if ($LASTEXITCODE -or ($result | ConvertFrom-Json).tag -ne 'Err') { throw 'Bad MIDI accepted' }
    $app = Start-Process .\sunless.exe -ArgumentList '--steps','500000000','--allow','console.write','--allow-read',$data,'run',$src -NoNewWindow -PassThru
    try {
        for ($i=0; $i -lt 150; $i++) {
            Start-Sleep -Milliseconds 100
            $app.Refresh()
            if ($app.HasExited -or $app.MainWindowHandle -ne 0) { break }
        }
        if ($app.HasExited -or $app.MainWindowTitle -notlike 'Sunless Engine 2D*') { throw 'Audio window missing' }
        Start-Sleep -Milliseconds 4100
        if (!$app.CloseMainWindow() -or !$app.WaitForExit(5000) -or $app.ExitCode -ne 0) { throw 'Audio close failed' }
    } finally { if (!$app.HasExited) { $app.Kill(); $app.WaitForExit() }; $app.Dispose() }
    Write-Output 'AudioDemo: MIDI loop, run and close, PCM limit, gains, WAV, Vorbis, Tone, Stop, Unload, permissions and invalid input OK'
} finally { Remove-Item -LiteralPath $root -Recurse -Force }
exit 0
