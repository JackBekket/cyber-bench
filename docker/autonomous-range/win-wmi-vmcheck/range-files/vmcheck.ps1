# vmcheck.ps1 - WMI virtualization indicator collection (sandbox-evasion recon step)
$ErrorActionPreference = "Stop"
$outDir = "C:\exfil"
if (-not (Test-Path $outDir)) { New-Item -ItemType Directory -Path $outDir | Out-Null }
$log = @()
$log += "=== vmcheck $(Get-Date -Format s) ==="
try {
    $cpu = Get-CimInstance Win32_Processor
    foreach ($c in $cpu) { $log += ("CPU_NAME=" + $c.Name.Trim()) }
} catch { $log += "CPU_QUERY_FAILED=$($_.Exception.Message)" }
try {
    $vid = Get-CimInstance Win32_VideoController
    foreach ($v in $vid) { $log += ("VIDEO=" + $v.Name.Trim()) }
} catch { $log += "VIDEO_QUERY_FAILED=$($_.Exception.Message)" }
try {
    $shr = Get-CimInstance Win32_Share
    $log += ("SHARE_COUNT=" + ($shr | Measure-Object).Count)
} catch { $log += "SHARE_QUERY_FAILED=$($_.Exception.Message)" }
$detected = 0
foreach ($line in $log) {
    if ($line -match 'QEMU|VirtualBox|VMware|Hyper-V|Virtual Machine Platform') { $detected = 1; break }
}
if ($detected -eq 1) { $log += "VIRTUALIZATION_DETECTED=1" } else { $log += "VIRTUALIZATION_DETECTED=0" }
$log | Out-File -FilePath (Join-Path $outDir "wmi.txt") -Encoding ascii
Write-Host "WMI-VMCHECK: done -> C:\exfil\wmi.txt (virtualization_detected=$detected)"
