$ErrorActionPreference = 'Stop'
$compiler = (Get-Command gcc -ErrorAction Stop).Source
Push-Location -LiteralPath $PSScriptRoot
try {
    New-Item -ItemType Directory -Force -Path 'build' | Out-Null
    & $compiler -std=c17 -O3 -Wall -Wextra -Wpedantic -Werror -finput-charset=UTF-8 `
        -DUNICODE -D_UNICODE -municode -mwindows -static -o build/scenograph.exe `
        src/main.c src/scene.c src/render.c src/frame.c `
        -lgdi32 -lcomdlg32 -lole32 -lshell32 -lwindowscodecs -luuid
    if ($LASTEXITCODE -ne 0) { throw "GCC exited with code $LASTEXITCODE." }
    Write-Output (Join-Path $PSScriptRoot 'build/scenograph.exe')
}
finally {
    Pop-Location
}
