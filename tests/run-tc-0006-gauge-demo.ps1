<#
.SYNOPSIS
Runs test case TC-0006 (specification: tests/tc-0006-gauge-demo.tex).
.DESCRIPTION
Runs TC-0006 in the x64 Debug tree in out/build.
.EXAMPLE
pwsh -NoProfile -File tests/run-tc-0006-gauge-demo.ps1
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
& (Join-Path $PSScriptRoot '../scripts/Invoke-CtestCase.ps1') -Id TC-0006
