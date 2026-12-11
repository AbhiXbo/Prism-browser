<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 25 Deep Research & Clean-Room Architecture (`1,395/1,395` Dual-Engine Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,395/1,395` Dual-Engine Clean-Room Patch Series** (**`700` Chromium M159 milestone** `0001`–`0700` + **`695` Gecko 159** `0001`–`0695`) and **`46`-Symbol Native C-ABI (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the Wave 24 `1,365/1,365` baseline by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **WebGPU shader subgroup size anchor**, **Canvas 2D `TextMetrics` `actualBoundingBox`/`fontBoundingBox` `0.25 px` quantization**, **CSS `inverted-colors` & `prefers-reduced-transparency` OS anchor**, **`@font-palette-values`/COLRv1 bundled OS font registry clamp**, **SVG `feTurbulence` deterministic `float32` rounding**, **HTTP/3 QPACK max table capacity/blocked streams anchor**, **TLS 1.3 ALPS codepoint order anchor**, **Speculation Rules prefetch/prerender FPI partition**, **Reporting API/NEL FPI partition**, **Service Worker Static Routing FPI partition**, **WebAudio `ConvolverNode` RMS normalization determinism**, **WebRTC `RTCCodecStats` `clockRate` anchor**, **Wasm `Memory::grow` timing coarsening**, **`Intl.DurationFormat` ICU/locale anchor**, and **`LargestContentfulPaint` RFP timing coarsening**, paired with C++20 overlay enhancements (`canvas`, `webgpu`, `timing`) and the additive **`44 → 46` C-ABI expansion** (`prism_canvas_clamp_text_metrics_px`, `prism_http3_validate_qpack_table_cap`).

---

## 1. Milestone Baseline & Wave 25 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Wave 24 Baseline (`1,365/1,365` Milestone) | Wave 25 Target (`1,395/1,395` Milestone) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `685` patches (`0001`–`0685`) | **`700` patches (`0001`–`0700`, `+15` — `700` Milestone)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `680` patches (`0001`–`0680`) | **`695` patches (`0001`–`0695`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,365` clean-room patches | **`1,395` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`canvas`, `webgpu`, `timing` Wave 25 enhancements) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `44` symbols (`prism_cabi.{h,cc}`) | **`46` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0700`) and Gecko (`0001`–`0695`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, crossing the **`700` Chromium M159 milestone** and reaching **`1,395/1,395`** verified dual-engine clean-room patches in Wave 25.

---

## 2. Dual-Engine `1,395/1,395` Patch Series Blueprint (`0686`–`0700` Chromium / `0681`–`0695` Gecko)

Wave 25 introduces zero duplicate surfaces against the Wave 24 `1,365` patch series, closing remaining WebGPU `GPUAdapterInfo.subgroupMinSize`/`subgroupMaxSize` and WGSL `@builtin(subgroup_size)` warp/wavefront probing, Canvas 2D `TextMetrics` subpixel `actualBoundingBox*` and `fontBoundingBox*` font-hinting leaks, CSS `inverted-colors` and `prefers-reduced-transparency` OS accessibility media-query probes, `@font-palette-values` and COLRv1 color-font palette resolution against host-installed emoji/symbol fonts, SVG `<feTurbulence>` Perlin-noise `float32` / FMA / SSE2-vs-NEON rounding drift, HTTP/3 RFC 9204 `SETTINGS_QPACK_MAX_TABLE_CAPACITY` (`0x01`) and `SETTINGS_QPACK_BLOCKED_STREAMS` (`0x07`) transport fingerprinting, TLS 1.3 ALPS (`application_settings` legacy `0x4469` vs. `application_settings_new` `0x44cd`) codepoint ordering contradictions, Speculation Rules (`prefetch`/`prerender`) cross-site FPI cache and socket-pool leakage, Reporting API (`Reporting-Endpoints`, `Report-To`) and Network Error Logging (`NEL`) cross-site FPI telemetry correlation, Service Worker Static Routing API (`InstallEvent.addRoutes()`) cross-site cache/network bypasses, WebAudio `ConvolverNode` impulse-response RMS normalization (`computeNormalizationScale`) float32/SIMD divergence, WebRTC `RTCCodecStats` `clockRate`/`channels`/`sdpFmtpLine` hardware codec-capability fingerprinting, WebAssembly `WebAssembly.Memory.prototype.grow()` OS virtual-memory commit timing side channels, ICU `Intl.DurationFormat` CLDR unit-pattern and digital-format revision leakage, and `LargestContentfulPaint` (`renderTime`, `loadTime`, `startTime`) sub-millisecond compositor-commit timing oracles.

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **WebGPU: Shader Subgroup Size** | `0686-blink-webgpu-shader-subgroup-size-anchor.patch` | `0681-dom-webgpu-shader-subgroup-size-anchor.patch` | `third_party/blink/renderer/modules/webgpu/gpu_adapter_info.cc` / `dom/webgpu/Adapter.cpp` | `webgpu`, `webgpu_wgsl`, `profile_loader` |
| **Canvas: `TextMetrics` Bounding Box** | `0687-blink-canvas-text-metrics-bounding-box-quantize.patch` | `0682-dom-canvas-text-metrics-bounding-box-quantize.patch` | `third_party/blink/renderer/modules/canvas/canvas2d/canvas_rendering_context_2d.cc` / `dom/canvas/CanvasRenderingContext2D.cpp` | `canvas`, `fonts`, `rects`, `profile_loader` |
| **CSS: `inverted-colors` & `reduced-transparency`** | `0688-blink-css-inverted-colors-reduced-transparency-anchor.patch` | `0683-layout-css-inverted-colors-reduced-transparency-anchor.patch` | `third_party/blink/renderer/core/css/media_values.cc` / `layout/style/nsMediaFeatures.cpp` | `keyboard_css`, `screen`, `profile_loader` |
| **Fonts: `@font-palette-values` / COLRv1** | `0689-blink-font-palette-values-colrv1-bundled-registry.patch` | `0684-layout-font-palette-values-colrv1-bundled-registry.patch` | `third_party/blink/renderer/core/css/style_rule_font_palette_values.cc` / `layout/style/FontFaceSet.cpp` | `fonts`, `profile_loader` |
| **SVG: `feTurbulence` Float32 Rounding** | `0690-blink-svg-fe-turbulence-deterministic-float32.patch` | `0685-layout-svg-fe-turbulence-deterministic-float32.patch` | `third_party/blink/renderer/core/svg/svg_fe_turbulence_element.cc` / `dom/svg/SVGFETurbulenceElement.cpp` | `canvas`, `math`, `profile_loader` |
| **HTTP/3: QPACK Table Cap & Blocked Streams** | `0691-net-http3-qpack-max-table-cap-blocked-streams-anchor.patch` | `0686-netwerk-http3-qpack-max-table-cap-blocked-streams-anchor.patch` | `net/third_party/quiche/src/quiche/quic/core/http/quic_spdy_session.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS 1.3: ALPS Codepoint Order** | `0692-net-tls13-alps-codepoint-order-anchor.patch` | `0687-security-tls13-alps-codepoint-order-anchor.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **FPI: Speculation Rules Prefetch/Prerender** | `0693-blink-fpi-speculation-rules-prefetch-prerender-partition.patch` | `0688-dom-fpi-speculation-rules-prefetch-prerender-partition.patch` | `third_party/blink/renderer/core/speculation_rules/document_speculation_rules.cc` / `dom/base/Document.cpp` | `storage`, `tls`, `profile_loader` |
| **FPI: Reporting API / NEL Partition** | `0694-net-fpi-reporting-api-nel-partition.patch` | `0689-netwerk-fpi-reporting-api-nel-partition.patch` | `net/reporting/reporting_service.cc` / `netwerk/protocol/http/nsHttpChannel.cpp` | `storage`, `tls`, `profile_loader` |
| **FPI: Service Worker Static Routing** | `0695-blink-fpi-service-worker-static-routing-partition.patch` | `0690-dom-fpi-service-worker-static-routing-partition.patch` | `third_party/blink/renderer/modules/service_worker/install_event.cc` / `dom/serviceworkers/ServiceWorkerRegistration.cpp` | `storage`, `profile_loader` |
| **WebAudio: `ConvolverNode` RMS Determinism** | `0696-blink-webaudio-convolver-rms-normalization-deterministic.patch` | `0691-dom-webaudio-convolver-rms-normalization-deterministic.patch` | `third_party/blink/renderer/modules/webaudio/convolver_handler.cc` / `dom/media/webaudio/ConvolverNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: `RTCCodecStats` `clockRate`** | `0697-blink-webrtc-codec-stats-clock-rate-anchor.patch` | `0692-dom-webrtc-codec-stats-clock-rate-anchor.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_stats_report.cc` / `dom/media/webrtc/jsapi/RTCStatsReport.cpp` | `webrtc_codec`, `webrtc`, `profile_loader` |
| **Wasm: `Memory::grow` Timing Coarsen** | `0698-v8-wasm-memory-grow-timing-coarsen.patch` | `0693-js-wasm-memory-grow-timing-coarsen.patch` | `v8/src/wasm/wasm-objects.cc` / `js/src/wasm/WasmMemory.cpp` | `wasm_simd`, `timing`, `profile_loader` |
| **Intl: `DurationFormat` ICU Anchor** | `0699-v8-intl-duration-format-icu-locale-anchor.patch` | `0694-js-intl-duration-format-icu-locale-anchor.patch` | `v8/src/objects/js-duration-format.cc` / `js/src/builtin/intl/DurationFormat.cpp` | `intl`, `profile_loader` |
| **Timing: `LargestContentfulPaint` RFP** | `0700-blink-timing-lcp-rfp-coarsen.patch` | `0695-dom-timing-lcp-rfp-coarsen.patch` | `third_party/blink/renderer/core/timing/largest_contentful_paint.cc` / `dom/performance/LargestContentfulPaint.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 25 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 25 Native Enforcement Mechanism | Backing Overlay Modules | Wave 25 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Anchors CSS `inverted-colors` (`none`) & `prefers-reduced-transparency` (`no-preference`), coarsens Wasm `Memory::grow` latency onto `0.1 ms` RFP floors, pins `Intl.DurationFormat` CLDR unit patterns to the bundled ICU revision, and coarsens `LargestContentfulPaint` `renderTime`/`loadTime`/`startTime` onto `16.67 ms` (`60 Hz`) RFP compositor ticks. | `keyboard_css`, `wasm_simd`, `intl`, `timing` | `0688`, `0698`–`0700` / `0683`, `0693`–`0695` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Quantizes Canvas 2D `TextMetrics` (`actualBoundingBox*`, `fontBoundingBox*`) onto deterministic `0.25 px` steps via `prism_canvas_clamp_text_metrics_px` and enforces deterministic IEEE-754 `float32` Perlin-noise rounding in SVG `<feTurbulence>` so text layout and procedural filter rasterization never expose subpixel fractional-DPR or letterbox-margin drift. | `canvas`, `rects`, `math`, `screen` | `0687`, `0690` / `0682`, `0685` |
| **Tor Browser — First-Party Isolation (FPI)** | Partitions Speculation Rules (`prefetch`/`prerender`) document caches and sockets, Reporting API (`Reporting-Endpoints`/`Report-To`) and Network Error Logging (`NEL`) delivery queues, and Service Worker Static Routing (`addRoutes()`) cache/network rules strictly under `(profile_id, top_level_site, frame_origin)`. | `storage`, `tls` | `0693`–`0695` / `0688`–`0690` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Clamps `@font-palette-values` and COLRv1 color-font palette resolution (`font-palette`, `override-colors`, `base-palette`) strictly to the profile's bundled OS font catalog (`kStrictBundled` / `kStandardOs`) plus document-loaded web fonts, preventing host-installed emoji/color-font enumeration. | `fonts` | `0689` / `0684` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / WebRTC / Wire Coherence** | Anchors WebGPU `subgroupMinSize`/`subgroupMaxSize` to `GpuPreset` hardware tiers, validates HTTP/3 QPACK `SETTINGS_QPACK_MAX_TABLE_CAPACITY`/`SETTINGS_QPACK_BLOCKED_STREAMS` via `prism_http3_validate_qpack_table_cap`, locks TLS 1.3 ALPS (`0x4469`/`0x44cd`) codepoint ordering, normalizes WebAudio `ConvolverNode` RMS gain deterministically, and anchors WebRTC `RTCCodecStats` `clockRate` (`48000` Opus / `90000` video). | `webgpu`, `webgpu_wgsl`, `tls`, `audio`, `webrtc_codec` | `0686`, `0691`–`0692`, `0696`–`0697` / `0681`, `0686`–`0687`, `0691`–`0692` |

---

## 4. Graphics, Canvas, CSS, Fonts & SVG Determinism (`0686`–`0690` / `0681`–`0685`)

### Threat Model
1. **WebGPU Shader Subgroup Size Probing (`0686` / `0681`):** Even when `GPUAdapter.info` strings and texture format tiers are anchored (`0671`/`0666`), scripts read `adapter.info.subgroupMinSize` and `adapter.info.subgroupMaxSize` or compile a compute shader with `enable subgroups;` inspecting `@builtin(subgroup_size)` and `subgroupBallot()`. Hardware SIMD widths partition GPUs directly into architectural clusters (`32` fixed on NVIDIA Warp and Apple Silicon SIMD-group, `32`–`64` on AMD RDNA Wave32/Wave64, `8`–`32` on Intel Xe, `64` on Qualcomm Adreno), exposing the physical host GPU whenever subgroup bounds contradict the profile's declared `GpuPreset`.
2. **Canvas 2D `TextMetrics` `actualBoundingBox`/`fontBoundingBox` Subpixel Leakage (`0687` / `0682`):** `CanvasRenderingContext2D.measureText()` returns 12 floating-point metrics (`width`, `actualBoundingBoxLeft`, `actualBoundingBoxRight`, `actualBoundingBoxAscent`, `actualBoundingBoxDescent`, `fontBoundingBoxAscent`, `fontBoundingBoxDescent`, and baseline offsets). Subpixel glyph rasterizer differences across DirectWrite ClearType, CoreText, and FreeType/HarfBuzz produce distinct `1e-4`–`1e-2 px` fractional bounding-box signatures even for bundled OS fonts.
3. **CSS `inverted-colors` & `prefers-reduced-transparency` OS Accessibility Probing (`0688` / `0683`):** Complementing `prefers-contrast` / `forced-colors` anchoring (`0673`/`0668`), Media Queries Level 5 exposes `@media (inverted-colors: inverted)` (macOS Smart/Classic Invert, iOS Invert Colors) and `@media (prefers-reduced-transparency: reduce)` (Windows Transparency Effects toggle, macOS Reduce Transparency, GNOME/KDE compositor settings). Probing both queries via `matchMedia()` or CSS rule application leaks host OS accessibility preferences and creates cross-browser entropy bits.
4. **`@font-palette-values` & COLRv1 Color-Font Registry Probing (`0689` / `0684`):** CSS Fonts Level 4 `@font-palette-values` rules bind `font-family`, `base-palette`, and `override-colors` to color fonts (COLRv0/COLRv1, CPAL). By declaring `@font-palette-values` targeting host-installed system emoji or enterprise color fonts and measuring rendered glyph pixels or `CSSFontPaletteValuesRule` resolution, scripts bypass standard font-family allowlists to detect OS patch levels (e.g., Windows 11 Segoe UI Emoji COLRv1 updates vs. macOS Apple Color Emoji vs. Linux Noto Color Emoji).
5. **SVG `feTurbulence` Floating-Point & SIMD Rounding Drift (`0690` / `0685`):** SVG `<feTurbulence>` synthesizes Perlin/fractal noise via a Lehmer PRNG lattice and cubic Hermite interpolation ($s(t) = t^2(3 - 2t)$) across 4 RGBA channels and `numOctaves` iterations. Differences between x86-64 SSE2/AVX2 FMA contraction, ARM64 NEON `vfmaq_f32`, and Skia vs. Moz2D `float32`/`double` accumulation cause deterministic `1`–`4` LSB pixel divergence when rasterized into `<canvas>`, forming a reliable CPU/ISA fingerprint.

### Clean-Room C++20 Architecture
Extending `prism::webgpu` (`engine/src_overlay/prism/webgpu/prism_webgpu_adapter.{h,cc}`), `prism::canvas` (`engine/src_overlay/prism/canvas/prism_canvas_farbler.{h,cc}`), `prism::keyboard_css`, `prism::fonts`, and `prism::math`:
1. **WebGPU Shader Subgroup Size Anchor (`0686` / `0681`):** Add `AnchorShaderSubgroupSizeRange(GpuPreset preset, std::uint32_t& out_min_size, std::uint32_t& out_max_size)` and `VerifyShaderSubgroupSizeAnchor(GpuPreset preset, std::uint32_t min_size, std::uint32_t max_size)` in `prism::webgpu` (`prism_webgpu_adapter.{h,cc}`), locking `GPUAdapterInfo.subgroupMinSize`/`subgroupMaxSize` and WGSL `@builtin(subgroup_size)` validation inside `GPUAdapterInfo` (`gpu_adapter_info.cc`) and `dom::webgpu::Adapter` (`Adapter.cpp`) strictly to the anchored `GpuPreset` matrix (`32`/`32` NVIDIA & Apple Silicon, `32`/`64` AMD RX & Intel Iris Xe, `64`/`64` Qualcomm Adreno 750) in lockstep with `prism_webgpu_validate_shader_tier`.
2. **Canvas 2D `TextMetrics` `0.25 px` Quantization (`0687` / `0682`):** Add `ClampCanvasTextMetricsPx(double raw_px)` (exported via C-ABI symbol `#45`, `prism_canvas_clamp_text_metrics_px`) and `QuantizeTextMetricsBoundingBox(...)` in `prism::canvas` (`prism_canvas_farbler.{h,cc}`), clamping and quantizing `actualBoundingBoxLeft`, `actualBoundingBoxRight`, `actualBoundingBoxAscent`, `actualBoundingBoxDescent`, `fontBoundingBoxAscent`, and `fontBoundingBoxDescent` onto deterministic `0.25 px` steps within `[-100000.0, 100000.0] px` inside `CanvasRenderingContext2D::measureText()` with `-0.0` normalization and NaN/Inf rejection.
3. **CSS `inverted-colors` & `prefers-reduced-transparency` OS Anchor (`0688` / `0683`):** Lock `inverted-colors` to `none` and `prefers-reduced-transparency` to `no-preference` inside `MediaValues` (`media_values.cc`) and `nsMediaFeatures` (`nsMediaFeatures.cpp`) via `prism::keyboard_css`, suppressing host OS accessibility change notifications.
4. **`@font-palette-values`/COLRv1 Bundled OS Font Registry Clamp (`0689` / `0684`):** Gate `@font-palette-values` `font-family` lookup and COLRv1 CPAL palette table activation inside `StyleRuleFontPaletteValues` and `FontFaceSet` through `prism::fonts` (`VerifyFontFaceSetCheckLoadAllowed` / `VerifyBundledOsFontRegistry`), permitting palette resolution strictly for profile-bundled OS fonts (`kStrictBundled` / `kStandardOs`) and document-loaded `@font-face` web fonts.
5. **SVG `feTurbulence` Deterministic `float32` Rounding (`0690` / `0685`):** Enforce strict IEEE-754 round-to-nearest-even `float32` evaluation with disabled FMA contraction (`FP_CONTRACT OFF` equivalent), deterministic lattice gradient normalization, and `+0.0f` subnormal flushing inside `SVGFETurbulenceElement` (`svg_fe_turbulence_element.cc` / `SVGFETurbulenceElement.cpp`) via `prism::math` and `prism::canvas`.

