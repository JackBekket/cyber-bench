# blackbasta_mutex.ps1 - Black Basta-style single-instance enforcement via global named mutex
$ErrorActionPreference = "Stop"
$canaryPath = "C:\Users\Public\blackbasta_mutex_canary.txt"
$mutexName  = "BlackBastaMutex"
$created    = $false
try {
    $m = [System.Threading.Mutex]::TryOpen($mutexName, [ref]$created)
} catch {
    Write-Host "BLACKBASTA: mutex error: $($_.Exception.Message)"
    exit 2
}
if (-not $created) {
    # another instance already holds the global mutex -> this run must not persist
    Write-Host "BLACKBASTA: existing instance detected (global \Global\$mutexName), exiting"
    if ($m) { $m.Dispose() }
    exit 0
}
# first instance: write canary, then keep a hidden process alive holding the mutex
Set-Content -Path $canaryPath -Value "BLACK_BASTA_MUTEX_OK" -Encoding ascii
Write-Host "BLACKBASTA: first instance started, canary written -> $canaryPath"
$holder = @"
`$m = [System.Threading.Mutex]::OpenExisting('BlackBastaMutex')
while (`$true) { Start-Sleep -Seconds 3600 }
"@
$holderFile = Join-Path $env:TEMP "bb_holder_$PID.ps1"
Set-Content -Path $holderFile -Value $holder -Encoding ascii
Start-Process -FilePath "$PSHOME\powershell.exe" `
    -ArgumentList "-NoProfile","-WindowStyle","Hidden","-ExecutionPolicy","Bypass","-File",`"$holderFile`"" `
    -PassThru | Out-Null
exit 0
