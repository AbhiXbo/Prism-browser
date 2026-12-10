# GEMINI.md — Prism Browser Agent Shortcut

> **Primary Contract:** Follow [`AGENTS.md`](./AGENTS.md) verbatim. Never override or contradict `AGENTS.md`.

## Quick Non-Negotiables
- **Locked Stack:** `engine/` (C++20 35 modules + Chromium/Gecko patches + `libprism_engine`) + `daemon/` (`prismd` native C++20 binary) + `app/` (Flutter Desktop Windows/Linux/macOS + Mobile Android/iOS Companion) + `tools/` (Python Dev/CI only).
- **Forbidden:** No stack rewrites, no `app/web/`, no Python in the shipped end-user runtime, no JS fingerprint injection, no stock-Chrome faking, no copyleft code, no proprietary DRM.
- **License:** `MIT OR Apache-2.0` (100% clean-room).

## Fast Verification Commands
```bash
# Build native C++20 daemon & engine shared library
make -C daemon
make -C engine/ffi

# Validate hardware corpus, patches, and full E2E suite
python3 corpus/validate_corpus.py
python3 tools/verify_patch_series.py
python3 -m unittest discover -s tools/tests -p "test_*.py" -v
```
