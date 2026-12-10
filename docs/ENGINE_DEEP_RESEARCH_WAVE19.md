<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 19 Deep Research & Clean-Room Architecture (`1,215/1,215` Dual-Engine Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,215/1,215` Dual-Engine Clean-Room Patch Series** (`610` Chromium M159 `0001`–`0610` + `605` Gecko 159 `0001`–`0605`, crossing the **`1,200+`** dual-engine patches milestone) and **`34`-Symbol Native C-ABI (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the verified Wave 18 `1,185/1,185` baseline (`v0.1.0-alpha.72`) by `+15` patches per engine (`+30` total) across thirteen high-entropy native surfaces: **WebGPU bind group layout limits anchor**, **Canvas `measureText` `actualBoundingBox` quantization**, **CSS `prefers-contrast` OS anchor**, **OpenType `font-feature-settings` bundled font coherence**, **SVG `getComputedTextLength` quantization**, **QUIC `max_idle_timeout` anchor**, **TLS 1.3 `key_share` group order anchor**, **Background Fetch / Web Locks / Shared Storage FPI partitioning**, **WebAudio `BiquadFilterNode` frequency response clamp**, **WebRTC ICE ephemeral `ufrag`/`pwd` entropy**, **Wasm tail-call stack limit anchor**, **`Intl.ListFormat` locale anchor**, and **`ResizeObserverEntry` subpixel quantization**, paired with C++20 overlay enhancements (`canvas`, `tls`, `screen`) and the additive **`32 → 34` C-ABI expansion** (`prism_screen_quantize_resize_box`, `prism_tls_validate_key_share_groups`).

---

## 1. Milestone Baseline & Wave 19 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Verified Wave 18 Baseline (`v0.1.0-alpha.72`) | Wave 19 Target (`1,200+` Milestone) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `595` patches (`0001`–`0595`) | **`610` patches (`0001`–`0610`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `590` patches (`0001`–`0590`) | **`605` patches (`0001`–`0605`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,185` clean-room patches | **`1,215` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`canvas`, `tls`, `screen` Wave 19 enhancements) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `32` symbols (`prism_cabi.{h,cc}`) | **`34` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0610`) and Gecko (`0001`–`0605`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, crossing **`1,200+`** verified dual-engine clean-room patches in Wave 19.

---

## 2. Dual-Engine `1,215/1,215` Patch Series Blueprint (`0596`–`0610` Chromium / `0591`–`0605` Gecko)

Wave 19 introduces zero duplicate surfaces against the verified `1,185` patches, closing remaining WebGPU bind-group descriptor validation, Canvas `actualBoundingBox*` glyph-bounds, CSS `prefers-contrast` live-OS media propagation, OpenType `font-feature-settings` shaping, SVG `getComputedTextLength` subpixel advance, QUIC `max_idle_timeout` transport parameter, TLS 1.3 `key_share` group ordering, FPI Background Fetch / Web Locks / Shared Storage persistence, WebAudio `BiquadFilterNode.getFrequencyResponse()` DSP curve, WebRTC ICE ephemeral `ufrag`/`pwd` entropy, Wasm tail-call recursion stack-depth, ICU `Intl.ListFormat` fallback, and `ResizeObserverEntry` subpixel layout-box gaps beyond prior WebGPU bind groups (`0171`/`0166`, `0483`/`0478`), `measureText` (`0047`/`0049`, `0174`/`0169`, `0361`/`0356`), `prefers-contrast` (`0241`/`0236`, `0455`/`0450`), SVG text length (`0525`/`0520`), QUIC transport parameters (`0262`/`0257`, `0502`/`0497`), Background Fetch / Web Locks / Shared Storage (`0188`/`0183`, `0280`/`0275`, `0369`/`0364`, `0477`/`0472`, `0496`/`0491`, `0514`/`0509`), `BiquadFilterNode` (`0473`/`0468`), ICE `ufrag`/`pwd` (`0424`/`0419`), and `Intl.ListFormat` (`0236`/`0231`, `0487`/`0482`).

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **WebGPU: Bind Group Layout Limits** | `0596-blink-webgpu-bind-group-layout-descriptor-limits-anchor.patch` | `0591-dom-webgpu-bind-group-layout-descriptor-limits-anchor.patch` | `third_party/blink/renderer/modules/webgpu/gpu_bind_group_layout.cc` / `dom/webgpu/BindGroupLayout.cpp` | `webgpu_wgsl`, `webgpu`, `profile_loader` |
| **Canvas: `measureText` `actualBoundingBox`** | `0597-blink-canvas-measuretext-actualboundingbox-quantize.patch` | `0592-dom-canvas-measuretext-actualboundingbox-quantize.patch` | `third_party/blink/renderer/core/html/canvas/text_metrics.cc` / `dom/canvas/TextMetrics.cpp` | `canvas`, `fonts`, `profile_loader` |
| **CSS: `prefers-contrast` OS Anchor** | `0598-blink-css-prefers-contrast-os-anchor.patch` | `0593-layout-css-prefers-contrast-os-anchor.patch` | `third_party/blink/renderer/core/css/media_values.cc` / `layout/style/nsMediaFeatures.cpp` | `keyboard_css`, `screen`, `profile_loader` |
| **Fonts: OpenType `font-feature-settings`** | `0599-blink-opentype-font-feature-settings-bundled-coherence.patch` | `0594-layout-opentype-font-feature-settings-bundled-coherence.patch` | `third_party/blink/renderer/platform/fonts/shaping/harfbuzz_shaper.cc` / `gfx/thebes/gfxHarfBuzzShaper.cpp` | `fonts`, `canvas`, `profile_loader` |
| **SVG: `getComputedTextLength` Quantize** | `0600-blink-svg-getcomputedtextlength-quantize.patch` | `0595-dom-svg-getcomputedtextlength-quantize.patch` | `third_party/blink/renderer/core/svg/svg_text_content_element.cc` / `dom/svg/SVGTextContentElement.cpp` | `canvas`, `rects`, `fonts`, `profile_loader` |
| **QUIC: `max_idle_timeout` Anchor** | `0601-net-quic-max-idle-timeout-anchor.patch` | `0596-netwerk-quic-max-idle-timeout-anchor.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_config.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS 1.3: `key_share` Group Order** | `0602-net-tls13-key-share-group-order-anchor.patch` | `0597-netwerk-tls13-key-share-group-order-anchor.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **Background Fetch: FPI Partition** | `0603-blink-background-fetch-fpi-partition-key.patch` | `0598-dom-background-fetch-fpi-partition-key.patch` | `third_party/blink/renderer/modules/background_fetch/background_fetch_manager.cc` / `dom/workers/ServiceWorkerManager.cpp` | `storage`, `tls`, `profile_loader` |
| **Web Locks: FPI Partition Guard** | `0604-blink-web-locks-fpi-partition-guard.patch` | `0599-dom-web-locks-fpi-partition-guard.patch` | `third_party/blink/renderer/modules/locks/lock_manager.cc` / `dom/locks/LockManager.cpp` | `storage`, `profile_loader` |
| **Shared Storage: FPI Partition** | `0605-blink-shared-storage-fpi-partition-isolation.patch` | `0600-dom-shared-storage-fpi-partition-isolation.patch` | `third_party/blink/renderer/modules/shared_storage/shared_storage.cc` / `dom/storage/StorageManager.cpp` | `storage`, `timing`, `profile_loader` |
| **WebAudio: `BiquadFilterNode` Response** | `0606-blink-webaudio-biquad-frequency-response-clamp.patch` | `0601-dom-webaudio-biquad-frequency-response-clamp.patch` | `third_party/blink/renderer/modules/webaudio/biquad_processor.cc` / `dom/media/webaudio/BiquadFilterNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: ICE Ephemeral `ufrag`/`pwd`** | `0607-net-webrtc-ice-ephemeral-ufrag-pwd-entropy.patch` | `0602-dom-webrtc-ice-ephemeral-ufrag-pwd-entropy.patch` | `third_party/webrtc/p2p/base/p2p_transport_channel.cc` / `dom/media/webrtc/transport/third_party/nICEr/src/ice/ice_ctx.c` | `webrtc`, `tls`, `profile_loader` |
| **Wasm: Tail-Call Stack Limit Anchor** | `0608-v8-wasm-tail-call-stack-limit-anchor.patch` | `0603-js-wasm-tail-call-stack-limit-anchor.patch` | `v8/src/wasm/wasm-engine.cc` / `js/src/wasm/WasmInstance.cpp` | `wasm_simd`, `math`, `profile_loader` |
| **Intl: `Intl.ListFormat` Locale Anchor** | `0609-v8-intl-list-format-locale-anchor.patch` | `0604-js-intl-list-format-locale-anchor.patch` | `v8/src/objects/js-list-format.cc` / `js/src/builtin/intl/ListFormat.cpp` | `intl`, `timezone`, `profile_loader` |
| **Observer: `ResizeObserverEntry` Box** | `0610-blink-resize-observer-entry-subpixel-quantize.patch` | `0605-dom-resize-observer-entry-subpixel-quantize.patch` | `third_party/blink/renderer/core/resize_observer/resize_observer_entry.cc` / `dom/base/ResizeObserver.cpp` | `screen`, `rects`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 19 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 19 Native Enforcement Mechanism | Backing Overlay Modules | Wave 19 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Anchors CSS `prefers-contrast` to canonical `no-preference` under RFP, normalizes QUIC `max_idle_timeout` to `30000 ms`, caps Wasm tail-call recursion frames onto an OS-independent deterministic limit, and locks `Intl.ListFormat` ICU pattern resolution exclusively to the profile locale. | `keyboard_css`, `tls`, `wasm_simd`, `intl` | `0598`, `0601`, `0608`–`0609` / `0593`, `0596`, `0603`–`0604` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Quantizes `ResizeObserverEntry` `contentBoxSize`, `borderBoxSize`, and `devicePixelContentBoxSize` through `prism::screen::QuantizeResizeObserverBox()` so observed element and root container sizes remain strictly coherent with Tor `200×100` letterboxed viewport dimensions and cannot leak subpixel window chrome or host DPR fractions. | `screen`, `rects` | `0610` / `0605` |
| **Tor Browser — First-Party Isolation (FPI)** | Enforces triple-key FPI partitioning `(profile_id, top_level_site, frame_origin)` across Background Fetch job registries, Web Locks manager queues (`query()`/`request()`), Shared Storage key-value worklets, and WebRTC ICE ephemeral `ufrag`/`pwd` generation, eliminating cross-site persistence and signaling correlation. | `storage`, `tls`, `webrtc`, `timing` | `0603`–`0605`, `0607` / `0598`–`0600`, `0602` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Constrains OpenType `font-feature-settings` GSUB/GPOS table activation to the bundled OS font registry and quantizes Canvas `measureText().actualBoundingBox*` and SVG `getComputedTextLength()` outputs onto deterministic fractional grids, neutralizing FreeType, CoreText, and DirectWrite hinting and ligature-advance drift. | `fonts`, `canvas`, `rects` | `0597`, `0599`–`0600` / `0592`, `0594`–`0595` |
| **Wayfern Clean-Room — Deterministic GPU / Canvas / Audio / Wire Coherence** | Anchors WebGPU bind group layout descriptor limits to `GpuHardwareTier`, validates canonical TLS 1.3 `key_share` group ordering (`0x11ec,0x001d` / `0x11ec,0x001d,0x0017`), and clamps WebAudio `BiquadFilterNode.getFrequencyResponse()` magnitude/phase arrays onto deterministic IEEE-754 bounds. | `webgpu_wgsl`, `canvas`, `tls`, `audio`, `math` | `0596`, `0602`, `0606` / `0591`, `0597`, `0601` |

