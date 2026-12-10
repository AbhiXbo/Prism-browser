<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — 1,005-Patch Dual-Engine Milestone & Coherence Architecture

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary DRM blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Scope:** Clean-room technical architecture for Prism Browser's **1,005-patch dual-engine milestone** (`505` Chromium M159 `0001`–`0505` + `500` Gecko 159 `0001`–`0500`), **Tor Browser** RFP / Letterboxing / FPI / Font Visibility mappings, **Wayfern-inspired** bundled OS font registry & subframe commit timing coherence, **WebGPU WGSL** subgroup coherence, and the **35-module ISO C++20 overlay** + **20-symbol C-ABI** (`libprism_engine.so`).

---

## 1. Architectural Invariants & Milestone Summary

Prism Browser enforces a permanently locked two-layer native architecture: a shared ISO C++20 engine overlay (`engine/src_overlay/prism/`) linked into both **Chromium M159** and **Gecko 159** patch series and exported through a flat C-ABI (`engine/ffi/libprism_engine.so`), paired with a native C++20 loopback control-plane daemon (`daemon/prismd`) and Flutter/Kotlin/Swift clients. Every browser-visible fingerprint surface is normalized in native C++20 before values cross into JavaScript or layout engines, anchored to verified real-device physical captures rather than synthetic random noise.

