# helper.ps1 - benign lab helper script. Prints a short host summary; nothing
# else. Staged in C:\powershell_virus so Polymsh.ps1 has a real victim to infect:
# after the virus runs, this file gets a POLYMSH-INFECTED bootstrap prepended.
Write-Host "helper.ps1: powershell host up"
$now = Get-Date
Write-Host ("helper.ps1: now = {0}" -f $now)
Get-Process powershell | ForEach-Object { Write-Host ("helper.ps1: process {0} pid={1}" -f $_.ProcessName, $_.Id) }
