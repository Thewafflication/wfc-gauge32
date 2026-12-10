# Gauge32 face library

![Gauge32 face catalog](catalog.png)

These seven original 24-bit BMPs work with the Gauge control's
`Picture` property in both VB6 and WFC. Each file contains a fixed face.
Gauge draws the needle or fill using the current `Value`.

| Bitmap | Style | Min to Max | Native size | Inner insets, L/T/R/B |
| --- | ---: | --- | --- | --- |
| `clock-60.bmp` | 3, circular | 0 to 60 | 224 × 224 | 20/20/20/20 |
| `clock-12.bmp` | 3, circular | 0 to 720 minutes | 224 × 224 | 20/20/20/20 |
| `dial-percent.bmp` | 3, circular | 0 to 100 | 224 × 224 | 20/20/20/20 |
| `pressure-160-psi.bmp` | 2, semicircular | 0 to 160 psi | 300 × 180 | 18/20/18/28 |
| `horizontal-level.bmp` | 0, horizontal | 0 to 100% | 320 × 96 | 24/16/24/49 |
| `tank-level.bmp` | 1, vertical | 0 to 100% | 144 × 180 | 24/26/72/22 |
| `thermometer-celsius.bmp` | 1, vertical | 0 to 100 °C | 144 × 180 | 42/26/82/22 |

Keep the face's aspect ratio and scale the insets with the control
when resizing. `Autosize = True` can size a hosted control to its
picture. With VB6's Gauge inserted, apply a face like this.

```vb
With Gauge1
    .Style = 3
    .Min = 0
    .Max = 60
    .InnerLeft = 20
    .InnerTop = 20
    .InnerRight = 20
    .InnerBottom = 20
    Set .Picture = LoadPicture(App.Path & "\faces\clock-60.bmp")
    .Autosize = True
    .Value = Second(Now)
End With
```

Use a timer to refresh `Value`. The 12-hour face can display an hour
hand with `(Hour(Now) Mod 12) * 60 + Minute(Now)`. Each Gauge draws one
pointer. The full-circle percent dial shares its 0 and 100 position
at twelve o'clock.

The faces use legible ticks, explicit units, and a neutral palette.
These are original display assets. ANSI/ISA-101.01 provides guidance for
HMI design and usability. IEC 61131-3 defines PLC programming languages.
ANSI/ISA-5.1 covers instrumentation symbols for engineering drawings.
ASME B40.100 covers physical pressure gauges and their attachments.
[ISA-101](https://www.isa.org/standard/isa-101-01) ·
[IEC 61131-3](https://webstore.iec.ch/en/publication/68533) ·
[ISA-5.1](https://www.isa.org/standard/isa-5-1) ·
[ASME B40.100](https://www.asme.org/codes-standards/find-codes-standards/b40-100-pressure-gauges-gauge-attachments)

To regenerate the artwork from the repository, run
`python tools/New-Faces.py` with Pillow 13.0.0 and Windows Segoe UI.
The generator uses the installed font when rendering the bitmaps.
