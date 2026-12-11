<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 18 Deep Research & Clean-Room Architecture (`1,185/1,185` Dual-Engine Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,185/1,185` Dual-Engine Clean-Room Patch Series** (`595` Chromium M159 `0001`–`0595` + `590` Gecko 159 `0001`–`0590`) and **`32`-Symbol Native C-ABI (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the verified Wave 17 `1,155/1,155` baseline (`v0.1.0-alpha.70`) by `+15` patches per engine (`+30` total) across thirteen high-entropy native surfaces: **WebGPU vertex attribute limits anchor**, **Canvas `createImageBitmap` premultiply clamp**, **CSS `forced-colors` OS anchor**, **variable font `opsz`/`wght` quantization**, **SVG `feTurbulence` deterministic kernel**, **QUIC spin bit zero privacy guard**, **HTTP/2 `SETTINGS` order anchor**, **`sendBeacon` / Speculation Rules / `103 Early Hints` FPI partitioning**, **WebAudio `ConvolverNode` deterministic normalization**, **WebRTC DTLS ephemeral session isolation**, **Wasm Relaxed-SIMD hardware gate**, **`Intl.DurationFormat` locale anchor**, and **`IntersectionObserver` subframe RFP timing coarsening**, paired with C++20 overlay enhancements (`audio`, `rects`, `timing`) and the additive **`30 → 32` C-ABI expansion** (`prism_timing_coarsen_intersection_ms`, `prism_http2_validate_settings_order`).

---

## 1. Milestone Baseline & Wave 18 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Verified Wave 17 Baseline (`v0.1.0-alpha.70`) | Wave 18 Target | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `580` patches (`0001`–`0580`) | **`595` patches (`0001`–`0595`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `575` patches (`0001`–`0575`) | **`590` patches (`0001`–`0590`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,155` clean-room patches | **`1,185` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`audio`, `rects`, `timing` Wave 18 enhancements) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `30` symbols (`prism_cabi.{h,cc}`) | **`32` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0595`) and Gecko (`0001`–`0590`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep.

---

## 2. Dual-Engine `1,185/1,185` Patch Series Blueprint (`0581`–`0595` Chromium / `0576`–`0590` Gecko)

Wave 18 introduces zero duplicate surfaces against the verified `1,155` patches, closing remaining GPU vertex-pipeline, bitmap premultiplication, OS high-contrast media-query, OpenType variable-axis, SVG procedural-noise, QUIC passive-RTT, HTTP/2 frame-order, FPI beacon/speculation/preload, convolution-DSP, WebRTC DTLS session-resumption, Wasm Relaxed-SIMD, ICU duration-formatting, and subframe observer-timing gaps beyond prior WebGL/WebGPU vertex limits (`0046`/`0048`, `0436`/`0431`), `createImageBitmap` (`0064`/`0057`, `0407`/`0402`), `forced-colors` (`0242`/`0237`, `0438`/`0433`), HTTP/2 `SETTINGS` (`0029`/`0023`, `0261`/`0256`, `0556`/`0551`), `sendBeacon` / Speculation Rules / `103 Early Hints` (`0372`/`0367`, `0375`/`0370`, `0385`/`0380`, `0446`/`0441`, `0447`/`0442`, `0501`/`0496`, `0530`/`0525`), `ConvolverNode` (`0516`/`0511`), `Intl.DurationFormat` (`0518`/`0513`), and `IntersectionObserver` (`0067`/`0059`, `0415`/`0410`, `0495`/`0490`).

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **WebGPU: Vertex Attribute Limits** | `0581-blink-webgpu-vertex-attribute-limits-anchor.patch` | `0576-dom-webgpu-vertex-attribute-limits-anchor.patch` | `third_party/blink/renderer/modules/webgpu/gpu_supported_limits.cc` / `dom/webgpu/SupportedLimits.cpp` | `webgpu_wgsl`, `webgpu`, `profile_loader` |
| **Canvas: `createImageBitmap` Premultiply** | `0582-blink-canvas-createimagebitmap-premultiply-clamp.patch` | `0577-dom-canvas-createimagebitmap-premultiply-clamp.patch` | `third_party/blink/renderer/core/imagebitmap/image_bitmap.cc` / `dom/canvas/ImageBitmap.cpp` | `canvas`, `math`, `profile_loader` |
| **CSS: `forced-colors` OS Anchor** | `0583-blink-css-forced-colors-os-anchor.patch` | `0578-layout-css-forced-colors-os-anchor.patch` | `third_party/blink/renderer/core/css/media_values.cc` / `layout/style/nsMediaFeatures.cpp` | `keyboard_css`, `screen`, `profile_loader` |
| **Fonts: Variable `opsz`/`wght` Quantize** | `0584-blink-variable-font-opsz-wght-quantize.patch` | `0579-layout-variable-font-opsz-wght-quantize.patch` | `third_party/blink/renderer/platform/fonts/font_description.cc` / `gfx/thebes/gfxFontVariations.cpp` | `fonts`, `rects`, `profile_loader` |
| **SVG: `feTurbulence` Deterministic Kernel** | `0585-blink-svg-feturbulence-deterministic-kernel.patch` | `0580-dom-svg-feturbulence-deterministic-kernel.patch` | `third_party/blink/renderer/core/svg/svg_fe_turbulence_element.cc` / `dom/svg/SVGFETurbulenceElement.cpp` | `canvas`, `rects`, `math`, `profile_loader` |
| **QUIC: Spin Bit Zero Privacy Guard** | `0586-net-quic-spin-bit-zero-privacy-guard.patch` | `0581-netwerk-quic-spin-bit-zero-privacy-guard.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_connection.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **HTTP/2: `SETTINGS` Order Anchor** | `0587-net-http2-settings-order-anchor.patch` | `0582-netwerk-http2-settings-order-anchor.patch` | `net/spdy/spdy_session.cc` / `netwerk/protocol/http/Http2Session.cpp` | `tls`, `profile_loader` |
| **Beacon: `sendBeacon` FPI Partition** | `0588-blink-sendbeacon-fpi-partition-key.patch` | `0583-dom-sendbeacon-fpi-partition-key.patch` | `third_party/blink/renderer/modules/beacon/navigator_beacon.cc` / `dom/base/Navigator.cpp` | `storage`, `tls`, `profile_loader` |
| **Speculation Rules: FPI Partition** | `0589-blink-speculation-rules-fpi-partition-guard.patch` | `0584-dom-speculation-rules-fpi-partition-guard.patch` | `third_party/blink/renderer/core/speculation_rules/document_speculation_rules.cc` / `dom/base/Document.cpp` | `storage`, `timing`, `profile_loader` |
| **Early Hints: `103` FPI Partition** | `0590-net-early-hints-103-fpi-partition-isolation.patch` | `0585-netwerk-early-hints-103-fpi-partition-isolation.patch` | `content/browser/loader/navigation_early_hints_manager.cc` / `netwerk/protocol/http/EarlyHintPreloader.cpp` | `storage`, `tls`, `profile_loader` |
| **WebAudio: `ConvolverNode` Normalization** | `0591-blink-webaudio-convolver-deterministic-normalize.patch` | `0586-dom-webaudio-convolver-deterministic-normalize.patch` | `third_party/blink/renderer/modules/webaudio/convolver_handler.cc` / `dom/media/webaudio/ConvolverNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: DTLS Ephemeral Session** | `0592-net-webrtc-dtls-ephemeral-session-isolation.patch` | `0587-dom-webrtc-dtls-ephemeral-session-isolation.patch` | `third_party/webrtc/p2p/dtls/dtls_transport.cc` / `dom/media/webrtc/transport/transportlayerdtls.cpp` | `webrtc`, `tls`, `profile_loader` |
| **Wasm: Relaxed-SIMD Hardware Gate** | `0593-v8-wasm-relaxed-simd-hardware-gate.patch` | `0588-js-wasm-relaxed-simd-hardware-gate.patch` | `v8/src/wasm/baseline/liftoff-compiler.cc` / `js/src/wasm/WasmFeatures.cpp` | `wasm_simd`, `math`, `profile_loader` |
| **Intl: `Intl.DurationFormat` Locale** | `0594-v8-intl-duration-format-locale-anchor.patch` | `0589-js-intl-duration-format-locale-anchor.patch` | `v8/src/objects/js-duration-format.cc` / `js/src/builtin/intl/DurationFormat.cpp` | `intl`, `timezone`, `profile_loader` |
| **Observer: `IntersectionObserver` RFP** | `0595-blink-intersection-observer-subframe-rfp-timing.patch` | `0590-dom-intersection-observer-subframe-rfp-timing.patch` | `third_party/blink/renderer/core/intersection_observer/intersection_observer_entry.cc` / `dom/base/DOMIntersectionObserver.cpp` | `timing`, `rects`, `screen`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 18 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 18 Native Enforcement Mechanism | Backing Overlay Modules | Wave 18 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Anchors CSS `forced-colors` to canonical `none` under RFP, disables QUIC latency spin-bit toggling (`spin = 0`), gates non-deterministic Wasm Relaxed-SIMD host instructions behind deterministic canonical lowering, locks `Intl.DurationFormat` ICU tables to the profile locale, and coarsens `IntersectionObserverEntry.time` onto `16.67 ms` (`60 Hz`) subframe RFP boundaries. | `keyboard_css`, `tls`, `wasm_simd`, `intl`, `timing` | `0583`, `0586`, `0593`–`0595` / `0578`, `0581`, `0588`–`0590` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Preserves Tor `200×100` letterboxed viewport geometry across `IntersectionObserverEntry.rootBounds`, `boundingClientRect`, and `intersectionRect` in nested subframes while snapping observation timestamps to `16.67 ms` frames so scroll-driven intersection callbacks cannot recover unquantized host viewport dimensions. | `rects`, `timing`, `screen` | `0595` / `0590` |
| **Tor Browser — First-Party Isolation (FPI)** | Extends triple-key FPI partitioning `(profile_id, top_level_site, frame_origin)` to `navigator.sendBeacon()` background dispatches, Speculation Rules prefetch/prerender candidate pools, `103 Early Hints` speculative preload caches, and WebRTC DTLS ephemeral session keys, preventing cross-site cache, socket, and ticket correlation. | `storage`, `tls`, `webrtc`, `timing` | `0588`–`0590`, `0592` / `0583`–`0585`, `0587` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Quantizes OpenType variable font `opsz` (optical size) and `wght` (weight) axes onto canonical fractional steps inside the bundled OS font registry, neutralizing subpixel glyph-advance variance across FreeType, CoreText, and DirectWrite rasterizers. | `fonts`, `rects`, `profile_loader` | `0584` / `0579` |
| **Wayfern Clean-Room — Deterministic GPU / Canvas / Audio / Wire Coherence** | Anchors WebGPU vertex attribute/buffer limits to `GpuHardwareTier`, clamps `createImageBitmap` alpha premultiplication rounding, enforces deterministic `feTurbulence` Perlin noise kernels, validates canonical HTTP/2 `SETTINGS` wire order, and normalizes WebAudio `ConvolverNode` impulse scaling deterministically. | `webgpu_wgsl`, `canvas`, `rects`, `tls`, `audio`, `math` | `0581`–`0582`, `0585`, `0587`, `0591` / `0576`–`0577`, `0580`, `0582`, `0586` |

---

## 4. Graphics, Typography, CSS & SVG Determinism (`0581`–`0585` / `0576`–`0580`)

### Threat Model
1. **WebGPU Vertex Attribute Limits Fingerprinting (`0581` / `0576`):** While Wave 10–17 anchored storage buffers, subgroups, and storage textures, inspecting `GPUAdapter.limits` / `GPUDevice.limits` for `maxVertexBuffers`, `maxVertexAttributes`, and `maxVertexBufferArrayStride` still distinguishes Apple Metal (`31` buffers / `31` attributes) from Vulkan mobile/desktop and Direct3D 12 (`16`–`32` attributes, `2048` vs. `4096` stride).
2. **Canvas `createImageBitmap` Premultiply Rounding Drift (`0582` / `0577`):** Passing `{ premultiplyAlpha: "premultiply" | "none", colorSpaceConversion: "default" }` to `createImageBitmap()` triggers SIMD- and backend-dependent alpha premultiplication (`SkColor4f` AVX2/NEON vs. Moz2D `PremultiplyData`), producing `±1` LSB channel divergence on semi-transparent pixels (`alpha ∈ [1, 254]`) that survives baseline readback hooks.
3. **CSS `forced-colors` OS Accessibility Oracle (`0583` / `0578`):** Even with prior `forced-colors` normalization (`0242`/`0237`, `0438`/`0433`), live Windows High Contrast / macOS Increase Contrast transitions propagated into `MediaValues` and CSS system color keywords (`Canvas`, `CanvasText`, `Highlight`, `LinkText`) in cross-origin iframes expose host OS accessibility state and theme palette identity.
4. **Variable Font `opsz`/`wght` Rasterizer Drift (`0584` / `0579`):** Rendering bundled variable fonts (`Inter`, `Roboto Flex`, `Segoe UI Variable`, `SF Pro`) with continuous CSS `font-variation-settings: "opsz" 14.37, "wght" 413.2` exposes subtle rounding differences in `Fixed 16.16` axis clamping and optical-size auto-selection (`font-optical-sizing: auto`) between DirectWrite, CoreText, and FreeType/HarfBuzz.
5. **SVG `feTurbulence` Perlin Kernel Floating-Point Divergence (`0585` / `0580`):** `<feTurbulence type="fractalNoise" baseFrequency="0.037" numOctaves="4" seed="42">` executes iterative pseudo-random lattice interpolation (`SkPerlinNoiseShader` vs. Moz2D `FilterNodeTurbulence`). FMA contraction differences and single-precision accumulation across x86-64 AVX2, ARM64 NEON, and GPU shaders yield reproducible host-specific pixel hashes when drawn onto a `<canvas>`.

### Clean-Room C++20 Architecture
Extending `prism::privacy` (`engine/src_overlay/prism/rects/prism_client_rects.{h,cc}`), `prism::webgpu_wgsl`, `prism::canvas`, `prism::keyboard_css`, and `prism::fonts`:
1. **WebGPU Vertex Attribute Limits Anchor (`0581` / `0576`):** Clamp `maxVertexBuffers` (`8` baseline / `16` desktop tier), `maxVertexAttributes` (`16` baseline / `30` desktop tier), and `maxVertexBufferArrayStride` (`2048` bytes) strictly to the active `GpuHardwareTier` anchor in `GPUSupportedLimits` / `SupportedLimits`, preventing host Metal/D3D12/Vulkan vertex-input limit disclosure.
2. **Canvas `createImageBitmap` Premultiply Clamp (`0582` / `0577`):** Enforce canonical round-to-nearest-even `(c * a + 127) / 255` integer premultiplication across `ImageBitmap` creation paths before GPU texture upload or 2D draw, disabling backend-specific fast-approximate SIMD premultiply shifts and applying domain-separated seeded perturbation via `prism::canvas::CanvasFarbler`.
3. **CSS `forced-colors` OS Anchor (`0583` / `0578`):** Lock `MediaValues::ForcedColors()` and `nsMediaFeatures` forced-colors evaluation to canonical `ForcedColors::kNone` under RFP across top-level and subframe contexts, anchoring CSS system colors to the `TargetOS` default light/dark palette and suppressing live OS High Contrast broadcasts.
4. **Variable Font `opsz`/`wght` Quantization (`0584` / `0579`):** Quantize variable font `wght` axis coordinates to `1.0` integer steps (clamped to `[100, 900]`) and `opsz` coordinates to `0.5 pt` canonical steps (clamped to `[6.0, 144.0]`) before shaping and glyph-advance measurement, coupling resulting glyph bounding boxes through `prism::privacy::QuantizeSubframeLayoutRect()` in `prism_client_rects.{h,cc}`.
5. **SVG `feTurbulence` Deterministic Kernel (`0585` / `0580`):** Enforce IEEE-754 non-FMA canonical lattice accumulation for `<feTurbulence>` (`fractalNoise` and `turbulence`), snap `baseFrequency` to canonical `1e-4` steps, and quantize filter-region bounding rectangles via `prism::privacy` (`prism_client_rects.{h,cc}`) so CPU and GPU filter paths produce identical per-profile output.

---

## 5. QUIC / HTTP/2 Wire Coherence & FPI Beacon/Speculation/Early-Hints Partitioning (`0586`–`0590` / `0581`–`0585`)

### Threat Model
1. **QUIC Spin Bit Passive RTT Surveillance (RFC 9000 §17.4, `0586` / `0581`):** The QUIC short-header latency spin bit flips once per round-trip time, enabling passive on-path observers to measure exact end-to-end RTT, infer client-to-proxy vs. proxy-to-origin distance, and distinguish client QUIC stacks by spin-bit adoption rates.
2. **HTTP/2 `SETTINGS` Frame Parameter Order Fingerprinting (RFC 9113 §6.5, `0587` / `0582`):** Beyond individual `SETTINGS` values (`0029`/`0023`, `0556`/`0551`), Akamai-style HTTP/2 wire classifiers inspect the exact wire sequence of `SETTINGS` identifiers in the initial connection preface (`1,2,4,6` for Chromium M159; `1,4,5` or `1,2,4,5,6` for Gecko 159). Reordered or duplicated `SETTINGS` IDs immediately flag non-authentic HTTP/2 stacks.
3. **`navigator.sendBeacon()` Cross-Site Credential & Connection Leakage (`0588` / `0583`):** Unload-surviving `sendBeacon()` POST requests outlive active document lifecycles and can reuse pooled H2/H3 connections or share per-origin `64 KiB` inflight byte quotas across embedded third-party frames unless bound to triple-key FPI.
4. **Speculation Rules Prefetch / Prerender Cross-Partition Side Channel (`0589` / `0584`):** `<script type="speculationrules">` triggers speculative cross-document prefetches and prerenders. Without strict FPI partition keys on the speculation candidate cache and DNS/TCP preconnect pool, an origin can probe whether a target URL was already prefetched under another top-level site.
5. **`103 Early Hints` Preload Cache Leakage (RFC 8297, `0590` / `0585`):** Informational `HTTP 103 Early Hints` responses (`Link: <...>; rel=preload`) arrive before final `200 OK` headers and populate early preload memory caches in `NavigationEarlyHintsManager` / `EarlyHintPreloader`. Unpartitioned early-hint preloads or missing `Cross-Origin-Resource-Policy` checks leak cached subresource presence across FPI boundaries.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`), `prism::storage_quota`, and `prism::timing`:
1. **QUIC Spin Bit Zero Privacy Guard (`0586` / `0581`):** Hard-lock the QUIC short-header spin bit to `0` across all outgoing packets in QUICHE (`QuicConnection`) and Neqo (`Http3Session`), preventing passive on-path RTT estimation and aligning with Tor/privacy-hardened QUIC transport profiles.
2. **HTTP/2 `SETTINGS` Order Anchor (`0587` / `0582`):** Add `ValidateHttp2SettingsOrder(settings_id_csv)` in `prism::tls` (exported via C-ABI symbol `#32`, `prism_http2_validate_settings_order`) and enforce canonical wire-order serialization of initial HTTP/2 `SETTINGS` frames (`1,2,4,6` for Chromium M159 with `HEADER_TABLE_SIZE=65536`, `ENABLE_PUSH=0`, `INITIAL_WINDOW_SIZE=6291456`, `MAX_HEADER_LIST_SIZE=262144`; `1,4,5` / `1,2,4,5,6` for Gecko 159) with zero duplicate IDs.
3. **Triple-Key FPI for `sendBeacon`, Speculation Rules, and `103 Early Hints` (`0588`–`0590` / `0583`–`0585`):** Scope every `sendBeacon` inflight quota/socket pool, Speculation Rules prefetch/prerender candidate store, and `103 Early Hints` preload cache strictly to:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$
   discarding cross-site speculation candidates and unpartitioned early-hint preloads before network dispatch.

