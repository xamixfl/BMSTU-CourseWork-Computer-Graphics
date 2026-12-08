$ErrorActionPreference = 'Stop'
$compiler = (Get-Command gcc -ErrorAction Stop).Source
Push-Location -LiteralPath $PSScriptRoot
try {
    & $compiler -std=c17 -O3 -Wall -Wextra -Wpedantic -Werror -finput-charset=UTF-8 `
        -DUNICODE -D_UNICODE -static -I ../code/src -o benchmark.exe `
        benchmark.c ../code/src/scene.c ../code/src/render.c ../code/src/frame.c `
        -lgdi32 -lcomdlg32 -lole32 -lshell32 -lwindowscodecs -luuid
    if ($LASTEXITCODE -ne 0) { throw "GCC exited with code $LASTEXITCODE." }
    Write-Output (Join-Path $PSScriptRoot 'benchmark.exe')
}
finally { Pop-Location }
