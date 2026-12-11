<!-- Copyright 2026 Prism Browser Contributors. SPDX-License-Identifier: MIT OR Apache-2.0 -->
# Prism Browser — Documentation Index

Clean navigation index for the Prism Browser repository (`v0.1.0-alpha.90`).

## 1. Architecture & Roadmap
- [`ROADMAP.md`](ROADMAP.md) — Engineering milestones (M1–M4), testing gap matrix, and once-daily GitHub sync policy.
- [`ARCHITECTURE_OVERVIEW.md`](ARCHITECTURE_OVERVIEW.md) — Permanently locked 2-Layer Native C++20 (`engine/` + `daemon/prismd`) + Flutter (`app/`) architecture.
- [`CHROMIUM_A_TO_Z_CPP_MAP.md`](CHROMIUM_A_TO_Z_CPP_MAP.md) — C++20 native overlay hook map for Chromium M159 & Gecko 159.
- [`MOBILE_ARCHITECTURE.md`](MOBILE_ARCHITECTURE.md) — Android Kotlin + iOS Swift companion architecture and Apple WebKit compliance boundary.
- [`REAL_DEVICE_FIDELITY_SPEC.md`](REAL_DEVICE_FIDELITY_SPEC.md) — Real-device hardware anchor & capture corpus (`410` captures, `44` anchors).

## 2. Build, Runners & Troubleshooting
- [`BUILD_GUIDE.md`](BUILD_GUIDE.md) — Local build & test instructions (`make`, CMake, Flutter).
- [`CROSS_PLATFORM_BUILD.md`](CROSS_PLATFORM_BUILD.md) — Linux, Windows (MSVC/MinGW), and macOS native build matrix.
- [`FLUTTER_DESKTOP_GUIDE.md`](FLUTTER_DESKTOP_GUIDE.md) — Flutter Desktop Studio (`1440×900`, Obsidian Dark / Crisp Light, `Ctrl/Cmd+K` Command Palette).
- [`DESKTOP_RUNNERS_AUDIT.md`](DESKTOP_RUNNERS_AUDIT.md) — Windows/Linux/macOS desktop runner configuration audit.
- [`TROUBLESHOOTING.md`](TROUBLESHOOTING.md) — Common build, C++20 toolchain, and loopback daemon troubleshooting.

## 3. API, Security & Release Governance
- [`PRISMD_API_REFERENCE.md`](PRISMD_API_REFERENCE.md) & [`API_REFERENCE.md`](API_REFERENCE.md) — Loopback `127.0.0.1` `prismd` REST API contracts.
- [`SECURITY_AND_COMPLIANCE.md`](SECURITY_AND_COMPLIANCE.md) & [`SECURITY_HARDENING_V010.md`](SECURITY_HARDENING_V010.md) — Zero-JS-injection, AES-256-GCM vault, and `MIT OR Apache-2.0` clean-room policy.
- [`QA_AND_SECURITY_AUDIT.md`](QA_AND_SECURITY_AUDIT.md) — Automated QA gate verification & security audit results.
- [`RELEASE_CHECKLIST_V010.md`](RELEASE_CHECKLIST_V010.md) — Pre-release verification checklist.
- [`SBOM_V010.json`](SBOM_V010.json) — CycloneDX 1.5 Software Bill of Materials.

## 4. Archives
- [`research/`](research/README.md) — Archived deep-dive engine research notes (`engine-research-01.md` .. `engine-research-34.md`, `coherence-architecture.md`).
- [`releases/`](releases/) — Historical alpha release notes.
