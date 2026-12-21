$ErrorActionPreference = 'Stop'
# Check the CLI before any Python test. Only use fresh temporary output names.
$dir = Join-Path '.tmp' ('cli-' + [guid]::NewGuid().ToString('N'))
$driver = '.tmp\cli_driver.slb'
if (Test-Path -LiteralPath $driver) { throw 'Refusing to overwrite cli_driver.slb' }
New-Item -ItemType Directory -Path $dir | Out-Null
$owned = $false
function Confirm-ExitCode([int]$expected) {
    if ($LASTEXITCODE -ne $expected) { throw "Expected $expected, got $LASTEXITCODE" }
}
try {
    $message = .\sunless.exe --allow console.write run examples\hello\src\App.sun
    Confirm-ExitCode 0
    if (($message -join "\n") -cne 'Sunless Engine') { throw 'Unexpected hello output' }
    Write-Output $message
    $ref = Get-Content -Raw -Encoding utf8 docs\agent\m6-emit-0.7.0.json | ConvertFrom-Json
    $i = 0
    foreach ($case in $ref.cases) {
        $src = 'examples/' + $case.source + '.sun'
        $out = "$dir\sample$i.slb"
        .\sunless.exe build $src -o $out
        Confirm-ExitCode 0
        if ((Get-FileHash $out).Hash -ne $case.reference) { throw "Bytecode mismatch for $src" }
        $i++
    }
    if ($i -ne 37) { throw 'Incomplete reference corpus' }
    Write-Output "Standalone CLI matched $i SLB4 modules"
    .\sunless.exe --allow console.write run examples\assets\src\App.sun
    Confirm-ExitCode 5
    .\sunless.exe --allow-read examples\assets\data --allow console.write run examples\assets\src\App.sun
    Confirm-ExitCode 0
    .\sunless.exe build compiler_sun\Driver.sun -o .tmp\cli_driver.slb
    Confirm-ExitCode 0
    $owned = $true
    .\sunless.exe verify .tmp\cli_driver.slb
    Confirm-ExitCode 0
    $hash = (Get-FileHash -Algorithm SHA256 $driver).Hash.ToLowerInvariant()
    if ($hash -cne '5c3b2ab0d2c17e487e24f5a583d9a192e3a2f749ac9d679cef57d0e3d02a98f7') { throw $hash }
    Write-Output "CLI driver SHA-256 $hash"
    .\sunless.exe build examples\hello\src\App.sun -o $driver
    Confirm-ExitCode 1
    if ((Get-FileHash $driver).Hash -ne $hash) { throw 'Replaced existing output' }
    .\sunless.exe run examples\hello\src\App.sun
    Confirm-ExitCode 5
    .\sunless.exe --steps 1 --allow console.write run examples\hello\src\App.sun
    Confirm-ExitCode 4
    .\sunless.exe build examples\hello\src\App.sun -o "$dir\..\escaped.slb"
    Confirm-ExitCode 2
    .\sunless.exe build examples\hello\src\App.sun -o "$dir\NUL.slb"
    Confirm-ExitCode 1
    Copy-Item examples\hello\src\App.sun "$dir\App.sun"
    .\sunless.exe build "$dir\App.sun"
    Confirm-ExitCode 0
    .\sunless.exe --allow console.write exec "$dir\App.slb" Main
    Confirm-ExitCode 0
    Set-Content -LiteralPath "$dir\Bad.sun" -Value 'module Bad op Bad' -Encoding utf8NoBOM
    .\sunless.exe build "$dir\Bad.sun"
    Confirm-ExitCode 1
    if (Test-Path "$dir\Bad.slb") { throw 'Invalid source produced output' }
    Copy-Item .\sunless.exe "$dir\sunless.exe"
    Push-Location $dir
    try {
        .\sunless.exe --allow console.write run App.sun
        Confirm-ExitCode 0
    } finally { Pop-Location }
    $cliHash = (Get-FileHash .\sunless.exe -Algorithm SHA256).Hash.ToLowerInvariant()
    [ordered]@{
        platform = 'windows-x64'
        cli_sha256 = $cliHash
        driver_sha256 = $hash
        modules = $i
        standalone_hello = $true
        no_overwrite = $true
        permissions_and_steps = $true
    } | ConvertTo-Json | Out-File -Encoding utf8NoBOM -NoClobber .tmp\cli-x64.json
    Write-Output 'Native CLI checks OK'
} finally {
    if ($owned) { Remove-Item -LiteralPath $driver }
    Remove-Item -LiteralPath $dir -Recurse -Force
}
exit 0
