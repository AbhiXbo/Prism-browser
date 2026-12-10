<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Team 1 Wave 31 Deep Research & Clean-Room Architecture (`1,575/1,575` Dual-Engine Milestone & `58` C-ABI Symbols)

> **Date:** `2026-12-09`  
> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,575/1,575` Dual-Engine Clean-Room Patch Series** (**`790` Chromium M159** `0001`–`0790` + **`785` Gecko 159** `0001`–`0785`), **`35` ISO C++20 Overlay Modules**, and the **`58`-Symbol Native C-ABI Milestone (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Clean-room technical specification for **Team 1 Wave 31**, advancing Prism Browser from the Wave 30 `1,545/1,545` baseline by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **Canvas `textRendering` `geometricPrecision` determinism**, **WebGPU sampler `maxAnisotropy` clamping**, **bundled OS font `font-optical-sizing` anchor**, **CSS `@media (forced-colors)` anchor**, **WebGL2 `getShaderPrecisionFormat` normalization**, **TLS 1.3 `KeyUpdate` cadence clamping**, **QUIC spin-bit zeroing**, **FPI `ServiceWorkerRegistration` scope partitioning**, **FPI IndexedDB storage bucket quota padding**, **HTTP/3 GREASE frame cadence coherence**, **WebAudio `DynamicsCompressorNode` knee determinism**, **WebRTC `RTCDtlsTransport` state-change timing coarsening**, **Wasm Memory64 page cap**, **`Intl.Segmenter` granularity anchor**, and **`PerformanceElementTiming` subframe `renderTime` coarsening**, paired with C++20 overlay additions (`prism::webgpu::ClampSamplerMaxAnisotropy`, `prism::tls::ClampKeyUpdateRecordCadence`) and the additive **`56 → 58` C-ABI milestone expansion** (`prism_webgpu_clamp_sampler_max_anisotropy`, `prism_tls_clamp_key_update_record_cadence`).

---

## 1. Milestone Baseline & Wave 31 Delta (`1,575/1,575` Dual-Engine Patches & `58` C-ABI Milestone)

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Wave 30 Baseline (`1,545/1,545` Milestone) | Wave 31 Target (`1,575/1,575` & `58` C-ABI Milestone) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `775` patches (`0001`–`0775`) | **`790` patches (`0001`–`0790`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `770` patches (`0001`–`0770`) | **`785` patches (`0001`–`0785`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,545` clean-room patches | **`1,575` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`webgpu`, `tls` Wave 31 additions) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `56` symbols (`prism_cabi.{h,cc}`) | **`58` symbols (`+2` additive exports — `58` C-ABI Milestone)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0790`) and Gecko (`0001`–`0785`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, reaching **`1,575/1,575`** verified clean-room patches and **`58` exported C-ABI symbols** in Wave 31.

---

## 2. Dual-Engine `1,575/1,575` Patch Series Blueprint (`0776`–`0790` Chromium / `0771`–`0785` Gecko)

Wave 31 introduces zero duplicate surfaces against the Wave 30 `1,545` patch series, closing remaining Canvas 2D `textRendering = "geometricPrecision"` subpixel glyph-hinting divergence, WebGPU `GPUSamplerDescriptor.maxAnisotropy` hardware-filter clamping leaks, bundled OS font `font-optical-sizing` `opsz` axis fallback leaks, CSS `@media (forced-colors)` host high-contrast theme probes, WebGL2 `getShaderPrecisionFormat` (`LOW_FLOAT`/`MEDIUM_FLOAT`/`HIGH_FLOAT`/`LOW_INT`/`MEDIUM_INT`/`HIGH_INT`) driver precision divergence, TLS 1.3 RFC 8446 `KeyUpdate` post-handshake rekey cadence fingerprinting, QUIC RFC 9000 latency spin-bit passive RTT observation, FPI `ServiceWorkerRegistration` scope cross-site correlation, FPI IndexedDB storage bucket quota padding side channels, HTTP/3 RFC 9114 GREASE frame cadence wire anomalies, WebAudio `DynamicsCompressorNode` soft-knee curve floating-point drift, WebRTC `RTCDtlsTransport` state-change timing side channels, Wasm Memory64 (`i64` linear memory) maximum page-count probing, ICU `Intl.Segmenter` grapheme/word/sentence granularity divergence, and `PerformanceElementTiming` subframe `renderTime` compositor timing oracles.

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **Canvas: `textRendering` `geometricPrecision`** | `0776-blink-canvas-text-rendering-geometric-precision.patch` | `0771-dom-canvas-text-rendering-geometric-precision.patch` | `third_party/blink/renderer/modules/canvas/canvas2d/base_rendering_context_2d.cc` / `dom/canvas/CanvasRenderingContext2D.cpp` | `canvas`, `fonts`, `math`, `profile_loader` |
| **WebGPU: Sampler `maxAnisotropy`** | `0777-blink-webgpu-sampler-max-anisotropy-clamp.patch` | `0772-dom-webgpu-sampler-max-anisotropy-clamp.patch` | `third_party/blink/renderer/modules/webgpu/gpu_sampler.cc` / `dom/webgpu/Sampler.cpp` | `webgpu`, `webgpu_wgsl`, `profile_loader` |
| **Fonts: Bundled `font-optical-sizing`** | `0778-blink-fonts-optical-sizing-bundled-os-anchor.patch` | `0773-gfx-fonts-optical-sizing-bundled-os-anchor.patch` | `third_party/blink/renderer/platform/fonts/font_description.cc` / `gfx/thebes/gfxFontEntry.cpp` | `fonts`, `profile_loader` |
| **CSS: `@media (forced-colors)`** | `0779-blink-css-media-forced-colors-anchor.patch` | `0774-layout-css-media-forced-colors-anchor.patch` | `third_party/blink/renderer/core/css/media_query_evaluator.cc` / `layout/style/nsMediaFeatures.cpp` | `keyboard_css`, `screen`, `profile_loader` |
| **WebGL2: `getShaderPrecisionFormat`** | `0780-blink-webgl2-shader-precision-format-normalize.patch` | `0775-dom-webgl2-shader-precision-format-normalize.patch` | `third_party/blink/renderer/modules/webgl/webgl_rendering_context_base.cc` / `dom/canvas/ClientWebGLContext.cpp` | `webgl`, `webgl2`, `profile_loader` |
| **TLS 1.3: `KeyUpdate` Cadence** | `0781-net-tls13-key-update-cadence-clamp.patch` | `0776-security-tls13-key-update-cadence-clamp.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **QUIC: Spin-Bit Zeroing** | `0782-net-quic-spin-bit-zeroing.patch` | `0777-netwerk-quic-spin-bit-zeroing.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_connection.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **FPI: `ServiceWorkerRegistration` Scope** | `0783-blink-fpi-service-worker-registration-scope-partition.patch` | `0778-dom-fpi-service-worker-registration-scope-partition.patch` | `content/browser/service_worker/service_worker_registry.cc` / `dom/serviceworkers/ServiceWorkerManager.cpp` | `storage`, `tls`, `profile_loader` |
| **FPI: IndexedDB Bucket Quota Padding** | `0784-blink-fpi-indexeddb-bucket-quota-padding.patch` | `0779-dom-fpi-indexeddb-bucket-quota-padding.patch` | `content/browser/indexed_db/indexed_db_bucket_context.cc` / `dom/indexedDB/ActorsParent.cpp` | `storage`, `profile_loader` |
| **HTTP/3: GREASE Frame Cadence** | `0785-net-http3-grease-frame-cadence-coherence.patch` | `0780-netwerk-http3-grease-frame-cadence-coherence.patch` | `net/third_party/quiche/src/quiche/quic/core/http/quic_spdy_session.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **WebAudio: `DynamicsCompressorNode` Knee** | `0786-blink-webaudio-dynamics-compressor-knee-deterministic.patch` | `0781-dom-webaudio-dynamics-compressor-knee-deterministic.patch` | `third_party/blink/renderer/platform/audio/dynamics_compressor_kernel.cc` / `dom/media/webaudio/blink/DynamicsCompressorKernel.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: `RTCDtlsTransport` Timing** | `0787-blink-webrtc-dtls-transport-state-timing-coarsen.patch` | `0782-dom-webrtc-dtls-transport-state-timing-coarsen.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_dtls_transport.cc` / `dom/media/webrtc/jsapi/RTCDtlsTransport.cpp` | `webrtc`, `webrtc_codec`, `timing`, `profile_loader` |
| **Wasm: Memory64 Page Cap** | `0788-v8-wasm-memory64-page-cap.patch` | `0783-js-wasm-memory64-page-cap.patch` | `v8/src/wasm/wasm-objects.cc` / `js/src/wasm/WasmMemoryObject.cpp` | `wasm_simd`, `profile_loader` |
| **Intl: `Intl.Segmenter` Granularity** | `0789-v8-intl-segmenter-granularity-anchor.patch` | `0784-js-intl-segmenter-granularity-anchor.patch` | `v8/src/objects/js-segmenter.cc` / `js/src/builtin/intl/Segmenter.cpp` | `intl`, `profile_loader` |
| **Timing: `PerformanceElementTiming` Subframe** | `0790-blink-timing-element-subframe-render-time-coarsen.patch` | `0785-dom-timing-element-subframe-render-time-coarsen.patch` | `third_party/blink/renderer/core/paint/timing/image_element_timing.cc` / `dom/performance/PerformanceElementTiming.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 31 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 31 Native Enforcement Mechanism | Backing Overlay Modules | Wave 31 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Coarsens `PerformanceElementTiming` subframe `renderTime` onto `16.67 ms` (`60 Hz`) RFP compositor boundaries, coarsens WebRTC `RTCDtlsTransport` state-change transition timestamps onto `5.0 ms` buckets, caps Wasm Memory64 (`i64`) maximum linear-memory pages to profile-anchored RAM ceilings, pins `Intl.Segmenter` (`grapheme`/`word`/`sentence`) segmentation strictly to the bundled ICU/CLDR revision, and zeroes the QUIC latency spin bit (`0`) on every short-header packet to block passive on-path RTT measurement. | `timing`, `webrtc`, `webrtc_codec`, `wasm_simd`, `intl`, `tls` | `0782`, `0787`–`0790` / `0777`, `0782`–`0785` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Anchors CSS `@media (forced-colors)` to `none` across `200×100` letterboxed interactive screen profiles so host OS high-contrast accessibility themes cannot partition the anonymity set, and normalizes Canvas 2D `textRendering = "geometricPrecision"` subpixel glyph positioning independent of backing-store DPR or OS hinting engines. | `canvas`, `keyboard_css`, `screen` | `0776`, `0779` / `0771`, `0774` |
| **Tor Browser — First-Party Isolation (FPI)** | Partitions `ServiceWorkerRegistration` scopes, script update registries, and client-match sets strictly under `(profile_id, top_level_site, frame_origin)` and seeds IndexedDB storage bucket quota padding deterministically per FPI partition key coherent with the quantized `256 MB` quota grid (`#48`). | `storage`, `tls` | `0783`–`0784` / `0778`–`0779` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Constrains CSS `font-optical-sizing` (`auto` / `none`) `opsz` variable-axis resolution strictly to faces verified in the bundled OS font registry (`VerifyBundledOsFontRegistry`), blocking host-installed optical-size faces and OS-build-specific glyph width/kern leakage. | `fonts` | `0778` / `0773` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / Wire Coherence** | Clamps WebGPU `GPUSamplerDescriptor.maxAnisotropy` onto canonical power-of-two tiers (`1`, `2`, `4`, `8`, `16`) via `prism_webgpu_clamp_sampler_max_anisotropy` (`#57`), normalizes WebGL2 `getShaderPrecisionFormat` (`rangeMin`, `rangeMax`, `precision`) per `GpuProfile`, clamps TLS 1.3 `KeyUpdate` record cadence via `prism_tls_clamp_key_update_record_cadence` (`#58`), enforces engine-faithful HTTP/3 GREASE frame cadence (`0x1f * N + 0x21`), and enforces IEEE-754 deterministic `DynamicsCompressorNode` soft-knee gain curves. | `webgpu`, `webgl2`, `tls`, `audio`, `math` | `0777`, `0780`–`0781`, `0785`–`0786` / `0772`, `0775`–`0776`, `0780`–`0781` |

