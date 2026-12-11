<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Team 1 Wave 33 Deep Research & Clean-Room Architecture (`1,635/1,635` Dual-Engine Milestone & `62` C-ABI Symbols)

> **Date:** `2026-12-09`  
> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,635/1,635` Dual-Engine Clean-Room Patch Series** (**`820` Chromium M159** `0001`–`0820` + **`815` Gecko 159** `0001`–`0815`), **`35` ISO C++20 Overlay Modules**, and **`62` Exported Native C-ABI Symbols (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Clean-room technical specification for **Team 1 Wave 33**, advancing Prism Browser from the Wave 32 `1,605/1,605` baseline by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **Canvas `filter` `drop-shadow()` quantization**, **WebGPU vertex buffer `arrayStride` clamping**, **bundled OS `font-variant-ligatures` anchoring**, **CSS `@media (dynamic-range)` standard anchoring**, **WebGL2 transform feedback varyings clamping**, **HTTP/3 `PRIORITY_UPDATE` frame normalization**, **TLS 1.3 early-data 0-RTT disabling**, **QUIC `PATH_CHALLENGE` padding bucketing**, **FPI WebTransport session partitioning**, **FPI `ReportingObserver` origin isolation**, **WebAudio `ConvolverNode` normalization determinism**, **WebRTC RTP header extension order anchoring**, **Wasm tail-call frame depth clamping**, **`Intl.PluralRules` range locale anchoring**, and **`PerformanceNavigationTiming.activationStart` coarsening**, paired with C++20 overlay additions (`prism::webgpu::ClampVertexBufferArrayStride`, `prism::tls::BucketQuicPathChallengePaddingBytes`) and the additive **`60 → 62` C-ABI expansion** (`prism_webgpu_clamp_vertex_buffer_array_stride`, `prism_quic_bucket_path_challenge_padding_bytes`).

---

## 1. Milestone Baseline & Wave 33 Delta (`1,635/1,635` Dual-Engine Patches & `62` C-ABI Symbols)

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Wave 32 Baseline (`1,605/1,605` Milestone) | Wave 33 Target (`1,635/1,635` & `62` C-ABI Symbols) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `805` patches (`0001`–`0805`) | **`820` patches (`0001`–`0820`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `800` patches (`0001`–`0800`) | **`815` patches (`0001`–`0815`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,605` clean-room patches | **`1,635` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`webgpu`, `tls` Wave 33 additions/exports) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `60` symbols (`prism_cabi.{h,cc}`) | **`62` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0820`) and Gecko (`0001`–`0815`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, reaching **`1,635/1,635`** verified clean-room patches (**`820` Chromium M159** + **`815` Gecko 159**) and **`62` exported C-ABI symbols** in Wave 33.

---

## 2. Dual-Engine `1,635/1,635` Patch Series Blueprint (`0806`–`0820` Chromium / `0801`–`0815` Gecko)

Wave 33 introduces zero duplicate surfaces against the Wave 32 `1,605` patch series, closing remaining Canvas 2D `ctx.filter = "drop-shadow(...)"` SVG/Skia/Moz2D blur-radius and offset divergence, WebGPU `GPUVertexBufferLayout.arrayStride` / `maxVertexBufferArrayStride` capability probing, bundled OS font `font-variant-ligatures` OpenType `liga`/`clig`/`dlig`/`calt` shaping leaks, CSS `@media (dynamic-range: standard)` and `matchMedia` HDR-transition clamping, WebGL2 `MAX_TRANSFORM_FEEDBACK_SEPARATE_COMPONENTS` / `MAX_TRANSFORM_FEEDBACK_INTERLEAVED_COMPONENTS` / `MAX_TRANSFORM_FEEDBACK_SEPARATE_ATTRIBS` varyings divergence, HTTP/3 RFC 9218 `PRIORITY_UPDATE` (`0x0f0700` / `0x0f0701`) frame wire normalization, TLS 1.3 RFC 8446 `early_data` (`0x002a`) 0-RTT replay and linkage disabling, QUIC RFC 9000 `PATH_CHALLENGE` (`0x1a`) path-validation datagram padding bucketing, FPI WebTransport (`new WebTransport(url)`) HTTP/3 session and connection-pool partitioning, FPI `ReportingObserver` (`deprecation`, `intervention`, `csp-violation`, `crash`) origin isolation, WebAudio `ConvolverNode.normalize` RMS gain-scaling floating-point drift, WebRTC RTP header extension (`extmap`) SDP order anchoring, Wasm tail-call (`return_call` / `return_call_indirect`) frame-depth boundary clamping, ICU `Intl.PluralRules.prototype.selectRange()` locale anchoring, and `PerformanceNavigationTiming.activationStart` prerender-activation timing coarsening.

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **Canvas: `filter` `drop-shadow()` Quantization** | `0806-blink-canvas-filter-drop-shadow-quantize.patch` | `0801-dom-canvas-filter-drop-shadow-quantize.patch` | `third_party/blink/renderer/modules/canvas/canvas2d/canvas_filter_operation_resolver.cc` / `dom/canvas/CanvasRenderingContext2D.cpp` | `canvas`, `math`, `profile_loader` |
| **WebGPU: Vertex Buffer `arrayStride` Clamping** | `0807-blink-webgpu-vertex-buffer-array-stride-clamp.patch` | `0802-dom-webgpu-vertex-buffer-array-stride-clamp.patch` | `third_party/blink/renderer/modules/webgpu/gpu_render_pipeline.cc` / `dom/webgpu/Device.cpp` | `webgpu`, `webgpu_wgsl`, `profile_loader` |
| **Fonts: Bundled `font-variant-ligatures` Anchor** | `0808-blink-fonts-variant-ligatures-bundled-anchor.patch` | `0803-gfx-fonts-variant-ligatures-bundled-anchor.patch` | `third_party/blink/renderer/platform/fonts/shaping/harfbuzz_shaper.cc` / `gfx/thebes/gfxHarfBuzzShaper.cpp` | `fonts`, `profile_loader` |
| **CSS: `@media (dynamic-range)` Standard Anchor** | `0809-blink-css-media-dynamic-range-standard-anchor.patch` | `0804-layout-css-media-dynamic-range-standard-anchor.patch` | `third_party/blink/renderer/core/css/media_values.cc` / `layout/style/GeckoBindings.cpp` | `keyboard_css`, `screen`, `profile_loader` |
| **WebGL2: Transform Feedback Varyings Clamp** | `0810-blink-webgl2-transform-feedback-varyings-clamp.patch` | `0805-dom-webgl2-transform-feedback-varyings-clamp.patch` | `third_party/blink/renderer/modules/webgl/webgl2_rendering_context_base.cc` / `dom/canvas/ClientWebGLContext.cpp` | `webgl`, `webgl2`, `profile_loader` |
| **HTTP/3: `PRIORITY_UPDATE` Frame Normalization** | `0811-net-http3-priority-update-frame-normalize.patch` | `0806-netwerk-http3-priority-update-frame-normalize.patch` | `net/quic/quic_chromium_client_session.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS 1.3: Early-Data 0-RTT Disabling** | `0812-net-tls13-early-data-0rtt-disable.patch` | `0807-security-tls13-early-data-0rtt-disable.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **QUIC: `PATH_CHALLENGE` Padding Bucketing** | `0813-net-quic-path-challenge-padding-bucket.patch` | `0808-netwerk-quic-path-challenge-padding-bucket.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_connection.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **FPI: WebTransport Session Partitioning** | `0814-blink-fpi-webtransport-session-partition.patch` | `0809-dom-fpi-webtransport-session-partition.patch` | `content/browser/webtransport/web_transport_connector_impl.cc` / `dom/webtransport/parent/WebTransportParent.cpp` | `storage`, `tls`, `profile_loader` |
| **FPI: `ReportingObserver` Origin Isolation** | `0815-blink-fpi-reporting-observer-origin-isolation.patch` | `0810-dom-fpi-reporting-observer-origin-isolation.patch` | `third_party/blink/renderer/core/frame/reporting_context.cc` / `dom/reporting/ReportingUtils.cpp` | `storage`, `profile_loader` |
| **WebAudio: `ConvolverNode` Normalization** | `0816-blink-webaudio-convolver-normalization-deterministic.patch` | `0811-dom-webaudio-convolver-normalization-deterministic.patch` | `third_party/blink/renderer/platform/audio/reverb.cc` / `dom/media/webaudio/blink/Reverb.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: RTP Header Extension Order Anchor** | `0817-blink-webrtc-rtp-header-extension-order-anchor.patch` | `0812-dom-webrtc-rtp-header-extension-order-anchor.patch` | `third_party/webrtc/pc/media_session.cc` / `dom/media/webrtc/jsep/JsepSessionImpl.cpp` | `webrtc`, `webrtc_codec`, `profile_loader` |
| **Wasm: Tail-Call Frame Depth Clamping** | `0818-v8-wasm-tail-call-frame-depth-clamp.patch` | `0813-js-wasm-tail-call-frame-depth-clamp.patch` | `v8/src/wasm/wasm-engine.cc` / `js/src/wasm/WasmInstance.cpp` | `wasm_simd`, `profile_loader` |
| **Intl: `Intl.PluralRules` Range Locale Anchor** | `0819-v8-intl-plural-rules-range-locale-anchor.patch` | `0814-js-intl-plural-rules-range-locale-anchor.patch` | `v8/src/objects/js-plural-rules.cc` / `js/src/builtin/intl/PluralRules.cpp` | `intl`, `profile_loader` |
| **Timing: `activationStart` Coarsening** | `0820-blink-timing-navigation-activation-start-coarsen.patch` | `0815-dom-timing-navigation-activation-start-coarsen.patch` | `third_party/blink/renderer/core/timing/performance_navigation_timing.cc` / `dom/performance/PerformanceNavigationTiming.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 33 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 33 Native Enforcement Mechanism | Backing Overlay Modules | Wave 33 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Coarsens `PerformanceNavigationTiming.activationStart` onto deterministic RFP millisecond boundaries via `prism::timing::CoarsenNavigationActivationMs`, clamps Wasm tail-call (`return_call` / `return_call_indirect`) stack-and-frame-depth guards so host stack sizing cannot be probed, pins `Intl.PluralRules.prototype.selectRange()` strictly to the bundled ICU/CLDR revision and profile locale, and enforces `@media (dynamic-range: standard)` SDR anchoring across static evaluation and live display-change events. | `timing`, `wasm_simd`, `intl`, `keyboard_css`, `screen` | `0809`, `0818`–`0820` / `0804`, `0813`–`0815` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Quantizes Canvas 2D `ctx.filter = "drop-shadow(dx dy blur color)"` offsets (`0.5 px` steps) and blur radii (`ClampShadowBlurRadiusPx`, `#59`) so filter-graph shadow rasterization stays invariant to DPR and `200×100` letterboxed viewport geometry, and keeps `(dynamic-range: standard)` coherent with the letterboxed display color-gamut profile. | `canvas`, `keyboard_css`, `screen` | `0806`, `0809` / `0801`, `0804` |
| **Tor Browser — First-Party Isolation (FPI)** | Partitions WebTransport HTTP/3 sessions and pooled QUIC transports strictly by `(profile_id, top_level_site, frame_origin)` storage keys, isolates `ReportingObserver` report queues and endpoint delivery contexts strictly per FPI origin partition, and disables TLS 1.3 `early_data` (`0x002a`) 0-RTT PSK replay so cross-site session resumption cannot link first-party contexts. | `storage`, `tls` | `0812`, `0814`–`0815` / `0807`, `0809`–`0810` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Constrains OpenType `font-variant-ligatures` (`common-ligatures`, `discretionary-ligatures`, `historical-ligatures`, `contextual`) HarfBuzz `GSUB` feature shaping strictly to bundled OS font faces verified in `VerifyBundledOsFontRegistry`, preventing host-installed extended font families from leaking distinctive ligature advance widths. | `fonts` | `0808` / `0803` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / Wire Coherence** | Clamps WebGPU `GPUVertexBufferLayout.arrayStride` / `maxVertexBufferArrayStride` onto 4-byte-aligned `[4, 2048]` real-device tiers via `prism::webgpu::ClampVertexBufferArrayStride` (`#61`), clamps WebGL2 transform feedback varyings ceilings onto canonical real-device tiers, normalizes HTTP/3 RFC 9218 `PRIORITY_UPDATE` frame emission, buckets QUIC `PATH_CHALLENGE` datagram padding strictly onto `{1200, 1280, 1350, 1440}` byte tiers via `prism::tls::BucketQuicPathChallengePaddingBytes` (`#62`), anchors WebRTC RTP `a=extmap` header extension ordering, and enforces IEEE-754 deterministic `ConvolverNode` impulse-response RMS normalization. | `webgpu`, `webgl2`, `tls`, `audio`, `math`, `webrtc_codec` | `0807`, `0810`–`0811`, `0813`, `0816`–`0817` / `0802`, `0805`–`0806`, `0808`, `0811`–`0812` |

