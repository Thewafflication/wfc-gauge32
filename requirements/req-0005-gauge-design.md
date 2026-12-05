# REQ-0005 — Gauge design-time support

**Content type:** Project requirement

**Status:** Implemented

The OCX shall self-register GaugeLib and both original class IDs. The
Gauge shall expose its property page and the stock picture and color
pages. The custom property page shall apply valid Gauge property edits
and reject invalid ranges.

## Verification

`TC-0005` exercises both classes and the live property page. It calls
per-user registration and unregistration in an isolated registry root.
