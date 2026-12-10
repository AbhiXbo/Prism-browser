<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 29 Deep Research & Clean-Room Architecture (`1,515/1,515` Dual-Engine Milestone — Crossing `1,500+` Patches & `54` C-ABI Symbols)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,515/1,515` Dual-Engine Clean-Room Patch Series** (**crossing the `1,500+` total patches milestone**: **`760` Chromium M159** `0001`–`0760` + **`755` Gecko 159** `0001`–`0755`) and the **`54`-Symbol Native C-ABI Milestone (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Clean-room technical specification advancing Prism Browser from the Wave 28 `1,485/1,485` baseline by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **Canvas blur filter kernel determinism**, **WebGPU vertex buffer `arrayStride` clamping**, **variable font axis default anchor**, **CSS container query size quantization**, **WebGL2 `MAX_COLOR_ATTACHMENTS` anchor**, **QUIC `ack_delay_exponent` (`0x0a`) transport-parameter anchor**, **TLS delegated credentials (`0x0022`) `signature_algorithms` anchor**, **FPI Fenced Frame URN partitioning**, **FPI Speculation Rules prefetch partitioning**, **FPI Service Worker navigation preload partitioning**, **WebAudio `DynamicsCompressor` knee determinism**, **WebRTC RTCP TWCC feedback coarsening**, **Wasm exception handling tag depth clamp**, **`Intl.Segmenter` granularity locale anchor**, and **Soft Navigation entry timing coarsening**, paired with C++20 overlay enhancements (`webgl2/prism_webgl2_shader_precision`, `tls/prism_tls_ja4_profile`, `timing/prism_performance_timing`) and the additive **`52 → 54` C-ABI milestone expansion** (`prism_webgl2_clamp_max_color_attachments`, `prism_quic_clamp_ack_delay_exponent`).

---

## 1. Milestone Baseline & Wave 29 Delta (`1,500+` Dual-Engine Patches Milestone)

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Wave 28 Baseline (`1,485/1,485` Milestone) | Wave 29 Target (`1,515/1,515` & `54` C-ABI Milestone) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `745` patches (`0001`–`0745`) | **`760` patches (`0001`–`0760`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `740` patches (`0001`–`0740`) | **`755` patches (`0001`–`0755`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,485` clean-room patches | **`1,515` clean-room patches (`+30`, `1,500+` Milestone)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`webgl2`, `tls`, `timing` Wave 29 enhancements) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `52` symbols (`prism_cabi.{h,cc}`) | **`54` symbols (`+2` additive exports — `54` C-ABI Milestone)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0760`) and Gecko (`0001`–`0755`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, crossing the **`1,500+` dual-engine patches milestone** at **`1,515/1,515`** verified clean-room patches and **`54` exported C-ABI symbols** in Wave 29.

---

## 2. Dual-Engine `1,515/1,515` Patch Series Blueprint (`0746`–`0760` Chromium / `0741`–`0755` Gecko)

Wave 29 introduces zero duplicate surfaces against the Wave 28 `1,485` patch series, closing remaining Canvas 2D Gaussian blur filter kernel sigma/radius tap-weight divergence, WebGPU `maxVertexBufferArrayStride` hardware-limit stratification, OpenType `fvar` variable font axis default-value and clamp-range leaks, CSS `@container` size-query (`inline-size` / `block-size` / `aspect-ratio`) subpixel boundary oracles, WebGL2 `MAX_COLOR_ATTACHMENTS` (`0x8CDF`) / `MAX_DRAW_BUFFERS` (`0x8824`) MRT tier leaks, QUIC RFC 9000 `ack_delay_exponent` (`0x0a`) transport-parameter wire deviations, TLS RFC 9345 `delegated_credential` (`0x0022`) `signature_algorithms` ordering contradictions, Fenced Frame `urn:uuid` config mapping cross-site join channels, Speculation Rules prefetch cache key partitioning gaps, Service Worker Navigation Preload (`NavigationPreloadManager`) cross-site fetch leakage, WebAudio `DynamicsCompressorNode` soft-knee curve transition and release-envelope drift, WebRTC RTCP Transport-Wide Congestion Control (TWCC, RFC 8888 / draft-holmer) microsecond receive-delta timing leaks, WebAssembly Exception Handling (`exnref` / `WebAssembly.Tag`) nesting depth probing, ICU `Intl.Segmenter` grapheme/word/sentence granularity locale divergence, and `SoftNavigationEntry` (`PerformanceObserver` `soft-navigation`) sub-millisecond SPA navigation timing oracles.

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **Canvas: Blur Filter Kernel** | `0746-blink-canvas-blur-filter-kernel-sigma-deterministic.patch` | `0741-dom-canvas-blur-filter-kernel-sigma-deterministic.patch` | `third_party/blink/renderer/modules/canvas/canvas2d/canvas_filter_operation_resolver.cc` / `dom/canvas/CanvasRenderingContext2D.cpp` | `canvas`, `math`, `profile_loader` |
| **WebGPU: Vertex Buffer `arrayStride`** | `0747-blink-webgpu-vertex-buffer-array-stride-clamp.patch` | `0742-dom-webgpu-vertex-buffer-array-stride-clamp.patch` | `third_party/blink/renderer/modules/webgpu/gpu_supported_limits.cc` / `dom/webgpu/SupportedLimits.cpp` | `webgpu`, `webgpu_wgsl`, `profile_loader` |
| **Fonts: Variable Axis Default Anchor** | `0748-blink-fonts-variable-axis-default-anchor.patch` | `0743-gfx-fonts-variable-axis-default-anchor.patch` | `third_party/blink/renderer/platform/fonts/opentype/font_settings.cc` / `gfx/thebes/gfxFontVariations.cpp` | `fonts`, `profile_loader` |
| **CSS: Container Query Size Quantize** | `0749-blink-css-container-query-size-quantize.patch` | `0744-layout-css-container-query-size-quantize.patch` | `third_party/blink/renderer/core/css/container_query_evaluator.cc` / `layout/style/ServoStyleSet.cpp` | `rects`, `keyboard_css`, `screen`, `profile_loader` |
| **WebGL2: `MAX_COLOR_ATTACHMENTS` Anchor** | `0750-blink-webgl2-max-color-attachments-tier-anchor.patch` | `0745-dom-webgl2-max-color-attachments-tier-anchor.patch` | `third_party/blink/renderer/modules/webgl/webgl2_rendering_context_base.cc` / `dom/canvas/ClientWebGLContext.cpp` | `webgl`, `webgl2`, `profile_loader` |
| **QUIC: `ack_delay_exponent` Anchor** | `0751-net-quic-ack-delay-exponent-wire-anchor.patch` | `0746-netwerk-quic-ack-delay-exponent-wire-anchor.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_config.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS: Delegated Credentials Sigalgs** | `0752-net-tls-delegated-credentials-sigalgs-anchor.patch` | `0747-security-tls-delegated-credentials-sigalgs-anchor.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **FPI: Fenced Frame URN Partition** | `0753-blink-fpi-fenced-frame-urn-partition.patch` | `0748-dom-fpi-fenced-frame-urn-partition.patch` | `content/browser/fenced_frame/fenced_frame_url_mapping.cc` / `dom/base/Document.cpp` | `storage`, `tls`, `profile_loader` |
| **FPI: Speculation Rules Prefetch Partition** | `0754-net-fpi-speculation-rules-prefetch-key-partition.patch` | `0749-netwerk-fpi-speculation-rules-prefetch-key-partition.patch` | `content/browser/preloading/prefetch/prefetch_container.cc` / `netwerk/protocol/http/nsHttpChannel.cpp` | `storage`, `tls`, `profile_loader` |
| **FPI: SW Navigation Preload Partition** | `0755-blink-fpi-sw-navigation-preload-partition.patch` | `0750-dom-fpi-sw-navigation-preload-partition.patch` | `content/browser/service_worker/service_worker_fetch_dispatcher.cc` / `dom/serviceworkers/ServiceWorkerInterceptController.cpp` | `storage`, `tls`, `profile_loader` |
| **WebAudio: `DynamicsCompressor` Knee** | `0756-blink-webaudio-dynamics-compressor-knee-deterministic.patch` | `0751-dom-webaudio-dynamics-compressor-knee-deterministic.patch` | `third_party/blink/renderer/platform/audio/dynamics_compressor_kernel.cc` / `dom/media/webaudio/blink/DynamicsCompressorKernel.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: RTCP TWCC Feedback Coarsen** | `0757-blink-webrtc-rtcp-twcc-feedback-coarsen.patch` | `0752-dom-webrtc-rtcp-twcc-feedback-coarsen.patch` | `third_party/webrtc/modules/rtp_rtcp/source/rtcp_packet/transport_feedback.cc` / `dom/media/webrtc/libwebrtcglue/MediaConduitInterface.cpp` | `webrtc`, `webrtc_codec`, `timing`, `profile_loader` |
| **Wasm: Exception Tag Depth Clamp** | `0758-v8-wasm-exception-tag-depth-clamp.patch` | `0753-js-wasm-exception-tag-depth-clamp.patch` | `v8/src/wasm/wasm-objects.cc` / `js/src/wasm/WasmException.cpp` | `wasm_simd`, `profile_loader` |
| **Intl: `Segmenter` Granularity Anchor** | `0759-v8-intl-segmenter-granularity-icu-anchor.patch` | `0754-js-intl-segmenter-granularity-icu-anchor.patch` | `v8/src/objects/js-segmenter.cc` / `js/src/builtin/intl/Segmenter.cpp` | `intl`, `profile_loader` |
| **Timing: Soft Navigation Entry Coarsen** | `0760-blink-timing-soft-navigation-entry-coarsen.patch` | `0755-dom-timing-soft-navigation-entry-coarsen.patch` | `third_party/blink/renderer/core/timing/soft_navigation_heuristics.cc` / `dom/performance/Performance.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 29 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 29 Native Enforcement Mechanism | Backing Overlay Modules | Wave 29 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Coarsens `SoftNavigationEntry.startTime` onto `16.67 ms` (`60 Hz`) RFP compositor boundaries, coarsens WebRTC RTCP TWCC receive-delta timestamps onto `2.0 ms` steps, caps Wasm exception handling (`exnref`) tag nesting depth against deterministic stack ceilings, and pins `Intl.Segmenter` grapheme/word/sentence break iterators strictly to the bundled ICU revision and profile locale. | `timing`, `webrtc`, `wasm_simd`, `intl` | `0757`–`0760` / `0752`–`0755` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Quantizes CSS `@container` size-query (`inline-size`, `block-size`, `aspect-ratio`) evaluation extents onto deterministic `0.5 CSS px` canonical steps coherent with `200×100` letterboxing and enforces deterministic separable Gaussian blur kernel sigma/tap weights on Canvas 2D surfaces. | `canvas`, `rects`, `keyboard_css`, `screen` | `0746`, `0749` / `0741`, `0744` |
| **Tor Browser — First-Party Isolation (FPI)** | Partitions Fenced Frame `urn:uuid` URL mappings, Speculation Rules prefetch network/cache containers, and Service Worker Navigation Preload responses strictly under `(profile_id, top_level_site, frame_origin)` with zero cross-site reuse or side-channel leakage. | `storage`, `tls` | `0753`–`0755` / `0748`–`0750` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Anchors OpenType `fvar` variable font axis default values (`wght`, `wdth`, `opsz`, `slnt`, `ital`) and `[min, max]` variation ranges strictly to the bundled OS font registry (`VerifyBundledOsFontRegistry`) so host system variable-font revisions cannot stratify profiles. | `fonts` | `0748` / `0743` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / Wire Coherence** | Clamps WebGL2 `MAX_COLOR_ATTACHMENTS` (`0x8CDF`) / `MAX_DRAW_BUFFERS` (`0x8824`) onto canonical power-of-two tiers (`4`, `8`, `16`) via `prism_webgl2_clamp_max_color_attachments` (`#53`), clamps WebGPU `maxVertexBufferArrayStride` to canonical `2048` B tiers, anchors QUIC `ack_delay_exponent` (`0x0a`) via `prism_quic_clamp_ack_delay_exponent` (`#54`) and TLS RFC 9345 delegated credentials (`0x0022`) sigalgs wire order, and enforces IEEE-754 deterministic `DynamicsCompressor` soft-knee transfer math. | `webgl`, `webgl2`, `webgpu`, `tls`, `audio`, `math` | `0747`, `0750`–`0752`, `0756` / `0742`, `0745`–`0747`, `0751` |

