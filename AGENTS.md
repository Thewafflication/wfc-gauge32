# wfc-gauge32 repository instructions

Work in this standalone repository. Use the parent WFC checkout as a
read-only reference unless the owner asks for an integration change.
Keep `wsp/` and `wcrt/` pinned through Git submodules.

Install the pinned tools from `requirements-dev.txt`, install
PSScriptAnalyzer 1.25.0, and run `pre-commit install`. Stage named paths
and use plain `git commit`. The hook opens the WFC progress window and runs
lint, the x64 Debug build, and CTest. Run one gate at a time across WFC
checkouts and wait for any running gate before building or editing.
GitHub Actions covers x86 and ARM64. This repository starts local.

Use stable `REQ-NNNN` and `TC-NNNN` identifiers for requirements and test
cases. Record reference evidence before making compatibility claims.
