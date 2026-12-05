<#
.SYNOPSIS
Runs test case TC-0002 (specification: tests/tc-0002-gauge-automation.tex).
.DESCRIPTION
Runs the CTest test TC-0002-gauge-automation of the x64 Debug tree in out/build.
.EXAMPLE
pwsh -NoProfile -File tests/run-tc-0002-gauge-automation.ps1
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
& (Join-Path $PSScriptRoot '../scripts/Invoke-CtestCase.ps1') -Id TC-0002