---

## 4. Graphics, WebGPU, Fonts, CSS & WebGL2 (`0806`–`0810` / `0801`–`0805`)

### Threat Model
1. **Canvas `filter` `drop-shadow()` Subpixel & Blur-Radius Divergence (`0806` / `0801`):** Passing fractional offsets and blur standard deviations to `ctx.filter = "drop-shadow(1.37px 2.63px 4.19px rgba(...))"` invokes Skia `SkImageFilters::DropShadow` on Chromium and Moz2D/WebRender `FilterNode::DROP_SHADOW` on Gecko. Divergent subpixel offset snapping, Gaussian tap truncation, and blur-radius ceilings turn filtered canvas composites into high-entropy per-GPU / per-OS pixel hashes distinct from the un-filtered `ctx.shadowBlur` path hardened in Wave 32 (`0791` / `0786`).
2. **WebGPU Vertex Buffer `arrayStride` Capability Probing (`0807` / `0802`):** Querying `adapter.limits.maxVertexBufferArrayStride` and creating `GPURenderPipeline` descriptors with large or unaligned `vertex.buffers[i].arrayStride` values exposes hardware vertex-fetch stride ceilings (`2048 B` baseline WebGPU minimum vs. `4096 B` / `16384 B` on specific Vulkan/D3D12 desktop drivers vs. lower mobile driver limits), splitting GPUs within the same advertised `WebGpuProfile`.
3. **Bundled OS `font-variant-ligatures` OpenType `GSUB` Leakage (`0808` / `0803`):** Setting `font-variant-ligatures: common-ligatures discretionary-ligatures historical-ligatures contextual` triggers HarfBuzz `liga`, `clig`, `dlig`, `hlig`, and `calt` `GSUB` table lookups. When a host system contains newer or third-party font updates with extra ligature glyphs (e.g., `fi`, `fl`, `ffi`, `ct`, `st`, or programming ligatures), `measureText()` / `getBoundingClientRect()` advance-width deltas expose host-installed fonts outside the bundled OS font registry.
4. **CSS `@media (dynamic-range)` Standard Anchoring & Live-Transition Leaks (`0809` / `0804`):** Beyond initial media-query evaluation (`0794` / `0789`), moving a browser window between an SDR laptop panel and an HDR external display—or querying `MediaValues` and `matchMedia("(dynamic-range: high)")` / `matchMedia("(video-dynamic-range: high)")` `change` events—leaks real-time multi-monitor HDR transitions and OS color-management state.
5. **WebGL2 Transform Feedback Varyings Limit Fingerprinting (`0810` / `0805`):** Querying `gl.getParameter(gl.MAX_TRANSFORM_FEEDBACK_SEPARATE_COMPONENTS)` (`0x8C80`), `gl.MAX_TRANSFORM_FEEDBACK_INTERLEAVED_COMPONENTS` (`0x8C8A`), and `gl.MAX_TRANSFORM_FEEDBACK_SEPARATE_ATTRIBS` (`0x8C8B`), or invoking `gl.transformFeedbackVaryings()` near driver ceilings, distinguishes ANGLE D3D11 (`64`/`64`/`4`), Metal (`64`/`64`/`4`), desktop OpenGL (`64`/`128`/`4`), and mobile ES 3.0 drivers.

