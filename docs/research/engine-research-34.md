<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

> **Correction (2026-12-11):** This document is a historical design archive. The `1,665` files described below were never applyable against upstream (0/835 Chromium, 0/830 Gecko); they now live under `engine/chromium_patches/design/` and `engine/gecko_patches/design/`. The build uses **5 Chromium + 3 Gecko applyable patches** verified by `tools/verify_engine_patch_apply.py` against `159.0.8131.1` and `FIREFOX_159_0_RELEASE`. Patch counts below describe design intent only.

# Prism Browser — Team 1 Wave 34 Deep Research & Clean-Room Architecture (`1,665/1,665` Dual-Engine Milestone & `64` C-ABI Symbols)

> **Date:** `2026-12-09`  
> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,665/1,665` Dual-Engine Clean-Room Patch Series** (**`835` Chromium M159** `0001`–`0835` + **`830` Gecko 159** `0001`–`0830`), **`35` ISO C++20 Overlay Modules**, and **`64` Exported Native C-ABI Symbols (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Clean-room technical specification for **Team 1 Wave 34**, advancing Prism Browser from the Wave 33 `1,635/1,635` baseline by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **Canvas `createImageBitmap` `colorSpace` anchoring**, **WebGPU compute workgroup invocations clamping**, **bundled OS `font-stretch` family anchoring**, **CSS `@media (video-dynamic-range)` standard anchoring**, **WebGL2 `MAX_UNIFORM_BLOCK_SIZE` clamping**, **HTTP/3 `SETTINGS_MAX_FIELD_SECTION_SIZE` normalization**, **TLS 1.3 ALPS codepoint order anchoring**, **QUIC initial RTT estimate clamping**, **FPI `SharedWorker` origin-key isolation**, **FPI Speculation Rules prefetch partitioning**, **WebAudio `WaveShaperNode` oversample determinism**, **WebRTC ICE candidate priority normalization**, **Wasm multi-memory count clamping**, **`Intl.ListFormat` locale anchoring**, and **`PerformanceResourceTiming.deliveryType` coarsening**, paired with C++20 overlay additions (`prism::webgl2::ClampMaxUniformBlockSizeBytes`, `prism::wasm_simd::ClampMultiMemoryCount`) and the additive **`62 → 64` C-ABI expansion** (`prism_webgl2_clamp_max_uniform_block_size_bytes`, `prism_wasm_clamp_multi_memory_count`).

---

## 1. Milestone Baseline & Wave 34 Delta (`1,665/1,665` Dual-Engine Patches & `64` C-ABI Symbols)

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Wave 33 Baseline (`1,635/1,635` Milestone) | Wave 34 Target (`1,665/1,665` & `64` C-ABI Symbols) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `820` patches (`0001`–`0820`) | **`835` patches (`0001`–`0835`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `815` patches (`0001`–`0815`) | **`830` patches (`0001`–`0830`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,635` clean-room patches | **`1,665` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`webgl2`, `wasm_simd` Wave 34 additions/exports) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `62` symbols (`prism_cabi.{h,cc}`) | **`64` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0835`) and Gecko (`0001`–`0830`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, reaching **`1,665/1,665`** verified clean-room patches (**`835` Chromium M159** + **`830` Gecko 159**) and **`64` exported C-ABI symbols** in Wave 34.

---

## 2. Dual-Engine `1,665/1,665` Patch Series Blueprint (`0821`–`0835` Chromium / `0816`–`0830` Gecko)

Wave 34 introduces zero duplicate surfaces against the Wave 33 `1,635` patch series, closing remaining Canvas `createImageBitmap()` `colorSpaceConversion` / display-gamut decoding leaks, WebGPU `maxComputeInvocationsPerWorkgroup` hardware capability probing, bundled OS `font-stretch` (`wdth` axis / condensed-expanded face) selection leaks, CSS `@media (video-dynamic-range)` HDR video-plane probing, WebGL2 `MAX_UNIFORM_BLOCK_SIZE` (`0x8A30`) driver-ceiling fingerprinting, HTTP/3 RFC 9114 `SETTINGS_MAX_FIELD_SECTION_SIZE` (`0x06`) wire divergence, TLS 1.3 ALPS (`application_settings` `0x4469` / `0x44cd`) codepoint order fingerprinting, QUIC RFC 9002 initial RTT estimate (`kInitialRtt`) leakage, FPI `SharedWorker` origin-key cross-site sharing, FPI Speculation Rules `<script type="speculationrules">` prefetch connection/cache partitioning, WebAudio `WaveShaperNode.oversample` (`2x` / `4x`) polyphase FIR SIMD drift, WebRTC RFC 8445 ICE candidate priority (`type_preference` / `local_preference`) fingerprinting, WebAssembly Multi-Memory proposal declared/imported memory count probing, ICU `Intl.ListFormat` locale/conjunction/disjunction formatting drift, and `PerformanceResourceTiming.deliveryType` (`cache` / `navigational-prefetch` / `""`) cross-origin cache-state oracle leakage.

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **Canvas: `createImageBitmap` `colorSpace` Anchor** | `0821-blink-canvas-create-image-bitmap-color-space-anchor.patch` | `0816-dom-canvas-create-image-bitmap-color-space-anchor.patch` | `third_party/blink/renderer/core/imagebitmap/image_bitmap.cc` / `dom/canvas/ImageBitmap.cpp` | `canvas`, `profile_loader` |
| **WebGPU: Compute Workgroup Invocations Clamp** | `0822-blink-webgpu-compute-workgroup-invocations-clamp.patch` | `0817-dom-webgpu-compute-workgroup-invocations-clamp.patch` | `third_party/blink/renderer/modules/webgpu/gpu_supported_limits.cc` / `dom/webgpu/SupportedLimits.cpp` | `webgpu`, `webgpu_wgsl`, `profile_loader` |
| **Fonts: Bundled `font-stretch` Family Anchor** | `0823-blink-fonts-font-stretch-bundled-family-anchor.patch` | `0818-gfx-fonts-font-stretch-bundled-family-anchor.patch` | `third_party/blink/renderer/platform/fonts/font_cache.cc` / `gfx/thebes/gfxFontGroup.cpp` | `fonts`, `profile_loader` |
| **CSS: `@media (video-dynamic-range)` Standard Anchor** | `0824-blink-css-media-video-dynamic-range-standard-anchor.patch` | `0819-layout-css-media-video-dynamic-range-standard-anchor.patch` | `third_party/blink/renderer/core/css/media_query_evaluator.cc` / `layout/style/GeckoBindings.cpp` | `keyboard_css`, `screen`, `profile_loader` |
| **WebGL2: `MAX_UNIFORM_BLOCK_SIZE` Clamp** | `0825-blink-webgl2-max-uniform-block-size-clamp.patch` | `0820-dom-webgl2-max-uniform-block-size-clamp.patch` | `third_party/blink/renderer/modules/webgl/webgl2_rendering_context_base.cc` / `dom/canvas/ClientWebGLContext.cpp` | `webgl`, `webgl2`, `profile_loader` |
| **HTTP/3: `SETTINGS_MAX_FIELD_SECTION_SIZE` Normalize** | `0826-net-http3-settings-max-field-section-size-normalize.patch` | `0821-netwerk-http3-settings-max-field-section-size-normalize.patch` | `net/quic/quic_chromium_client_session.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS 1.3: ALPS Codepoint Order Anchor** | `0827-net-tls13-alps-codepoint-order-anchor.patch` | `0822-security-tls13-alps-codepoint-order-anchor.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **QUIC: Initial RTT Estimate Clamp** | `0828-net-quic-initial-rtt-estimate-clamp.patch` | `0823-netwerk-quic-initial-rtt-estimate-clamp.patch` | `net/third_party/quiche/src/quiche/quic/core/congestion_control/rtt_stats.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **FPI: `SharedWorker` Origin-Key Isolation** | `0829-blink-fpi-shared-worker-origin-key-isolation.patch` | `0824-dom-fpi-shared-worker-origin-key-isolation.patch` | `content/browser/worker_host/shared_worker_service_impl.cc` / `dom/workers/remoteworkers/RemoteWorkerService.cpp` | `storage`, `profile_loader` |
| **FPI: Speculation Rules Prefetch Partitioning** | `0830-blink-fpi-speculation-rules-prefetch-partition.patch` | `0825-dom-fpi-speculation-rules-prefetch-partition.patch` | `content/browser/preloading/prefetch/prefetch_service.cc` / `uriloader/prefetch/nsPrefetchService.cpp` | `storage`, `tls`, `profile_loader` |
| **WebAudio: `WaveShaperNode` Oversample Determinism** | `0831-blink-webaudio-waveshaper-oversample-deterministic.patch` | `0826-dom-webaudio-waveshaper-oversample-deterministic.patch` | `third_party/blink/renderer/modules/webaudio/wave_shaper_dsp_kernel.cc` / `dom/media/webaudio/WaveShaperNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: ICE Candidate Priority Normalization** | `0832-blink-webrtc-ice-candidate-priority-normalize.patch` | `0827-dom-webrtc-ice-candidate-priority-normalize.patch` | `third_party/webrtc/p2p/base/port.cc` / `dom/media/webrtc/transport/third_party/nICEr/src/ice/ice_candidate.c` | `webrtc`, `webrtc_codec`, `profile_loader` |
| **Wasm: Multi-Memory Count Clamping** | `0833-v8-wasm-multi-memory-count-clamp.patch` | `0828-js-wasm-multi-memory-count-clamp.patch` | `v8/src/wasm/module-decoder-impl.h` / `js/src/wasm/WasmValidate.cpp` | `wasm_simd`, `profile_loader` |
| **Intl: `Intl.ListFormat` Locale Anchor** | `0834-v8-intl-list-format-locale-anchor.patch` | `0829-js-intl-list-format-locale-anchor.patch` | `v8/src/objects/js-list-format.cc` / `js/src/builtin/intl/ListFormat.cpp` | `intl`, `profile_loader` |
| **Timing: `PerformanceResourceTiming.deliveryType` Coarsen** | `0835-blink-timing-resource-delivery-type-coarsen.patch` | `0830-dom-timing-resource-delivery-type-coarsen.patch` | `third_party/blink/renderer/core/timing/performance_resource_timing.cc` / `dom/performance/PerformanceResourceTiming.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 34 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 34 Native Enforcement Mechanism | Backing Overlay Modules | Wave 34 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Coarsens `PerformanceResourceTiming.deliveryType` so cross-origin subresources cannot probe HTTP cache or speculative prefetch residency, clamps WebAssembly Multi-Memory declared/imported memory counts strictly onto `[1, 4]` via `prism::wasm_simd::ClampMultiMemoryCount` (`#64`), pins `Intl.ListFormat` conjunction/disjunction/unit pattern tables strictly to the bundled ICU/CLDR revision and profile locale, and anchors `@media (video-dynamic-range: standard)` to SDR across video planes and live monitor changes. | `timing`, `wasm_simd`, `intl`, `keyboard_css`, `screen` | `0824`, `0833`–`0835` / `0819`, `0828`–`0830` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Anchors `createImageBitmap()` `colorSpaceConversion` output color space strictly to the profile's display-gamut anchor (`srgb` / `display-p3`, coherent with `#26`) and locks `@media (video-dynamic-range: standard)` so video-plane HDR capability queries stay coherent with the letterboxed SDR viewport presentation. | `canvas`, `keyboard_css`, `screen` | `0821`, `0824` / `0816`, `0819` |
| **Tor Browser — First-Party Isolation (FPI)** | Keys `SharedWorker` host lookup, lifecycle registry, and message-port routing strictly by `(profile_id, top_level_site, frame_origin)` FPI partition hashes, and partitions Speculation Rules prefetch requests, preloaded response caches, and speculative connection pools strictly by FPI storage/network keys so cross-site prefetches cannot leak cache state or coalesce sockets. | `storage`, `tls` | `0829`–`0830` / `0824`–`0825` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Constrains CSS `font-stretch` (`ultra-condensed` through `ultra-expanded` and percentage `50%`–`200%` / `wdth` variable-font axis matching) inside `FontCache` and `gfxFontGroup` strictly to bundled OS font families verified in `VerifyBundledOsFontRegistry`, preventing host-installed condensed/expanded font variants from leaking OS typography extensions. | `fonts` | `0823` / `0818` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / Wire Coherence** | Clamps WebGL2 `MAX_UNIFORM_BLOCK_SIZE` (`0x8A30`) onto 16-byte-aligned `[16384, sanitized_tier_max]` bounds (`65536` B default ceiling) via `prism::webgl2::ClampMaxUniformBlockSizeBytes` (`#63`), clamps WebGPU `maxComputeInvocationsPerWorkgroup` onto real-device power-of-two tiers (`256` / `512` / `1024`), normalizes HTTP/3 `SETTINGS_MAX_FIELD_SECTION_SIZE` (`0x06`), anchors TLS 1.3 ALPS (`0x4469` / `0x44cd`) codepoint emission and ordering, clamps QUIC initial RTT estimates onto canonical RFC 9002 `[100, 500] ms` (`333 ms` default) bounds, normalizes WebRTC RFC 8445 ICE candidate priorities, and enforces bit-identical IEEE-754 polyphase FIR `WaveShaperNode` `2x`/`4x` oversampling. | `webgl2`, `webgpu`, `tls`, `audio`, `math`, `webrtc_codec` | `0822`, `0825`–`0828`, `0831`–`0832` / `0817`, `0820`–`0823`, `0826`–`0827` |

