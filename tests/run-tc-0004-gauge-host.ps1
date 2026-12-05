<#
.SYNOPSIS
Runs test case TC-0004 (specification: tests/tc-0004-gauge-host.tex).
.DESCRIPTION
Runs TC-0004 in the x64 Debug tree in out/build.
.EXAMPLE
pwsh -NoProfile -File tests/run-tc-0004-gauge-host.ps1
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
& (Join-Path $PSScriptRoot '../scripts/Invoke-CtestCase.ps1') -Id TC-0004
