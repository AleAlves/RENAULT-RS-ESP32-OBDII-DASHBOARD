# Compila e roda os testes no PC com o clang do Visual Studio (o código testado não usa Arduino).
$clang = Get-ChildItem "$env:ProgramFiles\Microsoft Visual Studio\2022\*\VC\Tools\Llvm\x64\bin\clang++.exe" | Select-Object -First 1
if (-not $clang) { throw "clang++ do Visual Studio não encontrado" }
$exe = Join-Path $env:TEMP "test_diag.exe"
& $clang.FullName -std=c++17 -finput-charset=utf-8 -D_CRT_SECURE_NO_WARNINGS "$PSScriptRoot\test_diag.cpp" -o $exe
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $exe
exit $LASTEXITCODE