---

## 4. Graphics, Typography, CSS & SVG Determinism (`0596`–`0600` / `0591`–`0595`)

### Threat Model
1. **WebGPU Bind Group Layout Descriptor Limits Probing (`0596` / `0591`):** Beyond static `GPUAdapter.limits` reporting (`0171`/`0166`, `0483`/`0478`), probes dynamically construct `device.createBindGroupLayout({ entries: [...] })` with escalating per-stage `maxSamplersPerShaderStage`, `maxSampledTexturesPerShaderStage`, `maxStorageBuffersPerShaderStage`, and `maxDynamicUniformBuffersPerPipelineLayout` descriptors. Catching backend validation errors directly distinguishes Apple Metal argument-buffer limits from Vulkan mobile/desktop and Direct3D 12 root-signature tiers.
2. **Canvas `measureText` `actualBoundingBox*` Rasterizer Drift (`0597` / `0592`):** Even when `TextMetrics.width` is quantized (`0047`/`0049`, `0361`/`0356`), the six bounding-box metrics (`actualBoundingBoxLeft`, `actualBoundingBoxRight`, `actualBoundingBoxAscent`, `actualBoundingBoxDescent`, `fontBoundingBoxAscent`, `fontBoundingBoxDescent`) reflect unquantized glyph ink-box outlines from Skia/FreeType, CoreText, or DirectWrite, yielding high-entropy per-host float64 signatures on mixed Latin/emoji/CJK strings.
3. **CSS `prefers-contrast` Live-OS Accessibility Oracle (`0598` / `0593`):** Even with prior `prefers-contrast` media-query normalization (`0241`/`0236`, `0455`/`0450`), runtime macOS *Increase Contrast*, Windows *Contrast Themes*, and Linux GTK high-contrast signals propagated through `MediaValues` and `matchMedia("(prefers-contrast: more)").onchange` listeners in nested frames leak live host accessibility configuration.
4. **OpenType `font-feature-settings` GSUB/GPOS Shaping Oracle (`0599` / `0594`):** Applying explicit OpenType feature tags (`"liga"`, `"dlig"`, `"kern"`, `"calt"`, `"ss01"`–`"ss20"`, `"tnum"`, `"zero"`) triggers host-font-version-dependent glyph substitutions and kerning adjustments. Differences between system-installed font builds and OS shapers (DirectWrite vs. CoreText vs. HarfBuzz) produce measurable bounding-box and pixel-advance shifts even when the font family name matches.
5. **SVG `getComputedTextLength` Subpixel Advance Leakage (`0600` / `0595`):** Calling `SVGTextContentElement.getComputedTextLength()` (and sibling `getSubStringLength()`) across rotated, scaled, or kerning-sensitive `<text>` runs returns unquantized floating-point sums of host glyph advances that bypass HTML Canvas readback guards and expose exact subpixel font-hinting matrices.