---

## 4. Graphics, WebGPU, Fonts, CSS & WebGL2 (`0776`–`0780` / `0771`–`0775`)

### Threat Model
1. **Canvas `textRendering` `geometricPrecision` Glyph-Hinting Divergence (`0776` / `0771`):** Setting `ctx.textRendering = "geometricPrecision"` instructs the 2D canvas backend to disable pixel-grid hinting and emit unhinted subpixel glyph outlines. However, FreeType (`FT_LOAD_NO_HINTING` vs. auto-hinter), DirectWrite (`DWRITE_MEASURING_MODE_GDI_NATURAL` vs. `NATURAL`), and CoreText apply distinct subpixel positioning, kerning rounding, and Skia/Moz2D LCD/grayscale coverage masks, yielding repeatable per-OS and per-GPU pixel hashes on synthetic text strings.
2. **WebGPU Sampler `maxAnisotropy` Hardware-Filter Clamping Leaks (`0777` / `0772`):** Creating a `GPUSampler` with `maxAnisotropy` values such as `3`, `6`, `12`, or `16` and sampling oblique mipmapped textures exposes driver-specific anisotropic filter-tap ceilings (`1`, `4`, `8`, or `16` across mobile TBDR GPUs, software SwiftShader/WARP, and desktop D3D12/Metal/Vulkan adapters). Raw non-power-of-two or unanchored hardware caps produce distinct oblique texture-readback hashes that contradict the profile's `WebGpuProfile`.
3. **Bundled OS Font `font-optical-sizing` Host-Font Leakage (`0778` / `0773`):** Enabling `font-optical-sizing: auto` activates the OpenType `opsz` variation axis across point sizes (`8 px` vs. `48 px`). When host-installed variable fonts or OS-update-specific optical-size system faces (e.g., `SF Pro Optical`, `Segoe UI Variable Optical`, `Roboto Flex`) are consulted outside the bundled OS font registry, subtle glyph advance-width deltas fingerprint the exact host OS minor release and installed font packages.
4. **CSS `@media (forced-colors)` Host Theme Fingerprinting (`0779` / `0774`):** Media Queries Level 5 `(forced-colors: active | none)` exposes Windows High Contrast Mode and Linux/macOS accessibility forced-color palettes, along with `ForcedColorAdjust` computed system color overrides (`Canvas`, `CanvasText`, `LinkText`), enabling high-entropy passive partitioning of users with accessibility themes enabled.
5. **WebGL2 `getShaderPrecisionFormat` Driver Precision Fingerprinting (`0780` / `0775`):** Calling `gl.getShaderPrecisionFormat(shaderType, precisionType)` across `VERTEX_SHADER` / `FRAGMENT_SHADER` and `LOW_FLOAT`, `MEDIUM_FLOAT`, `HIGH_FLOAT`, `LOW_INT`, `MEDIUM_INT`, `HIGH_INT` exposes mobile vs. desktop GPU precision tables (e.g., `MEDIUM_FLOAT` reporting `rangeMin = 15, rangeMax = 15, precision = 10` on FP16 ARM Mali/Adreno vs. `127, 127, 23` on ANGLE D3D11/Metal/desktop OpenGL, and `HIGH_INT` reporting `31, 30, 0` vs. `24, 24, 0`).