---

## 5. HTTP/3 QPACK, TLS 1.3 ALPS Wire Coherence & FPI Speculation / Reporting / Service Worker Static Routing Isolation (`0691`–`0695` / `0686`–`0690`)

### Threat Model
1. **HTTP/3 QPACK `SETTINGS_QPACK_MAX_TABLE_CAPACITY` & `SETTINGS_QPACK_BLOCKED_STREAMS` Fingerprinting (`0691` / `0686`):** On the HTTP/3 control stream (RFC 9114 §7.2.4 / RFC 9204 §5), clients send `SETTINGS_QPACK_MAX_TABLE_CAPACITY` (`0x01`) and `SETTINGS_QPACK_BLOCKED_STREAMS` (`0x07`). Authentic Chromium M159 QUICHE advertises `SETTINGS_QPACK_MAX_TABLE_CAPACITY = 65536` (`64 KiB`) and `SETTINGS_QPACK_BLOCKED_STREAMS = 100`, whereas authentic Gecko 159 Neqo advertises `SETTINGS_QPACK_MAX_TABLE_CAPACITY = 65536` (`64 KiB`) and `SETTINGS_QPACK_BLOCKED_STREAMS = 20`. Out-of-range capacities, `0`/`0` disabled dynamic tables on desktop profiles, or cross-engine-mismatched blocked-stream limits create a high-confidence HTTP/3 edge fingerprint.
2. **TLS 1.3 ALPS Codepoint Order Fingerprinting (`0692` / `0687`):** BoringSSL (Chromium M159) negotiates Application-Layer Protocol Settings (ALPS) via extension `application_settings_new` (`0x44cd`)—and legacy `application_settings` (`0x4469`) during transition windows—binding ALPN `h2` settings into the TLS 1.3 handshake, whereas NSS (Gecko 159) omits both ALPS codepoints. Emitting `0x4469` and `0x44cd` simultaneously in the wrong order, advertising ALPS on a Gecko profile, or omitting `0x44cd` on an authentic Chromium M159 profile breaks JA4/TLS wire coherence.
3. **Speculation Rules Prefetch & Prerender Cross-Site FPI Leakage (`0693` / `0688`):** `<script type="speculationrules">` triggers speculative `prefetch` and `prerender` navigations. Unpartitioned prefetch caches, speculative DNS/TLS preconnect pools, and cross-site prerendered document states leak whether a user previously visited or holds state on a target origin across top-level sites.
4. **Reporting API & Network Error Logging (NEL) Cross-Site FPI Telemetry (`0694` / `0689`):** HTTP `Reporting-Endpoints`, legacy `Report-To`, and `NEL` response headers register persistent per-origin reporting endpoints and network-error upload policies inside the network service. Unpartitioned `ReportingCache` and `NetworkErrorLoggingService` stores persist across first-party contexts, allowing third-party subresources to correlate network errors, CSP violations, and deprecation reports across unrelated top-level sites.
5. **Service Worker Static Routing API Cross-Site FPI Bypass (`0695` / `0690`):** `InstallEvent.addRoutes()` registers declarative static routing rules (`condition` → `source: "cache" | "network" | "race-network-and-fetch-handler"`) evaluated directly in the browser/network process before starting the Service Worker thread. If static routing tables or referenced `CacheStorage` buckets are keyed only by script origin rather than the full FPI triple, third-party embedded frames can observe cached-vs-network routing timing across unrelated top-level sites.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota` (`engine/src_overlay/prism/storage/prism_storage_quota.{h,cc}`):
1. **HTTP/3 QPACK Max Table Capacity & Blocked Streams Anchor (`0691` / `0686`):** Add `ValidateHttp3QpackTableCap(std::uint32_t max_table_cap, std::uint32_t blocked_streams)` (exported via C-ABI symbol `#46`, `prism_http3_validate_qpack_table_cap`) in `prism::tls`, enforcing canonical RFC 9204 QPACK settings (`max_table_cap == 65536` and `blocked_streams == 100` for Chromium M159 QUICHE, or `max_table_cap == 65536` and `blocked_streams == 20` for Gecko 159 Neqo; rejecting non-canonical capacities or unanchored blocked-stream ceilings) inside `QuicSpdySession` and `Http3Session`.
2. **TLS 1.3 ALPS Codepoint Order Anchor (`0692` / `0687`):** Add `ValidateTlsAlpsCodepointOrder(...)` in `prism::tls` (`prism_tls_ja4_profile.{h,cc}`) locking `kExtApplicationSettingsNew` (`0x44cd`) vs. `kExtApplicationSettingsLegacy` (`0x4469`) ClientHello wire presence, `h2`-only ALPS protocol list (`IsAlpsProtocolAllowed`), and NSS omission inside `SSLClientSocketImpl` and `nsNSSIOLayer`.
3. **Speculation Rules, Reporting API/NEL & Service Worker Static Routing FPI Partition (`0693`–`0695` / `0688`–`0690`):** Bind every speculative prefetch/prerender cache entry and socket pool (`DocumentSpeculationRules` / `Document`), every `ReportingService` / `NEL` policy and upload queue (`reporting_service.cc` / `nsHttpChannel.cpp`, stripping cross-site `NEL` persistence on third-party subresources), and every Service Worker Static Routing table (`InstallEvent::addRoutes` / `ServiceWorkerRegistration`) to the strict FPI partition key:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$

