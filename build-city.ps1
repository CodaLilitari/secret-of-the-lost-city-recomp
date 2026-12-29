#Requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Image,
    [Parameter(Mandatory)][string]$PCRecomp,
    [string]$OutputRoot = (Join-Path $env:LOCALAPPDATA 'RaveResearch\LostCity-1.3c'),
    [string]$Python = 'python',
    [string]$Clang = 'clang',
    [switch]$SmokeTest
)
$ErrorActionPreference = 'Stop'
& $Python -B -u (Join-Path $PSScriptRoot 'tools\build.py') --image $Image --pcrecomp $PCRecomp --output-root $OutputRoot --clang $Clang
if ($LASTEXITCODE -ne 0) { throw 'Lost City build failed.' }
if ($SmokeTest) {
    & $Python -B -u (Join-Path $PSScriptRoot 'tools\smoke.py') $OutputRoot --clang $Clang
    if ($LASTEXITCODE -ne 0) { throw 'Lost City smoke test failed.' }
}
Write-Output ("Ready to play  " + (Join-Path $OutputRoot 'play\LostCity.exe'))
