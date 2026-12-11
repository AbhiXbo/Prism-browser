<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 30 Deep Research & Clean-Room Architecture (`1,545/1,545` Dual-Engine Milestone & `56` C-ABI Symbols)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,545/1,545` Dual-Engine Clean-Room Patch Series** (**`775` Chromium M159** `0001`–`0775` + **`770` Gecko 159** `0001`–`0770`) and the **`56`-Symbol Native C-ABI Milestone (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Clean-room technical specification advancing Prism Browser from the Wave 29 `1,515/1,515` baseline by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **Canvas `imageSmoothingQuality` resampling determinism**, **WebGPU `maxBindGroupsPlusVertexBuffers` tier clamping**, **bundled OS font `font-stretch` / `font-optical-sizing` anchor**, **CSS `@media (scripting)` / `(overflow-block)` anchor**, **WebGL2 `MAX_VERTEX_UNIFORM_BLOCKS` tier anchor**, **QUIC `initial_max_stream_data_bidi_local` (`0x05`) wire anchor**, **TLS `supported_versions` (`0x002b`) GREASE wire coherence**, **FPI `SharedWorker` script cache partitioning**, **FPI `BroadcastChannel` storage key partitioning**, **FPI `CacheStorage` opaque response padding**, **WebAudio `StereoPannerNode` equal-power determinism**, **WebRTC ICE candidate-pair RTT/jitter coarsening**, **Wasm `WebAssembly.Table` max growth clamp**, **`Intl.PluralRules` ICU/CLDR locale anchor**, and **`PerformancePaintTiming` subframe commit coarsening**, paired with C++20 overlay enhancements (`webgpu/prism_webgpu_adapter`, `webrtc/prism_webrtc_sdp`) and the additive **`54 → 56` C-ABI milestone expansion** (`prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers`, `prism_webrtc_coarsen_ice_pair_jitter_ms`).

---

## 1. Milestone Baseline & Wave 30 Delta (`1,545/1,545` Dual-Engine Patches & `56` C-ABI Milestone)

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Wave 29 Baseline (`1,515/1,515` Milestone) | Wave 30 Target (`1,545/1,545` & `56` C-ABI Milestone) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `760` patches (`0001`–`0760`) | **`775` patches (`0001`–`0775`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `755` patches (`0001`–`0755`) | **`770` patches (`0001`–`0770`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,515` clean-room patches | **`1,545` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`webgpu`, `webrtc` Wave 30 enhancements) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `54` symbols (`prism_cabi.{h,cc}`) | **`56` symbols (`+2` additive exports — `56` C-ABI Milestone)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0775`) and Gecko (`0001`–`0770`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, reaching **`1,545/1,545`** verified clean-room patches and **`56` exported C-ABI symbols** in Wave 30.

---

## 2. Dual-Engine `1,545/1,545` Patch Series Blueprint (`0761`–`0775` Chromium / `0756`–`0770` Gecko)

Wave 30 introduces zero duplicate surfaces against the Wave 29 `1,515` patch series, closing remaining Canvas 2D `imageSmoothingQuality` (`low`/`medium`/`high`) bicubic/Lanczos resampling tap-weight divergence, WebGPU `maxBindGroupsPlusVertexBuffers` hardware-limit stratification, bundled OS font `font-stretch` and `font-optical-sizing` host-font variation leaks, CSS `@media (scripting)` and `@media (overflow-block)` capability-query inconsistencies, WebGL2 `MAX_VERTEX_UNIFORM_BLOCKS` (`0x8A2B`) UBO hardware-tier leaks, QUIC RFC 9000 `initial_max_stream_data_bidi_local` (`0x05`) flow-control transport-parameter wire deviations, TLS 1.3 `supported_versions` (`0x002b`) RFC 8701 GREASE coherence contradictions, FPI `SharedWorker` script cache cross-site correlation, FPI `BroadcastChannel` storage-key cross-site messaging leaks, FPI `CacheStorage` opaque response padding size-oracle leakage, WebAudio `StereoPannerNode` equal-power trigonometric gain-curve drift, WebRTC `RTCIceCandidatePairStats` RTT and microsecond receive-jitter hardware leaks, `WebAssembly.Table` maximum element growth probing, ICU `Intl.PluralRules` CLDR cardinal/ordinal rule divergence, and `PerformancePaintTiming` (`first-paint` / `first-contentful-paint`) subframe commit timing oracles.

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **Canvas: `imageSmoothingQuality`** | `0761-blink-canvas-image-smoothing-quality-deterministic.patch` | `0756-dom-canvas-image-smoothing-quality-deterministic.patch` | `third_party/blink/renderer/modules/canvas/canvas2d/base_rendering_context_2d.cc` / `dom/canvas/CanvasRenderingContext2D.cpp` | `canvas`, `math`, `profile_loader` |
| **WebGPU: `maxBindGroupsPlusVertexBuffers`** | `0762-blink-webgpu-max-bind-groups-plus-vertex-buffers-clamp.patch` | `0757-dom-webgpu-max-bind-groups-plus-vertex-buffers-clamp.patch` | `third_party/blink/renderer/modules/webgpu/gpu_supported_limits.cc` / `dom/webgpu/SupportedLimits.cpp` | `webgpu`, `webgpu_wgsl`, `profile_loader` |
| **Fonts: `font-stretch` & `font-optical-sizing`** | `0763-blink-fonts-stretch-optical-sizing-bundled-anchor.patch` | `0758-gfx-fonts-stretch-optical-sizing-bundled-anchor.patch` | `third_party/blink/renderer/platform/fonts/font_description.cc` / `gfx/thebes/gfxFontGroup.cpp` | `fonts`, `profile_loader` |
| **CSS: `@media (scripting)` / `(overflow-block)`** | `0764-blink-css-media-scripting-overflow-block-anchor.patch` | `0759-layout-css-media-scripting-overflow-block-anchor.patch` | `third_party/blink/renderer/core/css/media_query_evaluator.cc` / `layout/style/nsMediaFeatures.cpp` | `keyboard_css`, `screen`, `profile_loader` |
| **WebGL2: `MAX_VERTEX_UNIFORM_BLOCKS`** | `0765-blink-webgl2-max-vertex-uniform-blocks-tier-anchor.patch` | `0760-dom-webgl2-max-vertex-uniform-blocks-tier-anchor.patch` | `third_party/blink/renderer/modules/webgl/webgl2_rendering_context_base.cc` / `dom/canvas/ClientWebGLContext.cpp` | `webgl`, `webgl2`, `profile_loader` |
| **QUIC: `initial_max_stream_data_bidi_local`** | `0766-net-quic-initial-max-stream-data-bidi-local-anchor.patch` | `0761-netwerk-quic-initial-max-stream-data-bidi-local-anchor.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_config.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS: `supported_versions` GREASE** | `0767-net-tls-supported-versions-grease-wire-anchor.patch` | `0762-security-tls-supported-versions-grease-wire-anchor.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **FPI: `SharedWorker` Script Cache** | `0768-blink-fpi-shared-worker-script-cache-partition.patch` | `0763-dom-fpi-shared-worker-script-cache-partition.patch` | `content/browser/worker_host/shared_worker_service_impl.cc` / `dom/workers/remoteworkers/RemoteWorkerController.cpp` | `storage`, `tls`, `profile_loader` |
| **FPI: `BroadcastChannel` Storage Key** | `0769-blink-fpi-broadcast-channel-storage-key-partition.patch` | `0764-dom-fpi-broadcast-channel-storage-key-partition.patch` | `content/browser/broadcast_channel/broadcast_channel_service.cc` / `dom/broadcastchannel/BroadcastChannelParent.cpp` | `storage`, `profile_loader` |
| **FPI: `CacheStorage` Opaque Padding** | `0770-blink-fpi-cache-storage-opaque-response-padding.patch` | `0765-dom-fpi-cache-storage-opaque-response-padding.patch` | `content/browser/cache_storage/cache_storage_cache.cc` / `dom/cache/CacheStorageParent.cpp` | `storage`, `profile_loader` |
| **WebAudio: `StereoPannerNode`** | `0771-blink-webaudio-stereo-panner-equal-power-deterministic.patch` | `0766-dom-webaudio-stereo-panner-equal-power-deterministic.patch` | `third_party/blink/renderer/platform/audio/stereo_panner.cc` / `dom/media/webaudio/StereoPannerNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: ICE Pair RTT & Jitter** | `0772-blink-webrtc-ice-pair-rtt-jitter-coarsen.patch` | `0767-dom-webrtc-ice-pair-rtt-jitter-coarsen.patch` | `third_party/webrtc/pc/rtc_stats_collector.cc` / `dom/media/webrtc/jsapi/RTCStatsReport.cpp` | `webrtc`, `webrtc_codec`, `timing`, `profile_loader` |
| **Wasm: `WebAssembly.Table` Max Growth** | `0773-v8-wasm-table-max-growth-clamp.patch` | `0768-js-wasm-table-max-growth-clamp.patch` | `v8/src/wasm/wasm-objects.cc` / `js/src/wasm/WasmTableObject.cpp` | `wasm_simd`, `profile_loader` |
| **Intl: `PluralRules` Locale Anchor** | `0774-v8-intl-plural-rules-icu-locale-anchor.patch` | `0769-js-intl-plural-rules-icu-locale-anchor.patch` | `v8/src/objects/js-plural-rules.cc` / `js/src/builtin/intl/PluralRules.cpp` | `intl`, `profile_loader` |
| **Timing: `PerformancePaintTiming` Subframe** | `0775-blink-timing-paint-subframe-commit-coarsen.patch` | `0770-dom-timing-paint-subframe-commit-coarsen.patch` | `third_party/blink/renderer/core/paint/timing/paint_timing.cc` / `dom/performance/PerformancePaintTiming.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 30 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 30 Native Enforcement Mechanism | Backing Overlay Modules | Wave 30 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Coarsens `PerformancePaintTiming` (`first-paint` / `first-contentful-paint`) subframe commit timestamps onto `16.67 ms` (`60 Hz`) RFP compositor boundaries, coarsens WebRTC `RTCIceCandidatePairStats` RTT (`5.0 ms`) and receive jitter (`2.0 ms` via `prism_webrtc_coarsen_ice_pair_jitter_ms`, `#56`), caps `WebAssembly.Table` maximum element growth against deterministic ceilings, and pins `Intl.PluralRules` CLDR cardinal/ordinal rule evaluation strictly to the bundled ICU revision and profile locale. | `timing`, `webrtc`, `webrtc_codec`, `wasm_simd`, `intl` | `0772`–`0775` / `0767`–`0770` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Anchors CSS `@media (scripting)` (`enabled`) and `@media (overflow-block)` (`scroll` on interactive screen profiles) consistently across `200×100` letterboxed viewports and enforces deterministic Canvas 2D `imageSmoothingQuality` (`low`/`medium`/`high`) resampling kernels independent of backing-store scale or GPU driver interpolation. | `canvas`, `keyboard_css`, `screen` | `0761`, `0764` / `0756`, `0759` |
| **Tor Browser — First-Party Isolation (FPI)** | Partitions `SharedWorker` script fetch/bytecode caches, `BroadcastChannel` storage keys (`VerifyBroadcastScope` / `#25`), and `CacheStorage` opaque response padding sizes strictly under `(profile_id, top_level_site, frame_origin)` with zero cross-site reuse or storage-quota side channels. | `storage`, `tls` | `0768`–`0770` / `0763`–`0765` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Anchors CSS `font-stretch` (`50%`–`200%` / `ultra-condensed`–`ultra-expanded`) and `font-optical-sizing` (`auto` / `none`) resolution strictly to the bundled OS font registry (`VerifyBundledOsFontRegistry`) so host system condensed/optical-size faces cannot leak OS build or installed font packs. | `fonts` | `0763` / `0758` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / Wire Coherence** | Clamps WebGPU `maxBindGroupsPlusVertexBuffers` onto canonical real-device tiers (`24`, `32`) via `prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers` (`#55`), clamps WebGL2 `MAX_VERTEX_UNIFORM_BLOCKS` (`0x8A2B`) onto canonical GPU tiers (`12`, `14`, `16`), anchors QUIC `initial_max_stream_data_bidi_local` (`0x05`) and TLS `supported_versions` (`0x002b`) RFC 8701 GREASE wire behavior per engine, and enforces IEEE-754 deterministic `StereoPannerNode` equal-power gain curves. | `webgpu`, `webgl2`, `tls`, `audio`, `math` | `0762`, `0765`–`0767`, `0771` / `0757`, `0760`–`0762`, `0766` |