---

## 4. Canvas Blur Filter Kernel, WebGPU `arrayStride`, Variable Font Axis, CSS Container Query & WebGL2 `MAX_COLOR_ATTACHMENTS` (`0746`–`0750` / `0741`–`0745`)

### Threat Model
1. **Canvas Blur Filter Kernel Sigma & Tap-Weight Divergence (`0746` / `0741`):** Setting `ctx.filter = "blur(Xpx)"` invokes separable Gaussian convolution or multi-pass box-blur approximations (Skia `SkBlurImageFilter` GPU/CPU paths vs. Moz2D `FilterNodeSoftware` / D2D1 Gaussian blur). Differences in sigma-to-kernel-radius rounding, premultiplied-alpha edge clamping, and AVX2/NEON/GPU-shader tap accumulation produce distinct pixel hashes across CPU/GPU backends even on identical 2D geometry.
2. **WebGPU Vertex Buffer `arrayStride` Driver Stratification (`0747` / `0742`):** `GPUAdapter.limits.maxVertexBufferArrayStride` exposes hardware- and backend-specific vertex fetch stride ceilings (`2048` B WebGPU spec default vs. `4096` / `16384` / `65536` B on select Vulkan/Metal drivers). Unclamped reporting contradicts the anchored GPU preset and separates discrete Vulkan GPUs from Metal/D3D12 hosts.
3. **Variable Font Axis Default & Range Fingerprinting (`0748` / `0743`):** Probing OpenType `fvar` variable fonts (`Segoe UI Variable`, `SF Pro`, `Roboto Flex`, `Inter`) with `font-variation-settings` near axis defaults and min/max boundaries exposes host OS minor-version font updates (e.g., differing default `opsz` or `wght` bounds between Windows 11 23H2 vs. 24H2 or macOS 14 vs. 15) via `TextMetrics` and glyph advance widths.
4. **CSS Container Query Size Subpixel Oracles (`0749` / `0744`):** `@container (min-width: ...)` and `@container (aspect-ratio: ...)` evaluate layout-containment box sizes continuously during layout. Binary-searching container-query thresholds with subpixel CSS lengths leaks exact fractional DPR, scrollbar-gutter width, and viewport dimensions—bypassing `ResizeObserver` quantization (`#33`) and `200×100` letterboxing.
5. **WebGL2 `MAX_COLOR_ATTACHMENTS` MRT Tier Fingerprinting (`0750` / `0745`):** Querying `gl.getParameter(gl.MAX_COLOR_ATTACHMENTS)` (`0x8CDF`) and `gl.getParameter(gl.MAX_DRAW_BUFFERS)` (`0x8824`) exposes Multiple Render Target (MRT) hardware limits (`4` on legacy mobile GPUs, `8` on standard desktop/ANGLE D3D11/Metal/Vulkan, `16` on high-end workstation GPUs). Unanchored MRT ceilings contradict the active `GpuProfile` and leak underlying hardware tiers.