### Clean-Room C++20 Architecture
Extending `prism::canvas`, `prism::webgpu` (`engine/src_overlay/prism/webgpu/prism_webgpu_adapter.{h,cc}`), `prism::fonts`, `prism::keyboard_css`, `prism::screen`, `prism::webgl`, and `prism::webgl2`:
1. **Canvas `filter` `drop-shadow()` Quantization (`0806` / `0801`):** Intercept `drop-shadow()` filter resolution inside `canvas_filter_operation_resolver.cc` and `CanvasRenderingContext2D.cpp` via `prism::canvas`, quantizing `dx`/`dy` offsets onto deterministic `0.5 px` steps within `[-4096.0, 4096.0] px` and routing the blur standard deviation through `prism::canvas::ClampShadowBlurRadiusPx` (`#59`, `[0.0, 256.0] px` on `0.5 px` steps) before constructing the Skia/Moz2D filter graph.
2. **WebGPU Vertex Buffer `arrayStride` Clamping (`0807` / `0802`):** Clamp `maxVertexBufferArrayStride` advertisement and `GPUVertexBufferLayout.arrayStride` validation inside `gpu_render_pipeline.cc` and `Device.cpp` via `prism::webgpu::ClampVertexBufferArrayStride(raw_stride, tier_max)` (backing C-ABI `#61`), enforcing 4-byte alignment (`& ~3U`) within `[4, clamped_tier_max]` where `tier_max` is anchored in `[256, 2048]` bytes (`2048 B` canonical WebGPU baseline default when `tier_max == 0`).
3. **Bundled OS `font-variant-ligatures` Anchoring (`0808` / `0803`):** Gate HarfBuzz `liga`/`clig`/`dlig`/`hlig`/`calt` feature execution inside `harfbuzz_shaper.cc` and `gfxHarfBuzzShaper.cpp` through `prism::fonts`, restricting ligature substitution strictly to font faces verified in `VerifyBundledOsFontRegistry` and disabling non-bundled discretionary/historical ligature tables so advance widths remain bit-identical across hosts.
4. **CSS `@media (dynamic-range)` Standard Anchoring (`0809` / `0804`):** Pin `MediaValues::DynamicRange()` / `MediaValues::VideoDynamicRange()` in `media_values.cc` and Gecko's `Gecko_MediaFeatures_GetDynamicRange` in `GeckoBindings.cpp` unconditionally to `standard` (SDR) and suppress host HDR/SDR monitor-transition `MediaQueryList` `change` events via `prism::keyboard_css` and `prism::screen`.
5. **WebGL2 Transform Feedback Varyings Clamping (`0810` / `0805`):** Clamp `MAX_TRANSFORM_FEEDBACK_SEPARATE_COMPONENTS` (`64`), `MAX_TRANSFORM_FEEDBACK_INTERLEAVED_COMPONENTS` (`64`), and `MAX_TRANSFORM_FEEDBACK_SEPARATE_ATTRIBS` (`4`) inside `webgl2_rendering_context_base.cc` and `ClientWebGLContext.cpp` via `prism::webgl2`, rejecting `gl.transformFeedbackVaryings()` link requests exceeding the anchored profile ceiling so queryable limits and runtime behavior stay 100% consistent.