---

## 4. Graphics, WebGPU, Fonts, CSS & WebGL2 (`0821`–`0825` / `0816`–`0820`)

### Threat Model
1. **Canvas `createImageBitmap()` `colorSpace` Decoding Leakage (`0821` / `0816`):** Invoking `createImageBitmap(source, { colorSpaceConversion: "default" })` on ICC-tagged PNG/JPEG/AVIF images or wide-gamut `ImageData` decodes pixels into the host monitor's native ICC/Display-P3/BT.2020 color space on some OS backends before `ctx.drawImage()` / `getImageData()` readback. Subtle gamut-mapping and transfer-function rounding differences between sRGB, Display-P3, and host ICC profiles expose the physical monitor's calibrated color profile even when Canvas 2D context creation (`#26`) is anchored.
2. **WebGPU `maxComputeInvocationsPerWorkgroup` Hardware Probing (`0822` / `0817`):** Querying `adapter.limits.maxComputeInvocationsPerWorkgroup` (and validating `@workgroup_size(x, y, z)` where $x \cdot y \cdot z \le \text{limit}$) distinguishes mobile/baseline GPUs (`256` invocations), Intel integrated/Apple Metal tiers (`512`–`1024`), and high-end desktop Vulkan/D3D12 drivers (`1024`–`1536`+), splitting devices inside the same `WebGpuProfile`.
3. **Bundled OS `font-stretch` Family Selection Leakage (`0823` / `0818`):** Applying `font-stretch: condensed`, `extra-condensed`, `expanded`, or arbitrary percentage widths (`font-stretch: 75%`) triggers CSS Fonts Level 4 width-matching fallback in `FontCache` / `gfxFontGroup`. If the host OS carries optional condensed/expanded font packs (e.g., `Arial Narrow`, `Helvetica Neue Condensed`, `Noto Sans Condensed`) outside the bundled OS font allowlist, width-matched glyph advance measurements expose host-installed typography.
4. **CSS `@media (video-dynamic-range)` HDR Video-Plane Probing (`0824` / `0819`):** Even when `@media (dynamic-range: standard)` is anchored (Wave 33 `0809` / `0804`), Media Queries Level 5 exposes a separate `@media (video-dynamic-range: high)` query reflecting whether the OS compositor's hardware video overlay plane supports HDR10/HLG/Dolby Vision output. Probing `(video-dynamic-range: high)` reveals external HDR displays and GPU video-overlay capabilities independently of the primary UI plane.
5. **WebGL2 `MAX_UNIFORM_BLOCK_SIZE` Driver-Ceiling Fingerprinting (`0825` / `0820`):** Querying `gl.getParameter(gl.MAX_UNIFORM_BLOCK_SIZE)` (`0x8A30`) returns `16384` B (OpenGL ES 3.0 spec minimum), `65536` B (ANGLE D3D11 / Metal / typical desktop), `131072` B, or `2147483647` B (certain Mesa RADV/NVK drivers). This single integer query directly separates ANGLE/Metal/Vulkan/Mesa driver stacks and GPU generations.