### Clean-Room C++20 Architecture
Extending `prism::webgl2` (`engine/src_overlay/prism/webgl2/prism_webgl2_shader_precision.{h,cc}`), `prism::canvas`, `prism::math`, `prism::webgpu`, `prism::fonts`, `prism::privacy` (`rects`), and `prism::keyboard_css`:
1. **Canvas Blur Filter Kernel Determinism (`0746` / `0741`):** Route `ctx.filter = "blur(...)"` resolution in `canvas_filter_operation_resolver.cc` and `CanvasRenderingContext2D.cpp` through `prism::canvas` and `prism::math`, quantizing blur sigma onto `0.25 px` steps (`[0.0, 128.0] px` ceiling), enforcing a canonical separable IEEE-754 `float32` Gaussian tap table (FMA contraction disabled) with deterministic `sRGB` premultiplied-alpha edge clamping.
2. **WebGPU `maxVertexBufferArrayStride` Clamping (`0747` / `0742`):** Clamp `maxVertexBufferArrayStride` inside `gpu_supported_limits.cc` and `SupportedLimits.cpp` via `prism::webgpu` onto canonical `2048` B multiples (`2048` B canonical WebGPU spec anchor, `[2048, 4096]` B ceiling coherent with the active `WebGpuProfile` preset).
3. **Variable Font Axis Default Anchor (`0748` / `0743`):** Gate OpenType `fvar` axis tag resolution (`wght`, `wdth`, `opsz`, `slnt`, `ital`) in `font_settings.cc` and `gfxFontVariations.cpp` through `prism::fonts`, pinning axis default values and `[min, max]` clamps strictly to the bundled OS font catalog (`VerifyBundledOsFontRegistry`) and quantizing resolved variation coordinates to `1/64` (`0.015625`) fixed-point steps.
4. **CSS Container Query Size Quantization (`0749` / `0744`):** Quantize `@container` `inline-size` and `block-size` evaluation inputs in `container_query_evaluator.cc` and `ServoStyleSet.cpp` via `prism::privacy` (`VerifyContainerQueryRectCoherence` / `#33` `prism_screen_quantize_resize_box`) onto deterministic `0.5 CSS px` canonical steps coherent with Tor `200×100` letterboxing.
5. **WebGL2 `MAX_COLOR_ATTACHMENTS` Anchor (`0750` / `0745`):** Clamp `MAX_COLOR_ATTACHMENTS` (`0x8CDF`) and `MAX_DRAW_BUFFERS` (`0x8824`) inside `webgl2_rendering_context_base.cc` and `ClientWebGLContext.cpp` via `prism::webgl2::ClampMaxColorAttachments` (backing C-ABI `#53`), snapping raw driver limits onto canonical real-device power-of-two tiers (`4`, `8`, `16` within `[4, 16]`; `8` canonical desktop/ANGLE anchor, `4` conservative mobile floor) and guaranteeing `MAX_DRAW_BUFFERS == MAX_COLOR_ATTACHMENTS`.