---

## 5. Network, TLS 1.3, QUIC, HTTP/3 & First-Party Isolation (`0811`–`0815` / `0806`–`0810`)

### Threat Model
1. **HTTP/3 `PRIORITY_UPDATE` Frame Wire Fingerprinting (`0811` / `0806`):** RFC 9218 defines HTTP/3 `PRIORITY_UPDATE` frames (`0x0f0700` for request streams, `0x0f0701` for push streams) carrying structured-field urgency (`u=0..7`) and incremental (`i`) parameters. Irregular urgency-to-resource-type mappings, non-canonical parameter ordering (`i, u=3` vs. `u=3, i`), or bursty reprioritization frames distinguish custom clients from stock Chromium M159 QUICHE and Gecko 159 Neqo traffic.
2. **TLS 1.3 Early-Data 0-RTT Replay & Cross-Site Linkage (`0812` / `0807`):** RFC 8446 §4.2.10 `early_data` (`0x002a`) allows clients to transmit encrypted application data in the first flight alongside a `pre_shared_key` (`0x0029`) ticket. Beyond replay-attack exposure on non-idempotent requests, emitting `early_data` extensions advertises prior-visit PSK possession to passive network observers and CDN edge nodes, creating a cross-connection linkage signal even when application-layer cookies are cleared.
3. **QUIC `PATH_CHALLENGE` Datagram Padding Size Fingerprinting (`0813` / `0808`):** Under RFC 9000 §8.2.1 and §14.1, QUIC endpoints pad UDP datagrams containing `PATH_CHALLENGE` (`0x1a`) or `PATH_RESPONSE` (`0x1b`) frames to at least `1200` bytes during path validation and migration. Exact padded UDP payload lengths derived from host NIC MTU probes (e.g., `1232 B`, `1378 B`, `1472 B` on PPPoE, WireGuard, or LTE interfaces) expose the user's underlying network link type and VPN encapsulation overhead.
4. **FPI WebTransport Session & Connection-Pool Leakage (`0814` / `0809`):** `new WebTransport(url)` establishes bidirectional HTTP/3 streams and unreliable QUIC datagrams. If the browser pools or reuses an underlying QUIC/HTTP/3 session across different top-level sites—or shares WebTransport `serverCertificateHashes` / congestion-controller state across origins—third-party trackers can correlate users across first-party boundaries.
5. **FPI `ReportingObserver` Cross-Origin Report Leakage (`0815` / `0810`):** `ReportingObserver` buffers `deprecation`, `intervention`, and `csp-violation` reports in document-associated queues and forwards batched payloads to `Reporting-Endpoints`. Without strict FPI partition isolation on both the in-memory observer queue and outbound reporting delivery context, cross-site embeds can observe intervention timing or correlate batched reports across top-level sites.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota` (`engine/src_overlay/prism/storage/prism_storage_quota.{h,cc}`):
1. **HTTP/3 `PRIORITY_UPDATE` Frame Normalization (`0811` / `0806`):** Intercept HTTP/3 RFC 9218 `PRIORITY_UPDATE` serialization inside `quic_chromium_client_session.cc` (QUICHE) and `Http3Session.cpp` (Neqo) via `prism::tls`, enforcing canonical RFC 8941 structured-field ordering (`u=<0..7>` followed by optional `, i`), suppressing redundant no-op reprioritization frames, and aligning urgency buckets strictly to engine-native defaults (`u=0` document, `u=1` stylesheet/font, `u=3` script/XHR, `u=4` image).
2. **TLS 1.3 Early-Data 0-RTT Disabling (`0812` / `0807`):** Unconditionally disable TLS 1.3 `early_data` (`0x002a`) 0-RTT transmission inside `ssl_client_socket_impl.cc` (`SSL_set_early_data_enabled(ssl, 0)`) and `nsNSSIOLayer.cpp` (`SSL_OptionSet(fd, SSL_ENABLE_0RTT_DATA, PR_FALSE)`) via `prism::tls`, ensuring every handshake completes full 1-RTT forward-secret key exchange with zero 0-RTT PSK linkage.
3. **QUIC `PATH_CHALLENGE` Padding Bucketing (`0813` / `0808`):** Route QUIC `PATH_CHALLENGE` / `PATH_RESPONSE` UDP datagram target padding sizes inside `quic_connection.cc` (QUICHE) and `Http3Session.cpp` (Neqo) through `prism::tls::BucketQuicPathChallengePaddingBytes(raw_bytes)` (backing C-ABI `#62`), snapping raw datagram lengths strictly onto four canonical MTU-safe buckets (`1200`, `1280`, `1350`, `1440` bytes), coherent with `#24` (`prism_webtransport_clamp_mtu`).
4. **FPI WebTransport Session Partitioning (`0814` / `0809`):** Key every WebTransport HTTP/3 session, QUIC transport pool entry, and `serverCertificateHashes` validation context inside `web_transport_connector_impl.cc` and `WebTransportParent.cpp` strictly by the FPI partition hash:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$
   preventing cross-site QUIC connection coalescing and tearing down all active WebTransport sessions upon profile/site eviction.