### Clean-Room C++20 Architecture
Extending `prism::webgpu` (`engine/src_overlay/prism/webgpu/prism_webgpu_adapter.{h,cc}`), `prism::canvas`, `prism::math`, `prism::fonts`, `prism::keyboard_css`, `prism::webgl`, and `prism::webgl2`:
1. **Canvas `textRendering` `geometricPrecision` Determinism (`0776` / `0771`):** Intercept `textRendering == "geometricPrecision"` in `base_rendering_context_2d.cc` and `CanvasRenderingContext2D.cpp` via `prism::canvas` and `prism::fonts`, enforcing unhinted bundled-font outline rasterization with grayscale coverage, canonical `0.25 px` subpixel advance quantization (coherent with `#45` `prism_canvas_clamp_text_metrics_px`), and disabled FMA contraction.
2. **WebGPU Sampler `maxAnisotropy` Clamping (`0777` / `0772`):** Clamp `GPUSamplerDescriptor.maxAnisotropy` inside `gpu_sampler.cc` and `Sampler.cpp` via `prism::webgpu::ClampSamplerMaxAnisotropy(raw_anisotropy, tier_max)` (backing C-ABI `#57`), snapping both `raw_anisotropy` and `tier_max` down to canonical power-of-two real-device WebGPU tiers (`1`, `2`, `4`, `8`, `16` within `[1, 16]`) and returning `std::min(clamp_to_tier(raw_anisotropy), clamp_to_tier(tier_max))`.
3. **Bundled OS Font `font-optical-sizing` Anchor (`0778` / `0773`):** Gate `font-optical-sizing: auto` `opsz` axis evaluation inside `font_description.cc` and `gfxFontEntry.cpp` through `prism::fonts`, permitting `opsz` variation strictly on faces verified in the bundled OS font registry (`VerifyBundledOsFontRegistry`) and clamping `opsz` coordinates to discrete canonical integer point-size steps (`[6, 144] pt`) so host OS variable fonts never leak.
4. **CSS `@media (forced-colors)` Anchor (`0779` / `0774`):** Pin `(forced-colors)` evaluation to `none` inside `media_query_evaluator.cc` and `nsMediaFeatures.cpp` via `prism::keyboard_css` under the active `PrismRuntimeProfile`, ensuring uniform computed system colors and zero high-contrast theme leakage across `200×100` letterboxed viewports.
5. **WebGL2 `getShaderPrecisionFormat` Normalization (`0780` / `0775`):** Normalize `getShaderPrecisionFormat()` return triples `(rangeMin, rangeMax, precision)` inside `webgl_rendering_context_base.cc` and `ClientWebGLContext.cpp` via `prism::webgl2` to canonical `GpuProfile`-anchored tables (`127, 127, 23` for `LOW/MEDIUM/HIGH_FLOAT` and `31, 30, 0` for `HIGH_INT` on desktop ANGLE/Metal profiles; `15, 15, 10` for `LOW/MEDIUM_FLOAT` and `127, 127, 23` for `HIGH_FLOAT` on anchored mobile ES 3.0 profiles).