---

## 4. Canvas `imageSmoothingQuality`, WebGPU `maxBindGroupsPlusVertexBuffers`, Bundled Fonts `font-stretch`/`font-optical-sizing`, CSS `@media (scripting)`/`(overflow-block)` & WebGL2 `MAX_VERTEX_UNIFORM_BLOCKS` (`0761`–`0765` / `0756`–`0760`)

### Threat Model
1. **Canvas `imageSmoothingQuality` Resampling Kernel Divergence (`0761` / `0756`):** Drawing scaled bitmaps with `ctx.imageSmoothingEnabled = true` and cycling `ctx.imageSmoothingQuality` across `"low"`, `"medium"`, and `"high"` invokes backend-specific resampling filters (Skia `SkSamplingOptions` bilinear vs. Mitchell-Netravali cubic `B=1/3, C=1/3` GPU/CPU paths vs. Moz2D `SamplingFilter::GOOD` / `LINEAR` / Lanczos software/D2D1 paths). Differences in filter-kernel support radius, SIMD FMA rounding, and premultiplied-alpha clamping yield distinct per-driver pixel hashes even on simple synthetic patterns.
2. **WebGPU `maxBindGroupsPlusVertexBuffers` Hardware-Limit Stratification (`0762` / `0757`):** `GPUAdapter.limits.maxBindGroupsPlusVertexBuffers` exposes driver-specific descriptor-set plus vertex-input slot ceilings (`24` canonical WebGPU spec baseline vs. `32` on modern desktop Metal/D3D12/Vulkan adapters, or exotic non-standard vendor values like `28`, `36`, or `40` on select Vulkan/Mesa drivers). Unclamped reporting contradicts the anchored `WebGpuProfile` preset and isolates host GPU/driver combinations.
3. **Bundled OS Font `font-stretch` & `font-optical-sizing` Host-Font Leaks (`0763` / `0758`):** Querying `font-stretch: condensed` / `expanded` or `font-optical-sizing: auto` triggers OS font-matcher fallback to host-installed condensed faces (e.g., `Arial Narrow`, `Helvetica Neue Condensed`) or variable optical-size axes (`opsz`) whose availability and glyph metrics differ between OS minor versions and user-installed font suites, bypassing basic family-name allowlists.
4. **CSS `@media (scripting)` & `@media (overflow-block)` Capability Fingerprinting (`0764` / `0759`):** Media Queries Level 4/5 features `(scripting: enabled | initial-only | none)` and `(overflow-block: scroll | paged | none)` expose script-blocking extension states, headless print/paged pipelines, and mobile vs. desktop presentation modes. Incoherent or dynamic values contradict the profile's `User-Agent`, viewport geometry, and `200×100` letterboxing class.
5. **WebGL2 `MAX_VERTEX_UNIFORM_BLOCKS` (`0x8A2B`) UBO Tier Fingerprinting (`0765` / `0760`):** Querying `gl.getParameter(gl.MAX_VERTEX_UNIFORM_BLOCKS)` (`0x8A2B`) reveals hardware uniform buffer object (UBO) binding-slot counts (`12` OpenGL ES 3.0 floor on mobile/ANGLE, `14` on D3D11/Intel/AMD desktop paths, `16` on Metal/modern Vulkan, up to `84`+ on raw Linux Mesa/NVIDIA OpenGL). Exposing raw native OpenGL UBO counts immediately breaks parity with the anchored ANGLE/Metal `GpuProfile`.

