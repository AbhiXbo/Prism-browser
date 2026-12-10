<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 22 Deep Research & Clean-Room Architecture (`1,305/1,305` Dual-Engine Milestone — `1,300+` Patches Crossed)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,305/1,305` Dual-Engine Clean-Room Patch Series** (`655` Chromium M159 `0001`–`0655` + `650` Gecko 159 `0001`–`0650`, crossing the **`1,300+` dual-engine patches milestone**) and **`40`-Symbol Native C-ABI (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the Wave 21 `1,275/1,275` baseline by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **WebGPU subgroup size limits anchor**, **Canvas 2D `putImageData` dirty-rect coherence**, **CSS Scroll-Driven Animations timeline coarsening**, **CSS Paint Worklet DPR anchor**, **SVG `getPointAtLength` path quantization**, **QUIC `initial_max_streams_bidi` anchor**, **TLS 1.3 RFC 8449 `record_size_limit` anchor**, **`document.domain` FPI disable**, **`window.fence.reportEvent` FPI disable**, **Periodic Background Sync FPI disable**, **WebAudio `BiquadFilterNode` frequency response deterministic float32**, **WebRTC RTP header extensions order anchor**, **Wasm Memory64 max pages clamp**, **`Intl.supportedValuesOf` calendars anchor**, and **Element Timing API `renderTime` RFP coarsening**, paired with C++20 overlay enhancements (`audio`, `wasm_simd`, `rects`) and the additive **`38 → 40` C-ABI expansion** (`prism_svg_quantize_path_length_px`, `prism_tls_clamp_record_size_limit`).

---

## 1. Milestone Baseline & Wave 22 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Wave 21 Baseline (`1,275/1,275` Milestone) | Wave 22 Target (`1,305/1,305` Milestone — `1,300+`) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `640` patches (`0001`–`0640`) | **`655` patches (`0001`–`0655`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `635` patches (`0001`–`0635`) | **`650` patches (`0001`–`0650`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,275` clean-room patches | **`1,305` clean-room patches (`+30`, `1,300+` crossed)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`audio`, `wasm_simd`, `rects` Wave 22 enhancements) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `38` symbols (`prism_cabi.{h,cc}`) | **`40` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0655`) and Gecko (`0001`–`0650`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, crossing the **`1,300+`** threshold at **`1,305/1,305`** verified dual-engine clean-room patches in Wave 22.

---

## 2. Dual-Engine `1,305/1,305` Patch Series Blueprint (`0641`–`0655` Chromium / `0636`–`0650` Gecko)

Wave 22 introduces zero duplicate surfaces against the Wave 21 `1,275` patch series, closing remaining WebGPU `GPUSupportedLimits` `minSubgroupSize`/`maxSubgroupSize` hardware-warp probing, Canvas 2D `putImageData(imageData, dx, dy, dirtyX, dirtyY, dirtyWidth, dirtyHeight)` dirty-rect farbling coherence, CSS Scroll-Driven Animations (`ScrollTimeline` / `ViewTimeline`) high-resolution scroll-offset timing, CSS Paint Worklet (`registerPaint`) `devicePixelRatio` host leakage, SVG `SVGGeometryElement.getPointAtLength()` Bezier tessellation subpixel divergence, QUIC `initial_max_streams_bidi` (`0x08`) RFC 9000 transport parameter anchoring, TLS 1.3 RFC 8449 `record_size_limit` (`0x001c`) ClientHello wire normalization, `document.domain` setter / `window.fence.reportEvent()` / Periodic Background Sync (`periodicSync.register()`) FPI disablement, WebAudio `BiquadFilterNode.getFrequencyResponse()` deterministic float32 magnitude/phase evaluation, WebRTC `RTCRtpTransceiver` RTP header-extension wire order anchoring, WebAssembly Memory64 (`address: "i64"`) max-page clamping, ICU `Intl.supportedValuesOf("calendar")` bundled calendar allowlist anchoring, and Element Timing API (`PerformanceElementTiming.renderTime`) RFP coarsening gaps beyond prior `putImageData` baseline fidelity (`0009`/`0007`), Fenced Frame config isolation (`0634`/`0629`), Periodic Background Sync gating (`0543`/`0538`), `BiquadFilterNode` coefficients & response clamping (`0473`/`0468`, `0606`/`0601`), WebRTC RTP header-extension profile ordering (`0379`/`0374`), and `Intl.DateTimeFormat` calendar coherence (`0149`/`0144`).

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **WebGPU: Subgroup Size Limits** | `0641-blink-webgpu-subgroup-size-limits-anchor.patch` | `0636-dom-webgpu-subgroup-size-limits-anchor.patch` | `third_party/blink/renderer/modules/webgpu/gpu_supported_limits.cc` / `dom/webgpu/SupportedLimits.cpp` | `webgpu`, `webgl`, `profile_loader` |
| **Canvas: `putImageData` Dirty-Rect** | `0642-blink-canvas-putimagedata-dirty-rect-coherence.patch` | `0637-dom-canvas-putimagedata-dirty-rect-coherence.patch` | `third_party/blink/renderer/modules/canvas/canvas2d/base_rendering_context_2d.cc` / `dom/canvas/CanvasRenderingContext2D.cpp` | `canvas`, `rects`, `profile_loader` |
| **CSS: Scroll-Driven Animations** | `0643-blink-css-scroll-driven-animations-timeline-coarsen.patch` | `0638-layout-css-scroll-driven-animations-timeline-coarsen.patch` | `third_party/blink/renderer/core/animation/scroll_timeline.cc` / `dom/animation/ScrollTimeline.cpp` | `timing`, `keyboard_css`, `profile_loader` |
| **CSS: Paint Worklet DPR Anchor** | `0644-blink-css-paint-worklet-dpr-anchor.patch` | `0639-layout-css-paint-worklet-dpr-anchor.patch` | `third_party/blink/renderer/modules/csspaint/paint_worklet_global_scope.cc` / `layout/style/nsCSSProps.cpp` | `screen`, `keyboard_css`, `canvas`, `profile_loader` |
| **SVG: `getPointAtLength` Quantize** | `0645-blink-svg-getpointatlength-path-quantize.patch` | `0640-dom-svg-getpointatlength-path-quantize.patch` | `third_party/blink/renderer/core/svg/svg_geometry_element.cc` / `dom/svg/SVGGeometryElement.cpp` | `rects`, `math`, `profile_loader` |
| **QUIC: `initial_max_streams_bidi`** | `0646-net-quic-initial-max-streams-bidi-anchor.patch` | `0641-netwerk-quic-initial-max-streams-bidi-anchor.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_config.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS 1.3: RFC 8449 `record_size_limit`** | `0647-net-tls13-rfc8449-record-size-limit-anchor.patch` | `0642-security-tls13-rfc8449-record-size-limit-anchor.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **`document.domain`: FPI Disable** | `0648-blink-document-domain-fpi-disable.patch` | `0643-dom-document-domain-fpi-disable.patch` | `third_party/blink/renderer/core/dom/document.cc` / `dom/base/Document.cpp` | `storage`, `tls`, `profile_loader` |
| **`window.fence.reportEvent`: FPI Disable** | `0649-blink-fence-report-event-fpi-disable.patch` | `0644-dom-fence-report-event-fpi-disable.patch` | `third_party/blink/renderer/core/html/fenced_frame/fence.cc` / `dom/base/nsGlobalWindowInner.cpp` | `storage`, `tls`, `profile_loader` |
| **Periodic Background Sync: FPI Disable** | `0650-blink-periodic-background-sync-fpi-disable.patch` | `0645-dom-periodic-background-sync-fpi-disable.patch` | `third_party/blink/renderer/modules/background_sync/periodic_sync_manager.cc` / `dom/serviceworkers/ServiceWorkerRegistration.cpp` | `storage`, `timing`, `profile_loader` |
| **WebAudio: `BiquadFilterNode` Freq F32** | `0651-blink-webaudio-biquad-freq-response-deterministic-f32.patch` | `0646-dom-webaudio-biquad-freq-response-deterministic-f32.patch` | `third_party/blink/renderer/modules/webaudio/biquad_processor.cc` / `dom/media/webaudio/BiquadFilterNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: RTP Header Extensions Order** | `0652-blink-webrtc-rtp-header-extensions-order-anchor.patch` | `0647-dom-webrtc-rtp-header-extensions-order-anchor.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_rtp_transceiver.cc` / `dom/media/webrtc/jsapi/RTCRtpTransceiver.cpp` | `webrtc`, `profile_loader` |
| **Wasm: Memory64 Max Pages Clamp** | `0653-v8-wasm-memory64-max-pages-clamp.patch` | `0648-js-wasm-memory64-max-pages-clamp.patch` | `v8/src/wasm/wasm-js.cc` / `js/src/wasm/WasmJS.cpp` | `wasm_simd`, `profile_loader` |
| **Intl: `supportedValuesOf` Calendars** | `0654-v8-intl-supported-values-of-calendars-anchor.patch` | `0649-js-intl-supported-values-of-calendars-anchor.patch` | `v8/src/objects/intl-objects.cc` / `js/src/builtin/intl/IntlObject.cpp` | `intl`, `timezone`, `profile_loader` |
| **Timing: Element Timing `renderTime`** | `0655-blink-element-timing-rendertime-rfp-coarsen.patch` | `0650-dom-element-timing-rendertime-rfp-coarsen.patch` | `third_party/blink/renderer/core/timing/performance_element_timing.cc` / `dom/performance/PerformanceObserver.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 22 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 22 Native Enforcement Mechanism | Backing Overlay Modules | Wave 22 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Coarsens CSS Scroll-Driven Animations (`ScrollTimeline` / `ViewTimeline`) progress ticks onto `16.67 ms` compositor steps, clamps Wasm Memory64 max pages to anchored `device_memory_gb` tiers, locks `Intl.supportedValuesOf("calendar")` to the bundled ICU allowlist, and coarsens `PerformanceElementTiming.renderTime` onto `16.67 ms` / `0.1 ms` RFP boundaries. | `timing`, `keyboard_css`, `wasm_simd`, `intl` | `0643`, `0653`–`0655` / `0638`, `0648`–`0650` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Anchors CSS Paint Worklet `PaintWorkletGlobalScope.devicePixelRatio` to the profile DPR (`1.0` / `2.0`) and quantizes SVG `SVGGeometryElement.getPointAtLength()` / `getTotalLength()` path metrics onto deterministic `0.25 CSS px` grids via `prism_svg_quantize_path_length_px`, ensuring Houdini paint canvases and SVG geometry never expose host zoom or fractional letterbox deltas. | `screen`, `rects`, `math` | `0644`–`0645` / `0639`–`0640` |
| **Tor Browser — First-Party Isolation (FPI)** | Enforces origin-keyed agent clusters by disabling `document.domain` relaxation mutations, disables `window.fence.reportEvent()` cross-site beacon dispatch, and disables Periodic Background Sync (`periodicSync.register()` / wake-up scheduling) across all third-party and background contexts to eliminate cross-site and offline-window tracking. | `storage`, `tls`, `timing` | `0648`–`0650` / `0643`–`0645` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Maintains Canvas 2D `putImageData` dirty-rect readback/writeback coherence and CSS Paint Worklet rasterization against the bundled OS font registry (`prism::fonts`) and `prism::canvas` farbler so partial-rect text/glyph blits and Houdini paint callbacks never leak host rasterizer subpixel masks. | `canvas`, `rects`, `fonts` | `0642`, `0644` / `0637`, `0639` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / WebRTC / Wire Coherence** | Anchors WebGPU `minSubgroupSize`/`maxSubgroupSize` limits to the GPU vendor tier, normalizes QUIC `initial_max_streams_bidi` (`0x08`) and TLS 1.3 RFC 8449 `record_size_limit` (`0x001c`) via `prism_tls_clamp_record_size_limit`, enforces deterministic float32 `BiquadFilterNode.getFrequencyResponse()` evaluation, and locks WebRTC RTP header-extension wire order. | `webgpu`, `tls`, `audio`, `webrtc` | `0641`, `0646`–`0647`, `0651`–`0652` / `0636`, `0641`–`0642`, `0646`–`0647` |

---

## 4. Graphics, Canvas, CSS & SVG Determinism (`0641`–`0645` / `0636`–`0640`)

### Threat Model
1. **WebGPU Subgroup Size Limits Hardware-Warp Fingerprinting (`0641` / `0636`):** `GPUAdapter.limits` and `GPUDevice.limits` expose `minSubgroupSize` and `maxSubgroupSize` when the `subgroups` feature is present. Hardware architectures emit distinct ranges: NVIDIA warps report `[32, 32]`, AMD RDNA wave32/wave64 reports `[32, 64]`, Intel Gen12/Xe reports `[8, 32]`, and Apple Silicon SIMD-groups report `[32, 32]` (or `[4, 32]` on older Metal tiers). Unanchored subgroup bounds immediately expose the physical GPU silicon beneath the anchored WebGL/WebGPU vendor string.
2. **Canvas 2D `putImageData` Dirty-Rect Farbling Oracle (`0642` / `0637`):** While full-surface `putImageData`/`getImageData` fidelity is protected (`0009`/`0007`), passing a sub-region dirty rectangle (`putImageData(img, dx, dy, dirtyX, dirtyY, dirtyWidth, dirtyHeight)`) and immediately reading back overlapping vs. non-overlapping tiles exposes whether perturbation is applied per-blit or per-pixel coordinate, and can leak uninitialized Skia/Cairo/CoreGraphics backing-store premultiplication artifacts along dirty-rect edges.
3. **CSS Scroll-Driven Animations High-Resolution Timeline Probing (`0643` / `0638`):** `ScrollTimeline` and `ViewTimeline` drive CSS `@keyframes` and Web Animations `animation.currentTime` directly from compositor scroll offsets. Polling `getComputedStyle()` or `animation.effect.getComputedTiming().progress` during wheel/touchpad inertia scrolls leaks host compositor refresh rate (`120 Hz` / `144 Hz` / `240 Hz`), OS smooth-scroll physics curves, and subpixel wheel step granularity.
4. **CSS Paint Worklet (`registerPaint`) Host DPR Leakage (`0644` / `0639`):** Inside `PaintWorkletGlobalScope`, `devicePixelRatio` and backing-store dimensions passed to `paint(ctx, geom, properties)` can reflect the unquantized host physical display scale (`1.25`, `1.5`, `1.75`, `2.625`) rather than the profile-anchored `window.devicePixelRatio`, creating a cross-context DPR mismatch oracle between main-thread JS and Houdini paint callbacks.
5. **SVG `getPointAtLength()` Bezier Tessellation Divergence (`0645` / `0640`):** `SVGGeometryElement.getPointAtLength(distance)` and `getTotalLength()` flatten cubic/quadratic Bezier curves using engine- and CPU-specific adaptive subdivision tolerances (Skia `SkPathMeasure` vs. Moz2D `Path::ComputePointAtLength` with FMA/SSE/NEON rounding). Querying steep Bezier arcs produces deterministic float32/float64 coordinate residuals that classify the underlying math library and CPU ISA.

### Clean-Room C++20 Architecture
Extending `prism::privacy` (`engine/src_overlay/prism/rects/prism_client_rects.{h,cc}`), `prism::webgpu`, `prism::canvas`, `prism::timing`, `prism::keyboard_css`, `prism::screen`, and `prism::math`:
1. **WebGPU Subgroup Size Limits Anchor (`0641` / `0636`):** Pin `GPUSupportedLimits::minSubgroupSize()` / `maxSubgroupSize()` and `dom::webgpu::SupportedLimits` to the profile-anchored GPU vendor tier (`[32, 32]` canonical desktop/Apple Silicon tier; `[8, 32]` Intel Xe tier) coherent with `prism_webgpu_validate_shader_tier` (`#19`), rejecting raw driver subgroup range leakage.
2. **Canvas 2D `putImageData` Dirty-Rect Coherence (`0642` / `0637`):** Validate and clip dirty-rect bounds via `prism::privacy::VerifyPutImageDataDirtyRectBounds()` and derive pixel-coordinate-keyed SipHash perturbation inside `BaseRenderingContext2D::putImageData` and `CanvasRenderingContext2D::PutImageData` so dirty-rect partial writes and full-canvas writes remain bit-coherent with zero premultiplication seam leakage.
3. **CSS Scroll-Driven Animations Timeline Coarsening (`0643` / `0638`):** Quantize `ScrollTimeline::CurrentTimeMilliseconds()` and `dom::ScrollTimeline` normalized progress values onto `16.67 ms` (`60 Hz` compositor) / `0.5%` discrete progress buckets via `prism::timing`, eliminating high-refresh-rate and wheel-inertia side channels.
4. **CSS Paint Worklet DPR Anchor (`0644` / `0639`):** Bind `PaintWorkletGlobalScope::devicePixelRatio()` and Gecko CSS paint-worklet scale factors strictly to `PrismRuntimeProfile::device_pixel_ratio` via `prism::screen`, maintaining 1:1 parity with `window.devicePixelRatio` and Tor `200×100` letterboxed viewports.
5. **SVG `getPointAtLength` Path Quantization (`0645` / `0640`):** Add `QuantizeSvgPathLengthPx(raw_px)` in `prism::privacy` (`engine/src_overlay/prism/rects/prism_client_rects.{h,cc}`, exported via C-ABI symbol `#39`, `prism_svg_quantize_path_length_px`) snapping `getTotalLength()` and `getPointAtLength()` `DOMPoint` `(x, y)` coordinates onto deterministic `0.25 CSS px` steps within `[0.0, 1000000.0] px`, neutralizing Skia/Moz2D Bezier flattening drift.