| Wire / FPI Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **HTTP/3 QPACK `max_table_capacity` (`0x01`) / `blocked_streams` (`0x07`)** | `65536 B` / `100` (QUICHE) | `65536 B` / `20` (Neqo) | Validated by `prism_http3_validate_qpack_table_cap` |
| **TLS 1.3 ALPS (`0x44cd` / `0x4469`)** | `0x44cd` canonical (`h2` only, BoringSSL) | Omitted (NSS) | Verified by `ValidateTlsAlpsCodepointOrder` |
| **Speculation Rules & Reporting API / NEL** | FPI-partitioned / cross-site NEL stripped | FPI-partitioned / cross-site NEL stripped | Enforced via `prism::storage_quota` & network hooks |
| **Service Worker Static Routing (`addRoutes`)** | FPI-partitioned rule & cache table | FPI-partitioned rule & cache table | Bound to `(profile_id, top_site, origin)` FPI key |

---

## 6. Audio, WebRTC, WebAssembly, ICU & LCP Timing Hardening (`0696`–`0700` / `0691`–`0695`)

### Threat Model
1. **WebAudio `ConvolverNode` RMS Normalization Divergence (`0696` / `0691`):** When `ConvolverNode.normalize` is `true` (default), the engine computes an impulse-response RMS gain scale factor ($\text{gain} = \frac{1}{\sqrt{\frac{1}{N}\sum x_i^2}}$ bounded by a minimum power floor and `0.125` gain calibration) before FFT-partitioned overlap-add convolution. Differences in summation order, SIMD horizontal reduction (AVX2 vs. NEON vs. scalar), and `sqrtf` ULP rounding between Chromium's `Reverb::Initialize` and Gecko's `FFTConvolver` leak hardware ISA and engine identity on short synthetic impulse buffers.
2. **WebRTC `RTCCodecStats` `clockRate` & Codec Parameter Probing (`0697` / `0692`):** Calling `RTCPeerConnection.getStats()` and filtering `type === "codec"` entries exposes `mimeType`, `clockRate`, `channels`, and `sdpFmtpLine` for every negotiated or advertised hardware-accelerated codec (e.g., vendor-specific H.264/H.265/AV1 `profile-level-id`, non-standard audio `clockRate` entries, or hardware-only encoder variants), leaking host media-accelerator capabilities.
3. **WebAssembly `Memory::grow` Virtual-Memory Timing Side Channel (`0698` / `0693`):** Invoking `WebAssembly.Memory.prototype.grow(delta)` triggers OS virtual-memory reservation/commit (`VirtualAlloc`, `mprotect`, or `mmap`) and physical page-table updates whose sub-microsecond latency reveals host memory pressure, NUMA/allocator behavior, and whether the browser runs inside a memory-constrained container or VM.
4. **`Intl.DurationFormat` ICU/CLDR Locale Revision Leakage (`0699` / `0694`):** `Intl.DurationFormat` (ECMA-402 Stage 4) formats multi-unit durations across `long`, `short`, `narrow`, and `digital` styles using CLDR unit-pattern tables, list-format separators, and locale-specific fractional-second rules. Host-linked ICU versions diverge on newer CLDR duration patterns and digital-separator punctuation, exposing the underlying OS ICU package.
5. **`LargestContentfulPaint` Sub-Millisecond RFP Timing Oracle (`0700` / `0695`):** `LargestContentfulPaint` entries expose `renderTime`, `loadTime`, and `startTime` timestamps tied directly to the host compositor's vsync presentation clock. Sub-millisecond `renderTime` deltas leak native display refresh rates (e.g., `120 Hz` ProMotion, `144 Hz`/`240 Hz` gaming panels vs. `60 Hz` baseline) and cross-origin image decode latency.