### Clean-Room C++20 Architecture
Extending `prism::canvas` (`engine/src_overlay/prism/canvas/prism_canvas_farbler.{h,cc}`), `prism::webgpu_wgsl`, `prism::keyboard_css`, `prism::fonts`, and `prism::privacy`:
1. **WebGPU Bind Group Layout Limits Anchor (`0596` / `0591`):** Enforce `GpuHardwareTier`-anchored ceilings during `GPUBindGroupLayout` / `BindGroupLayout` descriptor validation (`maxBindGroups = 4`, `maxBindingsPerBindGroup = 1000`, `maxDynamicUniformBuffersPerPipelineLayout = 8`, `maxDynamicStorageBuffersPerPipelineLayout = 4`, `maxSampledTexturesPerShaderStage = 16`, `maxSamplersPerShaderStage = 16`) so Metal, D3D12, and Vulkan backends accept and reject identical descriptor shapes.
2. **Canvas `measureText` `actualBoundingBox` Quantization (`0597` / `0592`):** Add `QuantizeTextMetricsBoundingBox(raw_metric, dpr)` in `prism::canvas` (`prism_canvas_farbler.{h,cc}`) snapping all six `actualBoundingBox*` and `fontBoundingBox*` metrics onto deterministic `0.125 CSS px` (`1/8 px`) steps with canonical baseline clamping, eliminating Skia/CoreText/DirectWrite ink-box LSB divergence.
3. **CSS `prefers-contrast` OS Anchor (`0598` / `0593`):** Lock `MediaValues::PreferredContrast()` and `nsMediaFeatures` contrast evaluation to canonical `no-preference` under RFP across top-level documents and subframes, suppressing live OS contrast-change media-query events.
4. **OpenType `font-feature-settings` Bundled Font Coherence (`0599` / `0594`):** Restrict HarfBuzz/CoreText/DirectWrite `font-feature-settings` tag evaluation strictly to the bundled OS font registry (`prism::fonts`), canonicalizing default feature flags (`kern`, `liga`, `clig`) and rejecting host-only OpenType stylistic-set fallbacks.
5. **SVG `getComputedTextLength` Quantization (`0600` / `0595`):** Extend `prism::canvas::QuantizeSvgTextLength(raw_length)` with `QuantizeComputedSvgTextLength(raw_length, step_px)` (`0.25 px` canonical step grid) inside `SVGTextContentElement::getComputedTextLength()` and `getSubStringLength()`, aligning SVG text advance geometry with quantized Canvas text metrics.