---

## 5. QUIC / TLS 1.3 Wire Coherence & FPI `document.domain` / `window.fence.reportEvent` / Periodic Background Sync Disablement (`0646`–`0650` / `0641`–`0645`)

### Threat Model
1. **QUIC `initial_max_streams_bidi` Transport Parameter Fingerprinting (RFC 9000 §18.2, `0646` / `0641`):** The QUIC `initial_max_streams_bidi` (`0x08`) transport parameter advertises the initial bidirectional stream concurrency ceiling in the Initial packet. Authentic Chromium QUICHE advertises `100` bidirectional streams (`kDefaultMaxStreamsPerConnection`), whereas Gecko Neqo advertises `16`–`100` depending on HTTP/3 profile; non-standard values (e.g., `0`, `4`, `256`, `1024`) immediately distinguish custom or misconfigured QUIC stacks at CDN edge nodes.
2. **TLS 1.3 RFC 8449 `record_size_limit` Extension Fingerprinting (`0647` / `0642`):** The RFC 8449 `record_size_limit` (`0x001c`) ClientHello extension specifies the maximum plaintext+content-type record size the client accepts. Authentic Gecko 159 (NSS) advertises `16385` (`0x4001`, i.e., `2^14 + 1` for TLS 1.3 inner content type), whereas authentic Chromium M159 (BoringSSL) omits `0x001c` in ClientHello. Emitting non-canonical values (`4096`, `16384` under TLS 1.3, `> 16385`, or `< 64`) or emitting `0x001c` under a Chromium JA4 profile creates an immediate wire-fingerprint contradiction.
3. **`document.domain` Cross-Origin Subdomain Relaxation (`0648` / `0643`):** Mutating `document.domain` to a registrable superdomain relaxes the Same-Origin Policy between sibling subdomains (`a.example.com` and `b.example.com`), bypassing origin-keyed agent clusters and weakening FPI storage/DOM isolation.
4. **`window.fence.reportEvent()` Cross-Site Ad-Beacon Channel (`0649` / `0644`):** Even with `<fencedframe>` config isolation (`0634`/`0629`), `window.fence.reportEvent()`, `window.fence.setReportEventDataForAutomaticBeacons()`, and `window.fence.notifyEvent()` expose an out-of-band event-reporting API designed to exfiltrate impression and conversion beacons to third-party reporting origins outside standard FPI request partitioning.
5. **Periodic Background Sync Offline-Window Tracking (`0650` / `0645`):** Beyond baseline registration gating (`0543`/`0538`), `ServiceWorkerRegistration.periodicSync` (`register()`, `getTags()`, `unregister()`) and `periodicsync` background wake-up events allow origins to wake headless workers on host OS network/battery cadence, leaking device uptime, network transitions, and IP-rotation correlation across sessions.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota`:
1. **QUIC `initial_max_streams_bidi` Anchor (`0646` / `0641`):** Add `ClampQuicInitialMaxStreamsBidi(raw_streams)` in `prism::tls` clamping QUIC `initial_max_streams_bidi` (`0x08`) inside QUICHE (`QuicConfig`) and Neqo (`Http3Session`) to canonical `[16, 100]` (`100` anchored browser default), preventing custom-stack stream-limit fingerprinting.
2. **TLS 1.3 RFC 8449 `record_size_limit` Anchor (`0647` / `0642`):** Add `ClampTlsRecordSizeLimit(raw_bytes)` in `prism::tls` (exported via C-ABI symbol `#40`, `prism_tls_clamp_record_size_limit`) enforcing RFC 8449 §4 valid bounds (`[64, 16385]` bytes for TLS 1.3; `16385` canonical Gecko 159 NSS value, and `0` / extension omitted on Chromium M159 BoringSSL) inside `SSLClientSocketImpl` and `nsNSSIOLayer`.
3. **Strict FPI Disablement for `document.domain`, `window.fence.reportEvent`, and Periodic Background Sync (`0648`–`0650` / `0643`–`0645`):** Lock every document to origin-keyed agent clusters (`document.domain` setter becomes a no-op / throws `SecurityError` consistent with `Origin-Agent-Cluster: ?1`), stub/reject `window.fence.reportEvent()` and automatic beacon registration with zero network dispatch, and disable `periodicSync.register()` (returning rejected `NotAllowedError` / empty tag list) strictly scoped under:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$

