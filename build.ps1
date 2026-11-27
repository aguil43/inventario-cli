$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $root

if (-not (Test-Path "bin")) {
    New-Item -ItemType Directory -Path "bin" | Out-Null
}

Write-Host "Compilando inventario-cli..." -ForegroundColor Cyan

$sources = @(
    "src/main.cpp",
    "src/db.cpp",
    "src/commands.cpp",
    "src/utils/cli.cpp"
)

g++ -std=c++17 -O2 -Wall -Wextra -Iinclude @sources libs/sqlite3.dll -o bin/main.exe

if ($LASTEXITCODE -ne 0) {
    throw "Error de compilacion (codigo $LASTEXITCODE)"
}

Copy-Item -Path "libs/sqlite3.dll" -Destination "bin/sqlite3.dll" -Force

Write-Host "Compilacion exitosa: bin\main.exe" -ForegroundColor Green
