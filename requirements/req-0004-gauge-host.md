# REQ-0004 — Gauge view and input

**Content type:** Project requirement

**Status:** Implemented

The Gauge shall support windowed ActiveX hosts and render four gauge
styles. It shall dispatch the original mouse and keyboard event IDs
with the declared Automation argument types.

## Verification

`TC-0004` checks each style through IViewObject. It attaches the
control to an ActiveX host and verifies mouse, keyboard, and Enabled
behavior in the child window.