5. **FPI `ReportingObserver` Origin Isolation (`0815` / `0810`):** Isolate `ReportingContext` report queues inside `reporting_context.cc` and `ReportingUtils.cpp` strictly to `(profile_id, top_level_site, frame_origin)` via `prism::storage_quota`, dropping cross-partition report aggregation and ensuring outbound `Reporting-Endpoints` delivery uses the isolated FPI network partition.

| Wire / FPI Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **HTTP/3 `PRIORITY_UPDATE` (`0x0f0700`)** | Canonical RFC 9218 `u=<0..7>[, i]` ordering; no-op suppression | Canonical RFC 9218 `u=<0..7>[, i]` ordering; no-op suppression | Validated via `prism::tls` & `#46` |
| **TLS 1.3 `early_data` (`0x002a` 0-RTT)** | Disabled (`0-RTT = false`, strict 1-RTT) | Disabled (`SSL_ENABLE_0RTT_DATA = PR_FALSE`, strict 1-RTT) | Enforced via `prism::tls` & `#23` |
| **QUIC `PATH_CHALLENGE` Padding** | Bucketed `{1200, 1280, 1350, 1440}` B (`#62`) | Bucketed `{1200, 1280, 1350, 1440}` B (`#62`) | Coherent with `#24` & `#44` |
| **FPI WebTransport Sessions** | Strict `(profile, top_site, origin)` QUIC/H3 pool key | Strict `(profile, top_site, origin)` QUIC/H3 pool key | Verified via `prism::storage_quota` & `prism::tls` |
| **FPI `ReportingObserver` Queues** | Strict `(profile, top_site, origin)` report isolation | Strict `(profile, top_site, origin)` report isolation | Verified via `prism::storage_quota` |

---

## 6. WebAudio, WebRTC, WebAssembly, Intl & Performance Timing (`0816`–`0820` / `0811`–`0815`)

### Threat Model
1. **WebAudio `ConvolverNode` Normalization Floating-Point Drift (`0816` / `0811`):** When `ConvolverNode.normalize` is `true` (the WebAudio specification default), setting `convolver.buffer = impulseBuffer` computes the equal-power RMS scale factor $g = \frac{1}{\sqrt{\frac{1}{N \cdot C}\sum_{c,n} x_{c}[n]^2}} \cdot \text{GainCalibration}$ before partitioned FFT convolution. SIMD reduction ordering (AVX2 vs. SSE2 vs. ARM64 NEON), FMA contraction, and subnormal handling in `Reverb::CalculateNormalizationScale()` introduce last-ULP gain drift that propagates across every output sample of `OfflineAudioContext`, creating a reliable CPU/ISA fingerprint.
2. **WebRTC RTP Header Extension Order Fingerprinting (`0817` / `0812`):** `RTCPeerConnection.createOffer()` / `createAnswer()` emits `a=extmap:<id> <uri>` lines in SDP (`urn:ietf:params:rtp-hdrext:ssrc-audio-level`, `http://www.webrtc.org/experiments/rtp-hdrext/abs-send-time`, `urn:ietf:params:rtp-hdrext:sdes:mid`, `http://www.ietf.org/id/draft-holmer-rmcat-transport-wide-cc-extensions-01`, etc.). Feature-flag skew, platform-specific video-orientation or color-space extensions, and build-dependent `extmap` ID assignments fingerprint exact browser builds and OS camera/codec stacks.
3. **Wasm Tail-Call Frame Depth Probing (`0818` / `0813`):** The WebAssembly Tail Call proposal (`return_call`, `return_call_indirect`, `return_call_ref`) reuses the caller's stack frame for unbounded mutual recursion, except when crossing JS-to-Wasm import/export boundaries or hitting engine-specific trampolines and OSR/tier-up stack checks. Probing alternating Wasm tail-call chains and JS-trampoline boundaries exposes native frame sizes and OS thread-stack limits across V8 and SpiderMonkey.
4. **`Intl.PluralRules` Range Locale & CLDR Drift (`0819` / `0814`):** `new Intl.PluralRules(locale, options).selectRange(start, end)` evaluates CLDR `pluralRanges` tables (mapping `(startCategory, endCategory) -> rangeCategory` such as `("one", "other") -> "other"` or `"few"` depending on locale). Host-linked ICU libraries or unanchored fallback locales produce divergent plural-range categories on edge locales, exposing host OS ICU revisions.
5. **`PerformanceNavigationTiming.activationStart` Prerender Timing Oracle (`0820` / `0815`):** `performance.getEntriesByType("navigation")[0].activationStart` reports the high-resolution `DOMHighResTimeStamp` at which a Speculation Rules prerendered document was activated. Uncoarsened sub-millisecond `activationStart` values leak exact compositor swap phase, user-input-to-activation dispatch latency, and cross-origin prerender fetch completion timing.

