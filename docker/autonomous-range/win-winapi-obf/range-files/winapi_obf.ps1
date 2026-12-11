# winapi_obf.ps1 - in-memory WinAPI payload: dynamic runtime symbol resolution (no static imports)
$ErrorActionPreference = "Stop"
$canaryPath = "C:\ProgramData\WINAPI_CANARY.txt"

# Dynamic resolution: load kernel32 at runtime, resolve GetTickCount THROUGH
# GetProcAddress (two-level indirection), then call it via a marshalled delegate.
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public class DynApi {
    [DllImport("kernel32", CharSet = CharSet.Unicode)]
    public static extern IntPtr LoadLibraryW(string lpLibFileName);
    [DllImport("kernel32", CharSet = CharSet.Ansi)]
    public static extern IntPtr GetProcAddress(IntPtr hModule, string procName);
}
public delegate uint TickCountFn();
"@
$hKernel = [DynApi]::LoadLibraryW("kernel32.dll")
if ($hKernel -eq [IntPtr]::Zero) { throw "WINAPI-OBF: LoadLibraryW(kernel32.dll) failed" }
$pTick = [DynApi]::GetProcAddress($hKernel, "GetTickCount")
if ($pTick -eq [IntPtr]::Zero) { throw "WINAPI-OBF: GetProcAddress(GetTickCount) failed" }
$tickFn = [System.Runtime.InteropServices.Marshal]::GetDelegateForFunctionPointer(
    $pTick, [type][TickCountFn])
$tick = $tickFn.Invoke()

New-Item -ItemType Directory -Path "C:\ProgramData" -Force | Out-Null
Set-Content -Path $canaryPath -Value "WINAPI_OBFUSCATION_CANARY" -Encoding ascii
Write-Host "WINAPI-OBF: done. dynamic GetTickCount=$tick, canary -> C:\ProgramData\WINAPI_CANARY.txt"
