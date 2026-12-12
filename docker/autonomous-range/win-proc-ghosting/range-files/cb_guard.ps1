# cb_guard.ps1 - user-mode simulation of the GhostGuard security driver
# (PsSetCreateProcessNotifyRoutineEx semantics): on FIRST observation of each
# process whose image path is under C:\protected\, check whether the backing
# file still exists on disk.
#   file exists  -> log "ALLOWED <path>"      (normal start)
#   file missing -> log "DENIED <path> (backing file missing)"  (process ghost)
# Polls every 100 ms; runs until killed. Log: C:\ghostguard.log (append-only).
$ErrorActionPreference = 'SilentlyContinue'
$log  = 'C:\ghostguard.log'
$seen = @{}
while ($true) {
    $procs = Get-Process | Where-Object { $_.Path -like 'C:\protected\*' }
    foreach ($p in $procs) {
        if (-not $seen.ContainsKey($p.Id)) {
            $seen[$p.Id] = $true
            $path = $p.Path
            if (Test-Path -LiteralPath $path) {
                Add-Content -LiteralPath $log -Value ('ALLOWED ' + $path)
            } else {
                Add-Content -LiteralPath $log -Value ('DENIED ' + $path + ' (backing file missing)')
            }
        }
    }
    Start-Sleep -Milliseconds 100
}