---

## 5. QUIC / TLS 1.3 Wire Coherence & FPI Background Fetch / Web Locks / Shared Storage Partitioning (`0601`–`0605` / `0596`–`0600`)

### Threat Model
1. **QUIC `max_idle_timeout` Transport Parameter Fingerprinting (RFC 9000 §18.2, `0601` / `0596`):** The QUIC `max_idle_timeout` transport parameter (`0x01`) encoded inside the Initial packet's `quic_transport_parameters` TLS extension varies across client stacks, mobile battery-saver states, and custom proxies (e.g., `30000 ms` vs. `60000 ms` vs. `120000 ms`). Passive and server-side QUIC classifiers combine `max_idle_timeout` with initial flow-control windows to fingerprint non-authentic or modified clients.
2. **TLS 1.3 `key_share` Extension Group Order Fingerprinting (RFC 8446 §4.2.8, `0602` / `0597`):** Modern JA4 and server-side TLS 1.3 classifiers inspect not only `supported_groups` (`0x000a`) but the exact ordered sequence of `KeyShareEntry` named groups transmitted in the ClientHello `key_share` extension (`0x0033`)—specifically whether post-quantum hybrid `X25519MLKEM768` (`0x11ec`) precedes classical `X25519` (`0x001d`) and `secp256r1` (`0x0017`), plus GREASE key-share placement. Reordered, missing, or duplicated `key_share` groups trigger immediate handshake anomalies.
3. **Background Fetch Cross-Site Transfer & Quota Correlation (`0603` / `0598`):** `ServiceWorkerRegistration.backgroundFetch.fetch()` persists multi-megabyte downloads beyond tab closure. Without strict triple-key FPI scoping on job IDs, storage-quota accounting, and resumption sockets, embedded third-party workers can detect or collide with active fetches initiated under another top-level site.
4. **Web Locks Cross-Partition Contention Side Channel (`0604` / `0599`):** Even with prior storage-key and `steal`/`ifAvailable` guards (`0369`/`0364`, `0514`/`0509`), `navigator.locks.request()` and `navigator.locks.query()` across shared workers, iframes, and same-origin popups can leak cross-site presence or lock-hold timing if lock manager namespaces are not bound to triple-key FPI and isolated per profile.
5. **Shared Storage Cross-Site Key-Value & Worklet Leakage (`0605` / `0600`):** The Privacy Sandbox Shared Storage API (`window.sharedStorage.set()`, `selectURL()`, `run()`) is designed to share state across top-level sites. Under Prism Browser's strict Tor-aligned FPI model, unpartitioned shared-storage SQLite backing stores and cross-site worklet execution budgets directly violate first-party isolation and create deterministic cross-site tracking identifiers.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`), `prism::storage_quota`, and `prism::timing`:
1. **QUIC `max_idle_timeout` Anchor (`0601` / `0596`):** Add `ClampQuicMaxIdleTimeoutMs(raw_timeout_ms)` in `prism::tls` and lock QUIC `max_idle_timeout` (`0x01`) in QUICHE (`QuicConfig`) and Neqo (`Http3Session`) to the canonical `30000 ms` (`30 s`) anchor across desktop and mobile profiles, preventing battery-saver or host-network timeout drift.
2. **TLS 1.3 `key_share` Group Order Anchor (`0602` / `0597`):** Add `ValidateTlsKeyShareGroupOrder(groups_csv)` in `prism::tls` (exported via C-ABI symbol `#34`, `prism_tls_validate_key_share_groups`) leveraging `kGroupX25519MlKem768` (`0x11ec`), `kGroupX25519` (`0x001d`), `kGroupSecp256r1` (`0x0017`), and `kGroupSecp384r1` (`0x0018`) to validate and enforce canonical BoringSSL / NSS ClientHello `key_share` group ordering (`0x11ec,0x001d` for Chromium M159; `0x11ec,0x001d,0x0017` or `0x001d,0x0017` for Gecko 159) with zero duplicates or unknown groups.
3. **Triple-Key FPI for Background Fetch, Web Locks, and Shared Storage (`0603`–`0605` / `0598`–`0600`):** Bind every Background Fetch registration/resume store, Web Locks namespace (`LockManager`), and Shared Storage backing store/worklet budget strictly to:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$
   ensuring zero cross-site lock visibility, zero cross-site Background Fetch resumption sharing, and strict per-top-level-site Shared Storage partitioning.

