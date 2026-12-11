# Archived Gecko Design-Spec Patches

These **830** files (`0001`-`0830`) are the historical Prism Gecko patch
archive. They are **specifications, not applyable patches**.

They were authored as a design corpus: hunk line numbers, context lines, and in
some cases target paths never matched Firefox. Verification against
`FIREFOX_159_0_RELEASE` rejected all 830, including with `--recount` or
`git apply --3way`.

They are kept for design traceability and research notes only. Nothing in the
build consumes this directory:

- `engine/gecko_patches/series` lists the applyable series in the parent
  directory (currently 3 patches).
- `engine/build/build_prism_gecko.py` reads `series` only.
- `tools/verify_patch_series.py` and `tools/generate_coverage_matrix.py` scan
  the parent directory's `*.patch` glob, which does not descend into `design/`.

The applyable series is generated from exact upstream anchors by
`engine/build/gen_prism_engine_patches.py` and is re-applied against a sparse
clone of `FIREFOX_159_0_RELEASE` by `tools/verify_engine_patch_apply.py` in CI.

Do **not** add these files back to `series`: they are known non-applyable.
