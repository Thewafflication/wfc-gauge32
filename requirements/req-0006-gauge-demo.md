# REQ-0006 — Gauge demo

**Content type:** Project requirement

**Status:** Implemented

The standalone demo shall host four Gauge controls. A timer shall update
two controls, and the other two shall change in response to the Gauge
mouse and keyboard events. The demo shall load the OCX next to it without
requiring COM registration.

## Verification

`TC-0006` launches the demo with its normal controls in a hidden window.
It checks timer updates, pause and resume, and value changes caused by
mouse and keyboard events.