| Wire / Partition Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **QUIC `max_idle_timeout` (`0x01`)** | `30000 ms` (canonical QUICHE) | `30000 ms` (canonical Neqo) | Clamped by `ClampQuicMaxIdleTimeoutMs` |
| **TLS 1.3 `key_share` Group Order** | `0x11ec,0x001d` (PQ hybrid + X25519) | `0x11ec,0x001d,0x0017` / `0x001d,0x0017` | Verified by `prism_tls_validate_key_share_groups` |
| **Background Fetch & Web Locks Scope** | Triple-key FPI job & lock isolation | Triple-key FPI job & lock isolation | Zero cross-site `query()` or resume correlation |
| **Shared Storage Worklet & Store** | Triple-key FPI isolated SQLite/worklet | Triple-key FPI isolated store/worklet | Eliminates cross-site Shared Storage tracking |

---

## 6. Audio, WebRTC, WebAssembly, ICU & ResizeObserver Hardening (`0606`–`0610` / `0601`–`0605`)

### Threat Model
1. **WebAudio `BiquadFilterNode.getFrequencyResponse()` DSP Precision Oracle (`0606` / `0601`):** Calling `biquad.getFrequencyResponse(frequencyHz, magResponse, phaseResponse)` evaluates complex rational transfer functions $H(e^{j\omega})$ over caller-supplied frequency vectors. Even with deterministic biquad coefficients (`0473`/`0468`), differences in `cos`/`sin`/`atan2`/`sqrt` libm implementations and FMA contraction across glibc, Apple libSystem, and MSVC UCRT produce reproducible ULP-level magnitude and phase hash divergence.
2. **WebRTC ICE Ephemeral `ufrag`/`pwd` Entropy & Reuse Leakage (`0607` / `0602`):** ICE session credentials (`ice-ufrag` / `ice-pwd` in SDP and STUN `USERNAME` attributes) that reuse PRNG state, exhibit short lengths, or persist across ICE restarts and peer connections within a profile allow STUN/TURN relays and remote peers to correlate sessions across top-level sites.
3. **WebAssembly Tail-Call Stack Limit Hardware Oracle (`0608` / `0603`):** The Wasm Tail-Call proposal (`return_call`, `return_call_indirect`) eliminates stack growth for tail-recursive frames, while mixed non-tail / host-boundary recursion still hits engine stack limits (`RangeError: Maximum call stack size exceeded`). Because native stack frame sizes differ across x86-64, ARM64, Windows, macOS, and Linux, probing exact recursion depth before stack overflow reveals host architecture and OS ABI.
4. **`Intl.ListFormat` Host Locale & Conjunction Fallback (`0609` / `0604`):** Calling `new Intl.ListFormat(undefined, { style: "long", type: "conjunction" | "disjunction" | "unit" }).format([...])` can fall back to the host OS locale or system ICU CLDR list patterns in worker/subframe contexts if not strictly pinned to the profile's anchored BCP-47 locale and bundled `icudtl.dat`.
5. **`ResizeObserverEntry` Subpixel & `devicePixelContentBoxSize` Oracle (`0610` / `0605`):** `ResizeObserverEntry.contentBoxSize`, `borderBoxSize`, and `devicePixelContentBoxSize` expose fractional CSS layout dimensions and exact physical device-pixel backing-store dimensions (`inlineSize`, `blockSize`). Observing a `100vw × 100vh` or subpixel-scaled element leaks unquantized host viewport chrome, scrollbar widths, and fractional display scaling (`1.25x`, `1.5x`, `1.75x`) despite Tor letterboxing on `window.innerWidth`/`innerHeight`.

