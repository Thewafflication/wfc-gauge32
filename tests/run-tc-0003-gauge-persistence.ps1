<#
.SYNOPSIS
Runs test case TC-0003 (specification: tests/tc-0003-gauge-persistence.tex).
.DESCRIPTION
Runs TC-0003 in the x64 Debug tree in out/build.
.EXAMPLE
pwsh -NoProfile -File tests/run-tc-0003-gauge-persistence.ps1
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
& (Join-Path $PSScriptRoot '../scripts/Invoke-CtestCase.ps1') -Id TC-0003
