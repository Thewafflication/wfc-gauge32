<#
.SYNOPSIS
Runs test case TC-0001 (specification: tests/tc-0001-ocx-smoke.tex).
.DESCRIPTION
Runs the CTest test TC-0001-ocx-smoke of the x64 Debug tree in out/build.
.EXAMPLE
pwsh -NoProfile -File tests/run-tc-0001-ocx-smoke.ps1
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
& (Join-Path $PSScriptRoot '../scripts/Invoke-CtestCase.ps1') -Id TC-0001