| Wire / Partition Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **QUIC Short-Header Spin Bit** | `0` (disabled on all packets) | `0` (disabled on all packets) | Zero passive RTT spin-bit leakage |
| **HTTP/2 Initial `SETTINGS` Order** | `1,2,4,6` (`65536,0,6291456,262144`) | `1,4,5` / `1,2,4,5,6` (canonical Necko) | Verified by `prism_http2_validate_settings_order` |
| **`sendBeacon` Quota & Socket Scope** | `64 KiB` per `(profile_id, top_level_site, origin)` | `64 KiB` per `(profile_id, top_level_site, origin)` | Zero cross-site connection or quota sharing |
| **Speculation Rules & `103 Early Hints`** | Triple-key FPI preload/prefetch isolation | Triple-key FPI preload/prefetch isolation | Rejects cross-partition speculative reuse |

---

## 6. Audio, WebRTC, WebAssembly, ICU & Observer Timing Hardening (`0591`–`0595` / `0586`–`0590`)

### Threat Model
1. **WebAudio `ConvolverNode` Normalization & FFT Gain Drift (`0591` / `0586`):** Setting `convolver.normalize = true` computes an RMS power-scaling factor over the impulse response buffer (`CalculateNormalizationScale()`). Subtle differences in RMS accumulation order, `sqrt()`/`pow()` FMA contraction, and FFT backend (PFFFT vs. KissFFT vs. Apple vDSP) cause reproducible host-specific output hashes even on synthetic impulse responses.
2. **WebRTC DTLS Session Resumption & Ephemeral Key Correlation (`0592` / `0587`):** Reusing DTLS 1.2/1.3 session tickets, PSKs, or long-lived self-signed DTLS certificates across separate `RTCPeerConnection` instances or top-level sites allows a remote ICE/TURN peer or signaling server to link sessions across FPI partitions.
3. **WebAssembly Relaxed-SIMD Non-Deterministic Hardware Oracle (`0593` / `0588`):** The Wasm Relaxed-SIMD specification explicitly permits implementation-defined results for instructions such as `f32x4.relaxed_madd`, `f32x4.relaxed_min/max`, `i32x4.relaxed_trunc_f32x4_s`, and `i8x16.relaxed_swizzle` so compilers can emit native x86 FMA/AVX2 vs. ARM64 NEON instructions. Probing NaN/overflow inputs directly reveals whether the host CPU is x86-64, ARM64 Apple Silicon, or ARM64 Cortex.
4. **`Intl.DurationFormat` Locale & Unit-Style ICU Leakage (`0594` / `0589`):** Calling `new Intl.DurationFormat(undefined, { style: "long" | "digital" }).format({ hours: 1, minutes: 2, seconds: 3 })` consults the host default locale and system ICU numbering/unit tables if not pinned to the profile's anchored BCP-47 locale and bundled `icudtl.dat`.
5. **`IntersectionObserver` Subframe RFP Timing & Geometry Oracle (`0595` / `0590`):** High-resolution `IntersectionObserverEntry.time` timestamps delivered to cross-origin iframes expose compositor VSync phase (`120 Hz` / `144 Hz` / `240 Hz` refresh rates) and cross-frame paint latency, while unquantized `intersectionRect` / `rootBounds` deltas leak subpixel scrollbar and viewport geometry.

