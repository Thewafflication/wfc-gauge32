# REQ-0003 — Gauge persistence

**Content type:** Project requirement

**Status:** Implemented

The control shall load and save Gauge properties in the stream and
property-bag formats observed on Gauge 1.00.0024. Failed loads shall
preserve the current control state.

## Verification

`TC-0003` checks original stream fixtures, bitmap persistence, a
truncated stream, and legacy property bag names and types.
