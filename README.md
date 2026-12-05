# wfc-gauge32

Standalone WFC compatibility project for `GAUGE32.OCX`.

## Status

The Windows build produces `gauge32.ocx`. The DLL is a loadable
placeholder with a version resource. See [COMPATIBILITY.md](COMPATIBILITY.md) for reference availability.
A reference binary and control implementation are pending.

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

## First milestone

- Identify the reference binary and record its version and hash.
- Inventory the controls, interfaces, properties, methods, and events.
- Check what WFC already supports and record the first verified gap.
- Use the evidence to define implementation and test milestones.