### Clean-Room C++20 Architecture
Extending `prism::audio` (`engine/src_overlay/prism/audio/prism_audio_farbler.{h,cc}`), `prism::privacy` (`engine/src_overlay/prism/rects/prism_client_rects.{h,cc}`), `prism::timing` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`), `prism::webrtc`, `prism::wasm_simd`, and `prism::intl`:
1. **WebAudio `ConvolverNode` Deterministic Normalization (`0591` / `0586`):** Add `ComputeDeterministicConvolverGain(raw_rms, channel_count)` in `prism::audio` (`prism_audio_farbler.{h,cc}`) to clamp and quantize `ConvolverNode` impulse normalization gain onto deterministic IEEE-754 canonical steps (`[0.015625, 64.0]` gain envelope, `1e-5` step grid) before FFT partition convolution, neutralizing vDSP/PFFFT/KissFFT normalization drift.
2. **WebRTC DTLS Ephemeral Session Isolation (`0592` / `0587`):** Disable DTLS session-ticket caching and PSK resumption across `RTCPeerConnection` lifecycles in `DtlsTransport` / `TransportLayerDtls`, enforcing fresh ephemeral ECDHE keypairs and per-`(profile_id, top_level_site)` certificate isolation on every peer connection.
3. **Wasm Relaxed-SIMD Hardware Gate (`0593` / `0588`):** Gate Wasm Relaxed-SIMD execution in V8 Liftoff/TurboFan and SpiderMonkey Ion/Baseline to canonical deterministic lowering (matching non-relaxed IEEE-754 `min`/`max`, saturating truncation, and strict non-FMA multiply-add semantics) or disable host-divergent Relaxed-SIMD opcodes under strict RFP profiles so x86-64 and ARM64 hosts produce identical bit patterns.
4. **`Intl.DurationFormat` Locale Anchor (`0594` / `0589`):** Resolve default `Intl.DurationFormat` locales, numbering systems, and unit-display tables exclusively from `PrismRuntimeProfile::locale` and the bundled `icudtl.dat` via `prism::intl`, rejecting host OS locale fallback.
5. **`IntersectionObserver` Subframe RFP Timing Coarsening (`0595` / `0590`):** Add `CoarsenIntersectionObserverMs(raw_ms, is_subframe)` in `prism::timing` (exported via C-ABI symbol `#31`, `prism_timing_coarsen_intersection_ms`) snapping `IntersectionObserverEntry.time` onto `16.67 ms` (`60 Hz`) RFP frames (`100.0 ms` ceiling under strict cross-origin subframe mode) while clamping `rootBounds`/`intersectionRect` through `prism::privacy` (`prism_client_rects.{h,cc}`) to preserve Tor `200×100` letterboxing.

