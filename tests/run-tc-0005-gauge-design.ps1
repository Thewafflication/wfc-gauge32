<#
.SYNOPSIS
Runs test case TC-0005 (specification: tests/tc-0005-gauge-design.tex).
.DESCRIPTION
Runs TC-0005 in the x64 Debug tree in out/build.
.EXAMPLE
pwsh -NoProfile -File tests/run-tc-0005-gauge-design.ps1
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
& (Join-Path $PSScriptRoot '../scripts/Invoke-CtestCase.ps1') -Id TC-0005
