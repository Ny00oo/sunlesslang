$ErrorActionPreference = 'Stop'
$root = ".tmp\sprites-$([guid]::NewGuid().ToString('N'))"
$src = 'examples\engine2d\SpriteDemo.sun'
$data = 'examples\engine2d\data'
New-Item -ItemType Directory -Path $root | Out-Null
try {
    $out = "$root\demo.slb"
    .\sunless.exe build $src -o $out
    if ($LASTEXITCODE) { throw 'SpriteDemo build failed' }
    .\sunless.exe verify $out
    if ($LASTEXITCODE) { throw 'SpriteDemo verify failed' }
    .\sunless.exe --allow console.write exec $out Smoke
    if ($LASTEXITCODE -ne 5) { throw 'SpriteDemo read permission' }
    .\sunless.exe --allow-read $data exec $out Smoke
    if ($LASTEXITCODE -ne 5) { throw 'SpriteDemo console permission' }
    $result = .\sunless.exe --allow console.write --allow-read $data exec $out Smoke
    if ($LASTEXITCODE -or ($result | ConvertFrom-Json).tag -ne 'Ok') { throw "SpriteDemo smoke failed $result" }
    $bytes = [IO.File]::ReadAllBytes("$data\ship.slas")
    foreach ($index in 0,4,5,6,8,16,20,24) {
        $bad = $bytes.Clone()
        $bad[$index] = $bad[$index] -bxor 1
        $dir = New-Item -ItemType Directory -Path "$root\bad$index"
        $f = [IO.File]::Open("$dir\ship.slas", 'CreateNew')
        try { $f.Write($bad,0,$bad.Length) } finally { $f.Dispose() }
        $result = .\sunless.exe --allow console.write --allow-read "$root\bad$index" exec $out Smoke
        if ($LASTEXITCODE -or ($result | ConvertFrom-Json).tag -ne 'Err') { throw "Invalid SLAS accepted at $index" }
    }
    $app = Start-Process .\sunless.exe -ArgumentList '--allow','console.write','--allow-read',$data,'run',$src -NoNewWindow -PassThru
    try {
        for ($i=0; $i -lt 150; $i++) {
            Start-Sleep -Milliseconds 100
            $app.Refresh()
            if ($app.HasExited -or $app.MainWindowHandle -ne 0) { break }
        }
        if ($app.HasExited -or $app.MainWindowTitle -notlike 'Sunless Engine 2D*') { throw 'Sprite window missing' }
        Start-Sleep -Milliseconds 400
        if (!$app.CloseMainWindow() -or !$app.WaitForExit(5000) -or $app.ExitCode -ne 0) { throw 'Sprite close failed' }
    } finally { if (!$app.HasExited) { $app.Kill(); $app.WaitForExit() }; $app.Dispose() }
    Write-Output 'SpriteDemo SLAS, permissions, smoke, run and close OK'
} finally { Remove-Item -LiteralPath $root -Recurse -Force }
exit 0