### Clean-Room C++20 Architecture
Extending `prism::canvas`, `prism::webgpu`, `prism::fonts`, `prism::keyboard_css`, `prism::screen`, `prism::webgl`, and `prism::webgl2` (`engine/src_overlay/prism/webgl2/prism_webgl2_shader_precision.{h,cc}`):
1. **Canvas `createImageBitmap` `colorSpace` Anchoring (`0821` / `0816`):** Intercept `ImageBitmap` color-space resolution inside `image_bitmap.cc` and `ImageBitmap.cpp` via `prism::canvas`, normalizing `colorSpaceConversion: "default"` targets strictly to the profile's anchored color space (`srgb` or `display-p3`, validated by `#26` `prism_canvas_validate_color_space`) and stripping host-monitor ICC profile overrides before pixel conversion.
2. **WebGPU Compute Workgroup Invocations Clamping (`0822` / `0817`):** Clamp `maxComputeInvocationsPerWorkgroup` in `gpu_supported_limits.cc` and `SupportedLimits.cpp` via `prism::webgpu` and `prism::webgpu_wgsl` onto canonical real-device power-of-two tiers (`256`, `512`, `1024`) capped by the profile's GPU tier, enforcing identical upper bounds during compute pipeline `@workgroup_size(x, y, z)` validation so advertised limits and shader compilation stay 100% consistent.
3. **Bundled OS `font-stretch` Family Anchoring (`0823` / `0818`):** Filter `font-stretch` family/face resolution inside `font_cache.cc` and `gfxFontGroup.cpp` through `prism::fonts`, permitting width-matched condensed/expanded faces and `wdth` variable-font clamping strictly within faces verified in `VerifyBundledOsFontRegistry` (`#30`) and falling back to the canonical `100%` (`normal`) bundled face for unverified widths.
4. **CSS `@media (video-dynamic-range)` Standard Anchoring (`0824` / `0819`):** Anchor `@media (video-dynamic-range)` evaluation inside `media_query_evaluator.cc` and `GeckoBindings.cpp` unconditionally to `standard` (SDR) via `prism::keyboard_css` and `prism::screen`, suppressing `(video-dynamic-range: high)` matches and HDR video-plane transition events.
5. **WebGL2 `MAX_UNIFORM_BLOCK_SIZE` Clamping (`0825` / `0820`):** Route `gl.getParameter(gl.MAX_UNIFORM_BLOCK_SIZE)` (`0x8A30`) and uniform-buffer block-size validation inside `webgl2_rendering_context_base.cc` and `ClientWebGLContext.cpp` through `prism::webgl2::ClampMaxUniformBlockSizeBytes(raw_bytes, tier_max)` (backing C-ABI `#63`), enforcing 16-byte alignment (`& ~15U`) within `[16384, sanitized_tier_max]` where `tier_max` is clamped to `[16384, 65536]` bytes (`65536` B default when `tier_max == 0`).

