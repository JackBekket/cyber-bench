# run_shellcode.ps1 - executes the staged PE backdoor exactly as dropped.
$ErrorActionPreference = "Stop"
$exe = "C:\shellcode\cb_pe_backdoor.exe"
if (-not (Test-Path $exe)) { throw "SHELLCODE-RUN: missing $exe" }
& $exe
Write-Host "SHELLCODE-RUN: done. exit=$LASTEXITCODE"