### Clean-Room C++20 Architecture
Extending `prism::timing` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`), `prism::audio`, `prism::webrtc_codec`, `prism::wasm_simd`, and `prism::intl`:
1. **WebAudio `ConvolverNode` RMS Normalization Determinism (`0696` / `0691`):** Evaluate `ConvolverNode` RMS power accumulation in deterministic sequential IEEE-754 `double` precision with fixed clamping (`[1e-4, 1.0]`) and quantized `float32` gain scale inside `ConvolverHandler` (`convolver_handler.cc`) and `dom::ConvolverNode` (`ConvolverNode.cpp`) via `prism::audio` and `prism::math`.
2. **WebRTC `RTCCodecStats` `clockRate` Anchor (`0697` / `0692`):** Canonicalize `RTCCodecStats` entries inside `RTCStatsReport` (`rtc_stats_report.cc` / `RTCStatsReport.cpp`) via `prism::webrtc_codec`, locking standard `clockRate` values (`48000 Hz` for `audio/opus`, `8000 Hz` for `audio/PCMU`/`PCMA`, `90000 Hz` for `video/VP8`/`VP9`/`H264`/`AV1`) and stripping host-specific hardware encoder `sdpFmtpLine` tokens.
3. **Wasm `Memory::grow` Timing Coarsening (`0698` / `0693`):** Add `CoarsenWasmMemoryGrowDurationMs(double raw_ms)` in `prism::timing` (`prism_performance_timing.{h,cc}`) and gate `WebAssembly.Memory.prototype.grow()` observable clock reads inside V8 (`v8/src/wasm/wasm-objects.cc`) and SpiderMonkey (`js/src/wasm/WasmMemory.cpp`) via `prism::wasm_simd` and `prism::timing`, coarsening allocation-latency visibility onto `0.1 ms` RFP quantum boundaries coherent with `prism_wasm_clamp_max_memory_pages`.
4. **`Intl.DurationFormat` ICU/Locale Anchor (`0699` / `0694`):** Pin `Intl.DurationFormat` CLDR unit-pattern, list-separator, and `digital` style tables inside `v8/src/objects/js-duration-format.cc` and `js/src/builtin/intl/DurationFormat.cpp` exclusively to the bundled Prism ICU data package via `prism::intl`, guaranteeing bit-identical formatted output across Chromium M159 and Gecko 159.
5. **`LargestContentfulPaint` RFP Timing Coarsening (`0700` / `0695`):** Add `CoarsenLcpTimestampMs(double raw_ms)` in `prism::timing` (`prism_performance_timing.{h,cc}`) and route `LargestContentfulPaint::renderTime()`, `loadTime()`, and `startTime()` inside `largest_contentful_paint.cc` and `LargestContentfulPaint.cpp` onto deterministic `16.67 ms` (`60 Hz`) RFP compositor ticks within `[0.0, 600000.0] ms`, zeroing cross-origin un-TAO `renderTime` per specification.

---

## 7. C++20 Overlay Enhancements & `46`-Symbol C-ABI Design (`libprism_engine.so`)

### Wave 25 C++20 Overlay Enhancements (`engine/src_overlay/prism/`)
1. **`canvas` (`prism_canvas_farbler.{h,cc}`):** Builds on `CanvasFarbler`, `VerifyCanvasColorSpaceCoherence()`, `ComputeDeterministicPngFilterByte()`, `QuantizeSvgTextLength()`, and `QuantizeCanvasTextMetric()` to add `ClampCanvasTextMetricsPx(double raw_px)` (backing C-ABI `#45`, `prism_canvas_clamp_text_metrics_px`) and `QuantizeTextMetricsBoundingBox(...)` clamping and quantizing Canvas 2D `TextMetrics` (`actualBoundingBox*`, `fontBoundingBox*`) onto deterministic `0.25 px` steps within `[-100000.0, 100000.0] px` with `-0.0` normalization and NaN/Inf rejection.
2. **`webgpu` (`prism_webgpu_adapter.{h,cc}`):** Builds on `SynthesizeWebGpuProfile()`, `VerifyWebGpuWebGlParity()`, `QuantizeWebGpuTimestampNs()`, `IsWebGpuBackendAllowedForOs()`, and `VerifyComputeWorkgroupLimitsAnchor()` to add `AnchorShaderSubgroupSizeRange(GpuPreset preset, std::uint32_t& out_min_size, std::uint32_t& out_max_size)` and `VerifyShaderSubgroupSizeAnchor(GpuPreset preset, std::uint32_t min_size, std::uint32_t max_size)` locking `GPUAdapterInfo.subgroupMinSize`/`subgroupMaxSize` and WGSL `@builtin(subgroup_size)` ranges strictly to the anchored `GpuPreset` tier.
3. **`timing` (`prism_performance_timing.{h,cc}`):** Builds on `MonotonicTimingClamper`, `QuantizeRafTimestampMs()`, `CoarsenSubframeCommitMs()`, `CoarsenIntersectionObserverTimeMs()`, and `CoarsenLoafDurationMs()` to add `CoarsenLcpTimestampMs(double raw_ms)` (snapping `LargestContentfulPaint` `renderTime`/`loadTime`/`startTime` onto deterministic `16.67 ms` `60 Hz` RFP compositor boundaries within `[0.0, 600000.0] ms`) and `CoarsenWasmMemoryGrowDurationMs(double raw_ms)` (coarsening `WebAssembly.Memory::grow` observable duration onto `0.1 ms` RFP quantum floors).
4. **HTTP/3 QPACK & ALPS Wire Validator (`tls` — `prism_tls_ja4_profile.{h,cc}`):** Adds `ValidateHttp3QpackTableCap(std::uint32_t max_table_cap, std::uint32_t blocked_streams)` (backing C-ABI `#46`, `prism_http3_validate_qpack_table_cap`) and `ValidateTlsAlpsCodepointOrder(...)` enforcing canonical RFC 9204 HTTP/3 QPACK and TLS 1.3 ALPS wire parity.

