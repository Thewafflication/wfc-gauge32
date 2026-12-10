# wfc-gauge32

Standalone WFC compatibility project for `GAUGE32.OCX`.

## Status

Version `1.1.0` implements the Gauge control and its property page.
The Windows build produces `gauge32.ocx` with `GaugeLib 1.0` Automation,
four gauge styles, input events, and legacy stream and property-bag
persistence. The release also includes seven reusable bitmap faces.
See the [compatibility inventory](COMPATIBILITY.md) for
behavior measured against MicroHelp Gauge `1.00.0024`.
The persistence loader applies the same MouseIcon type check as Automation.
Sparse property-bag saves include the format fields and the nondefault
properties that the original control writes.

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

## Demo

Run `out/build/Debug/Gauge32Demo.exe` after an x64 Debug build. The
demo loads `gauge32.ocx` from the same folder without COM registration.

- The top row shows a repeating bar and a dial that rises and falls.
  **Show clock** switches the dial to the local time's second hand.
  **Pause timer** freezes both animated gauges.
- Click or drag vertically in the tank gauge to set its level.
- Focus the pressure gauge by clicking it or pressing **Tab**. The
  arrow keys change its value by five. **Home** and **End** jump to
  zero and 160 psi.

TC-0006 starts the demo in a hidden window and checks the real timer,
mouse and keyboard event handlers, clock switching, and pause and resume.

## Face library

The [face catalog](faces/README.md) lists the clock, pressure, level,
and temperature bitmaps with the corresponding Gauge32 settings.
Download `wfc-gauge32-faces.zip` from the
[Gauge32 release](https://github.com/Thewafflication/wfc-gauge32/releases/latest)
for the bitmaps and setup instructions. The demo embeds the same faces.

## Registration

Use `regsvr32 /n /i:user gauge32.ocx` for per-user registration. Add
`/u` to remove that registration. Use `regsvr32` that matches the OCX
and host architecture. Gauge uses the original `GaugeLib` class IDs.

## Milestones

1. **Reference inventory (complete).** Record the version, hash, COM
   identifiers, and dispatch member names and IDs from the original disc.
2. **COM activation and automation (complete).** Implement the original
   class and dispatch interfaces and test the range properties.
3. **Visual and event behavior (complete).** Exercise the four styles
   and event delivery in a windowed ActiveX host. Round-trip original
   stream data, including a bitmap, and exercise property bags.
4. **Design-time support (complete).** Verify the Gauge property page
   and per-user registration and unregistration in an isolated root.

The automated fixtures exercise the x64 control. The x86 and ARM64
jobs are defined in GitHub Actions. A VB6 IDE project and saved form are
still needed for end-to-end VB6 verification.

## WPM package

The signed `wfc-gauge32` package carries x86, x64, and ARM64 builds.
Install it with WPM using the release repository and the WFC release
signing key.

```powershell
wpm repo add https://github.com/Thewafflication/wfc-gauge32/releases/latest/download
wpm update
wpm install wfc-gauge32
```
