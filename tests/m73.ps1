$ErrorActionPreference = 'Stop'
$dir = Join-Path (Resolve-Path .tmp) ('gfx-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $dir | Out-Null
try {
    Copy-Item .\sunless.exe, .\demos\gdi\*.sun -Destination $dir
    Push-Location $dir
    try {
        .\sunless.exe run Frame.sun
        if ($LASTEXITCODE -ne 5 -or (Test-Path .sunless_key)) { throw 'Missing permission check' }
        foreach ($name in 'Frame.sun','Pulse.sun') {
            $output = .\sunless.exe --allow console.write run $name
            if ($LASTEXITCODE -ne 0 -or $output) { throw "GDI run failed for $name $output" }
            if ((Get-Content -Raw .sunless_key) -cnotmatch '^[UDLR]$') { throw 'Invalid key state' }
            Remove-Item -LiteralPath .sunless_key
        }
        $frame = Get-Content -Raw Frame.sun
        $frame.Replace('module Frame','module Invalid').Replace('GFX_BOX:2:3','GFX_BOX:999999999999:3') | Out-File -Encoding utf8NoBOM -NoClobber Invalid.sun
        $output = .\sunless.exe --allow console.write run Invalid.sun
        if ($LASTEXITCODE -ne 1 -or $output -or (Test-Path .sunless_key)) { throw 'Invalid coordinate accepted' }
        $frame.Replace('module Frame','module Notice').Replace('GFX_SHOW','GFX_NOTICE') | Out-File -Encoding utf8NoBOM -NoClobber Notice.sun
        $output = .\sunless.exe --allow console.write run Notice.sun
        if ($LASTEXITCODE -ne 0 -or $output -cne 'GFX_NOTICE' -or (Test-Path .sunless_key)) { throw 'Lost console text' }
        Set-Content .sunless_key -Value 'preserve' -NoNewline
        $output = .\sunless.exe --allow console.write run Frame.sun
        if ($LASTEXITCODE -ne 0 -or $output -or (Get-Content -Raw .sunless_key) -cne 'preserve') {
            throw 'GDI replaced existing state'
        }
        Write-Output 'Standalone GDI Frame and Pulse OK, permissions and no overwrite OK'
    } finally { Pop-Location }
} finally { Remove-Item -LiteralPath $dir -Recurse -Force }
exit 0