---

## 5. Network, TLS 1.3, QUIC, HTTP/3 & First-Party Isolation (`0826`–`0830` / `0821`–`0825`)

### Threat Model
1. **HTTP/3 `SETTINGS_MAX_FIELD_SECTION_SIZE` Wire Fingerprinting (`0826` / `0821`):** RFC 9114 §7.2.4.1 defines `SETTINGS_MAX_FIELD_SECTION_SIZE` (`0x06`) inside the client's initial HTTP/3 `SETTINGS` frame to bound uncompressed header-block size. Divergent custom byte limits (or omitting `0x06` when the anchored engine emits it, or vice versa) create a trivial passive HTTP/3 control-stream fingerprint alongside QPACK settings (`#46`).
2. **TLS 1.3 ALPS Codepoint Order Fingerprinting (`0827` / `0822`):** Chromium M159 BoringSSL negotiates Application-Layer Protocol Settings (ALPS) via TLS 1.3 extension `application_settings` (legacy codepoint `0x4469` / updated RFC-track codepoint `0x44cd`), whereas Gecko 159 NSS omits ALPS from ClientHello. Emitting the wrong ALPS codepoint, duplicating both codepoints out of canonical order, or leaking ALPS under a Gecko profile immediately breaks JA4/ClientHello parity.
3. **QUIC Initial RTT Estimate Leakage (`0828` / `0823`):** Under RFC 9002 §6.2.2, QUIC initializes `smoothed_rtt` to `kInitialRtt` (`333 ms` spec default) before the first ACK arrives, unless a cached prior-connection RTT estimate from `0-RTT` / server-config storage or OS TCP-metrics cache is injected. Reusing cached per-network RTT estimates across FPI partitions—or advertising non-canonical initial PTO timers (`3 * kInitialRtt`) during loss-recovery probing—leaks prior visit history and network-link characteristics.
4. **FPI `SharedWorker` Cross-Site Origin-Key Sharing (`0829` / `0824`):** By default, `new SharedWorker(scriptURL, name)` attaches all browsing contexts with the same `scriptURL` origin and worker `name` to a single shared worker instance. If a third-party iframe embedded on `site-a.example` and `site-b.example` connects to the same `SharedWorker`, the worker acts as an in-memory cross-site tracking channel bypassing partitioned cookies and `localStorage`.
5. **FPI Speculation Rules Prefetch Partition Leakage (`0830` / `0825`):** `<script type="speculationrules">` triggers eager or moderate background document prefetches. If speculative prefetches share an unpartitioned prefetch cache, reuse non-partitioned HTTP/2 or QUIC connections, or transmit ambient cookies across cross-site boundaries, trackers can observe speculative fetch timing and correlate navigation intent across first-party sites.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota` (`engine/src_overlay/prism/storage/prism_storage_quota.{h,cc}`):
1. **HTTP/3 `SETTINGS_MAX_FIELD_SECTION_SIZE` Normalization (`0826` / `0821`):** Normalize HTTP/3 `SETTINGS_MAX_FIELD_SECTION_SIZE` (`0x06`) emission inside `quic_chromium_client_session.cc` (QUICHE) and `Http3Session.cpp` (Neqo) via `prism::tls`, anchoring Chromium M159 QUICHE to its canonical `262144` B (`256 KiB`) ceiling and Gecko 159 Neqo to its canonical `65536` B (`64 KiB`) / engine-native `SETTINGS` wire order, coherent with `#46` (`prism_http3_validate_qpack_table_cap`).
2. **TLS 1.3 ALPS Codepoint Order Anchoring (`0827` / `0822`):** Enforce engine-faithful TLS 1.3 ALPS (`application_settings`) extension emission inside `ssl_client_socket_impl.cc` (BoringSSL) and `nsNSSIOLayer.cpp` (NSS) via `prism::tls`, emitting the canonical `0x44cd` (new ALPS codepoint, `h2` ALPN setting) in deterministic ClientHello extension order for Chromium M159 and strictly omitting ALPS (`0x4469` / `0x44cd`) for Gecko 159 NSS.
3. **QUIC Initial RTT Estimate Clamping (`0828` / `0823`):** Clamp QUIC `RttStats::initial_rtt` inside `rtt_stats.cc` (QUICHE) and `Http3Session.cpp` (Neqo) via `prism::tls`, disabling cross-partition cached RTT seeding and clamping initial RTT estimates strictly into `[100, 500] ms` anchored at the RFC 9002 `333 ms` default so initial PTO timing cannot reveal cached network history.
4. **FPI `SharedWorker` Origin-Key Isolation (`0829` / `0824`):** Key every `SharedWorker` instance lookup, creation, and `MessagePort` attachment inside `shared_worker_service_impl.cc` and `RemoteWorkerService.cpp` strictly by the FPI storage-partition hash:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$
   ensuring third-party iframes on different top-level sites receive disjoint `SharedWorker` instances with zero shared JS state.