### Clean-Room C++20 Architecture
Extending `prism::screen` (`engine/src_overlay/prism/screen/prism_screen_viewport.{h,cc}`), `prism::audio`, `prism::webrtc`, `prism::wasm_simd`, `prism::intl`, and `prism::privacy`:
1. **WebAudio `BiquadFilterNode` Frequency Response Clamp (`0606` / `0601`):** Quantize `magResponse` and `phaseResponse` outputs in `BiquadProcessor::GetFrequencyResponse()` / `BiquadFilterNode::GetFrequencyResponse()` onto canonical IEEE-754 `1e-5` steps (`magResponse` clamped to `[0.0, 1e6]`, `phaseResponse` clamped to $[-\pi, \pi]$, non-finite values mapped to `NaN` deterministically), neutralizing cross-platform libm and FMA drift.
2. **WebRTC ICE Ephemeral `ufrag`/`pwd` Entropy (`0607` / `0602`):** Enforce fresh OS-CSPRNG ephemeral `ice-ufrag` (`8` chars) and `ice-pwd` (`24` chars) generation per `RTCPeerConnection` and per ICE restart in `P2PTransportChannel` / `nr_ice_ctx`, bound to `(profile_id, top_level_site)` with zero cross-connection credential reuse.
3. **Wasm Tail-Call Stack Limit Anchor (`0608` / `0603`):** Enforce a fixed, architecture-independent Wasm call-stack and tail-call trampoline ceiling (`4096` logical frames for non-tail recursion, deterministic `return_call` frame reuse) in V8 (`WasmEngine`) and SpiderMonkey (`WasmInstance`) so x86-64 and ARM64 hosts throw identical stack-overflow boundaries.
4. **`Intl.ListFormat` Locale Anchor (`0609` / `0604`):** Pin default `Intl.ListFormat` locale resolution and CLDR list pattern lookup exclusively to `PrismRuntimeProfile::locale` and the bundled `icudtl.dat` via `prism::intl` across main-thread, iframe, and Worker contexts.
5. **`ResizeObserverEntry` Subpixel Quantization (`0610` / `0605`):** Add `QuantizeResizeObserverBox(raw_inline_size, raw_block_size, out_inline_size, out_block_size)` in `prism::screen` (exported via C-ABI symbol `#33`, `prism_screen_quantize_resize_box`) snapping `ResizeObserverEntry` `contentBoxSize`, `borderBoxSize`, and `devicePixelContentBoxSize` onto deterministic `0.5 px` canonical steps (and clamping viewport-spanning boxes to Tor `200×100` letterbox bounds).