---

## 5. QUIC `ack_delay_exponent`, TLS Delegated Credentials Sigalgs & FPI Fenced Frame / Speculation Prefetch / SW Navigation Preload (`0751`–`0755` / `0746`–`0750`)

### Threat Model
1. **QUIC `ack_delay_exponent` (`0x0a`) Transport Parameter Fingerprinting (`0751` / `0746`):** Under RFC 9000 §18.2, QUIC endpoints advertise `ack_delay_exponent` (transport parameter ID `0x0a`, valid wire range `[0, 20]`, protocol default `3` yielding $2^3 = 8\ \mu\text{s}$ ACK-delay scaling). Both authentic Chromium M159 QUICHE and Gecko 159 Neqo anchor `ack_delay_exponent` to `3` (or omit when equal to default `3`). Emitting non-canonical exponents (e.g., `0`, `1`, `10`, or out-of-range `> 20`) immediately distinguishes modified or proxy-terminated QUIC stacks from authentic browser clients.
2. **TLS Delegated Credentials (`0x0022`) `signature_algorithms` Ordering (`0752` / `0747`):** RFC 9345 defines TLS 1.3 extension `delegated_credential` (`0x0022`), carrying a `SignatureSchemeList` of supported signature algorithms for short-lived delegated credentials. Authentic Gecko 159 NSS emits `0x0022` with its canonical ECDSA/EdDSA-first algorithm order (`0x0403, 0x0503, 0x0603, 0x0203`), whereas authentic Chromium M159 BoringSSL omits `0x0022` on standard browser profiles. Emitting `0x0022` on Chromium profiles or permuting its `SignatureSchemeList` on Gecko profiles creates a high-entropy JA4 / ClientHello contradiction.
3. **Fenced Frame `urn:uuid` Mapping Cross-Site Leakage (`0753` / `0748`):** Fenced Frames (`<fencedframe config=...>`) resolve opaque `urn:uuid` URLs mapped from Protected Audience / Shared Storage worklets. If `FencedFrameURLMapping` tables or inner network isolation keys are shared across top-level sites or retain cross-site referrer/cache state, a third party can correlate `urn:uuid` resolution timing or subresource cache hits across first-party boundaries.
4. **Speculation Rules Prefetch Cache Key Partitioning (`0754` / `0749`):** `<script type="speculationrules">` triggers speculative `Sec-Purpose: prefetch` requests before user navigation. Without strict First-Party Isolation on the prefetch container key (`PrefetchContainer::Key`), credentialed cookies, HTTP cache entries, or TLS session tickets from a cross-site referrer can bleed into the target top-level navigation.
5. **Service Worker Navigation Preload Cross-Site Leakage (`0755` / `0750`):** `registration.navigationPreload.enable()` dispatches a parallel network fetch carrying `Service-Worker-Navigation-Preload: <header_value>` while the Service Worker boots. If the navigation preload header state or response cache is not strictly partitioned by `(profile_id, top_level_site, frame_origin)`, embedded frames or cross-site navigations can observe or leak prior preload header tags.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota` (`engine/src_overlay/prism/storage/prism_storage_quota.{h,cc}`):
1. **QUIC `ack_delay_exponent` (`0x0a`) Anchor (`0751` / `0746`):** Anchor `ack_delay_exponent` inside `QuicConfig` (`quic_config.cc`) and `Http3Session` (`Http3Session.cpp`) via `prism::tls::ClampQuicAckDelayExponent` (backing C-ABI `#54`), bounding wire values strictly to RFC 9000 `[0, 20]` (`3` canonical browser anchor for Chromium M159 QUICHE and Gecko 159 Neqo, coherent with `#44` `prism_quic_validate_transport_params_order`).
2. **TLS Delegated Credentials (`0x0022`) Sigalgs Anchor (`0752` / `0747`):** Enforce engine-faithful RFC 9345 `delegated_credential` (`0x0022`) emission inside `ssl_client_socket_impl.cc` and `nsNSSIOLayer.cpp` via `prism::tls::ValidateDelegatedCredentialsSigalgsOrder`: Chromium M159 BoringSSL omits `0x0022` cleanly; Gecko 159 NSS emits the canonical ordered `SignatureSchemeList` (`0x0403,0x0503,0x0603,0x0203`) with zero duplicates.
3. **Fenced Frame URN, Speculation Rules Prefetch & SW Navigation Preload FPI Partition (`0753`–`0755` / `0748`–`0750`):** Bind every Fenced Frame `urn:uuid` mapping (`fenced_frame_url_mapping.cc` / `Document.cpp`), Speculation Rules prefetch container (`prefetch_container.cc` / `nsHttpChannel.cpp`), and Service Worker Navigation Preload dispatcher (`service_worker_fetch_dispatcher.cc` / `ServiceWorkerInterceptController.cpp`) strictly to the FPI partition key:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$

