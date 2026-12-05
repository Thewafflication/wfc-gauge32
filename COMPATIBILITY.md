# GAUGE32.OCX compatibility

## WFC baseline

At WFC `fb74f34`, `GAUGE32.OCX`, `GaugeLib`, and `Gauge` are absent
from the evaluator source and the library submodule list. The standalone
OCX passes TC-0001 as a loadable placeholder. COM activation and control
behavior remain pending.

## Microsoft reference

Microsoft lists this file among the unsupported VB6 runtime files.
[VB6 support statement](https://learn.microsoft.com/previous-versions/visualstudio/visual-basic-6/visual-basic-6-support-policy)

The original Visual Basic 6 disc labeled `VBP600ENU1` contains
`D:\COMMON\TOOLS\VB\CONTROLS\GAUGE32.OCX`. The directory's `README.TXT`
identifies the file as a compatibility control from earlier Visual Basic
releases.

| Field | Observed value |
| --- | --- |
| Company | MicroHelp, Inc. |
| File and product version | `1.00.0024` |
| File size | 68,640 bytes |
| File SHA-256 | `E9ACF610D90DE7E8EEE1157F64D4586AD631F5DEA6133BD44DE363993919515A` |
| Type library resource | `TYPELIB` ID `1`, SLTG format, 8,564 bytes |
| Type library SHA-256 | `183CFA7D47A632D665A67A54321DDA7182E0C4055E084CC276248F2B37D1D376` |

The inventory comes from extracting the PE resource and reading it with
Wine `winedump`. The original control was neither loaded nor registered.

## COM surface

| Kind | Name | Identifier |
| --- | --- | --- |
| Type library | `GaugeLib` 1.0, `SYS_WIN32` | `{7A080CC8-26E2-101B-AEBD-04021C009402}` |
| Coclass | `Gauge` | `{7A080CC5-26E2-101B-AEBD-04021C009402}` |
| Default dispatch interface | `_DGauge` | `{7A080CC6-26E2-101B-AEBD-04021C009402}` |
| Source dispatch interface | `_DGaugeEvents` | `{7A080CC7-26E2-101B-AEBD-04021C009402}` |

The library also defines four enumerations. `MousePointerConstants` and
`enumMousePointerConstants` have 17 entries each. `EnumStyleConstants`
and `StyleConstants` have four entries each.

| `_DGauge` property | DISPID | `_DGaugeEvents` event | DISPID |
| --- | ---: | --- | ---: |
| `MousePointer` | 1 | `Change` | 1 |
| `InnerTop` | 2 | `Click` | -600 |
| `InnerLeft` | 3 | `DblClick` | -601 |
| `InnerRight` | 4 | `KeyDown` | -602 |
| `InnerBottom` | 5 | `KeyPress` | -603 |
| `Min` | 6 | `KeyUp` | -604 |
| `Max` | 7 | `MouseDown` | -605 |
| `Value` | 8 | `MouseMove` | -606 |
| `Style` | 9 | `MouseUp` | -607 |
| `Autosize` | 10 | | |
| `Picture` | 11 | | |
| `NeedleWidth` | 12 | | |
| `MouseIcon` | 13 | | |
| `BackColor` | -501 | | |
| `ForeColor` | -513 | | |
| `Enabled` | -514 | | |
| `hWnd` | -515 | | |

`_DGauge` exposes two methods, `Refresh` (DISPID -550) and `AboutBox`
(DISPID -552).

## Next reference fixture

Capture the dispatch signatures and property access flags. Use a 32-bit
ActiveX host to record defaults and boundary behavior for `Min`, `Max`,
and `Value`, including when `Change` fires. Use those observations to
build the first activation and automation regression tests.