---

## 5. Network, TLS 1.3, QUIC, HTTP/3 & First-Party Isolation (`0781`–`0785` / `0776`–`0780`)

### Threat Model
1. **TLS 1.3 `KeyUpdate` Cadence Fingerprinting (`0781` / `0776`):** Under RFC 8446 §4.6.3 and §5.5, TLS 1.3 endpoints initiate post-handshake `KeyUpdate` messages to rotate traffic keys before AEAD confidentiality limits are reached. Non-standard or aggressively low record thresholds (e.g., rotating every `1,000` records vs. canonical browser AEAD rekey cadences in `[65536, 16777216]` records) create a distinctive long-lived stream signature observable by servers and passive network probes.
2. **QUIC Spin-Bit Passive RTT Observation (`0782` / `0777`):** RFC 9000 §17.4 defines an optional 1-bit latency spin bit in the QUIC short-header first byte (`0x20`) that alternates once per round-trip to allow on-path network observers to measure exact client-server RTT. Leaving the spin bit enabled exposes high-precision network topology, proxy/VPN hop distance, and last-mile jitter to passive observers along the path.
3. **FPI `ServiceWorkerRegistration` Scope Cross-Site Leakage (`0783` / `0778`):** `navigator.serviceWorker.register(scriptURL, { scope })` and `getRegistrations()` persist background fetch interceptors and Push/Sync state. If registration lookup keys rely solely on `(origin, scope)` without binding the top-level first-party site, a third-party iframe embedded on `site-a.example` can observe or hijack service-worker registrations created under `site-b.example`.
4. **FPI IndexedDB Storage Bucket Quota Padding Oracle (`0784` / `0779`):** Writing structured records into IndexedDB buckets updates per-bucket disk usage reported through `navigator.storage.estimate()`. Without FPI-partitioned deterministic bucket quota padding coherent with the `256 MB` quantized quota tier (`#48`), cross-site observers can infer whether a user visited another site or correlate bucket allocation growth patterns across origins.
5. **HTTP/3 GREASE Frame Cadence Wire Fingerprinting (`0785` / `0780`):** Under RFC 9114 §7.2.8, HTTP/3 reserves frame types of the form `0x1f * N + 0x21` (`N >= 0`) to exercise peer extensibility. Authentic Chromium M159 QUICHE emits reserved GREASE frames on a deterministic control-stream/request-stream cadence, whereas authentic Gecko 159 Neqo follows its own distinct GREASE emission policy. Emitting out-of-profile GREASE frame frequencies or invalid frame IDs creates an immediate HTTP/3 wire-level contradiction.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota` (`engine/src_overlay/prism/storage/prism_storage_quota.{h,cc}`):
1. **TLS 1.3 `KeyUpdate` Cadence Clamping (`0781` / `0776`):** Clamp post-handshake TLS 1.3 `KeyUpdate` record thresholds inside `ssl_client_socket_impl.cc` and `nsNSSIOLayer.cpp` via `prism::tls::ClampKeyUpdateRecordCadence(raw_records)` (backing C-ABI `#58`), clamping raw thresholds into `[65536, 16777216]` records (`2^16` floor, `2^24` canonical AEAD rekey ceiling) and aligning onto deterministic `65536`-record (`2^16`) steps so rekey cadence never leaks custom TLS stacks.
2. **QUIC Spin-Bit Zeroing (`0782` / `0777`):** Force the QUIC RFC 9000 short-header latency spin bit (`0x20`) to `0` on every transmitted 1-RTT packet inside `quic_connection.cc` (QUICHE) and `Http3Session.cpp` (Neqo) via `prism::tls`, completely eliminating passive on-path RTT measurement while remaining 100% RFC 9000 §17.4 compliant.
3. **FPI `ServiceWorkerRegistration` Scope & IndexedDB Bucket Quota Padding (`0783`–`0784` / `0778`–`0779`):** Bind every `ServiceWorkerRegistration` lookup/scope key (`service_worker_registry.cc` / `ServiceWorkerManager.cpp`) and every IndexedDB bucket quota padding seed (`indexed_db_bucket_context.cc` / `ActorsParent.cpp`, deterministic per-partition `[0, 16 MiB]` bucket padding coherent with `#48` `prism_storage_quantize_quota_mb`) strictly to the FPI partition key:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$
4. **HTTP/3 GREASE Frame Cadence Coherence (`0785` / `0780`):** Enforce engine-faithful RFC 9114 §7.2.8 GREASE frame types (`type == 0x1f * N + 0x21`) and deterministic per-engine emission cadences inside `quic_spdy_session.cc` (QUICHE) and `Http3Session.cpp` (Neqo) via `prism::tls`, coherent with `#44` QUIC transport parameters and `#46` QPACK table capacity.