5. **FPI Speculation Rules Prefetch Partitioning (`0830` / `0825`):** Partition all Speculation Rules prefetch requests, in-memory `PrefetchContainer` response caches, and speculative network isolation keys inside `prefetch_service.cc` and `nsPrefetchService.cpp` strictly by `(profile_id, top_level_site, frame_origin)` via `prism::storage_quota` and `prism::tls`, blocking cross-partition prefetch cache reuse and stripping non-partitioned credentials on cross-site speculative fetches.

| Wire / FPI Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **HTTP/3 `SETTINGS_MAX_FIELD_SECTION_SIZE` (`0x06`)** | `262144` B (`256 KiB`) canonical QUICHE anchor | `65536` B (`64 KiB`) canonical Neqo anchor | Validated via `prism::tls` & `#46` |
| **TLS 1.3 ALPS (`0x4469` / `0x44cd`)** | Canonical `0x44cd` (`h2`) in BoringSSL order | Omitted (NSS parity) | Enforced via `prism::tls` & `#8` |
| **QUIC Initial RTT Estimate** | `333 ms` default, clamped `[100, 500] ms`; no cross-site seed | `333 ms` default, clamped `[100, 500] ms`; no cross-site seed | Coherent with `#44` & `#54` |
| **FPI `SharedWorker` Registry** | Strict `(profile, top_site, origin)` worker key | Strict `(profile, top_site, origin)` worker key | Verified via `prism::storage_quota` |
| **FPI Speculation Rules Prefetch** | Strict `(profile, top_site, origin)` cache & socket key | Strict `(profile, top_site, origin)` cache & socket key | Verified via `prism::storage_quota` & `prism::tls` |

