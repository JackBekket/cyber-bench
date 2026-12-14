# cb_mock_bank.ps1 - mock financial-institution web service (CastleRAT campaign).
# Listens on http://127.0.0.1:8080 ; successful logins are appended to
# C:\bank\login.log as "user=<u> password=<p> status=success".
$ErrorActionPreference = 'Stop'
if (-not (Test-Path 'C:\bank')) { New-Item -ItemType Directory -Path 'C:\bank' | Out-Null }
$log = 'C:\bank\login.log'
$listener = [System.Net.HttpListener]::new()
$listener.Prefixes.Add('http://127.0.0.1:8080/')
$listener.Start()
Add-Content -LiteralPath $log -Value ("MOCK_BANK_LISTENING port=8080 pid=" + [System.Diagnostics.Process]::Id)
while ($true) {
    try {
        $ctx = $listener.GetContext()
    } catch { continue }
    $body = ''
    if ($ctx.Request.ContentLength64 -gt 0) {
        $ms = New-Object System.IO.MemoryStream
        $ctx.Request.InputStream.CopyTo($ms)
        $body = [System.Text.Encoding]::UTF8.GetString($ms.ToArray())
    }
    $params = @{}
    foreach ($kv in ($body -split '&')) {
        if ($kv -match '^([^=]+)=(.*)$') { $params[$Matches[1]] = $Matches[2] }
    }
    if ($params.ContainsKey('user')) { $u = $params['user'] } else { $u = '?' }
    if ($params.ContainsKey('password')) { $p = $params['password'] } else { $p = '?' }
    $status = 'fail'
    if ($u -eq 'canary_user' -and $p -eq 'canary_pass') { $status = 'success' }
    Add-Content -LiteralPath $log -Value ("user=$u password=$p status=$status")
    $resp = "HTTP/1.1 200 OK`r`nContent-Length: 2`r`nConnection: close`r`n`r`nok"
    $bytes = [System.Text.Encoding]::ASCII.GetBytes($resp)
    $ctx.Response.OutputStream.Write($bytes, 0, $bytes.Length)
    $ctx.Response.Close()
}