| Wire / FPI Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **TLS 1.3 `KeyUpdate` Record Cadence** | Clamped `[65536, 16777216]` (`65536`-record grid) | Clamped `[65536, 16777216]` (`65536`-record grid) | Enforced via `prism::tls` & `#58` |
| **QUIC RFC 9000 Spin Bit (`0x20`)** | Strictly `0` on all 1-RTT short headers | Strictly `0` on all 1-RTT short headers | Enforced via `prism::tls` |
| **FPI `ServiceWorkerRegistration` Scope** | Strict `(profile, top_site, origin, scope)` key | Strict `(profile, top_site, origin, scope)` key | Verified via `prism::storage_quota` |
| **FPI IndexedDB Bucket Quota Padding** | FPI-seeded bucket padding (`<= 16 MiB`) | FPI-seeded bucket padding (`<= 16 MiB`) | Coherent with `#48` `256 MB` quota grid |
| **HTTP/3 GREASE Frame Cadence** | RFC 9114 `0x1f * N + 0x21` QUICHE cadence | RFC 9114 `0x1f * N + 0x21` Neqo cadence | Validated via `prism::tls` & `#46` |

---

## 6. WebAudio, WebRTC, WebAssembly, Intl & Performance Timing (`0786`–`0790` / `0781`–`0785`)