| Wire / FPI Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **QUIC `initial_max_streams_bidi` (`0x08`)** | `100` (canonical QUICHE) | `100` (canonical Neqo ceiling) | Clamped by `ClampQuicInitialMaxStreamsBidi` |
| **TLS 1.3 RFC 8449 `record_size_limit` (`0x001c`)** | Omitted (`0`, canonical BoringSSL) | `16385` (`0x4001`, canonical NSS) | Clamped by `prism_tls_clamp_record_size_limit` |
| **`document.domain` Setter** | Disabled (`Origin-Agent-Cluster` locked) | Disabled (`Origin-Agent-Cluster` locked) | Zero cross-subdomain SOP relaxation |
| **`window.fence.reportEvent` & Periodic Sync** | Disabled / zero network beacons | Disabled / zero background wakeups | Zero cross-site or offline-cadence leaks |

---

## 6. Audio, WebRTC, WebAssembly, ICU & Element Timing Hardening (`0651`–`0655` / `0646`–`0650`)

### Threat Model
1. **WebAudio `BiquadFilterNode.getFrequencyResponse()` Float32 Drift (`0651` / `0646`):** Beyond filter coefficient normalization (`0473`/`0468`) and response clamping (`0606`/`0601`), `BiquadFilterNode.getFrequencyResponse(frequencyHz, magResponse, phaseResponse)` evaluates complex transfer functions $H(e^{j\omega})$ via `cos`/`sin`/`atan2`/`sqrt` across arbitrary caller-supplied frequency arrays. Platform `libm` differences (glibc vs. musl vs. UCRT vs. Apple libSystem) and FMA contraction produce ULP-level float32 divergence in `magResponse` and `phaseResponse` arrays, forming a zero-render synchronous OS/CPU fingerprint.
2. **WebRTC `RTCRtpTransceiver` RTP Header Extensions Order Leakage (`0652` / `0647`):** Even with baseline RTP header-extension profile filtering (`0379`/`0374`), `RTCRtpTransceiver.setHeaderExtensionsToNegotiate()` / `getHeaderExtensionsToNegotiate()` and SDP `a=extmap` emission expose engine- and platform-specific extension ordering (e.g., `abs-send-time`, `transport-cc`, `video-orientation`, `playout-delay`, `color-space`, `av1-dependency-descriptor`) tied to hardware codec and capture-pipeline capabilities.
3. **WebAssembly Memory64 (`address: "i64"`) Max-Pages Host RAM Probing (`0653` / `0648`):** While 32-bit `WebAssembly.Memory` is clamped via `prism_wasm_clamp_max_memory_pages` (`#29`), WebAssembly Memory64 (`new WebAssembly.Memory({ initial: 1n, maximum: N, address: "i64" })`) permits `maximum` values exceeding `65536` pages (`4 GiB`). Binary-searching the maximum accepted `maximum` page count or `memory.grow()` failure threshold directly probes host physical RAM, OS virtual address-space width (`48-bit` vs. `57-bit`), and swap limits.
4. **`Intl.supportedValuesOf("calendar")` ICU Version & OS Table Leakage (`0654` / `0649`):** Beyond `Intl.DateTimeFormat` calendar coherence (`0149`/`0144`), calling `Intl.supportedValuesOf("calendar")` enumerates the full compiled ICU calendar list (e.g., `buddhist`, `chinese`, `coptic`, `dangi`, `ethioaa`, `ethiopic`, `gregory`, `hebrew`, `indian`, `islamic-*`, `iso8601`, `japanese`, `persian`, `roc`). Divergent ICU builds or host-patched `icudtl.dat` packages alter list membership and lexicographical order, exposing the exact host OS/ICU revision.
5. **Element Timing API `renderTime` Sub-Millisecond Paint Oracle (`0655` / `0650`):** `PerformanceElementTiming` (`elementtiming` attribute + `PerformanceObserver({ type: "element" })`) exposes `renderTime`, `loadTime`, `intersectionRect`, and `naturalWidth`/`naturalHeight`. Uncoarsened `renderTime` timestamps reveal exact GPU compositor commit latency, font-shaping completion timing, and display VSync phase, while `intersectionRect` can leak unquantized subpixel layout offsets.