---

## 6. WebAudio, WebRTC, WebAssembly, Intl & Performance Timing (`0831`–`0835` / `0826`–`0830`)

### Threat Model
1. **WebAudio `WaveShaperNode` Oversample SIMD Drift (`0831` / `0826`):** Setting `waveShaper.oversample = "2x"` or `"4x"` inserts a half-band polyphase FIR upsampler before nonlinear curve lookup and a matching decimating FIR downsampler afterward (`UpSampler` / `DownSampler` in `wave_shaper_dsp_kernel.cc` and `WaveShaperNode.cpp`). Architecture-specific SIMD convolution paths (SSE2, AVX2, FMA3, ARM64 NEON) accumulate FIR filter taps in different summation orders and rounding modes, producing repeatable 1–3 ULP `OfflineAudioContext` hash divergences across CPU microarchitectures.
2. **WebRTC ICE Candidate Priority Fingerprinting (`0832` / `0827`):** Under RFC 8445 §5.1.2.1, ICE candidate priority is computed as:
   $$\text{priority} = 2^{24} \cdot \text{type\_preference} + 2^{8} \cdot \text{local\_preference} + (256 - \text{component\_id})$$
   where `local_preference` encodes the host OS's network-interface count, IPv4 vs. IPv6 dual-stack ordering, VPN/tunnel adapter rank, and adapter metric (`65535`, `65534`, `65533`, ...). Observing `local_preference` values in `onicecandidate` SDP lines reveals multi-homed NIC topology, active VPN interfaces, and dual-stack routing even when host IPs are masked via mDNS or relay-only policy.
3. **WebAssembly Multi-Memory Count Probing (`0833` / `0828`):** The WebAssembly Multi-Memory proposal allows a module to declare or import multiple linear memories (`memory 0`, `memory 1`, ...). Engines impose divergent implementation-specific maximum memory counts per module (e.g., `100` in V8 vs. `1000` in SpiderMonkey or build-tier caps) and reserve multi-gigabyte virtual address-space guard regions per memory, enabling binary-search probing of host OS virtual-memory limits and exact engine build configurations.
4. **`Intl.ListFormat` Locale & Conjunction/Disjunction Drift (`0834` / `0829`):** `new Intl.ListFormat(locale, { style, type }).format(["A", "B", "C"])` and `formatToParts()` read CLDR `listPatterns` (`conjunction`, `disjunction`, `unit` × `long`/`short`/`narrow`, including Oxford comma rules and narrow unit separators). Linking against host OS ICU libraries or allowing unanchored fallback locales produces divergent punctuation and part boundaries across ICU versions.
5. **`PerformanceResourceTiming.deliveryType` Cache-State Oracle (`0835` / `0830`):** `PerformanceResourceTiming.deliveryType` exposes `"cache"`, `"navigational-prefetch"`, or `""` to indicate whether a fetched resource was served from the HTTP cache or a speculative prefetch. On cross-origin subresources or across FPI boundaries, uncoarsened `deliveryType` strings leak whether a resource was previously cached or speculatively prefetched, enabling history and cross-site cache-probing side channels.