| Wire / FPI Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **QUIC `ack_delay_exponent` (`0x0a`)** | `3` canonical (`[0, 20]` RFC 9000 clamp) | `3` canonical (`[0, 20]` RFC 9000 clamp) | Validated via `prism::tls`, `#44` & `#54` |
| **TLS Delegated Credentials (`0x0022`)** | Omitted (authentic BoringSSL ClientHello) | Canonical `0x0403,0x0503,0x0603,0x0203` | Verified via `prism::tls` wire validator |
| **Fenced Frame URN & Speculation Prefetch** | FPI-partitioned / zero cross-site reuse | FPI-partitioned / isolated prefetch key | Enforced via `prism::storage_quota` FPI key |
| **SW Navigation Preload Header & Cache** | FPI-partitioned per `(profile, top_site, origin)` | FPI-partitioned per `(profile, top_site, origin)` | Bound to `ComputePartitionedStorageKeyHash` |

---

## 6. WebAudio `DynamicsCompressor` Knee, WebRTC RTCP TWCC, Wasm Exception Tag Depth, `Intl.Segmenter` & Soft Navigation Timing (`0756`–`0760` / `0751`–`0755`)

### Threat Model
1. **WebAudio `DynamicsCompressorNode` Soft-Knee Curve Drift (`0756` / `0751`):** `DynamicsCompressorKernel::Saturate()` and `KneeCurve()` compute exponential/logarithmic soft-knee gain reduction (`threshold`, `knee`, `ratio`, `attack`, `release`) over 128-sample render quanta. Divergences in `std::expf` / `std::logf` libm implementations, SIMD FMA contraction, and subnormal envelope decay across x86-64/ARM64 hosts produce repeatable `OfflineAudioContext` fingerprint hashes—one of the highest-entropy classic WebAudio vectors.
2. **WebRTC RTCP TWCC Feedback Timing Side Channel (`0757` / `0752`):** Transport-Wide Congestion Control (TWCC, RTCP payload feedback format 15) encodes packet arrival receive deltas at `250 µs` (`0.25 ms`) resolution. Inspecting TWCC feedback intervals or exposing raw high-resolution packet-arrival jitter leaks host NIC interrupt coalescing timers, OS scheduler tick granularity, and physical clock skew.
3. **WebAssembly Exception Handling Tag Depth Probing (`0758` / `0753`):** The Wasm Exception Handling proposal (`WebAssembly.Tag`, `try_table`, `throw`, `exnref`) allows recursive throw/catch chains that probe engine-specific call-stack frame sizes and maximum exception-handler nesting depths before trapping with `RangeError` / stack overflow. Because frame sizes differ by ISA (x86-64 vs. ARM64), tier-up compiler (Liftoff/TurboFan vs. Baseline/Ion), and OS stack guard size, max catch depth fingerprints host architecture and OS.
4. **`Intl.Segmenter` Granularity ICU/CLDR Divergence (`0759` / `0754`):** `new Intl.Segmenter(locale, { granularity: "grapheme" | "word" | "sentence" })` delegates to ICU `BreakIterator` UAX #29 / UAX #14 rules. Host-linked ICU versions diverge on newer Unicode emoji ZWJ grapheme clusters, CJK dictionary word-break tables, and locale-specific sentence-boundary exceptions (`en-US` vs. `de-DE` abbreviations), leaking host OS ICU builds.
5. **Soft Navigation Entry Sub-Millisecond Timing Oracle (`0760` / `0755`):** `PerformanceObserver({ type: "soft-navigation" })` emits `SoftNavigationEntry` records whose `startTime` and `navigationId` correlate user-initiated SPA URL mutations with DOM paint completion. Uncoarsened sub-millisecond `startTime` timestamps expose GPU paint latency, compositor frame pacing (`120 Hz` / `144 Hz` / `240 Hz`), and main-thread scheduling jitter.