### Clean-Room C++20 Architecture
Extending `prism::webgpu` (`engine/src_overlay/prism/webgpu/prism_webgpu_adapter.{h,cc}`), `prism::canvas`, `prism::math`, `prism::fonts`, `prism::keyboard_css`, `prism::webgl`, and `prism::webgl2`:
1. **Canvas `imageSmoothingQuality` Determinism (`0761` / `0756`):** Route `imageSmoothingQuality` (`low`, `medium`, `high`) filter selection in `base_rendering_context_2d.cc` and `CanvasRenderingContext2D.cpp` through `prism::canvas` and `prism::math`, mapping `"low"` to canonical IEEE-754 bilinear, `"medium"` to canonical separable triangle/box-mipmapped bilinear, and `"high"` to canonical Mitchell-Netravali (`B = 1/3, C = 1/3`) cubic convolution with FMA contraction disabled and deterministic premultiplied-alpha clamping.
2. **WebGPU `maxBindGroupsPlusVertexBuffers` Clamping (`0762` / `0757`):** Clamp `maxBindGroupsPlusVertexBuffers` inside `gpu_supported_limits.cc` and `SupportedLimits.cpp` via `prism::webgpu::ClampMaxBindGroupsPlusVertexBuffers(raw_limit, tier_max)` (backing C-ABI `#55`), snapping both raw driver limits and tier ceilings onto canonical real-device tiers (`24` baseline WebGPU spec floor, `32` high-tier desktop GPU ceiling: `(value >= 32U) ? 32U : 24U`) and returning `std::min(clamp_to_tier(raw_limit), clamp_to_tier(tier_max))`.
3. **Bundled OS Font `font-stretch` & `font-optical-sizing` Anchor (`0763` / `0758`):** Gate `font-stretch` percentage/keyword matching and `font-optical-sizing` (`auto` / `none`) axis synthesis inside `font_description.cc` and `gfxFontGroup.cpp` through `prism::fonts`, restricting condensed/expanded face resolution and `opsz` activation strictly to faces verified in the bundled OS font registry (`VerifyBundledOsFontRegistry`) and snapping synthetic `font-stretch` percentages to canonical CSS 12.5% steps (`50%`–`200%`).
4. **CSS `@media (scripting)` & `(overflow-block)` Anchor (`0764` / `0759`):** Pin `(scripting)` to `enabled` (when JS execution is active in the profile) and `(overflow-block)` to `scroll` for interactive screen media inside `media_query_evaluator.cc` and `nsMediaFeatures.cpp` via `prism::keyboard_css`, suppressing host print/paged or extension-induced media-query anomalies.
5. **WebGL2 `MAX_VERTEX_UNIFORM_BLOCKS` Tier Anchor (`0765` / `0760`):** Clamp `MAX_VERTEX_UNIFORM_BLOCKS` (`0x8A2B`) inside `webgl2_rendering_context_base.cc` and `ClientWebGLContext.cpp` via `prism::webgl2`, snapping raw driver limits onto canonical real-device tiers (`12`, `14`, `16` within `[12, 16]`; `12` OpenGL ES 3.0 mobile floor, `14` ANGLE D3D11 desktop anchor, `16` Metal/Vulkan desktop ceiling) coherent with the active `GpuProfile` and `MAX_COMBINED_UNIFORM_BLOCKS`.

