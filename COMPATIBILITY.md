# GAUGE32.OCX compatibility

## WFC baseline

At WFC `fb74f34`, `GAUGE32.OCX`, `GaugeLib`, and `Gauge` are absent
from the evaluator source and the library submodule list. The standalone
OCX implements COM activation and the Gauge automation surface.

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

Wine `winedump` identified the embedded SLTG resource. A 32-bit Windows
Automation reader verified the types, and an isolated COM probe used the
license supplied on the disc to observe runtime behavior. The reference
OCX was never registered.

## COM surface

| Kind | Name | Identifier |
| --- | --- | --- |
| Type library | `GaugeLib` 1.0, `SYS_WIN32` | `{7A080CC8-26E2-101B-AEBD-04021C009402}` |
| Coclass | `Gauge` | `{7A080CC5-26E2-101B-AEBD-04021C009402}` |
| Default dispatch interface | `_DGauge` | `{7A080CC6-26E2-101B-AEBD-04021C009402}` |
| Source dispatch interface | `_DGaugeEvents` | `{7A080CC7-26E2-101B-AEBD-04021C009402}` |
| Design-time property page | `GaugeLib.GaugePropPage.1` | `{C7D6D444-7FDE-101B-AFF8-00AA003E1700}` |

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

## Observed automation behavior

- `Min`, `Max`, and `Value` are signed 16-bit properties with defaults
  of `0`, `100`, and `0`. A valid range has `0 <= Min < Max`.
- Changing a bound clamps `Value` to the new range. `Change` fires when
  the effective value changes. A direct out-of-range assignment clamps
  `Value` and returns VB error 380 without firing `Change`.
- The four inner offsets default to 5. Negative offsets return VB error
  380. `NeedleWidth` also rejects zero and defaults to 1.
- `Style` accepts 0 through 3. `MousePointer` maps values above 15 to
  the custom pointer value 99 and rejects negative values.
- `Enabled` defaults to true, `Autosize` to false, `BackColor` to white,
  and `ForeColor` to black. Assigning `hWnd` returns VB error 383.
- `Picture` and `MouseIcon` expose standard OLE pictures. Assigning a
  bitmap to `MouseIcon` returns VB error 481.

## Observed persistence

The original `IPersistStreamInit` stream starts with version `0x10000`,
the extent in HIMETRIC, and the stock property flags `0x49`. Scalar
properties follow, then the face picture and mouse icon. Each image has
a one-byte presence marker and, when present, a standard OLE picture
stream. TC-0003 uses the original default and bitmap streams and checks
that the control can load and save both byte for byte.

The original also exposes `IPersistStorage` and `IPersistPropertyBag`.
Its property bag uses `_Version`, `_ExtentX`, `_ExtentY`, `_StockProps`,
and the named Gauge properties. Boolean values use `VT_BOOL`. Gauge
dimensions, ranges, style, and cursor values use `VT_I2` in this format.
The 32-bit reference probe called `IPersistPropertyBag::Save` with
`fSaveAllProperties` false and true. A sparse save always wrote the
version, extent, stock flags, and NeedleWidth. The sparse save also wrote
nondefault Value, BackColor, and Enabled, even on a second call after
clearing the dirty flag. A full save included the default scalar values.
TC-0003 covers sparse and full bags and reloads the sparse result.
The replacement also applies the Automation MouseIcon type restriction
when loading either persistence format. TC-0003 verifies that rejecting
a bitmap mouse icon leaves the current state and dirty flag intact.

## Host and design-time verification

TC-0004 checks horizontal and vertical fill and the two needle styles
through `IViewObject`. It attaches Gauge to a windowed ActiveX host and
tests mouse, keyboard, and `Enabled` behavior. Rendering and the About
dialog use WFC visuals.

TC-0005 checks discovery of the Gauge, picture, and color pages. It runs
valid and invalid edits against the custom page, then exercises the
per-user `DllInstall` path in a temporary registry root. Gauge preserves
the four original COM exports. `GaugeLib.Gauge` and `GaugeLib.Gauge.1`
identify the control class when registered.

The automation, persistence, and host fixtures run on x64 locally.
End-to-end VB6 IDE and existing form-project testing remains pending.