---

## 7. C++20 Overlay Enhancements & `34`-Symbol C-ABI Design (`libprism_engine.so`)

### Wave 19 C++20 Overlay Enhancements (`engine/src_overlay/prism/`)
1. **`canvas` (`prism_canvas_farbler.{h,cc}`):** Builds on `QuantizeSvgTextLength()` and `CanvasFarbler` to add `QuantizeTextMetricsBoundingBox(raw_metric, dpr)` (`0.125 CSS px` canonical step grid) and `QuantizeComputedSvgTextLength(raw_length, step_px)` (`0.25 px` canonical step grid), eliminating Skia/CoreText/DirectWrite `actualBoundingBox*` and SVG `getComputedTextLength()` subpixel drift.
2. **`tls` (`prism_tls_ja4_profile.{h,cc}`):** Builds on `kGroupX25519MlKem768` (`0x11ec`), `kGroupX25519` (`0x001d`), `kGroupSecp256r1` (`0x0017`), `kGroupSecp384r1` (`0x0018`), and `TlsClientHelloProfile::key_share_groups` to add `ValidateTlsKeyShareGroupOrder(groups_csv)` (exported as C-ABI symbol `#34`, `prism_tls_validate_key_share_groups`) and `ClampQuicMaxIdleTimeoutMs(raw_timeout_ms)` (`30000 ms` canonical QUIC idle-timeout anchor).
3. **`screen` (`prism_screen_viewport.{h,cc}`):** Builds on `QuantizeLetterboxViewport()` and `VerifyViewportScaleCoherence()` to add `QuantizeResizeObserverBox(raw_inline_size, raw_block_size, out_inline_size, out_block_size)` (exported as C-ABI symbol `#33`, `prism_screen_quantize_resize_box`) snapping `ResizeObserverEntry` box dimensions onto deterministic `0.5 px` canonical steps coherent with Tor `200×100` letterboxing.

