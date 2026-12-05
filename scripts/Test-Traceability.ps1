<#
.SYNOPSIS
Checks the links between requirements, test specifications and runners.
.DESCRIPTION
Runs the pinned WSP check (wsp/tools/Test-Traceability.ps1) on requirements/
(req-NNNN-*.md), tests/ (tc-NNNN-*.tex specifications and run-tc-NNNN-*.ps1
runners).
.EXAMPLE
pwsh -NoProfile -File scripts/Test-Traceability.ps1
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$root = Split-Path -Parent $PSScriptRoot
& (Join-Path $root 'wsp/tools/Test-Traceability.ps1') `
    -RepositoryRoot $root `
    -RequirementsPath 'requirements' `
    -TestSpecificationsPath 'tests' `
    -TestImplementationsPath 'tests'
if (-not $?) {
    throw 'The traceability check failed.'
}
