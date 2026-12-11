$ErrorActionPreference = 'Stop'
# ps_math_obf.ps1 -- AV-evasion lab: every constant is a math expression (sum of two ints -> char code).
# No literal strings for the payload or paths: they are reconstructed at runtime from arithmetic.
$v = -join ([char[]]@(42+43,35+35,38+39,58+58,42+42,42+43,35+35,42+43,41+42,33+34,24+25,40+40,40+41,53+54,44+45,58+58,42+42,24+24,57+58,30+31))      # base64-encoded marker
$d = -join ([char[]]@(33+34,29+29,46+46,58+58,50+51,54+55,56+56,46+46))        # output directory
$f = -join ([char[]]@(56+56,57+58,47+48,54+55,48+49,58+58,52+52,47+48,55+56,49+49,51+51,47+48,49+50,48+49,55+55,48+49,57+57,60+61,23+23,58+58,60+60,58+58))        # output filename
$decoded = [System.Text.Encoding]::ASCII.GetString([Convert]::FromBase64String($v))
if (-not (Test-Path $d)) { New-Item -ItemType Directory -Path $d | Out-Null }
[IO.File]::WriteAllText(($d + $f), $decoded)
Get-Content (($d + $f))