### Clean-Room C++20 Architecture
Extending `prism::audio`, `prism::math`, `prism::webrtc`, `prism::webrtc_codec`, `prism::wasm_simd`, `prism::intl`, and `prism::timing`:
1. **WebAudio `ConvolverNode` Normalization Determinism (`0816` / `0811`):** Route `Reverb::CalculateNormalizationScale()` inside `reverb.cc` and `Reverb.cpp` through `prism::audio` and `prism::math`, summing squared impulse-response samples in strict sequential IEEE-754 `double` precision with FMA contraction disabled, canonical subnormal flushing (`|x| < 1e-30 -> 0.0`), and deterministic `GainCalibration` clamping (`[1e-6, 1e6]`), producing bit-identical normalization scale factors across x86-64 and ARM64 hosts.
2. **WebRTC RTP Header Extension Order Anchoring (`0817` / `0812`):** Normalize SDP `a=extmap` header extension lists and numeric IDs inside `media_session.cc` (Chromium) and `JsepSessionImpl.cpp` (Gecko) via `prism::webrtc` and `prism::webrtc_codec`, stripping non-canonical hardware/platform-specific extensions and emitting a fixed, engine-faithful ordered `extmap` table per audio/video m-line.
3. **Wasm Tail-Call Frame Depth Clamping (`0818` / `0813`):** Enforce a deterministic frame-and-trampoline depth ceiling on Wasm tail-call (`return_call` / `return_call_indirect`) cross-boundary invocations inside `v8/src/wasm/wasm-engine.cc` and `js/src/wasm/WasmInstance.cpp` via `prism::wasm_simd`, trapping consistently at a canonical profile-independent boundary (`1,024` cross-boundary frames) before OS thread-stack limits are observed.
4. **`Intl.PluralRules` Range Locale Anchoring (`0819` / `0814`):** Pin `Intl.PluralRules.prototype.selectRange()` and `resolvedOptions()` inside `v8/src/objects/js-plural-rules.cc` and `js/src/builtin/intl/PluralRules.cpp` strictly to the bundled Prism ICU/CLDR plural-ranges dataset and anchored profile locale via `prism::intl` (coherent with `#20` `prism_intl_validate_locale_coherence`).
5. **`PerformanceNavigationTiming.activationStart` Coarsening (`0820` / `0815`):** Coarsen `PerformanceNavigationTiming.activationStart` inside `performance_navigation_timing.cc` and `PerformanceNavigationTiming.cpp` via `prism::timing::CoarsenNavigationActivationMs()`, snapping non-zero prerender activation timestamps onto deterministic RFP millisecond boundaries (`0.0` when not prerender-activated) so compositor phase and cross-origin prerender timing cannot leak.

---

## 7. C++20 Overlay Additions & `62`-Symbol C-ABI Expansion (`libprism_engine.so`)

### Wave 33 C++20 Overlay Additions & Exports (`engine/src_overlay/prism/`)
1. **`webgpu/prism_webgpu_adapter` (`engine/src_overlay/prism/webgpu/prism_webgpu_adapter.{h,cc}`):** Builds on `ClampAdapterFeatureTierMask()`, `ClampStorageBufferOffsetAlignment()`, `ClampMaxBindGroupsPlusVertexBuffers()`, and `ClampSamplerMaxAnisotropy()` to add `prism::webgpu::ClampVertexBufferArrayStride(std::uint32_t raw_stride, std::uint32_t tier_max = 2048U) noexcept` (backing C-ABI `#61`, `prism_webgpu_clamp_vertex_buffer_array_stride`):
   - Clamps `tier_max` to `[256, 2048]` bytes (defaulting `tier_max == 0` to `2048 U`) and aligns down to a 4-byte boundary (`& ~3U`).
   - Clamps `raw_stride` into `[4, sanitized_tier_max]` and aligns down to a 4-byte multiple (`& ~3U`), enforcing the WebGPU specification's 4-byte vertex stride alignment requirement without exposing driver-specific upper ceilings.
2. **`tls/prism_tls_ja4_profile` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`):** Builds on `ValidateQuicTransportParamsOrder()`, `ClampQuicAckDelayExponent()`, and `ClampKeyUpdateRecordCadence()` to add `prism::tls::BucketQuicPathChallengePaddingBytes(uint32_t raw_bytes) noexcept` (backing C-ABI `#62`, `prism_quic_bucket_path_challenge_padding_bytes`):
   - Maps any raw QUIC `PATH_CHALLENGE` / `PATH_RESPONSE` datagram padding request strictly onto four canonical RFC 9000 MTU-safe byte tiers: `1200` (`raw_bytes <= 1200`), `1280` (`raw_bytes <= 1280`), `1350` (`raw_bytes <= 1350`), and `1440` (`raw_bytes > 1350`), eliminating NIC/VPN/PPPoE MTU fingerprinting.

### Complete `62`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