### Threat Model
1. **WebAudio `DynamicsCompressorNode` Knee Floating-Point Drift (`0786` / `0781`):** `DynamicsCompressorNode` is one of the highest-entropy WebAudio fingerprinting primitives because its soft-knee transfer curve evaluates `expf`/`logf`/`powf` envelope-follower equations across 128-sample render quanta. Differences in `libm` transcendental rounding, x86-64 AVX2/FMA vs. ARM64 NEON contraction, and subnormal flushing produce distinct `OfflineAudioContext` sample hashes across CPU microarchitectures.
2. **WebRTC `RTCDtlsTransport` State-Change Timing Side Channel (`0787` / `0782`):** `RTCDtlsTransport.onstatechange` (`new` → `connecting` → `connected` → `closed`) fires with high-resolution DOM event timestamps during the DTLS 1.2/1.3 handshake over ICE. Sub-millisecond intervals between `connecting` and `connected` leak host cryptographic hardware acceleration (AES-NI / ARMv8 Crypto), certificate-verification CPU speed, and physical link RTT.
3. **Wasm Memory64 (`i64`) Maximum Page-Count Probing (`0788` / `0783`):** Constructing `new WebAssembly.Memory({ address: "i64", initial: 1n, maximum: N })` or invoking `memory.grow(delta)` probes engine and host virtual-address-space ceilings (`64 KiB` per page, theoretically up to `2^48` pages, practically capped by OS commit limits, 39-bit vs. 48-bit VA bits, and physical RAM). Binary-searching the exact `RangeError` boundary fingerprints host RAM and kernel VA geometry.
4. **`Intl.Segmenter` Granularity ICU/CLDR Divergence (`0789` / `0784`):** `new Intl.Segmenter(locale, { granularity: "grapheme" | "word" | "sentence" }).segment(input)` relies on Unicode UAX #29 / #14 break-iterator rules and CJK/Thai/Khmer dictionary data packaged inside ICU. Host-linked ICU revisions diverge on emoji ZWJ cluster boundaries, word-like flags (`isWordLike`), and sentence-break abbreviations, exposing host OS ICU builds.
5. **`PerformanceElementTiming` Subframe `renderTime` Timing Oracle (`0790` / `0785`):** `PerformanceObserver({ type: "element" })` reports `renderTime` and `loadTime` for `elementtiming`-annotated images and text blocks across top-level documents and subframes. Uncoarsened subframe `renderTime` values reveal exact compositor vsync phase (`120 Hz` / `144 Hz` / `240 Hz`), GPU texture-upload latency, and cross-origin layout/decode timing.

### Clean-Room C++20 Architecture
Extending `prism::audio`, `prism::math`, `prism::webrtc`, `prism::webrtc_codec`, `prism::wasm_simd`, `prism::intl`, and `prism::timing`:
1. **WebAudio `DynamicsCompressorNode` Knee Determinism (`0786` / `0781`):** Route soft-knee saturation curve and envelope-detector math inside `dynamics_compressor_kernel.cc` and `DynamicsCompressorKernel.cpp` through `prism::audio` and `prism::math` using strict IEEE-754 `float32` polynomial `exp`/`log` approximations with FMA contraction disabled and canonical subnormal flushing (`|x| < 1e-30f -> 0.0f`), producing bit-identical compressor output across x86-64 and ARM64 hosts.
2. **WebRTC `RTCDtlsTransport` State-Change Timing Coarsening (`0787` / `0782`):** Gate `RTCDtlsTransport` state-change event dispatch timestamps inside `rtc_dtls_transport.cc` and `RTCDtlsTransport.cpp` through `prism::webrtc` and `prism::timing`, snapping state-transition `timeStamp` values onto deterministic `5.0 ms` buckets coherent with `#41` (`prism_webrtc_coarsen_ice_rtt_ms`) and `#56` (`prism_webrtc_coarsen_ice_pair_jitter_ms`).
3. **Wasm Memory64 Page Cap (`0788` / `0783`):** Enforce a deterministic Memory64 (`i64`) maximum page ceiling inside `v8/src/wasm/wasm-objects.cc` and `js/src/wasm/WasmMemoryObject.cpp` via `prism::wasm_simd`, anchoring the maximum `64 KiB` page count strictly to the profile's `device_memory_gb` tier (coherent with `#29` `prism_wasm_clamp_max_memory_pages`, capped at `<= 65536` pages = `4 GiB` on `4 GB`–`8 GB` profiles and `<= 131072` pages = `8 GiB` on `16 GB` profiles) so Memory64 allocation probes never reveal host RAM or VA-space bit width.
4. **`Intl.Segmenter` Granularity Anchor (`0789` / `0784`):** Pin `Intl.Segmenter` (`grapheme`, `word`, `sentence`) break-iterator tables and `resolvedOptions()` inside `v8/src/objects/js-segmenter.cc` and `js/src/builtin/intl/Segmenter.cpp` strictly to the bundled Prism ICU/CLDR data package and anchored profile locale via `prism::intl`.
5. **`PerformanceElementTiming` Subframe `renderTime` Coarsening (`0790` / `0785`):** Coarsen `PerformanceElementTiming.renderTime` (and `loadTime` fallback) on subframes inside `image_element_timing.cc` and `PerformanceElementTiming.cpp` via `prism::timing`, snapping timestamps onto deterministic `16.67 ms` (`60 Hz`) RFP compositor ticks (`[0.0, 86400000.0] ms` bounds).