### Clean-Room C++20 Architecture
Extending `prism::audio` (`engine/src_overlay/prism/audio/prism_audio_farbler.{h,cc}`), `prism::wasm_simd` (`engine/src_overlay/prism/wasm_simd/prism_wasm_simd_threads.{h,cc}`), `prism::webrtc_sdp`, `prism::intl`, and `prism::timing`:
1. **WebAudio `BiquadFilterNode` Frequency Response Deterministic Float32 (`0651` / `0646`):** Add `QuantizeBiquadFrequencyResponseF32(raw_val)` and `EvaluateCanonicalBiquadResponseF32(...)` in `prism::audio` (`prism_audio_farbler.{h,cc}`), computing $H(e^{j\omega})$ in IEEE-754 `double` precision with FMA disabled, flushing subnormals to `+0.0f`, and quantizing `magResponse` and `phaseResponse` onto deterministic `1e-6f` float32 steps inside `BiquadProcessor::GetFrequencyResponse` and `BiquadFilterNode::GetFrequencyResponse`.
2. **WebRTC RTP Header Extensions Order Anchor (`0652` / `0647`):** Sort and filter `RTCRtpTransceiver` header extensions and SDP `a=extmap` entries against the canonical per-engine allowlist order (`urn:ietf:params:rtp-hdrext:sdes:mid`, `ssrc-audio-level`, `abs-send-time`, `transport-wide-cc`, `video-orientation`, `toffset`) via `prism::webrtc_sdp`, stripping hardware-dependent experimental URIs.
3. **Wasm Memory64 Max Pages Clamp (`0653` / `0648`):** Add `ClampWasmMemory64MaxPages(requested_pages, device_memory_gb)` in `prism::wasm_simd` (`prism_wasm_simd_threads.{h,cc}`) clamping `address: "i64"` `WebAssembly.Memory` descriptors and `memory.grow()` requests to deterministic `device_memory_gb`-anchored ceilings (`<= 65536` pages = `4 GiB` on `<= 8 GB` profiles; `<= 131072` pages = `8 GiB` on `>= 16 GB` profiles) inside `v8/src/wasm/wasm-js.cc` and `js/src/wasm/WasmJS.cpp`.
4. **`Intl.supportedValuesOf` Calendars Anchor (`0654` / `0649`):** Pin `Intl.supportedValuesOf("calendar")` inside `v8/src/objects/intl-objects.cc` and `js/src/builtin/intl/IntlObject.cpp` to the canonical sorted bundled-ICU calendar set defined in `prism::intl`, ensuring identical array length, identifiers, and ordering across Chromium M159 and Gecko 159 regardless of host OS.
5. **Element Timing API `renderTime` RFP Coarsening (`0655` / `0650`):** Route `PerformanceElementTiming::renderTime()` and `loadTime()` through `prism::timing` onto deterministic `16.67 ms` (`60 Hz` compositor) / `0.1 ms` RFP steps and quantize `intersectionRect` via `prism::privacy`, neutralizing compositor-phase and image-decode timing side channels.

