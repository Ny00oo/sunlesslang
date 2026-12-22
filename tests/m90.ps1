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
    $opts = @('--steps','500000000','--allow','console.write','--allow-read',$root,'--allow-write',$save)
    foreach ($n in 1..3) {
        $result = .\sunless.exe @opts exec $out CheckScores
        if ($LASTEXITCODE -or $result -ne '0') { throw "Score round $n failed $result" }
    }
    $path = "$save\highscore.dat"
    $bytes = [IO.File]::ReadAllBytes($path)
    if ($bytes.Length -ne 72 -or [BitConverter]::ToUInt32($bytes,52) -ne 67004 -or [BitConverter]::ToUInt32($bytes,56) -ne 54003) { throw 'Score mismatch' }
    Write-Output 'Shooter: create, append twice and read back OK'
} finally { Remove-Item -LiteralPath $root -Recurse -Force }
exit 0