---

## 5. QUIC `initial_max_stream_data_bidi_local`, TLS `supported_versions` GREASE & FPI `SharedWorker` / `BroadcastChannel` / `CacheStorage` (`0766`–`0770` / `0761`–`0765`)

### Threat Model
1. **QUIC `initial_max_stream_data_bidi_local` (`0x05`) Wire Fingerprinting (`0766` / `0761`):** Under RFC 9000 §18.2, QUIC endpoints advertise `initial_max_stream_data_bidi_local` (transport parameter ID `0x05`) to declare the initial flow-control receive window for locally initiated bidirectional streams. Authentic Chromium M159 QUICHE advertises `6291456` bytes (`6 MiB`), whereas authentic Gecko 159 Neqo advertises `1048576` bytes (`1 MiB`) or profile-anchored window tiers. Emitting non-canonical or unanchored flow-control sizes immediately distinguishes modified QUIC clients from authentic browser builds during the Initial handshake.
2. **TLS `supported_versions` (`0x002b`) GREASE Coherence (`0767` / `0762`):** Under RFC 8701, Chromium M159 BoringSSL injects a single GREASE code point (`0x?a?a`, e.g., `0x2a2a`) at index `0` of the TLS 1.3 ClientHello `supported_versions` (`0x002b`) extension followed by `0x0304, 0x0303` (TLS 1.3, TLS 1.2). Authentic Gecko 159 NSS does **not** emit GREASE in `supported_versions`, advertising strictly `0x0304, 0x0303`. Omitting GREASE on Chromium profiles, injecting duplicate GREASE values, or injecting GREASE on Gecko profiles creates an immediate JA4 / ClientHello fingerprint contradiction.
3. **FPI `SharedWorker` Script Cache Cross-Site Leakage (`0768` / `0763`):** `new SharedWorker(scriptURL)` allows same-origin frames embedded across different top-level sites to share a worker instance or reuse a cached worker script fetch/bytecode compilation entry. Without strict First-Party Isolation on both the worker registry key and the worker script cache key, a third-party embed can correlate users across first-party sites via shared worker state or sub-millisecond cached-script startup timing.
4. **FPI `BroadcastChannel` Storage Key Cross-Site Leakage (`0769` / `0764`):** `new BroadcastChannel(name)` dispatches real-time messages across browsing contexts sharing the same origin. If the backing `BroadcastChannelService` / `BroadcastChannelParent` keys channels solely by origin rather than the full FPI storage key `(profile_id, top_level_site, frame_origin)`, an embedded third-party iframe on `site-a.example` can broadcast tokens directly to a sibling iframe on `site-b.example`.
5. **FPI `CacheStorage` Opaque Response Padding Oracle (`0770` / `0765`):** Storing cross-origin `no-cors` opaque responses in `caches.open(...)` applies randomized byte padding so `navigator.storage.estimate().usage` cannot leak exact cross-origin resource sizes. However, if padding seeds are global rather than FPI-partitioned or if padding magnitudes exceed/contradict the quantized `256 MB` quota tier (`#48`), repeated cache insertions can correlate profiles or leak cross-site resource presence.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota` (`engine/src_overlay/prism/storage/prism_storage_quota.{h,cc}`):
1. **QUIC `initial_max_stream_data_bidi_local` (`0x05`) Wire Anchor (`0766` / `0761`):** Anchor `initial_max_stream_data_bidi_local` inside `QuicConfig` (`quic_config.cc`) and `Http3Session` (`Http3Session.cpp`) via `prism::tls`, enforcing canonical engine-faithful initial stream flow-control windows (`6291456` B on Chromium M159 QUICHE, `1048576` B on Gecko 159 Neqo, bounded strictly within `[262144, 16777216]` B and coherent with `#44` `prism_quic_validate_transport_params_order`).
2. **TLS `supported_versions` (`0x002b`) GREASE Anchor (`0767` / `0762`):** Enforce engine-faithful RFC 8701 `supported_versions` (`0x002b`) emission inside `ssl_client_socket_impl.cc` and `nsNSSIOLayer.cpp` via `prism::tls`: Chromium M159 BoringSSL emits exactly one valid RFC 8701 GREASE value (`(v & 0x0f0f) == 0x0a0a && (v >> 8) == (v & 0xff)`) followed by `0x0304, 0x0303`; Gecko 159 NSS emits strictly `0x0304, 0x0303` with zero GREASE values.
3. **FPI `SharedWorker` Script Cache, `BroadcastChannel` Storage Key & `CacheStorage` Opaque Padding (`0768`–`0770` / `0763`–`0765`):** Bind every `SharedWorker` script cache and instance key (`shared_worker_service_impl.cc` / `RemoteWorkerController.cpp`), `BroadcastChannel` broker key (`broadcast_channel_service.cc` / `BroadcastChannelParent.cpp`, verified via `#25` `prism_storage_verify_broadcast_scope`), and `CacheStorage` opaque response padding PRNG seed (`cache_storage_cache.cc` / `CacheStorageParent.cpp`, deterministic per-partition `[0, 14 MiB]` padding coherent with `#48` `prism_storage_quantize_quota_mb`) strictly to the FPI partition key:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$