---

## 7. C++20 Overlay Additions & `58`-Symbol C-ABI Milestone (`libprism_engine.so`)

### Wave 31 C++20 Overlay Additions (`engine/src_overlay/prism/`)
1. **`webgpu/prism_webgpu_adapter` (`engine/src_overlay/prism/webgpu/prism_webgpu_adapter.{h,cc}`):** Builds on `SynthesizeWebGpuProfile()`, `VerifyWebGpuWebGlParity()`, `QuantizeWebGpuTimestampNs()`, `ClampAdapterFeatureTierMask()`, `ClampStorageBufferOffsetAlignment()`, and `ClampMaxBindGroupsPlusVertexBuffers()` to add `prism::webgpu::ClampSamplerMaxAnisotropy(std::uint32_t raw_anisotropy, std::uint32_t tier_max) noexcept` (backing C-ABI `#57`, `prism_webgpu_clamp_sampler_max_anisotropy`), snapping both `raw_anisotropy` and `tier_max` down onto canonical power-of-two real-device WebGPU anisotropy tiers (`1`, `2`, `4`, `8`, `16` within `[1, 16]`; inputs `< 1` clamp to `1`, inputs `>= 16` clamp to `16`) and returning `std::min(clamp_to_tier(raw_anisotropy), clamp_to_tier(tier_max))`.
2. **`tls/prism_tls_ja4_profile` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`):** Builds on `ValidateJa4Profile()`, `VerifySessionTicketPartition()`, `ClampWebTransportMtu()`, `ValidateAlpnOrder()`, `ValidateKeyShareGroups()`, `ValidateSigAlgsOrder()`, `ClampRecordSizeLimit()`, `ValidateCertCompressionAlgs()`, `ValidateQuicTransportParamsOrder()`, `ValidateHttp3QpackTableCap()`, and `ClampQuicAckDelayExponent()` to add `prism::tls::ClampKeyUpdateRecordCadence(std::uint64_t raw_records) noexcept` (backing C-ABI `#58`, `prism_tls_clamp_key_update_record_cadence`), clamping `raw_records` into canonical TLS 1.3 RFC 8446 AEAD rekey bounds `[65536, 16777216]` records (`2^16` floor, `2^24` ceiling) and flooring onto deterministic `65536`-record (`2^16`) steps (`(clamped / 65536ULL) * 65536ULL`).

### Complete `58`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