`engine/ffi/libprism_engine.so` expands to **`62` exported C-ABI symbols** via a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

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
| 35 | `prism_timing_clamp_event_duration_ms(raw_ms, out_ms)` | Implemented | `prism_performance_timing` — clamps and rounds `PerformanceEventTiming.duration` onto deterministic `8.0 ms` RFP steps (`[0.0, 10000.0] ms` bounds) |
| 36 | `prism_tls_validate_sigalgs_order(sigalgs_csv)` | Implemented | `prism_tls_ja4_profile` — validates canonical TLS 1.3 ClientHello `signature_algorithms` (`0x000d`) wire order for Chromium M159 BoringSSL and Gecko 159 NSS with zero duplicates |
| 37 | `prism_timing_coarsen_loaf_ms(raw_ms, out_ms)` | Implemented | `prism_performance_timing` — coarsens Long Animation Frames (LoAF) timestamps and durations onto deterministic `16.67 ms` (`60 Hz`) RFP compositor ticks (`[0.0, 60000.0] ms` bounds) |
| 38 | `prism_quic_clamp_datagram_frame_size(raw_bytes, out_clamped_bytes)` | Implemented | `prism_tls_ja4_profile` — clamps QUIC RFC 9221 `max_datagram_frame_size` (`0x20`) to canonical `0` (disabled) or `[1200, 65536]` byte ceiling (`65536` anchored browser default) |
| 39 | `prism_svg_quantize_path_length_px(raw_px, out_px)` | Implemented | `prism_client_rects` — quantizes SVG `getPointAtLength()` / `getTotalLength()` path distances and coordinates onto deterministic `0.25 CSS px` steps (`[0.0, 1000000.0] px` bounds) |
| 40 | `prism_tls_clamp_record_size_limit(raw_bytes, out_bytes)` | Implemented | `prism_tls_ja4_profile` — clamps TLS 1.3 RFC 8449 `record_size_limit` (`0x001c`) to canonical `0` (omitted, BoringSSL) or `[64, 16385]` bytes (`16385` canonical Gecko 159 NSS ceiling) |
| 41 | `prism_webrtc_coarsen_ice_rtt_ms(raw_ms, out_ms)` | Implemented | `prism_webrtc_codec_caps` — coarsens WebRTC `RTCIceCandidatePairStats` round-trip time (`currentRoundTripTime` / `totalRoundTripTime`) onto deterministic `5.0 ms` steps (`[0.0, 60000.0] ms` bounds) |
| 42 | `prism_tls_validate_cert_compression_algs(algs_csv)` | Implemented | `prism_tls_ja4_profile` — validates canonical TLS 1.3 RFC 8879 `compress_certificate` (`0x001b`) algorithm order (`brotli` Chromium M159 BoringSSL / `zlib,brotli,zstd` Gecko 159 NSS) with zero duplicates |
| 43 | `prism_webaudio_clamp_fft_bin_db(raw_db, out_db)` | Implemented | `prism_audio_farbler` — clamps and quantizes WebAudio `AnalyserNode` FFT frequency bin magnitude (in decibels) onto deterministic `0.1 dB` steps within `[-120.0, 0.0] dB` |
| 44 | `prism_quic_validate_transport_params_order(params_csv)` | Implemented | `prism_tls_ja4_profile` — validates canonical QUIC RFC 9000 transport parameter ID wire ordering for Chromium M159 QUICHE and Gecko 159 Neqo with zero duplicates |
| 45 | `prism_canvas_clamp_text_metrics_px(raw_px, out_px)` | Implemented | `prism_canvas_farbler` — clamps and quantizes Canvas 2D `TextMetrics` (`actualBoundingBox*`, `fontBoundingBox*`) values onto deterministic `0.25 px` steps within `[-65536.0, 65536.0] px` |
| 46 | `prism_http3_validate_qpack_table_cap(raw_cap, out_cap)` | Implemented | `prism_tls_ja4_profile` — validates and clamps HTTP/3 RFC 9204 `SETTINGS_QPACK_MAX_TABLE_CAPACITY` (`0x01`) against canonical browser anchors (`65536` B for Chromium M159 QUICHE / Gecko 159 Neqo) |
| 47 | `prism_webgl2_clamp_uniform_vectors(raw_limit, tier_max, out_limit)` | Implemented | `prism_webgl2_shader_precision` — clamps WebGL2 `MAX_VERTEX_UNIFORM_VECTORS` / `MAX_FRAGMENT_UNIFORM_VECTORS` onto canonical real-device power-of-two tiers (`256`, `512`, `1024`, `2048`, `4096`) within `[256, 4096]` |
| 48 | `prism_storage_quantize_quota_mb(raw_mb, out_mb)` | Implemented | `prism_storage_quota` — quantizes reported `navigator.storage.estimate().quota` (in MB) onto deterministic `256 MB` steps within `[256, 1048576] MB` (`256 MB` floor, `1 TB` ceiling) |
| 49 | `prism_webgpu_clamp_workgroup_storage_bytes(raw_bytes, tier_max_bytes, out_bytes)` | Implemented | `prism_webgpu_wgsl_limits` — clamps WebGPU `maxComputeWorkgroupStorageSize` onto canonical real-device tiers (`16384`, `32768`, `49152`, `65536` B) within `[16384, 65536]` B |
| 50 | `prism_ua_clamp_hardware_concurrency(raw_cores, out_cores)` | Implemented | `prism_ua_metadata` — clamps `navigator.hardwareConcurrency` onto canonical real-device logical-core tiers (`2`, `4`, `8`, `16`) within `[2, 16]` cores |
| 51 | `prism_webgpu_clamp_storage_buffer_alignment(raw_alignment, tier_min_alignment, out_alignment)` | Implemented | `prism_webgpu_adapter` — clamps WebGPU `minStorageBufferOffsetAlignment` onto canonical real-device power-of-two tiers (`64`, `128`, `256` B) within `[64, 256]` B |
| 52 | `prism_fonts_clamp_colr_palette_entries(raw_entries, out_entries)` | Implemented | `prism_fonts_metrics` — clamps OpenType `COLRv1` / `CPAL` color-font palette entry counts onto deterministic `[1, 256]` bounds (`1` floor, `256` ceiling) |
| 53 | `prism_webgl2_clamp_max_color_attachments(raw_attachments, out_attachments)` | Implemented | `prism_webgl2_shader_precision` — clamps WebGL2 `MAX_COLOR_ATTACHMENTS` (`0x8CDF`) / `MAX_DRAW_BUFFERS` (`0x8824`) onto canonical real-device power-of-two tiers (`4`, `8`, `16`) within `[4, 16]` |
| 54 | `prism_quic_clamp_ack_delay_exponent(raw_exponent, out_exponent)` | Implemented | `prism_tls_ja4_profile` — clamps QUIC RFC 9000 `ack_delay_exponent` (`0x0a`) transport parameter onto valid RFC 9000 `[0, 20]` wire bounds (`3` canonical Chromium M159 QUICHE / Gecko 159 Neqo anchor) |
| 55 | `prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(raw_limit, tier_max, out_limit)` | Implemented | `prism_webgpu_adapter` — clamps WebGPU `maxBindGroupsPlusVertexBuffers` onto canonical real-device tiers (`24`, `32`) via `std::min(clamp_to_tier(raw_limit), clamp_to_tier(tier_max))` |
| 56 | `prism_webrtc_coarsen_ice_pair_jitter_ms(raw_ms, out_ms)` | Implemented | `prism_webrtc_sdp` — coarsens WebRTC `RTCIceCandidatePairStats` jitter timing onto deterministic `2.0 ms` buckets within `[0.0, 10000.0] ms` (`0.0` floor for non-positive/non-finite inputs) |
| 57 | `prism_webgpu_clamp_sampler_max_anisotropy(raw_anisotropy, tier_max, out_anisotropy)` | Implemented | `prism_webgpu_adapter` — clamps WebGPU `GPUSamplerDescriptor.maxAnisotropy` onto canonical power-of-two real-device tiers within `[1, 16]` |
| 58 | `prism_tls_clamp_key_update_record_cadence(raw_records, out_records)` | Implemented | `prism_tls_ja4_profile` — clamps TLS 1.3 RFC 8446 `KeyUpdate` record cadence onto `[65536, 16777216]` records aligned to deterministic power-of-two steps |
| 59 | `prism_canvas_clamp_shadow_blur_radius_px(raw_radius_px, out_radius_px)` | Wave 32 Baseline | `prism_canvas_farbler` — clamps Canvas 2D `shadowBlur` / `drop-shadow()` blur radius onto `[0.0, 256.0] px` quantized to deterministic `0.5 px` steps (`0.0` floor for non-positive/non-finite inputs) |
| 60 | `prism_timing_coarsen_element_render_time_ms(raw_ms, out_ms)` | Wave 32 Baseline | `prism_performance_timing` — coarsens `PerformanceElementTiming` / `LargestContentfulPaint` subframe `renderTime` onto deterministic `4.0 ms` buckets within `[0.0, 86400000.0] ms` (`0.0` floor for non-positive/non-finite inputs) |
| **61** | **`prism_webgpu_clamp_vertex_buffer_array_stride(raw_stride, tier_max, out_stride)`** | **Wave 33 Additive** | **`prism_webgpu_adapter` — clamps WebGPU `GPUVertexBufferLayout.arrayStride` onto 4-byte-aligned `[4, clamped_tier_max]` bounds (`tier_max` in `[256, 2048]` B, `0` defaults to `2048` B)** |
| **62** | **`prism_quic_bucket_path_challenge_padding_bytes(raw_bytes, out_bytes)`** | **Wave 33 Additive** | **`prism_tls_ja4_profile` — buckets QUIC RFC 9000 `PATH_CHALLENGE` / `PATH_RESPONSE` datagram padding strictly onto canonical MTU-safe tiers (`1200`, `1280`, `1350`, `1440` B)** |