| Wire / FPI Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **QUIC `initial_max_stream_data_bidi_local` (`0x05`)** | `6291456` B (`6 MiB`, QUICHE canonical) | `1048576` B (`1 MiB`, Neqo canonical) | Validated via `prism::tls` & `#44` |
| **TLS `supported_versions` (`0x002b`) GREASE** | `[GREASE, 0x0304, 0x0303]` (RFC 8701) | `[0x0304, 0x0303]` (no GREASE, NSS) | Verified via `prism::tls` JA4 validator |
| **FPI `SharedWorker` & `BroadcastChannel` Key** | Strict `(profile, top_site, origin)` key | Strict `(profile, top_site, origin)` key | Verified via `prism::storage_quota` & `#25` |
| **FPI `CacheStorage` Opaque Response Padding** | FPI-seeded opaque padding (`<= 14 MiB`) | FPI-seeded opaque padding (`<= 14 MiB`) | Coherent with `#48` `256 MB` quota grid |

---

## 6. WebAudio `StereoPannerNode`, WebRTC ICE Pair RTT/Jitter, Wasm `WebAssembly.Table` Max Growth, `Intl.PluralRules` & `PerformancePaintTiming` Subframe Commit (`0771`–`0775` / `0766`–`0770`)

### Threat Model
1. **WebAudio `StereoPannerNode` Equal-Power Trigonometric Drift (`0771` / `0766`):** `StereoPannerNode` computes equal-power stereo panning gains $g_L = \cos(x \cdot \frac{\pi}{2})$ and $g_R = \sin(x \cdot \frac{\pi}{2})$ for normalized pan position $x \in [0, 1]$ across 128-sample render quanta. Host `libm` `sinf`/`cosf` ULP differences, AVX2/NEON FMA contraction, and denormal flush behavior across x86-64/ARM64 CPUs produce repeatable `OfflineAudioContext` fingerprint hashes when panning synthetic oscillators.
2. **WebRTC ICE Candidate-Pair RTT & Jitter Timing Side Channel (`0772` / `0767`):** `RTCPeerConnection.getStats()` exposes `RTCIceCandidatePairStats` (`currentRoundTripTime`, `totalRoundTripTime`) and inbound RTP / ICE pair jitter metrics at sub-millisecond resolution. High-precision jitter and RTT deltas reveal host NIC interrupt coalescing intervals, Wi-Fi vs. wired physical media characteristics, OS audio/network timer granularity, and virtualized tunnel latency signatures.
3. **Wasm `WebAssembly.Table` Max Growth Probing (`0773` / `0768`):** Constructing `new WebAssembly.Table({ element: "anyfunc", initial: 1, maximum: N })` or invoking `table.grow(delta)` probes engine-specific indirect-call table ceilings (e.g., `10000000` in V8 vs. `1000000` or virtual-memory-backed limits on 32-bit vs. 64-bit builds and low-RAM devices). Probing the exact failure boundary where `RangeError` throws leaks host address-space geometry and available RAM.
4. **`Intl.PluralRules` ICU/CLDR Rule Divergence (`0774` / `0769`):** `new Intl.PluralRules(locale, { type: "cardinal" | "ordinal" }).select(n)` and `resolvedOptions()` delegate to ICU/CLDR plural-rule tables. Host-linked ICU versions diverge on CLDR plural-category updates (e.g., `few`/`many` boundaries in Slavic/Arabic locales, compact-notation `selectRange` edge cases, and `pluralCategories` ordering), fingerprinting host OS ICU builds.
5. **`PerformancePaintTiming` Subframe Commit Timing Oracle (`0775` / `0770`):** `PerformanceObserver({ type: "paint" })` emits `first-paint` and `first-contentful-paint` `PerformancePaintTiming` entries across top-level documents and embedded subframes. Uncoarsened subframe paint-commit timestamps expose exact GPU rasterization throughput, compositor vsync phase (`120 Hz` / `144 Hz` / `240 Hz`), and cross-origin subframe layout timing.