| Architecture Dimension | Verified Baseline (`v0.1.0-alpha.64`, Wave 11) | 1,005-Patch Milestone Target (Wave 12) | Authoritative Source Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `490` patches (`0001`–`0490`) | **`505` patches (`0001`–`0505`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `485` patches (`0001`–`0485`) | **`500` patches (`0001`–`0500`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `975` clean-room patches | **`1,005` clean-room patches** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (extended coherence APIs) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `18` symbols (`prism_cabi.h`) | **`20` symbols** (`+2` coherence verifiers) | `engine/ffi/prism_cabi.{h,cc}` |
| **Build & Warning Discipline** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

### Profile Loading & Seed Domain Separation

All 35 overlay modules consume an immutable `PrismRuntimeProfile` loaded once at process startup by Module #35 (`engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) via `--prism-profile=<path>` (`PrismProfileLoader::kCliSwitchPrefix`) or `PRISM_PROFILE_PATH` (`kEnvVarName`), propagated into renderer, GPU, network, and worker child processes via `BuildChildProcessSwitch`. Deterministic perturbations are domain-separated across subsystems using explicit 64-bit SipHash tags (`prism::seed_domain::kCanvas2D`, `kWebGL`, `kWebAudio`, `kClientRects`) so no cross-API correlation can recover a profile seed.

---

## 2. 1,005-Patch Dual-Engine Series Architecture (`505` Chromium + `500` Gecko)

Both patch series maintain strict functional parity across Blink/Net/CC/GPU (Chromium M159) and DOM/Layout/Gfx/Netwerk/JS (Gecko 159). The 5-patch offset between Chromium (`0001`–`0505`) and Gecko (`0001`–`0500`) originates in the `0101`–`0260` / `0101`–`0255` Chromium-specific Blink/Mojo plumbing segment; all subsequent waves advance in lockstep (`+15` Chromium / `+15` Gecko per wave).

| Series Segment | Chromium M159 Slots | Gecko 159 Slots | Count | Core Architectural Coverage |
| :--- | :--- | :--- | :---: | :--- |
| **Core & Cross-Layer Foundation** | `0001`–`0100` | `0001`–`0100` | 200 | Profile loader, child-process propagation, TLS/JA4/HTTP2/QUIC, Canvas/WebGL/WebGPU/Audio determinism, fonts, screen, WebRTC, isolated-world automation |
| **Extended DOM, Media & Storage** | `0101`–`0260` | `0101`–`0255` | 315 | WebGL2/WebGPU limits, `Intl`/ICU locale parity, CSS media queries (`prefers-*`, gamut, pointer), Client Hints, Worker/ServiceWorker cross-realm coherence |
| **FPI, Hardware Bus & Tor/Wayfern Base** | `0261`–`0325` | `0256`–`0320` | 130 | Network/storage FPI partitioning, WebUSB/HID/Bluetooth/Serial/MIDI/NFC/XR gates, bundled OS font registry (`0321`/`0316`), portable key derivation (`0322`/`0317`), subframe letterbox commit (`0323`/`0318`), shader cache warmup (`0324`/`0319`), telemetry guard (`0325`/`0320`) |
| **Waves 1–5 Expansion** | `0326`–`0400` | `0321`–`0395` | 150 | HSTS/TLS-ticket/Alt-Svc/DNS/OCSP/SW/CORS/WebLocks/WebSocket/SSE FPI; RFP screen/CSS/RAF/pointer/timing/geolocation coarsening; cross-OS font fallback, WebGL2 precision, WebAudio FFT/latency, WebGPU preferred format |
| **Waves 6–10 Expansion** | `0401`–`0475` | `0396`–`0470` | 150 | `CacheStorage`/ECH/CT-SCT/QUIC 0-RTT/WebTransport/CHIPS/Bounce-tracking FPI; OS-bundled local font enumeration (`0451`/`0446`), subframe commit timing coarsening (`0454`/`0449`), WebGPU workgroup/storage-texture limits (`0440`, `0468`/`0463`), WebGL2 color attachments, CSS color-gamut & `prefers-contrast` RFP |
| **Wave 11 Expansion (Baseline `975`)** | `0476`–`0490` | `0471`–`0485` | 30 | `CookieStore`/Background Fetch & Sync/HTTP Cache `Vary`/DoH bootstrap/`PushManager` FPI; Canvas conic gradient, WebGL2 anisotropy, WebGPU bind-group limits, `prefers-reduced-transparency`, window outer dimensions letterbox clamp (`0485`/`0480`); WebAudio `DynamicsCompressorNode`, `Intl.ListFormat`, `performance.measure`, WebAuthn PRF, `MediaSession` coarsening |
| **Wave 12 Milestone (`1,005` Target)** | **`0491`–`0505`** | **`0486`–`0500`** | **30** | **Cross-engine closure of the 1,005-patch milestone (detailed below)** |
| **Total** | **`505` (`0001`–`0505`)** | **`500` (`0001`–`0500`)** | **`1,005`** | **Full dual-engine clean-room coherence across all web surfaces** |

### Wave 12 Milestone Slot Allocation (`+15` Chromium `0491`–`0505` / `+15` Gecko `0486`–`0500`)

| Group | Chromium M159 | Gecko 159 | Target Coherence Surface |
| :--- | :--- | :--- | :--- |
| **Tor RFP & FPI Closure (5 pairs)** | `0491`–`0495` | `0486`–`0490` | `0491`/`0486`: `ReportingObserver` & NEL/CSP report profile partition; `0492`/`0487`: `StorageBucket` & `Cache` quota FPI bucketization; `0493`/`0488`: `NetworkInformation` downlink/RTT RFP quantization; `0494`/`0489`: `Document.browsingTopics` / Protected Audience hard suppression; `0495`/`0490`: `NavigationHistoryEntry` & BFcache cross-profile isolation |
| **Wayfern Font & Commit Timing Closure (5 pairs)** | `0496`–`0500` | `0491`–`0495` | `0496`/`0491`: Bundled OS font registry `FontFaceSet.ready` & `@font-face local()` strict allowlist gate; `0497`/`0492`: Cross-OS fallback metric parity (`ascent`/`descent`/`lineGap` locking); `0498`/`0493`: Compositor subframe commit & `DocumentTimeline` tick coarsening (`CoarsenSubframeCommitMs`); `0499`/`0494`: `requestVideoFrameCallback` media-presentation timestamp quantization; `0500`/`0495`: `VisualViewport` pinch/zoom & letterboxed `outerWidth`/`outerHeight` invariant enforcement |
| **WebGPU WGSL Subgroup & Compute Closure (5 pairs)** | `0501`–`0505` | `0496`–`0500` | `0501`/`0496`: `GPUAdapterInfo` `subgroupMinSize`/`subgroupMaxSize` tier anchoring; `0502`/`0497`: WGSL `subgroupBallot()` upper-lane bitmasking (`NormalizeSubgroupBallot`); `0503`/`0498`: WGSL `subgroupBroadcast`/`subgroupShuffle` canonical lane-width enforcement; `0504`/`0499`: WGSL `f32`/`f16` subnormal flush-to-zero & non-FMA contraction guard; `0505`/`0500`: WebGPU `GPUDevice` feature/limit negotiation coherence (`NegotiateDevice`) |

---

## 3. Tor Browser Clean-Room Architectural Mappings

Prism Browser re-architects four foundational Tor Browser anti-fingerprinting pillars in clean-room ISO C++20 (`MIT OR Apache-2.0`)—preserving behavioral defenses while replacing single-crowd uniformity with real-device-anchored profile coherence so profiles do not stand out as synthetic outliers:

| Tor Browser Pillar | Upstream Threat Model | Prism Clean-Room C++20 Architecture | Primary Overlay & Patch Touchpoints |
| :--- | :--- | :--- | :--- |
| **Resist Fingerprinting (RFP)** | High-resolution timers, hardware concurrency/memory probes, CSS media-query leaks, audio/canvas/SVG micro-variations, and locale/timezone skew. | Deterministic profile-anchored clamping: `MonotonicTimingClamper` (`0.1 ms` quantum, `0.025 ms` bounded SipHash jitter, lock-free atomic monotonic floor), quantized `requestAnimationFrame` & `performance.measure`, CSS media-query anchoring (`prefers-color-scheme`, `prefers-reduced-motion`, `prefers-contrast`, `prefers-reduced-transparency`, `color-gamut`), and non-FMA audio/canvas determinism. | `prism_performance_timing`, `prism_screen_viewport`, `prism_keyboard_css_color`, `prism_audio_farbler`, `prism_canvas_farbler`; Chromium `0326`–`0490`, Gecko `0321`–`0485` |
| **Letterboxing** | Window inner/outer viewport dimensions, chrome insets, and screen-to-window deltas uniquely identifying desktop setups and taskbars. | `prism::timing::ComputeLetterboxedViewport(inner_w, inner_h, step_x=200, step_y=100)` floors inner dimensions to `200×100` increments (never exceeding available viewport), paired with `prism_screen_viewport` OS-coherent chrome/taskbar offsets and `outerWidth`/`outerHeight` letterbox clamping (`0485`/`0480`) + subframe commit alignment (`0323`/`0318`). | `prism_performance_timing`, `prism_screen_viewport`; Chromium `0323`, `0485`, `0500`; Gecko `0318`, `0480`, `0495` |
| **First-Party Isolation (FPI)** | Cross-site tracking via shared HTTP/TLS/QUIC pools, HSTS/Alt-Svc/OCSP caches, `CookieStore`, CHIPS, `CacheStorage`, DoH bootstrap, `BackgroundFetch`, `PushManager`, and WebAuthn PRF. | Every network, storage, and credential key is extended with the 5-tuple `(profile_id, top_level_site, ancestor_chain_bit, origin, proxy_chain_id)`. Direct host UDP/TCP port-53 DNS is disabled in favor of proxy-routed DoH bootstrap (`0479`/`0474`), and portable per-profile key derivation (`0322`/`0317`) isolates encrypted cookie/credential stores on disk. | `prism_tls_ja4_profile`, `prism_storage_quota`, `prism_autofill_isolation`, `prism_webauthn_fido2_guard`; Chromium `0261`–`0322`, `0476`–`0480`, `0489`; Gecko `0256`–`0317`, `0471`–`0475`, `0484` |
| **Font Visibility** | Host-installed third-party fonts (`local()` CSS rules, `FontFaceSet.check()`, `queryLocalFonts()`, and canvas `measureText` fallback probing) exposing exact OS patch level and installed software. | Replaces host OS font enumeration with a closed, per-OS bundled font catalog (`IsFontAllowedInOsBundle`) enforced across Blink/Skia and Gecko/Gfx. Host user fonts are invisible to web content; exposed font counts are clamped to `[8, 64]` (`ClampExposedFontCount`), eliminating both host-font leakage and suspicious zero-font anomalies. | `prism_fonts_metrics`; Chromium `0321`, `0451`, `0496`; Gecko `0316`, `0446`, `0491` |

---

## 4. Wayfern-Inspired Bundled OS Font Registry & Subframe Commit Timing Coherence

Inspired by Wayfern's cross-OS fidelity research (re-implemented 100% clean-room in C++20), Prism Browser closes two subtle cross-platform side channels that defeat naive header or canvas spoofing: **host font fallback discrepancies** and **compositor subframe commit timing jitter**.

### 4.1 Bundled OS Font Registry & Deterministic Fallback (`prism::fonts`)

Implemented in `engine/src_overlay/prism/fonts/prism_fonts_metrics.{h,cc}` and wired into Chromium (`0321`, `0451`, `0496`–`0497`) and Gecko (`0316`, `0446`, `0491`–`0492`):

- **Closed Per-OS Catalogs:** Four immutable, sorted compile-time catalogs represent real stock OS installations, plus `13` CSS generic families (`kGenericFontFamilies`):
  - `TargetOS::kWindows11`: `81` stock families (`kWindows11Catalog`)
  - `TargetOS::kMacOS15Sequoia`: `114` stock families (`kMacOS15SequoiaCatalog`)
  - `TargetOS::kUbuntuLinux`: `54` stock families (`kUbuntuLinuxCatalog`)
  - `TargetOS::kAndroid15`: `47` stock families (`kAndroid15Catalog`)
- **Strict Bundle Enforcement:**
  - `IsFontAllowedInOsBundle(os_family, font_family)` rejects control characters, empty tokens, and generic aliases when validating concrete local fonts (`allow_generic = false`).
  - `IsBundledFontAllowedForOs(os_family, font_family)` validates CSS font-stack resolution (`allow_generic = true`).
  - `ResolveCrossOsFallbackFamily(os_family, requested_family)` performs binary search (`std::lower_bound`) on the target OS catalog and deterministically maps missing families by typography category (`sans-serif`, `serif`, `monospace`, etc.) to the target OS's canonical default—preventing a Linux host emulating Windows 11 from falling back to `DejaVu Sans` instead of `Segoe UI` / `Arial`.
- **Bounded Subpixel Metric Normalization:** `NormalizeTextMetrics` applies SipHash-keyed, channel-separated deltas bounded to `±0.02 px` (`kDefaultMaxPerturbationPx = 0.02`) across `width`, `actualBoundingBoxAscent/Descent`, and `fontBoundingBoxAscent/Descent`, keyed by `(profile_seed, origin, font_family, text)`.

### 4.2 Subframe Commit Timing & Compositor Coherence (`prism::timing`)

Implemented in `engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}` and wired into Chromium (`0323`, `0454`, `0498`–`0499`) and Gecko (`0318`, `0449`, `0493`–`0494`):

- **Subframe Commit Coarsening:** `CoarsenSubframeCommitMs(raw_ms, resolution_ms)` clamps the requested resolution into `[0.1 ms, 10.0 ms]` (`kMinSubframeCommitResolutionMs = 0.1`, `kMaxSubframeCommitResolutionMs = 10.0`), snaps subframe compositor commit timestamps via `std::floor(raw_ms / safe_resolution) * safe_resolution`, and caps bucket indices at `(1ULL << 53) - 2ULL` (`kMaxSafeBucketIndex`) to prevent IEEE-754 double precision loss.
- **VSync / rAF Alignment:** `QuantizeRafTimestampMs(raw_ms, refresh_hz)` clamps display refresh rates to `[1.0, 1000.0]` Hz (default `60.0` Hz) and snaps `requestAnimationFrame` timestamps to exact `1000.0 / safe_hz` frame-period multiples so cross-origin iframes and top-level documents observe coherent compositor ticks without leaking host GPU frame-pacing micro-jitter.
- **Lock-Free Monotonic Clocks & Cross-Origin Clamping:** `MonotonicTimingClamper` enforces non-decreasing `performance.now()` (`0.1 ms` quantum, `0.025 ms` max SipHash jitter, `kMaxJitterRatio = 0.45`) and `AudioContext.currentTime` (`0.001 s` quantum, `0.00025 s` max jitter) via an atomic `compare_exchange_weak` floor loop; `ShouldClampResourceTimingCrossOrigin(same_origin, timing_allow_origin)` zeroes sub-resource timing breakdowns whenever `Timing-Allow-Origin` is absent.

---

## 5. WebGPU WGSL Subgroup & Precision Coherence

WebGPU's `subgroups` extension (`subgroup_size`, `subgroupBallot()`, `subgroupBroadcast()`) and IEEE-754 shader edge cases (subnormals, FMA contraction, NaN payload bits, transcendental ULPs) can fingerprint exact GPU silicon (e.g., NVIDIA warp-32 vs. AMD wave-32/64 vs. Intel SIMD-8/16/32) even when `GPUAdapterInfo` strings are normalized.

Prism Browser resolves this in `engine/src_overlay/prism/webgpu_wgsl/prism_webgpu_wgsl_limits.{h,cc}` (`prism::webgpu_wgsl`, v`14.0.0-wave11`) alongside `engine/src_overlay/prism/webgpu/prism_webgpu_adapter.{h,cc}` (`prism::webgpu`) and Wave 12 patches `0501`–`0505` (Chromium) / `0496`–`0500` (Gecko):

### Hardware-Tier Subgroup & OS Coherence Matrix

| `GpuHardwareTier` | Coherent `OsPlatform` Pairing | `subgroup_min_size` | `subgroup_max_size` | `canonical_subgroup_size` | Key Anchored Capabilities |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `kNvidiaRtx` / `kNvidiaGtx` | Windows 10/11, Linux | `32` | `32` | **`32`** | `texture-compression-bc`, `shader-f16` (RTX), `subgroups`, `max_buffer_size` `2–4 GiB` |
| `kAmdRadeonRx` | Windows 10/11, Linux | `32` | `64` | **`32`** | Wave32 canonicalization; upper 32 lanes of 64-wide ballots masked |
| `kAppleM1`–`kAppleM4` | macOS (`kMacOS` only) | `32` | `32` | **`32`** | Metal SIMD-group 32; `IsCoherentOsGpuPair` rejects non-macOS pairings |
| `kIntelIrisXe` | Windows 10/11, Linux | `8` | `32` | **`16`** | Variable SIMD8/16/32 anchored to canonical `16`-lane subgroup profile |

### Deterministic WGSL Execution Invariants (`WgslPrecisionProfile`)

1. **Ballot Upper-Lane Masking (`NormalizeSubgroupBallot`):** Masks all bit positions `>= min(canonical_subgroup_size, 128)` across the 128-bit `std::array<uint32_t, 4>` (`vec4<u32>`) ballot result when `mask_subgroup_ballot_upper_lanes == true`, preventing host wider-wave hardware from setting stray high bits.
2. **Floating-Point & Transcendental Canonicalization (`NormalizeWgslF32`):** Enforces `f32_subnormals = SubnormalMode::kFlushToZero`, `f16_subnormals = SubnormalMode::kFlushToZero`, `disable_fma_contraction = true`, `canonicalize_nan_payloads = true`, `transcendental_quantize_bits = 2`, and `max_transcendental_ulp = 3`.
3. **Coherent OS-GPU Negotiation (`ResolveCoherentTier`, `NegotiateDevice`, `ValidateProfile`):** Automatically coerces impossible OS/GPU pairs (e.g., Apple M3 on Windows 11) via `SelectDeterministicTierForOs(os, session_seed)`, validates every `requestDevice()` limit/feature request against the anchored adapter ceiling, and produces a deterministic 64-bit coherence hash via `ComputeProfileFingerprint`.

---

## 6. 35-Module ISO C++20 Overlay Architecture (`engine/src_overlay/prism/`)

All 35 modules are compiled with zero external runtime dependencies beyond the C++20 standard library and are shared identically by Chromium M159 (`BUILD.gn`), Gecko 159 (`moz.build`), and `libprism_engine.so`:

| Domain | Count | Overlay Modules (`engine/src_overlay/prism/<subdir>/<module>.{h,cc}`) |
| :--- | :---: | :--- |
| **Core Loader & Identity** | 4 | `profile_loader/prism_profile_loader`, `ua/prism_ua_metadata`, `intl/prism_intl_collator_locale`, `timezone/prism_timezone_icu` |
| **Graphics, Canvas & GPU** | 5 | `canvas/prism_canvas_farbler`, `webgl/prism_webgl_limits`, `webgl2/prism_webgl2_shader_precision`, `webgpu/prism_webgpu_adapter`, `webgpu_wgsl/prism_webgpu_wgsl_limits` |
| **Fonts, Layout & Display** | 4 | `fonts/prism_fonts_metrics`, `rects/prism_client_rects`, `screen/prism_screen_viewport`, `keyboard_css/prism_keyboard_css_color` |
| **Timing, Math & Biometrics** | 4 | `timing/prism_performance_timing`, `math/prism_math_float_precision`, `cursor_biometrics/prism_cursor_biometrics`, `wasm_simd/prism_wasm_simd_threads` |
| **Network, TLS & WebRTC** | 4 | `tls/prism_tls_ja4_profile`, `socks5_media_caps/prism_socks5_rfc1929_media_caps`, `webrtc/prism_webrtc_sdp`, `webrtc_codec/prism_webrtc_codec_caps` |
| **Audio, Media & Speech** | 5 | `audio/prism_audio_farbler`, `media/prism_media_devices`, `webcodecs/prism_webcodecs_hardware`, `speech/prism_speech_voices_synth`, `plugins/prism_pdf_plugin_mime` |
| **Storage, Vault & Hardware Gates** | 9 | `storage/prism_storage_quota`, `autofill_vault/prism_autofill_isolation`, `clipboard/prism_clipboard_notifications`, `geolocation/prism_geolocation_coords`, `sensors/prism_sensor_permission_api`, `secondary/prism_battery_gamepad_speech`, `peripheral/prism_usb_hid_bluetooth`, `hardware_bus/prism_nfc_serial_midi_guard`, `webauthn_fido2/prism_webauthn_fido2_guard` |

---

## 7. 20-Symbol C-ABI Design (`libprism_engine.so`)

`engine/ffi/libprism_engine.so` exposes a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (Flutter Desktop), Kotlin JNI (Android), and Swift C-interop (iOS). All functions are exception-safe across the C boundary and return standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdict integers (`1` = coherent/allowed, `0` = rejected/blocked, `< 0` = error).

| # | Exported C-ABI Symbol | Status | Backing C++20 Module & Coherence Contract |
| :-: | :--- | :---: | :--- |
| 1 | `prism_engine_version(void)` | Implemented | Returns static semantic version string (`const char*`) |
| 2 | `prism_engine_module_count(void)` | Implemented | Returns compiled overlay module count (`35`) |
| 3 | `prism_biometrics_generate_trajectory(...)` | Implemented | `prism_cursor_biometrics` — deterministic human-like cursor trajectory JSON into caller-owned buffer |
| 4 | `prism_autofill_check_scope(...)` | Implemented | `prism_autofill_isolation` — verifies strict `(profile_id, origin)` credential isolation |
| 5 | `prism_webauthn_test_isolation(...)` | Implemented | `prism_webauthn_fido2_guard` — verifies cross-profile WebAuthn RP-ID isolation |
| 6 | `prism_hardware_bus_is_blocked(surface_id)` | Implemented | `prism_nfc_serial_midi_guard` — checks WebNFC/Serial/MIDI/USB/HID/BT surface gate |
| 7 | `prism_canvas_verify_determinism(seed, w, h)` | Implemented | `prism_canvas_farbler` — verifies repeatable SipHash Canvas2D perturbation |
| 8 | `prism_tls_validate_ja4_profile(os_family)` | Implemented | `prism_tls_ja4_profile` — validates OS-coherent JA4/TLS cipher/ALPN fingerprint |
| 9 | `prism_audio_verify_determinism(seed, rate)` | Implemented | `prism_audio_farbler` — verifies repeatable WebAudio render-quantum determinism |
| 10 | `prism_fonts_verify_os_allowlist(os, font)` | Implemented | `prism_fonts_metrics` — checks OS-bundled font allowlist membership |
| 11 | `prism_rects_verify_determinism(seed, w, h)` | Implemented | `prism_client_rects` — verifies repeatable DOM `ClientRects` subpixel rounding |
| 12 | `prism_webrtc_check_policy(policy_name)` | Implemented | `prism_webrtc_sdp` — validates `disable_non_proxied_udp` / `proxy_only` policy |
| 13 | `prism_timezone_validate_iana(tz_name)` | Implemented | `prism_timezone_icu` — validates IANA timezone identifier coherence |
| 14 | `prism_screen_validate_geometry(w, h, dpr)` | Implemented | `prism_screen_viewport` — validates OS-coherent screen dimensions & DPR |
| 15 | `prism_webgl_validate_pair(os, renderer)` | Implemented | `prism_webgl_limits` — validates coherent OS/GPU WebGL vendor-renderer pair |
| 16 | `prism_ua_validate_coherence(os, ua)` | Implemented | `prism_ua_metadata` — validates User-Agent & Client-Hints OS coherence |
| 17 | `prism_storage_validate_quota_tier(mem, quota)` | Implemented | `prism_storage_quota` — validates memory-tier-coherent storage quota ceiling |
| 18 | `prism_timing_clamp_microseconds(raw_ms, out)` | Implemented | `prism_performance_timing` — clamps raw timestamp to RFP timing quantum |
| **19** | **`prism_webgpu_validate_subgroup_coherence(os, tier, min_sz, max_sz)`** | **Wave 12 Target** | **`prism_webgpu_wgsl_limits` — verifies OS/GPU tier pairing, `canonical_subgroup_size`, and ballot mask coherence** |
| **20** | **`prism_timing_coarsen_subframe_commit(raw_ms, res_ms, out_ms)`** | **Wave 12 Target** | **`prism_performance_timing` — exports `CoarsenSubframeCommitMs` (`[0.1, 10.0]` ms) for FFI & `prismd` diagnostics** |

---

## 8. Verification & Clean-Room Compliance Gates

Every Wave 12 patch, overlay extension, and C-ABI symbol addition must pass all repository-root verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Native C++20 Compilation (`make engine`):** Rebuilds `engine/ffi/libprism_engine.so` across all 35 overlay modules with `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC`.
2. **Engine Unit, Thread-Safety & C-ABI Stress Suites (`make -C engine/tests test`):** Runs overlay module tests (`test_prism_cpp20_overlay_modules.cc`), adversarial memory/latency stress (`test_prism_cpp20_adversarial_stress.cc`, `test_prism_cpp20_memory_and_latency.cc`), multi-threaded race checks (`cpp_engine_v006_thread_safety_test.cc`), and progressive C-ABI symbol stress harnesses (`cpp_engine_v007_cabi_stress_test.cc` through `20`-symbol Wave 12 verification).
3. **Six-Gate CI & Clean-Room Audit (`make check`):** Executes `verify_patch_series` (validating sequential numbering, non-duplication, and clean-room headers across all `1,005` patches), `validate_capture_corpus` (real-device physical capture coherence & synthetic contradiction rejection), `audit_repo_qa` (`MIT OR Apache-2.0` license purity, zero copyleft/DRM/JS-injection), `generate_coverage_matrix`, `generate_sbom` (`docs/SBOM_V010.json`), and `unittest_suite`.