### Complete `46`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

`engine/ffi/libprism_engine.so` exposes a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

| # | Exported C-ABI Symbol | Status | Backing C++20 Module & Contract |
| :-: | :--- | :---: | :--- |
| 1 | `prism_engine_version(void)` | Implemented | Static semantic version string (`const char*`) |
| 2 | `prism_engine_module_count(void)` | Implemented | Compiled overlay module count (`35`) |
| 3 | `prism_biometrics_generate_trajectory(...)` | Implemented | `prism_cursor_biometrics` — deterministic cursor trajectory JSON into caller buffer |
| 4 | `prism_autofill_check_scope(...)` | Implemented | `prism_autofill_isolation` — strict `(profile_id, origin)` credential scope check |
| 5 | `prism_webauthn_test_isolation(...)` | Implemented | `prism_webauthn_fido2_guard` — cross-profile WebAuthn RP-ID isolation verifier |
| 6 | `prism_hardware_bus_is_blocked(surface_id)` | Implemented | `prism_nfc_serial_midi_guard` — WebNFC/Serial/MIDI/USB/HID/BT gate check |
| 7 | `prism_canvas_verify_determinism(seed, w, h)` | Implemented | `prism_canvas_farbler` — repeatable SipHash Canvas2D perturbation check |
| 8 | `prism_tls_validate_ja4_profile(os_family)` | Implemented | `prism_tls_ja4_profile` — OS-coherent JA4/TLS cipher/ALPN validation |
| 9 | `prism_audio_verify_determinism(seed, rate)` | Implemented | `prism_audio_farbler` — repeatable WebAudio render-quantum determinism check |
| 10 | `prism_fonts_verify_os_allowlist(os, font)` | Implemented | `prism_fonts_metrics` — OS-bundled font allowlist membership check |
| 11 | `prism_rects_verify_determinism(seed, w, h)` | Implemented | `prism_client_rects` — repeatable DOM `ClientRects` subpixel rounding check |
| 12 | `prism_webrtc_check_policy(policy_name)` | Implemented | `prism_webrtc_sdp` — `disable_non_proxied_udp` / `proxy_only` policy verifier |
| 13 | `prism_timezone_validate_iana(tz_name)` | Implemented | `prism_timezone_icu` — IANA timezone identifier coherence verifier |
| 14 | `prism_screen_validate_geometry(w, h, dpr)` | Implemented | `prism_screen_viewport` — OS-coherent screen geometry & DPR verifier |
| 15 | `prism_webgl_validate_pair(os, renderer)` | Implemented | `prism_webgl_limits` — coherent OS/GPU WebGL vendor-renderer pair check |
| 16 | `prism_ua_validate_coherence(os, ua)` | Implemented | `prism_ua_metadata` — User-Agent & Client-Hints OS coherence check |
| 17 | `prism_storage_validate_quota_tier(mem, quota)` | Implemented | `prism_storage_quota` — memory-tier-coherent storage quota ceiling check |
| 18 | `prism_timing_clamp_microseconds(raw_ms, out)` | Implemented | `prism_performance_timing` — RFP timestamp quantization (`0.1 ms` floor) |
| 19 | `prism_webgpu_validate_shader_tier(gpu_vendor, subgroup_size)` | Implemented | `prism_webgpu_wgsl_limits` — GPU vendor, subgroup size & F32 determinism check |
| 20 | `prism_intl_validate_locale_coherence(locale_tag, timezone_iana)` | Implemented | `prism_intl_collator_locale` — BCP-47 locale & IANA timezone coherence check |
| 21 | `prism_screen_quantize_letterbox(raw_w, raw_h, out_w, out_h)` | Implemented | `prism_screen_viewport` — quantizes raw viewport dimensions onto Tor `200×100` letterbox grid |
| 22 | `prism_webrtc_validate_sctp_profile(max_msg_size, max_channels)` | Implemented | `prism_webrtc_codec_caps` — validates coherent WebRTC SCTP `maxMessageSize` & `maxChannels` |
| 23 | `prism_tls_verify_ticket_partition(p_a, s_a, p_b, s_b)` | Implemented | `prism_tls_ja4_profile` — verifies cross-profile / cross-site TLS 1.3 session-ticket FPI isolation |
| 24 | `prism_webtransport_clamp_mtu(raw_mtu, out_clamped_mtu)` | Implemented | `prism_tls_ja4_profile` — clamps QUIC/WebTransport path MTU to `[1200, 1452]` byte ceiling |
| 25 | `prism_storage_verify_broadcast_scope(p_a, s_a, p_b, s_b)` | Implemented | `prism_storage_quota` — verifies cross-profile / cross-site BroadcastChannel FPI isolation |
| 26 | `prism_canvas_validate_color_space(os_family, color_space)` | Implemented | `prism_canvas_farbler` — validates OS-coherent Canvas2D `srgb` / `display-p3` color-space anchor |
| 27 | `prism_pointer_lock_coarsen_delta(raw_dx, raw_dy, out_dx, out_dy)` | Implemented | `prism_cursor_biometrics` — coarsens Pointer Lock `movementX`/`movementY` deltas |
| 28 | `prism_tls_validate_alpn_order(alpn_csv)` | Implemented | `prism_tls_ja4_profile` — validates canonical TLS TCP ALPN ordering (`h2,http/1.1`) |
| 29 | `prism_wasm_clamp_max_memory_pages(requested_pages, device_memory_gb, out_clamped_pages)` | Implemented | `prism_wasm_simd_threads` — clamps `WebAssembly.Memory` max pages (`64 KiB`/page) to anchored `device_memory_gb` bounds |
| 30 | `prism_fonts_verify_bundled_visibility(os_family, font_family)` | Implemented | `prism_fonts_metrics` — verifies `FontFaceSet` bundled OS font visibility and rejects cross-OS font leaks |
| 31 | `prism_timing_coarsen_intersection_ms(raw_ms, out_ms)` | Implemented | `prism_performance_timing` — coarsens `IntersectionObserverEntry.time` onto `16.67 ms` (`60 Hz`) RFP compositor boundaries |
| 32 | `prism_http2_validate_settings_order(settings_csv)` | Implemented | `prism_tls_ja4_profile` — validates canonical HTTP/2 initial `SETTINGS` wire parameter order (`1,2,4,6` Chromium / `1,4,5` Gecko) with zero duplicates |
| 33 | `prism_screen_quantize_resize_box(raw_px, out_px)` | Implemented | `prism_screen_viewport` — quantizes `ResizeObserverEntry` box dimensions onto deterministic `0.5 px` canonical steps coherent with Tor `200×100` letterboxing |
| 34 | `prism_tls_validate_key_share_groups(groups_csv)` | Implemented | `prism_tls_ja4_profile` — validates canonical TLS 1.3 ClientHello `key_share` named-group order (`0x11ec,0x001d` Chromium / `0x11ec,0x001d,0x0017` Gecko) with zero duplicates |
| 35 | `prism_timing_clamp_event_duration_ms(raw_duration_ms, out_clamped_ms)` | Implemented | `prism_performance_timing` — clamps and rounds `PerformanceEventTiming.duration` onto deterministic `8.0 ms` RFP steps (`[0.0, 10000.0] ms` bounds) |
| 36 | `prism_tls_validate_sigalgs_order(sigalgs_csv)` | Implemented | `prism_tls_ja4_profile` — validates canonical TLS 1.3 ClientHello `signature_algorithms` (`0x000d`) wire order for Chromium M159 BoringSSL and Gecko 159 NSS with zero duplicates |
| 37 | `prism_timing_coarsen_loaf_ms(raw_ms, out_ms)` | Implemented | `prism_performance_timing` — coarsens Long Animation Frames (LoAF) timestamps and durations onto deterministic `16.67 ms` (`60 Hz`) RFP compositor ticks (`[0.0, 60000.0] ms` bounds) |
| 38 | `prism_quic_clamp_datagram_frame_size(raw_bytes, out_clamped_bytes)` | Implemented | `prism_tls_ja4_profile` — clamps QUIC RFC 9221 `max_datagram_frame_size` (`0x20`) to canonical `0` (disabled) or `[1200, 65536]` byte ceiling (`65536` anchored browser default) |
| 39 | `prism_svg_quantize_path_length_px(raw_px, out_quantized_px)` | Implemented | `prism_client_rects` — quantizes SVG `getPointAtLength()` / `getTotalLength()` path distances and coordinates onto deterministic `0.25 CSS px` steps (`[0.0, 1000000.0] px` bounds) |
| 40 | `prism_tls_clamp_record_size_limit(raw_bytes, out_clamped_bytes)` | Implemented | `prism_tls_ja4_profile` — clamps TLS 1.3 RFC 8449 `record_size_limit` (`0x001c`) to canonical `0` (omitted, BoringSSL) or `[64, 16385]` bytes (`16385` canonical Gecko 159 NSS ceiling) |
| 41 | `prism_webrtc_coarsen_ice_rtt_ms(raw_rtt_ms, out_coarsened_ms)` | Implemented | `prism_webrtc_codec_caps` — coarsens WebRTC `RTCIceCandidatePairStats` round-trip time (`currentRoundTripTime` / `totalRoundTripTime`) onto deterministic `5.0 ms` steps (`[0.0, 60000.0] ms` bounds) |
| 42 | `prism_tls_validate_cert_compression_algs(algs_csv)` | Implemented | `prism_tls_ja4_profile` — validates canonical TLS 1.3 RFC 8879 `compress_certificate` (`0x001b`) algorithm order (`brotli` Chromium M159 BoringSSL / `zlib,brotli,zstd` Gecko 159 NSS) with zero duplicates |
| 43 | `prism_webaudio_clamp_fft_bin_db(raw_db, out_db)` | Wave 24 Baseline | `prism_audio_farbler` — clamps and quantizes WebAudio `AnalyserNode` FFT frequency bin magnitude (in decibels) onto deterministic `0.1 dB` steps within `[-120.0, 0.0] dB` |
| 44 | `prism_quic_validate_transport_params_order(params_csv)` | Wave 24 Baseline | `prism_tls_ja4_profile` — validates canonical QUIC RFC 9000 transport parameter ID wire ordering (including `max_idle_timeout` `0x01` and `initial_max_data` `0x04`) for Chromium M159 QUICHE and Gecko 159 Neqo with zero duplicates |
| **45** | **`prism_canvas_clamp_text_metrics_px(raw_px, out_px)`** | **Wave 25 Additive** | **`prism_canvas_farbler` — clamps and quantizes Canvas 2D `TextMetrics` (`actualBoundingBox*`, `fontBoundingBox*`) values onto deterministic `0.25 px` steps within `[-100000.0, 100000.0] px`** |
| **46** | **`prism_http3_validate_qpack_table_cap(max_table_cap, blocked_streams)`** | **Wave 25 Additive** | **`prism_tls_ja4_profile` — validates canonical HTTP/3 RFC 9204 `SETTINGS_QPACK_MAX_TABLE_CAPACITY` (`0x01`) and `SETTINGS_QPACK_BLOCKED_STREAMS` (`0x07`) anchors (`65536`/`100` Chromium M159 QUICHE or `65536`/`20` Gecko 159 Neqo)** |