---

## 7. C++20 Overlay Enhancements & `40`-Symbol C-ABI Design (`libprism_engine.so`)

### Wave 22 C++20 Overlay Enhancements (`engine/src_overlay/prism/`)
1. **`audio` (`prism_audio_farbler.{h,cc}`):** Builds on `AudioFarbler`, `QuantizeBiquadGainDb()`, and `VerifyWaveShaperOversampleCoherence()` to add `QuantizeBiquadFrequencyResponseF32(raw_val)` and `EvaluateCanonicalBiquadResponseF32(...)` enforcing deterministic double-promoted `BiquadFilterNode.getFrequencyResponse()` magnitude and phase outputs rounded to `1e-6f` steps with subnormals flushed to `+0.0f`.
2. **`wasm_simd` (`prism_wasm_simd_threads.{h,cc}`):** Builds on `WasmCapabilityEnvelope`, `WasmMemoryPolicy`, `ValidateMemoryDescriptor()`, and `ClampWasmMaxMemoryPages()` to add `ClampWasmMemory64MaxPages(requested_pages, device_memory_gb)` capping 64-bit `WebAssembly.Memory` (`address: "i64"`) page budgets (`64 KiB`/page) to anchored `device_memory_gb` bounds so Memory64 allocations cannot probe host physical RAM.
3. **`rects` (`prism_client_rects.{h,cc}`):** Builds on `FarbleBoundingClientRect()`, `VerifyContainerQueryRectCoherence()`, and `QuantizeSvgPathCoordinate()` to add `QuantizeSvgPathLengthPx(raw_px)` (backing C-ABI `#39`, `prism_svg_quantize_path_length_px`) quantizing SVG `getPointAtLength()` / `getTotalLength()` path metrics onto deterministic `0.25 CSS px` steps (`[0.0, 1000000.0] px` bounds), plus `VerifyPutImageDataDirtyRectBounds()` for Canvas 2D dirty-rect sub-region coherence.
4. **C-ABI Backing Helpers (`tls`):** Extends `prism::tls` (`prism_tls_ja4_profile.{h,cc}`) with `ClampTlsRecordSizeLimit(raw_bytes)` (backing C-ABI `#40`, `prism_tls_clamp_record_size_limit`) enforcing RFC 8449 `record_size_limit` (`0x001c`) bounds (`0` omitted or `[64, 16385]` bytes, `16385` canonical TLS 1.3 NSS ceiling) and `ClampQuicInitialMaxStreamsBidi(raw_streams)` anchoring QUIC `initial_max_streams_bidi` (`0x08`) to `[16, 100]`.

