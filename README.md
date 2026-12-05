# wfc-gauge32

Standalone WFC compatibility project for `GAUGE32.OCX`.

## Status

The Windows build produces `gauge32.ocx`. The DLL is a loadable
placeholder with a version resource. The original Visual Basic 6 media
provided MicroHelp Gauge `1.00.0024`. Its class, interfaces, and dispatch
members are documented in [COMPATIBILITY.md](COMPATIBILITY.md).

## Build and test

Use Windows with MSVC, CMake 3.28 or later, PowerShell 7, and Python.

```powershell
git submodule update --init
python -m pip install --requirement requirements-dev.txt
Install-Module PSScriptAnalyzer -RequiredVersion 1.25.0 -Scope CurrentUser
pre-commit install
```

Plain `git commit` runs WSP lint, builds x64 Debug into
`out/build/Debug/gauge32.ocx`, and runs the DLL smoke test. The gate writes
its log to `out/test-progress.log`. GitHub Actions defines Windows x86,
x64, and ARM64 jobs.

WSP and WCRT are pinned to the same revisions as WFC. The placeholder
uses WSP build and verification rules. WCRT source is available for
runtime work as the control is implemented.

## Milestones

1. **Reference inventory (complete).** Record the version, hash, COM
   identifiers, and dispatch member names and IDs from the original disc.
2. **COM activation and automation (next).** Capture property and event
   signatures, then implement class activation and test range properties.
3. **Visual and event behavior (planned).** Verify the four gauge styles,
   persistence, and event delivery in an ActiveX host.