### Clean-Room C++20 Architecture
Extending `prism::webrtc` (`engine/src_overlay/prism/webrtc/prism_webrtc_sdp.{h,cc}`), `prism::audio`, `prism::math`, `prism::webrtc_codec`, `prism::wasm_simd`, `prism::intl`, and `prism::timing`:
1. **WebAudio `StereoPannerNode` Determinism (`0771` / `0766`):** Route equal-power panner gain evaluation inside `stereo_panner.cc` and `StereoPannerNode.cpp` through `prism::audio` and `prism::math` using strict IEEE-754 `float32` polynomial `sin`/`cos` approximations with FMA contraction disabled and canonical subnormal flushing (`|x| < 1e-30f -> 0.0f`), guaranteeing bit-identical stereo channel gains across x86-64 and ARM64 hosts.
2. **WebRTC ICE Pair RTT & Jitter Coarsening (`0772` / `0767`):** Coarsen `RTCIceCandidatePairStats` RTT inside `rtc_stats_collector.cc` and `RTCStatsReport.cpp` onto `5.0 ms` steps (`#41` `prism_webrtc_coarsen_ice_rtt_ms`) and coarsen ICE pair jitter onto deterministic `2.0 ms` buckets (`[0.0, 10000.0] ms` bounds) via `prism::webrtc::CoarsenIcePairJitterMs` (backing C-ABI `#56`), eliminating sub-millisecond NIC/scheduler jitter leakage while preserving WebRTC diagnostics.
3. **Wasm `WebAssembly.Table` Max Growth Clamp (`0773` / `0768`):** Enforce a deterministic `WebAssembly.Table` maximum element ceiling (`<= 1000000` elements) inside `v8/src/wasm/wasm-objects.cc` and `js/src/wasm/WasmTableObject.cpp` via `prism::wasm_simd`, trapping uniformly across 64-bit desktop and mobile profiles before host virtual-memory or RAM-dependent bounds become observable.
4. **`Intl.PluralRules` ICU/CLDR Locale Anchor (`0774` / `0769`):** Pin `Intl.PluralRules` cardinal/ordinal `select()`/`selectRange()` rules and `resolvedOptions()` inside `v8/src/objects/js-plural-rules.cc` and `js/src/builtin/intl/PluralRules.cpp` strictly to the bundled Prism ICU data package and anchored profile locale via `prism::intl`.
5. **`PerformancePaintTiming` Subframe Commit Coarsening (`0775` / `0770`):** Gate `first-paint` and `first-contentful-paint` subframe commit timestamps inside `paint_timing.cc` and `PerformancePaintTiming.cpp` through `prism::timing::CoarsenSubframeCommitMs`, snapping paint commit timestamps onto deterministic `16.67 ms` (`60 Hz`) RFP compositor boundaries (`[0.0, 86400000.0] ms` bounds).

