$ErrorActionPreference = "Stop"
$env:PATH = "C:\msys64\ucrt64\bin;" + $env:PATH
$CXX = "C:\msys64\ucrt64\bin\g++.exe"
$FLAGS = @("-std=c++17", "-O3", "-Wall", "-Wextra", "-Werror")

New-Item -ItemType Directory -Force -Path "build" | Out-Null

Write-Host "Building test_bitboard..."
& $CXX @FLAGS "tests/test_bitboard.cpp" -o "build/test_bitboard.exe"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Running test_bitboard..."
& ".\build\test_bitboard.exe"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Building test_stage2..."
& $CXX @FLAGS "tests/test_stage2.cpp" -o "build/test_stage2.exe"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Running test_stage2..."
& ".\build\test_stage2.exe"
exit $LASTEXITCODE
