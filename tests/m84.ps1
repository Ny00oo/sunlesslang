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
    'not an ogg' | Out-File "$root\chime.ogg" -NoClobber
    $result = .\sunless.exe --allow console.write --allow-read $root exec $out Smoke
    if ($LASTEXITCODE -or ($result | ConvertFrom-Json).tag -ne 'Err') { throw 'Bad OGG accepted' }
    Write-Output 'AudioDemo: WAV, Vorbis, Tone, Stop, Unload, permissions and invalid input OK'
} finally { Remove-Item -LiteralPath $root -Recurse -Force }
exit 0