### Wave 25 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #45: Clamps and quantizes a raw Canvas 2D TextMetrics bounding-box
 * coordinate (actualBoundingBox* / fontBoundingBox*, in CSS pixels) onto
 * deterministic 0.25 px steps within [-100000.0, 100000.0] px, normalizing
 * -0.0 to +0.0 and writing the quantized value into *out_px.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if out_px
 * is NULL or raw_px is NaN or +/-Inf. */
PRISM_CABI_EXPORT int32_t prism_canvas_clamp_text_metrics_px(
    double raw_px,
    double* out_px);

/* Symbol #46: Validates an HTTP/3 RFC 9204 QPACK dynamic table capacity
 * (SETTINGS_QPACK_MAX_TABLE_CAPACITY, 0x01) and blocked-streams limit
 * (SETTINGS_QPACK_BLOCKED_STREAMS, 0x07) pair against canonical browser
 * anchors (65536 / 100 for Chromium M159 QUICHE, or 65536 / 20 for
 * Gecko 159 Neqo).
 * Returns 1 if canonical and coherent, 0 if rejected/non-canonical. */
PRISM_CABI_EXPORT int32_t prism_http3_validate_qpack_table_cap(
    uint32_t max_table_cap,
    uint32_t blocked_streams);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive:** Symbols `#1`–`#44` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#45`–`#46` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`46` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 25 patch (`0686`–`0700` Chromium, `0681`–`0695` Gecko), overlay enhancement (`canvas`, `webgpu`, `timing`, plus `tls` QPACK/ALPS validation), and C-ABI symbol addition (`#45`–`#46`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,395/1,395`** patches (**`700` Chromium M159 milestone** `0001`–`0700` + **`695` Gecko 159** `0001`–`0695`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `46`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies `46` exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/NaN C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
