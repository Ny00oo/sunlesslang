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
        Set-Content .sunless_key -Value 'preserve' -NoNewline
        $output = .\sunless.exe --allow console.write run Frame.sun
        if ($LASTEXITCODE -ne 0 -or $output -or (Get-Content -Raw .sunless_key) -cne 'preserve') {
            throw 'GDI replaced existing state'
        }
        Write-Output 'Standalone GDI Frame and Pulse OK, permissions and no overwrite OK'
    } finally { Pop-Location }
} finally { Remove-Item -LiteralPath $dir -Recurse -Force }
exit 0