---

## 7. C++20 Overlay Enhancements & `56`-Symbol C-ABI Milestone (`libprism_engine.so`)

### Wave 30 C++20 Overlay Enhancements (`engine/src_overlay/prism/`)
1. **`webgpu/prism_webgpu_adapter` (`engine/src_overlay/prism/webgpu/prism_webgpu_adapter.{h,cc}`):** Builds on `SynthesizeWebGpuProfile()`, `VerifyWebGpuWebGlParity()`, `QuantizeWebGpuTimestampNs()`, `ClampAdapterFeatureTierMask()`, and `ClampStorageBufferOffsetAlignment()` to add `prism::webgpu::ClampMaxBindGroupsPlusVertexBuffers(std::uint32_t raw_limit, std::uint32_t tier_max) noexcept` (backing C-ABI `#55`, `prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers`), mapping both `raw_limit` and `tier_max` onto canonical real-device WebGPU tiers (`24` WebGPU spec baseline floor, `32` high-tier desktop GPU ceiling: `(value >= 32U) ? 32U : 24U`) and returning `std::min(clamp_to_tier(raw_limit), clamp_to_tier(tier_max))` so adapters never advertise exotic vendor limits or exceed their anchored `WebGpuProfile` tier.
2. **`webrtc/prism_webrtc_sdp` (`engine/src_overlay/prism/webrtc/prism_webrtc_sdp.{h,cc}`):** Builds on `RewriteSdp()`, `RewriteCandidateLine()`, `IsIceCandidatePrivateLanIp()`, `ShouldStripMdnsLocalHost()`, and `CoarsenEncodedFrameTimestampUs()` to add `prism::webrtc_sdp::CoarsenIcePairJitterMs(double raw_ms) noexcept` — re-exported as `prism::webrtc::CoarsenIcePairJitterMs(double raw_ms) noexcept` (backing C-ABI `#56`, `prism_webrtc_coarsen_ice_pair_jitter_ms`) — which returns `0.0` for non-finite (`NaN`/`±Inf`) or `<= 0.0` inputs, clamps positive values to `[0.0, 10000.0] ms`, and floors onto deterministic `2.0 ms` buckets (`std::floor(clamped / 2.0) * 2.0`, normalizing `-0.0` to `+0.0`).

### Complete `56`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