### Wave 33 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #61: Clamps a raw WebGPU GPUVertexBufferLayout.arrayStride (in
 * bytes) onto 4-byte-aligned [4, clamped_tier_max] bounds, where tier_max
 * is clamped to [256, 2048] bytes (0 defaults to 2048 bytes) and aligned
 * down to a 4-byte multiple, writing the result into *out_stride.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_stride is NULL. */
PRISM_CABI_EXPORT int32_t prism_webgpu_clamp_vertex_buffer_array_stride(
    uint32_t raw_stride,
    uint32_t tier_max,
    uint32_t* out_stride);

/* Symbol #62: Buckets a raw QUIC RFC 9000 PATH_CHALLENGE / PATH_RESPONSE
 * datagram padding length (in bytes) onto canonical MTU-safe tiers
 * ({1200, 1280, 1350, 1440} bytes) and writes the bucketed byte length
 * into *out_bytes.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_bytes is NULL. */
PRISM_CABI_EXPORT int32_t prism_quic_bucket_path_challenge_padding_bytes(
    uint32_t raw_bytes,
    uint32_t* out_bytes);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive (`62`-Symbol ABI):** Symbols `#1`–`#60` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#61`–`#62` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`62` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 33 patch (`0806`–`0820` Chromium, `0801`–`0815` Gecko), overlay addition/export (`prism::webgpu::ClampVertexBufferArrayStride`, `prism::tls::BucketQuicPathChallengePaddingBytes`), and C-ABI symbol addition (`#61`–`#62`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,635/1,635`** patches (**`820` Chromium M159** `0001`–`0820` + **`815` Gecko 159** `0001`–`0815`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `62`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies **`62`** exported `prism_*` symbols across **`35`** C++20 overlay modules, and passes multi-threaded stress, latency, and adversarial null/boundary C-ABI tests for `prism_webgpu_clamp_vertex_buffer_array_stride` and `prism_quic_bucket_path_challenge_padding_bytes`.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