### Complete `40`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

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
| 37 | `prism_timing_coarsen_loaf_ms(raw_ms, out_ms)` | Wave 21 Baseline | `prism_performance_timing` — coarsens Long Animation Frames (LoAF) timestamps and durations onto deterministic `16.67 ms` (`60 Hz`) RFP compositor ticks (`[0.0, 60000.0] ms` bounds) |
| 38 | `prism_quic_clamp_datagram_frame_size(raw_bytes, out_clamped_bytes)` | Wave 21 Baseline | `prism_tls_ja4_profile` — clamps QUIC RFC 9221 `max_datagram_frame_size` (`0x20`) to canonical `0` (disabled) or `[1200, 65536]` byte ceiling (`65536` anchored browser default) |
| **39** | **`prism_svg_quantize_path_length_px(raw_px, out_quantized_px)`** | **Wave 22 Additive** | **`prism_client_rects` — quantizes SVG `getPointAtLength()` / `getTotalLength()` path distances and coordinates onto deterministic `0.25 CSS px` steps (`[0.0, 1000000.0] px` bounds)** |
| **40** | **`prism_tls_clamp_record_size_limit(raw_bytes, out_clamped_bytes)`** | **Wave 22 Additive** | **`prism_tls_ja4_profile` — clamps TLS 1.3 RFC 8449 `record_size_limit` (`0x001c`) to canonical `0` (omitted, BoringSSL) or `[64, 16385]` bytes (`16385` canonical Gecko 159 NSS ceiling)** |