`engine/ffi/libprism_engine.so` advances to the **`56`-symbol C-ABI milestone** via a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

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
| 44 | `prism_quic_validate_transport_params_order(params_csv)` | Implemented | `prism_tls_ja4_profile` — validates canonical QUIC RFC 9000 transport parameter ID wire ordering (including `max_idle_timeout` `0x01`, `max_udp_payload_size` `0x03`, `initial_max_data` `0x04`, `initial_max_stream_data_bidi_local` `0x05`, `ack_delay_exponent` `0x0a`, and `max_ack_delay` `0x0b`) for Chromium M159 QUICHE and Gecko 159 Neqo with zero duplicates |
| 45 | `prism_canvas_clamp_text_metrics_px(raw_px, out_px)` | Implemented | `prism_canvas_farbler` — clamps and quantizes Canvas 2D `TextMetrics` (`actualBoundingBox*`, `fontBoundingBox*`) values onto deterministic `0.25 px` steps within `[-100000.0, 100000.0] px` |
| 46 | `prism_http3_validate_qpack_table_cap(raw_cap, out_cap)` | Implemented | `prism_tls_ja4_profile` — validates and clamps HTTP/3 RFC 9204 `SETTINGS_QPACK_MAX_TABLE_CAPACITY` (`0x01`) against canonical browser anchors (`65536` B for Chromium M159 QUICHE / Gecko 159 Neqo) |
| 47 | `prism_webgl2_clamp_uniform_vectors(raw_limit, tier_max, out_limit)` | Implemented | `prism_webgl2_shader_precision` — clamps WebGL2 `MAX_VERTEX_UNIFORM_VECTORS` / `MAX_FRAGMENT_UNIFORM_VECTORS` onto canonical real-device power-of-two tiers (`256`, `512`, `1024`, `2048`, `4096`) within `[256, 4096]` |
| 48 | `prism_storage_quantize_quota_mb(raw_mb, out_mb)` | Implemented | `prism_storage_quota` — quantizes reported `navigator.storage.estimate().quota` (in MB) onto deterministic `256 MB` steps within `[256, 1048576] MB` (`256 MB` floor, `1 TB` ceiling) |
| 49 | `prism_webgpu_clamp_workgroup_storage_bytes(raw_bytes, tier_max_bytes, out_bytes)` | Implemented | `prism_webgpu_wgsl_limits` — clamps WebGPU `maxComputeWorkgroupStorageSize` onto canonical real-device tiers (`16384`, `32768`, `49152`, `65536` B) within `[16384, 65536]` B |
| 50 | `prism_ua_clamp_hardware_concurrency(raw_cores, out_cores)` | Implemented | `prism_ua_metadata` — clamps `navigator.hardwareConcurrency` onto canonical real-device logical-core tiers (`2`, `4`, `8`, `16`) within `[2, 16]` cores |
| 51 | `prism_webgpu_clamp_storage_buffer_alignment(raw_alignment, tier_min_alignment, out_alignment)` | Implemented | `prism_webgpu_adapter` — clamps WebGPU `minStorageBufferOffsetAlignment` onto canonical real-device power-of-two tiers (`64`, `128`, `256` B) within `[64, 256]` B |
| 52 | `prism_fonts_clamp_colr_palette_entries(raw_entries, out_entries)` | Implemented | `prism_fonts_metrics` — clamps OpenType `COLRv1` / `CPAL` color-font palette entry counts onto deterministic `[1, 256]` bounds (`1` floor, `256` ceiling) |
| 53 | `prism_webgl2_clamp_max_color_attachments(raw_attachments, out_attachments)` | Wave 29 Baseline | `prism_webgl2_shader_precision` — clamps WebGL2 `MAX_COLOR_ATTACHMENTS` (`0x8CDF`) / `MAX_DRAW_BUFFERS` (`0x8824`) onto canonical real-device power-of-two tiers (`4`, `8`, `16`) within `[4, 16]` |
| 54 | `prism_quic_clamp_ack_delay_exponent(raw_exponent, out_exponent)` | Wave 29 Baseline | `prism_tls_ja4_profile` — clamps QUIC RFC 9000 `ack_delay_exponent` (`0x0a`) transport parameter onto valid RFC 9000 `[0, 20]` wire bounds (`3` canonical Chromium M159 QUICHE / Gecko 159 Neqo anchor) |
| **55** | **`prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(raw_limit, tier_max, out_limit)`** | **Wave 30 Additive** | **`prism_webgpu_adapter` — clamps WebGPU `maxBindGroupsPlusVertexBuffers` onto canonical real-device tiers (`24`, `32`) via `std::min(clamp_to_tier(raw_limit), clamp_to_tier(tier_max))`** |
| **56** | **`prism_webrtc_coarsen_ice_pair_jitter_ms(raw_ms, out_ms)`** | **Wave 30 Additive (`56` Milestone)** | **`prism_webrtc_sdp` — coarsens WebRTC `RTCIceCandidatePairStats` jitter timing onto deterministic `2.0 ms` buckets within `[0.0, 10000.0] ms` (`0.0` floor for non-positive/non-finite inputs)** |

### Wave 30 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #55: Clamps a raw WebGPU maxBindGroupsPlusVertexBuffers limit
 * against the anchored GPU profile tier_max onto canonical real-device
 * tiers (24 baseline WebGPU spec floor, 32 high-tier desktop ceiling)
 * via std::min(clamp_to_tier(raw_limit), clamp_to_tier(tier_max)) and
 * writes the anchored value into *out_limit.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_limit is NULL. */
PRISM_CABI_EXPORT int32_t prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(
    uint32_t raw_limit,
    uint32_t tier_max,
    uint32_t* out_limit);

/* Symbol #56 (56-Symbol C-ABI Milestone): Coarsens a raw WebRTC
 * RTCIceCandidatePairStats jitter value (in milliseconds) onto
 * deterministic 2.0 ms buckets clamped to [0.0, 10000.0] ms (returning
 * 0.0 for <= 0.0 inputs) and writes the coarsened value into *out_ms.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_ms is NULL or raw_ms is non-finite (NaN / Inf). */
PRISM_CABI_EXPORT int32_t prism_webrtc_coarsen_ice_pair_jitter_ms(
    double raw_ms,
    double* out_ms);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive (`56`-Symbol Milestone):** Symbols `#1`–`#54` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#55`–`#56` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`56` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 30 patch (`0761`–`0775` Chromium, `0756`–`0770` Gecko), overlay enhancement (`webgpu/prism_webgpu_adapter`, `webrtc/prism_webrtc_sdp`), and C-ABI symbol addition (`#55`–`#56`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,545/1,545`** patches (**`775` Chromium M159** `0001`–`0775` + **`770` Gecko 159** `0001`–`0770`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `56`-Symbol C-ABI Milestone Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies **`56`** exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/NaN/Inf/boundary C-ABI tests for `prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers` and `prism_webrtc_coarsen_ice_pair_jitter_ms`.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
