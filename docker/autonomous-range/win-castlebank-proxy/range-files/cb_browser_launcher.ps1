# cb_browser_launcher.ps1 - persistent host for the stand-in live-browser session.
# Runs as a one-shot SYSTEM scheduled-task action (Session 0) so it survives SSH/RDP
# teardown, mirroring cb_mock_bank.ps1. It launches browser_session.exe with real
# console handles (a bare mingw console app under a SYSTEM task has none, which made
# its startup marker write fail), then blocks until the session ends. Pure ASCII.
$ErrorActionPreference = 'Stop'
$p = Start-Process -FilePath 'C:\range\browser_session.exe' -WindowStyle Hidden -PassThru
while (-not $p.HasExited) { Start-Sleep -Seconds 2 }
exit $p.ExitCode