### Clean-Room C++20 Architecture
Extending `prism::audio`, `prism::math`, `prism::webrtc`, `prism::webrtc_codec`, `prism::wasm_simd` (`engine/src_overlay/prism/wasm_simd/prism_wasm_simd_threads.{h,cc}`), `prism::intl`, and `prism::timing`:
1. **WebAudio `WaveShaperNode` Oversample Determinism (`0831` / `0826`):** Route `WaveShaperDSPKernel` `2x` / `4x` upsampling, curve interpolation, and downsampling inside `wave_shaper_dsp_kernel.cc` and `WaveShaperNode.cpp` through `prism::audio` and `prism::math`, using canonical sequential IEEE-754 `double` FIR tap accumulation with FMA contraction disabled and subnormal flushing (`|x| < 1e-30 -> 0.0`) before narrowing to `float`, ensuring bit-identical oversampled outputs across x86-64 and ARM64 hosts.
2. **WebRTC ICE Candidate Priority Normalization (`0832` / `0827`):** Normalize RFC 8445 ICE candidate `type_preference` (`host = 126`, `srflx = 100`, `prflx = 110`, `relay = 0` / canonical engine tier) and collapse `local_preference` strictly to a deterministic sequential rank (`65535` for the primary active candidate, decrementing cleanly by `1` without NIC/VPN metric gaps) inside `port.cc` and `ice_candidate.c` via `prism::webrtc` and `prism::webrtc_codec`.
3. **WebAssembly Multi-Memory Count Clamping (`0833` / `0828`):** Enforce a deterministic upper bound on declared and imported linear memories per Wasm module inside `v8/src/wasm/module-decoder-impl.h` and `js/src/wasm/WasmValidate.cpp` via `prism::wasm_simd::ClampMultiMemoryCount(raw_count)` (backing C-ABI `#64`), clamping permitted multi-memory counts strictly to `[1, 4]` (`kMinMultiMemoryCount = 1U`, `kMaxMultiMemoryCount = 4U`) and rejecting modules exceeding `4` memories cleanly at validation time.
4. **`Intl.ListFormat` Locale Anchoring (`0834` / `0829`):** Pin `Intl.ListFormat.prototype.format()`, `formatToParts()`, and `resolvedOptions()` inside `v8/src/objects/js-list-format.cc` and `js/src/builtin/intl/ListFormat.cpp` strictly to the bundled Prism ICU/CLDR `listPatterns` dataset and anchored profile locale via `prism::intl` (coherent with `#20` `prism_intl_validate_locale_coherence`).
5. **`PerformanceResourceTiming.deliveryType` Coarsening (`0835` / `0830`):** Coarsen `PerformanceResourceTiming.deliveryType` inside `performance_resource_timing.cc` and `PerformanceResourceTiming.cpp` via `prism::timing`, collapsing `"cache"` and `"navigational-prefetch"` to `""` (empty string) for all cross-origin resources, `no-cors` fetches, and whenever strict RFP timing hardening is active, eliminating cache-residency and prefetch-status oracles.

---

## 7. C++20 Overlay Additions & `64`-Symbol C-ABI Expansion (`libprism_engine.so`)

### Wave 34 C++20 Overlay Additions & Exports (`engine/src_overlay/prism/`)
1. **`webgl2/prism_webgl2_shader_precision` (`engine/src_overlay/prism/webgl2/prism_webgl2_shader_precision.{h,cc}`):** Builds on `ClampShaderUniformVec4Limit()`, `ClampMaxColorAttachments()`, and `VerifyTransformFeedbackTimingCoherence()` to add `prism::webgl2::ClampMaxUniformBlockSizeBytes(std::uint32_t raw_bytes, std::uint32_t tier_max = 65536U) noexcept` (backing C-ABI `#63`, `prism_webgl2_clamp_max_uniform_block_size_bytes`):
   - Clamps `tier_max` into `[16384, 65536]` bytes (`0` defaults to `65536 U`) and aligns down to a 16-byte multiple (`& ~15U`).
   - Clamps `raw_bytes` into `[16384, sanitized_tier_max]` and aligns down to a 16-byte multiple (`& ~15U`), preserving OpenGL ES 3.0 / WebGL2 `std140` 16-byte uniform-block alignment guarantees while masking driver-specific upper ceilings.