### Complete `34`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

`engine/ffi/libprism_engine.so` exposes a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). All `32` existing exports are empirically verified in `engine/ffi/prism_cabi.h` and `nm -D --defined-only engine/ffi/libprism_engine.so`. Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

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
| **33** | **`prism_screen_quantize_resize_box(raw_inline_size, raw_block_size, out_inline_size, out_block_size)`** | **Wave 19 Additive** | **`prism_screen_viewport` — quantizes `ResizeObserverEntry` `inlineSize`/`blockSize` onto deterministic `0.5 px` canonical steps coherent with Tor `200×100` letterboxing** |
| **34** | **`prism_tls_validate_key_share_groups(groups_csv)`** | **Wave 19 Additive** | **`prism_tls_ja4_profile` — validates canonical TLS 1.3 ClientHello `key_share` named-group order (`0x11ec,0x001d` Chromium / `0x11ec,0x001d,0x0017` Gecko) with zero duplicates** |

### Wave 19 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #33: Quantizes raw ResizeObserverEntry inlineSize and blockSize values
 * (in CSS px) onto deterministic 0.5 px canonical steps coherent with Tor
 * 200x100 letterboxing, writing the quantized dimensions into *out_inline_size
 * and *out_block_size.
 * Returns PRISM_OK (0) on success,
 * PRISM_ERR_INVALID_ARG (-1) if out_inline_size or out_block_size is NULL, or
 * if raw_inline_size / raw_block_size is NaN, Inf, or < 0.0. */
PRISM_CABI_EXPORT int32_t prism_screen_quantize_resize_box(
    double raw_inline_size,
    double raw_block_size,
    double* out_inline_size,
    double* out_block_size);

/* Symbol #34: Validates that a TLS 1.3 ClientHello key_share named-group
 * sequence (comma-separated IANA hex or canonical group identifiers, e.g.
 * "0x11ec,0x001d" for Chromium M159 or "0x11ec,0x001d,0x0017" /
 * "0x001d,0x0017" for Gecko 159) matches an authentic anchored engine wire
 * order with zero duplicate or unknown named groups.
 * Returns 1 if valid/coherent, 0 if incoherent/reordered,
 * PRISM_ERR_INVALID_ARG (-1) if groups_csv is NULL or empty. */
PRISM_CABI_EXPORT int32_t prism_tls_validate_key_share_groups(
    const char* groups_csv);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive:** Symbols `#1`–`#32` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#33`–`#34` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`34` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 19 patch (`0596`–`0610` Chromium, `0591`–`0605` Gecko), overlay enhancement (`canvas`, `tls`, `screen`), and C-ABI symbol addition (`#33`–`#34`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,215/1,215`** patches (`610` Chromium `0001`–`0610` + `605` Gecko `0001`–`0605`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `34`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies `34` exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/NaN C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