---

## 7. C++20 Overlay Enhancements & `32`-Symbol C-ABI Design (`libprism_engine.so`)

### Wave 18 C++20 Overlay Enhancements (`engine/src_overlay/prism/`)
1. **`audio` (`prism_audio_farbler.{h,cc}`):** Adds `ComputeDeterministicConvolverGain(raw_rms, channel_count)` alongside `ClampCompressorReductionDb()` and `QuantizeBiquadGainDb()` to quantize `ConvolverNode` impulse normalization scaling onto deterministic `1e-5` steps within `[0.015625, 64.0]`, eliminating vDSP/PFFFT/KissFFT gain drift.
2. **`rects` (`prism_client_rects.{h,cc}`):** Adds `QuantizeSubframeLayoutRect(rect, step_px)` and `VerifyIntersectionRectLetterboxCoherence(rect, viewport_w, viewport_h)` in `prism::privacy` to quantize variable-font glyph bounds, SVG `feTurbulence` filter regions, and `IntersectionObserver` subframe rects onto canonical subpixel grids aligned with Tor `200×100` letterboxing.
3. **`timing` (`prism_performance_timing.{h,cc}`):** Adds `CoarsenIntersectionObserverMs(raw_ms, is_subframe)` building on `kTorRfpMinGranularityMs = 0.1`, `kTorRfpDefaultGranularityMs = 1000.0 / 60.0`, and `AlignSubframeCommitTimestamp()` to snap `IntersectionObserverEntry.time` onto `16.67 ms` (`60 Hz`) RFP compositor boundaries (`100.0 ms` under strict subframe isolation) while preserving monotonicity.
4. **`tls` (`prism_tls_ja4_profile.{h,cc}`):** Adds `ValidateHttp2SettingsOrder(settings_id_csv)` building on `kH2SettingHeaderTableSize` (`1`) through `kH2SettingMaxHeaderListSize` (`6`) and `Http2SettingsProfile` to verify canonical Chromium M159 (`1,2,4,6`) and Gecko 159 (`1,4,5` / `1,2,4,5,6`) HTTP/2 `SETTINGS` wire ordering with zero duplicate or malformed IDs.