### Clean-Room C++20 Architecture
Extending `prism::timing` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`), `prism::audio`, `prism::math`, `prism::webrtc`, `prism::webrtc_codec`, `prism::wasm_simd`, and `prism::intl`:
1. **WebAudio `DynamicsCompressor` Knee Determinism (`0756` / `0751`):** Route soft-knee exponential/logarithmic shaping inside `dynamics_compressor_kernel.cc` and `DynamicsCompressorKernel.cpp` through `prism::audio` and `prism::math` using strict IEEE-754 `float32` polynomial approximations with FMA contraction disabled and canonical subnormal flushing (`|x| < 1e-30f -> 0.0f`).
2. **WebRTC RTCP TWCC Feedback Coarsening (`0757` / `0752`):** Coarsen RTCP TWCC receive-time deltas inside `transport_feedback.cc` and `MediaConduitInterface.cpp` via `prism::timing::CoarsenTwccFeedbackDeltaMs` onto deterministic `2.0 ms` steps (`[0.0, 60000.0] ms` bounds, coherent with `#41` `prism_webrtc_coarsen_ice_rtt_ms`), eliminating `250 µs` hardware clock-skew leakage while preserving congestion-control stability.
3. **Wasm Exception Handling Tag Depth Clamp (`0758` / `0753`):** Enforce a deterministic exception-tag nesting ceiling (`<= 256` nested `try_table` / `exnref` handler frames) inside `v8/src/wasm/wasm-objects.cc` and `js/src/wasm/WasmException.cpp` via `prism::wasm_simd`, trapping uniformly before host ISA/OS stack-size divergence is observable.
4. **`Intl.Segmenter` Granularity Locale Anchor (`0759` / `0754`):** Pin `Intl.Segmenter` (`grapheme`, `word`, `sentence`) `BreakIterator` rule tables inside `v8/src/objects/js-segmenter.cc` and `js/src/builtin/intl/Segmenter.cpp` strictly to the bundled Prism ICU data package and anchored profile locale via `prism::intl`.
5. **Soft Navigation Entry Timing Coarsening (`0760` / `0755`):** Gate `SoftNavigationEntry.startTime` inside `soft_navigation_heuristics.cc` and `Performance.cpp` through `prism::timing::CoarsenSoftNavigationStartMs`, snapping SPA soft-navigation timestamps onto deterministic `16.67 ms` (`60 Hz`) RFP compositor boundaries (`[0.0, 86400000.0] ms` bounds).

