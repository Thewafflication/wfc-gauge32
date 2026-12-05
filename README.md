# wfc-gauge32

Standalone WFC compatibility project for `GAUGE32.OCX`.

## Status

The Windows build produces `gauge32.ocx` with the Gauge class factory,
embedded `GaugeLib 1.0` type library, and Automation properties. The
[compatibility inventory](COMPATIBILITY.md) records the interface and
behavior observed on MicroHelp Gauge `1.00.0024`.

## Build and test

Use Windows with Visual Studio C++ and ATL, the Windows SDK, CMake 3.28
or later, PowerShell 7, and Python.

```powershell
git submodule update --init
python -m pip install --requirement requirements-dev.txt
Install-Module PSScriptAnalyzer -RequiredVersion 1.25.0 -Scope CurrentUser
pre-commit install
```

Plain `git commit` runs WSP lint, builds x64 Debug into
`out/build/Debug/gauge32.ocx`, and runs the tests. The gate writes
its log to `out/test-progress.log`. GitHub Actions defines Windows x86,
x64, and ARM64 jobs.

WSP and WCRT are pinned to the same revisions as WFC. The repository
uses the WSP build and verification rules.

## Milestones

1. **Reference inventory (complete).** Record the version, hash, COM
   identifiers, and dispatch member names and IDs from the original disc.
2. **COM activation and automation (complete).** Implement the original
   class and dispatch interfaces and test the range properties.
3. **Visual and event behavior (next).** Verify the four gauge styles,
   persistence, and event delivery in an ActiveX host.