### Complete `32`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

`engine/ffi/libprism_engine.so` exposes a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). All `30` existing exports are empirically verified in `engine/ffi/prism_cabi.h` and `nm -D --defined-only engine/ffi/libprism_engine.so`. Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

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
| **31** | **`prism_timing_coarsen_intersection_ms(raw_ms, is_subframe, out_coarsened_ms)`** | **Wave 18 Additive** | **`prism_performance_timing` — coarsens `IntersectionObserverEntry.time` onto `16.67 ms` (`60 Hz`) RFP compositor boundaries (`100 ms` strict subframe mode)** |
| **32** | **`prism_http2_validate_settings_order(settings_id_csv)`** | **Wave 18 Additive** | **`prism_tls_ja4_profile` — validates canonical HTTP/2 initial `SETTINGS` wire parameter order (`1,2,4,6` Chromium / `1,4,5` Gecko) with zero duplicates** |

### Wave 18 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #31: Coarsens a raw IntersectionObserverEntry.time timestamp (in ms) onto
 * deterministic Tor RFP compositor boundaries (16.67 ms / 60 Hz for top-level frames,
 * or 100.0 ms ceiling when is_subframe != 0) and writes the result into
 * *out_coarsened_ms.
 * Returns PRISM_OK (0) on success,
 * PRISM_ERR_INVALID_ARG (-1) if out_coarsened_ms is NULL, raw_ms is NaN/Inf,
 * or raw_ms < 0.0. */