---

## 7. C++20 Overlay Enhancements & `54`-Symbol C-ABI Milestone (`libprism_engine.so`)

### Wave 29 C++20 Overlay Enhancements (`engine/src_overlay/prism/`)
1. **`webgl2/prism_webgl2_shader_precision` (`engine/src_overlay/prism/webgl2/prism_webgl2_shader_precision.{h,cc}`):** Builds on `WebGL2ShaderPrecision`, `CapabilityLimits`, `VerifyBackendShaderPrecisionCoherence()`, `VerifyTransformFeedbackTimingCoherence()`, and `ClampShaderUniformVec4Limit()` to add `ClampMaxColorAttachments(std::uint32_t raw_attachments, std::uint32_t* out_attachments)` (backing C-ABI `#53`, `prism_webgl2_clamp_max_color_attachments`), clamping WebGL2 `MAX_COLOR_ATTACHMENTS` (`0x8CDF`) / `MAX_DRAW_BUFFERS` (`0x8824`) onto canonical real-device power-of-two tiers (`4`, `8`, `16` within `[4, 16]`; snapping values `< 4` up to `4`, non-power-of-two intermediate values downward to the nearest supported canonical tier so applications never over-allocate render targets, capping `> 16` at `16`, and rejecting `0` or `nullptr` with `PRISM_ERR_INVALID_ARG`).
2. **`tls/prism_tls_ja4_profile` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`):** Builds on `SynthesizeChromiumProfile()`, `ComputeJa4Detailed()`, `VerifyTlsHttp2Parity()`, `VerifyTlsSessionTicketPartition()`, `IsAlpsProtocolAllowed()`, `VerifyTlsKeyShareGroupOrder()`, and `ValidateQuicTransportParamsOrder()` to add `ClampQuicAckDelayExponent(std::uint32_t raw_exponent, std::uint32_t* out_exponent)` (backing C-ABI `#54`, `prism_quic_clamp_ack_delay_exponent`), clamping QUIC RFC 9000 `ack_delay_exponent` (`0x0a`) onto valid RFC 9000 wire bounds `[0, 20]` (snapping out-of-range values `> 20` onto the `20` RFC ceiling, validating against the canonical `3` browser default anchor, and rejecting `nullptr` with `PRISM_ERR_INVALID_ARG`), plus `ValidateDelegatedCredentialsSigalgsOrder(std::string_view sigalgs_csv)` for RFC 9345 `0x0022` ClientHello verification.
3. **`timing/prism_performance_timing` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`):** Builds on `MonotonicTimingClamper`, `QuantizeRafTimestampMs()`, `CoarsenSubframeCommitMs()`, `CoarsenIntersectionObserverTimeMs()`, `CoarsenLoafDurationMs()`, and `CoarsenNavigationActivationMs()` to add `CoarsenSoftNavigationStartMs(double raw_ms)` (snapping `SoftNavigationEntry.startTime` onto deterministic `16.67 ms` (`60 Hz`) RFP compositor boundaries within `[0.0, 86400000.0] ms`) and `CoarsenTwccFeedbackDeltaMs(double raw_ms)` (coarsening WebRTC RTCP TWCC receive-time deltas onto deterministic `2.0 ms` steps within `[0.0, 60000.0] ms`).

### Complete `54`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

`engine/ffi/libprism_engine.so` advances to the **`54`-symbol C-ABI milestone** via a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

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
| 44 | `prism_quic_validate_transport_params_order(params_csv)` | Implemented | `prism_tls_ja4_profile` — validates canonical QUIC RFC 9000 transport parameter ID wire ordering (including `max_idle_timeout` `0x01`, `max_udp_payload_size` `0x03`, `initial_max_data` `0x04`, `ack_delay_exponent` `0x0a`, and `max_ack_delay` `0x0b`) for Chromium M159 QUICHE and Gecko 159 Neqo with zero duplicates |
| 45 | `prism_canvas_clamp_text_metrics_px(raw_px, out_px)` | Implemented | `prism_canvas_farbler` — clamps and quantizes Canvas 2D `TextMetrics` (`actualBoundingBox*`, `fontBoundingBox*`) values onto deterministic `0.25 px` steps within `[-100000.0, 100000.0] px` |
| 46 | `prism_http3_validate_qpack_table_cap(raw_cap, out_cap)` | Implemented | `prism_tls_ja4_profile` — validates and clamps HTTP/3 RFC 9204 `SETTINGS_QPACK_MAX_TABLE_CAPACITY` (`0x01`) against canonical browser anchors (`65536` B for Chromium M159 QUICHE / Gecko 159 Neqo) |
| 47 | `prism_webgl2_clamp_uniform_vectors(raw_vectors, out_vectors)` | Implemented | `prism_webgl2_shader_precision` — clamps WebGL2 `MAX_VERTEX_UNIFORM_VECTORS` / `MAX_FRAGMENT_UNIFORM_VECTORS` onto canonical real-device power-of-two tiers (`256`, `512`, `1024`, `2048`, `4096`) within `[256, 4096]` |
| 48 | `prism_storage_quantize_quota_mb(raw_mb, out_mb)` | Implemented | `prism_storage_quota` — quantizes reported `navigator.storage.estimate().quota` (in MB) onto deterministic `256 MB` steps within `[256, 1048576] MB` (`256 MB` floor, `1 TB` ceiling) |
| 49 | `prism_webgpu_clamp_workgroup_storage_bytes(raw_bytes, out_bytes)` | Implemented | `prism_webgpu_wgsl_limits` — clamps WebGPU `maxComputeWorkgroupStorageSize` onto canonical real-device tiers (`16384`, `32768`, `49152`, `65536` B) within `[16384, 65536]` B |
| 50 | `prism_ua_clamp_hardware_concurrency(raw_cores, out_cores)` | Implemented | `prism_ua_metadata` — clamps `navigator.hardwareConcurrency` onto canonical real-device logical-core tiers (`2`, `4`, `8`, `16`) within `[2, 16]` cores |
| 51 | `prism_webgpu_clamp_storage_buffer_alignment(raw_alignment, out_alignment)` | Wave 28 Baseline | `prism_webgpu_adapter` — clamps WebGPU `minStorageBufferOffsetAlignment` onto canonical real-device power-of-two tiers (`32`, `64`, `128`, `256` B) within `[32, 256]` B |
| 52 | `prism_fonts_clamp_colr_palette_entries(raw_entries, out_entries)` | Wave 28 Baseline | `prism_fonts_metrics` — clamps OpenType `COLRv1` / `CPAL` color-font palette entry counts onto deterministic `[1, 256]` bounds (`1` floor, `256` ceiling) |
| **53** | **`prism_webgl2_clamp_max_color_attachments(raw_attachments, out_attachments)`** | **Wave 29 Additive** | **`prism_webgl2_shader_precision` — clamps WebGL2 `MAX_COLOR_ATTACHMENTS` (`0x8CDF`) / `MAX_DRAW_BUFFERS` (`0x8824`) onto canonical real-device power-of-two tiers (`4`, `8`, `16`) within `[4, 16]`** |
| **54** | **`prism_quic_clamp_ack_delay_exponent(raw_exponent, out_exponent)`** | **Wave 29 Additive (`54` Milestone)** | **`prism_tls_ja4_profile` — clamps QUIC RFC 9000 `ack_delay_exponent` (`0x0a`) transport parameter onto valid RFC 9000 `[0, 20]` wire bounds (`3` canonical Chromium M159 QUICHE / Gecko 159 Neqo anchor)** |

### Wave 29 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #53: Clamps a raw WebGL2 MAX_COLOR_ATTACHMENTS (0x8CDF) /
 * MAX_DRAW_BUFFERS (0x8824) value onto canonical real-device power-of-two
 * tiers (4, 8, 16) within [4, 16] (4 floor, 16 ceiling), snapping
 * intermediate non-power-of-two values conservatively downward to the
 * nearest supported canonical tier and writing the result into
 * *out_attachments.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_attachments is NULL or raw_attachments == 0. */
PRISM_CABI_EXPORT int32_t prism_webgl2_clamp_max_color_attachments(
    uint32_t raw_attachments,
    uint32_t* out_attachments);

/* Symbol #54 (54-Symbol C-ABI Milestone): Clamps a raw QUIC RFC 9000
 * ack_delay_exponent (0x0a) transport parameter onto valid RFC 9000
 * [0, 20] wire bounds (with 3 as the canonical Chromium M159 QUICHE /
 * Gecko 159 Neqo default anchor), capping values > 20 at 20 and writing
 * the anchored exponent into *out_exponent.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_exponent is NULL. */
PRISM_CABI_EXPORT int32_t prism_quic_clamp_ack_delay_exponent(
    uint32_t raw_exponent,
    uint32_t* out_exponent);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive (`54`-Symbol Milestone):** Symbols `#1`–`#52` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#53`–`#54` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`54` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 29 patch (`0746`–`0760` Chromium, `0741`–`0755` Gecko), overlay enhancement (`webgl2/prism_webgl2_shader_precision`, `tls/prism_tls_ja4_profile`, `timing/prism_performance_timing`), and C-ABI symbol addition (`#53`–`#54`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,515/1,515`** patches (**`760` Chromium M159** `0001`–`0760` + **`755` Gecko 159** `0001`–`0755`, crossing the `1,500+` dual-engine milestone), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `54`-Symbol C-ABI Milestone Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies **`54`** exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/zero C-ABI tests for `prism_webgl2_clamp_max_color_attachments` and `prism_quic_clamp_ack_delay_exponent`.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