### Wave 22 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #39: Quantizes a raw SVG path length or getPointAtLength() metric
 * (in CSS px) onto deterministic 0.25 CSS px steps within [0.0, 1000000.0] px,
 * writing the quantized value into *out_quantized_px.
 * Returns PRISM_OK (0) on success,
 * PRISM_ERR_INVALID_ARG (-1) if out_quantized_px is NULL, or if raw_px is
 * NaN, Inf, or < 0.0. */
PRISM_CABI_EXPORT int32_t prism_svg_quantize_path_length_px(
    double raw_px,
    double* out_quantized_px);

/* Symbol #40: Clamps a TLS 1.3 RFC 8449 record_size_limit (0x001c) extension
 * value (in bytes) to canonical 0 (omitted, Chromium M159 BoringSSL) or
 * [64, 16385] bytes (16385 canonical Gecko 159 NSS ceiling), writing the
 * clamped value into *out_clamped_bytes.
 * Returns PRISM_OK (0) on success,
 * PRISM_ERR_INVALID_ARG (-1) if out_clamped_bytes is NULL or raw_bytes < 0. */
PRISM_CABI_EXPORT int32_t prism_tls_clamp_record_size_limit(
    int32_t raw_bytes,
    int32_t* out_clamped_bytes);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive:** Symbols `#1`–`#38` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#39`–`#40` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`40` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 22 patch (`0641`–`0655` Chromium, `0636`–`0650` Gecko), overlay enhancement (`audio`, `wasm_simd`, `rects`, `tls`), and C-ABI symbol addition (`#39`–`#40`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,305/1,305`** patches (`655` Chromium `0001`–`0655` + `650` Gecko `0001`–`0650`, crossing the `1,300+` dual-engine patches milestone), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `40`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies `40` exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/NaN C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