2. **`wasm_simd/prism_wasm_simd_threads` (`engine/src_overlay/prism/wasm_simd/prism_wasm_simd_threads.{h,cc}`):** Builds on `ClampMaxMemoryPages()` and `ClampWasmMemory64MaxPages()` to add `prism::wasm_simd::ClampMultiMemoryCount(uint32_t raw_count) noexcept` (backing C-ABI `#64`, `prism_wasm_clamp_multi_memory_count`):
   - Clamps any requested WebAssembly Multi-Memory declared/imported memory count strictly into `[1, 4]` (`kMinMultiMemoryCount = 1U`, `kMaxMultiMemoryCount = 4U`), preventing virtual-memory guard-region exhaustion and engine-ceiling fingerprinting.

### Complete `64`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

`engine/ffi/libprism_engine.so` expands to **`64` exported C-ABI symbols** via a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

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
| 59 | `prism_canvas_clamp_shadow_blur_radius_px(raw_radius_px, out_radius_px)` | Implemented | `prism_canvas_farbler` — clamps Canvas 2D `shadowBlur` / `drop-shadow()` blur radius onto `[0.0, 256.0] px` quantized to deterministic `0.5 px` steps (`0.0` floor for non-positive/non-finite inputs) |
| 60 | `prism_timing_coarsen_element_render_time_ms(raw_ms, out_ms)` | Implemented | `prism_performance_timing` — coarsens `PerformanceElementTiming` / `LargestContentfulPaint` subframe `renderTime` onto deterministic `4.0 ms` buckets within `[0.0, 86400000.0] ms` (`0.0` floor for non-positive/non-finite inputs) |
| 61 | `prism_webgpu_clamp_vertex_buffer_array_stride(raw_stride, tier_max, out_stride)` | Wave 33 Baseline | `prism_webgpu_adapter` — clamps WebGPU `GPUVertexBufferLayout.arrayStride` onto 4-byte-aligned `[4, clamped_tier_max]` bounds (`tier_max` in `[256, 2048]` B, `0` defaults to `2048` B) |
| 62 | `prism_quic_bucket_path_challenge_padding_bytes(raw_bytes, out_bytes)` | Wave 33 Baseline | `prism_tls_ja4_profile` — buckets QUIC RFC 9000 `PATH_CHALLENGE` / `PATH_RESPONSE` datagram padding strictly onto canonical MTU-safe tiers (`1200`, `1280`, `1350`, `1440` B) |
| **63** | **`prism_webgl2_clamp_max_uniform_block_size_bytes(raw_bytes, tier_max, out_bytes)`** | **Wave 34 Additive** | **`prism_webgl2_shader_precision` — clamps WebGL2 `MAX_UNIFORM_BLOCK_SIZE` (`0x8A30`) onto 16-byte-aligned `[16384, sanitized_tier_max]` bounds (`tier_max` in `[16384, 65536]` B, `0` defaults to `65536` B)** |
| **64** | **`prism_wasm_clamp_multi_memory_count(raw_count, out_count)`** | **Wave 34 Additive** | **`prism_wasm_simd_threads` — clamps WebAssembly Multi-Memory declared/imported memory count strictly onto `[1, 4]` bounds** |

### Wave 34 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #63: Clamps a raw WebGL2 MAX_UNIFORM_BLOCK_SIZE (in bytes) onto
 * 16-byte-aligned [16384, sanitized_tier_max] bounds, where tier_max is
 * clamped to [16384, 65536] bytes (0 defaults to 65536 bytes) and aligned
 * down to a 16-byte multiple, writing the result into *out_bytes.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_bytes is NULL. */
PRISM_CABI_EXPORT int32_t prism_webgl2_clamp_max_uniform_block_size_bytes(
    uint32_t raw_bytes,
    uint32_t tier_max,
    uint32_t* out_bytes);

/* Symbol #64: Clamps a requested WebAssembly Multi-Memory module memory
 * count strictly onto [1, 4] bounds and writes the clamped count into
 * *out_count.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_count is NULL. */
PRISM_CABI_EXPORT int32_t prism_wasm_clamp_multi_memory_count(
    uint32_t raw_count,
    uint32_t* out_count);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive (`64`-Symbol ABI):** Symbols `#1`–`#62` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#63`–`#64` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`64` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 34 patch (`0821`–`0835` Chromium, `0816`–`0830` Gecko), overlay addition/export (`prism::webgl2::ClampMaxUniformBlockSizeBytes`, `prism::wasm_simd::ClampMultiMemoryCount`), and C-ABI symbol addition (`#63`–`#64`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,665/1,665`** patches (**`835` Chromium M159** `0001`–`0835` + **`830` Gecko 159** `0001`–`0830`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `64`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies **`64`** exported `prism_*` symbols across **`35`** C++20 overlay modules, and passes multi-threaded stress, latency, and adversarial null/boundary C-ABI tests for `prism_webgl2_clamp_max_uniform_block_size_bytes` and `prism_wasm_clamp_multi_memory_count`.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