PRISM_CABI_EXPORT int32_t prism_timing_coarsen_intersection_ms(
    double raw_ms,
    int32_t is_subframe,
    double* out_coarsened_ms);

/* Symbol #32: Validates that an HTTP/2 initial SETTINGS frame identifier sequence
 * (comma-separated RFC 9113 parameter IDs, e.g. "1,2,4,6" for Chromium M159 or
 * "1,4,5" / "1,2,4,5,6" for Gecko 159) matches an authentic anchored engine wire
 * order with zero duplicate or unknown parameter IDs.
 * Returns 1 if valid/coherent, 0 if incoherent/reordered,
 * PRISM_ERR_INVALID_ARG (-1) if settings_id_csv is NULL or empty. */
PRISM_CABI_EXPORT int32_t prism_http2_validate_settings_order(
    const char* settings_id_csv);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive:** Symbols `#1`–`#30` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#31`–`#32` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`32` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 18 patch (`0581`–`0595` Chromium, `0576`–`0590` Gecko), overlay enhancement (`audio`, `rects`, `timing`, `tls`), and C-ABI symbol addition (`#31`–`#32`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,185/1,185`** patches (`595` Chromium `0001`–`0595` + `590` Gecko `0001`–`0590`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `32`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies `32` exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/NaN C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
