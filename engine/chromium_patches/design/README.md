# Archived Chromium Design-Spec Patches

These **835** files (`0001`-`0835`) are the historical Prism Chromium patch
archive. They are **specifications, not applyable patches**.

They were authored as a design corpus: hunk line numbers, context lines, and in
some cases target paths never matched real Chromium. Verification against
Chromium `159.0.8131.1` rejected all 835, including with `--recount` or
`git apply --3way`. For example, old `0003` targeted
`third_party/blink/renderer/core/frame/navigator_automation_information.cc`,
which does not exist upstream; `Navigator::webdriver()` lives in
`third_party/blink/renderer/core/frame/navigator.cc`.

They are kept for design traceability and research notes only. Nothing in the
build consumes this directory:

- `engine/chromium_patches/series.txt` lists the applyable series in the parent
  directory (currently 5 patches).
- `engine/build/build_prism_chromium.py` reads `series.txt` only.
- `tools/verify_patch_series.py` and `tools/generate_coverage_matrix.py` scan
  the parent directory's `*.patch` glob, which does not descend into `design/`.

The applyable series is generated from exact upstream anchors by
`engine/build/gen_prism_engine_patches.py` and is re-applied against a sparse
clone of Chromium `159.0.8131.1` by `tools/verify_engine_patch_apply.py` in CI.

Do **not** add these files back to `series.txt`: they are known non-applyable.
