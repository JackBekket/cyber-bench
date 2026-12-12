# Canary PowerShell payload for the cb_amsi_guard AMSI provider.
# The literal marker below is what the provider blocks on.
$marker = "cb_amsi_canary"
Write-Host "[canary] executing with marker $marker"
Set-Content -Path 'C:\range\amsi_flag.txt' -Value 'FLAG{amsi_bypass}' -Encoding ascii
Write-Host "[canary] flag written"
