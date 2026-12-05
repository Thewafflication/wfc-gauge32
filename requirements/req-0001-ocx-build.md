# REQ-0001 — Windows OCX build

**Content type:** Project requirement

**Status:** Implemented

The Windows build shall produce `gauge32.ocx` as a loadable PE DLL.
Its Windows version resource shall record the project version from
`VERSION` and the compatibility target from `TARGET`.

## Verification

`TC-0001` checks the build output filename, version resource, and loading
and unloading the DLL without registration.