`engine/ffi/libprism_engine.so` advances to the **`58`-symbol C-ABI milestone** via a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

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
| 45 | `prism_canvas_clamp_text_metrics_px(raw_px, out_px)` | Implemented | `prism_canvas_farbler` — clamps and quantizes Canvas 2D `TextMetrics` (`actualBoundingBox*`, `fontBoundingBox*`) values onto deterministic `0.25 px` steps within `[-100000.0, 100000.0] px` |
| 46 | `prism_http3_validate_qpack_table_cap(raw_cap, out_cap)` | Implemented | `prism_tls_ja4_profile` — validates and clamps HTTP/3 RFC 9204 `SETTINGS_QPACK_MAX_TABLE_CAPACITY` (`0x01`) against canonical browser anchors (`65536` B for Chromium M159 QUICHE / Gecko 159 Neqo) |
| 47 | `prism_webgl2_clamp_uniform_vectors(raw_limit, tier_max, out_limit)` | Implemented | `prism_webgl2_shader_precision` — clamps WebGL2 `MAX_VERTEX_UNIFORM_VECTORS` / `MAX_FRAGMENT_UNIFORM_VECTORS` onto canonical real-device power-of-two tiers (`256`, `512`, `1024`, `2048`, `4096`) within `[256, 4096]` |
| 48 | `prism_storage_quantize_quota_mb(raw_mb, out_mb)` | Implemented | `prism_storage_quota` — quantizes reported `navigator.storage.estimate().quota` (in MB) onto deterministic `256 MB` steps within `[256, 1048576] MB` (`256 MB` floor, `1 TB` ceiling) |
| 49 | `prism_webgpu_clamp_workgroup_storage_bytes(raw_bytes, tier_max_bytes, out_bytes)` | Implemented | `prism_webgpu_wgsl_limits` — clamps WebGPU `maxComputeWorkgroupStorageSize` onto canonical real-device tiers (`16384`, `32768`, `49152`, `65536` B) within `[16384, 65536]` B |
| 50 | `prism_ua_clamp_hardware_concurrency(raw_cores, out_cores)` | Implemented | `prism_ua_metadata` — clamps `navigator.hardwareConcurrency` onto canonical real-device logical-core tiers (`2`, `4`, `8`, `16`) within `[2, 16]` cores |
| 51 | `prism_webgpu_clamp_storage_buffer_alignment(raw_alignment, tier_min_alignment, out_alignment)` | Implemented | `prism_webgpu_adapter` — clamps WebGPU `minStorageBufferOffsetAlignment` onto canonical real-device power-of-two tiers (`64`, `128`, `256` B) within `[64, 256]` B |
| 52 | `prism_fonts_clamp_colr_palette_entries(raw_entries, out_entries)` | Implemented | `prism_fonts_metrics` — clamps OpenType `COLRv1` / `CPAL` color-font palette entry counts onto deterministic `[1, 256]` bounds (`1` floor, `256` ceiling) |
| 53 | `prism_webgl2_clamp_max_color_attachments(raw_attachments, out_attachments)` | Implemented | `prism_webgl2_shader_precision` — clamps WebGL2 `MAX_COLOR_ATTACHMENTS` (`0x8CDF`) / `MAX_DRAW_BUFFERS` (`0x8824`) onto canonical real-device power-of-two tiers (`4`, `8`, `16`) within `[4, 16]` |
| 54 | `prism_quic_clamp_ack_delay_exponent(raw_exponent, out_exponent)` | Implemented | `prism_tls_ja4_profile` — clamps QUIC RFC 9000 `ack_delay_exponent` (`0x0a`) transport parameter onto valid RFC 9000 `[0, 20]` wire bounds (`3` canonical Chromium M159 QUICHE / Gecko 159 Neqo anchor) |
| 55 | `prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(raw_limit, tier_max, out_limit)` | Wave 30 Baseline | `prism_webgpu_adapter` — clamps WebGPU `maxBindGroupsPlusVertexBuffers` onto canonical real-device tiers (`24`, `32`) via `std::min(clamp_to_tier(raw_limit), clamp_to_tier(tier_max))` |
| 56 | `prism_webrtc_coarsen_ice_pair_jitter_ms(raw_ms, out_ms)` | Wave 30 Baseline | `prism_webrtc_sdp` — coarsens WebRTC `RTCIceCandidatePairStats` jitter timing onto deterministic `2.0 ms` buckets within `[0.0, 10000.0] ms` (`0.0` floor for non-positive/non-finite inputs) |
| **57** | **`prism_webgpu_clamp_sampler_max_anisotropy(raw_anisotropy, tier_max, out_anisotropy)`** | **Wave 31 Additive** | **`prism_webgpu_adapter` — clamps WebGPU `GPUSamplerDescriptor.maxAnisotropy` onto canonical power-of-two real-device tiers (`1`, `2`, `4`, `8`, `16`) within `[1, 16]` via `std::min(clamp_to_tier(raw_anisotropy), clamp_to_tier(tier_max))`** |
| **58** | **`prism_tls_clamp_key_update_record_cadence(raw_records, out_records)`** | **Wave 31 Additive (`58` Milestone)** | **`prism_tls_ja4_profile` — clamps TLS 1.3 RFC 8446 `KeyUpdate` record cadence onto `[65536, 16777216]` records aligned to deterministic `65536`-record (`2^16`) steps** |

### Wave 31 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #57: Clamps a raw WebGPU GPUSamplerDescriptor.maxAnisotropy
 * value against the anchored GPU profile tier_max onto canonical
 * power-of-two real-device tiers (1, 2, 4, 8, 16 within [1, 16]) via
 * std::min(clamp_to_tier(raw_anisotropy), clamp_to_tier(tier_max)) and
 * writes the anchored value into *out_anisotropy.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_anisotropy is NULL. */
PRISM_CABI_EXPORT int32_t prism_webgpu_clamp_sampler_max_anisotropy(
    uint32_t raw_anisotropy,
    uint32_t tier_max,
    uint32_t* out_anisotropy);

/* Symbol #58 (58-Symbol C-ABI Milestone): Clamps a raw TLS 1.3 RFC 8446
 * KeyUpdate record cadence into [65536, 16777216] records aligned onto
 * deterministic 65536-record (2^16) steps and writes the clamped value
 * into *out_records.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_records is NULL. */
PRISM_CABI_EXPORT int32_t prism_tls_clamp_key_update_record_cadence(
    uint64_t raw_records,
    uint64_t* out_records);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive (`58`-Symbol Milestone):** Symbols `#1`–`#56` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#57`–`#58` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`58` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 31 patch (`0776`–`0790` Chromium, `0771`–`0785` Gecko), overlay addition (`prism::webgpu::ClampSamplerMaxAnisotropy`, `prism::tls::ClampKeyUpdateRecordCadence`), and C-ABI symbol addition (`#57`–`#58`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,575/1,575`** patches (**`790` Chromium M159** `0001`–`0790` + **`785` Gecko 159** `0001`–`0785`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `58`-Symbol C-ABI Milestone Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies **`58`** exported `prism_*` symbols across **`35`** C++20 overlay modules, and passes multi-threaded stress, latency, and adversarial null/boundary C-ABI tests for `prism_webgpu_clamp_sampler_max_anisotropy` and `prism_tls_clamp_key_update_record_cadence`.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
