<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 27 Deep Research & Clean-Room Architecture (`1,455/1,455` Dual-Engine & `50` C-ABI Symbols Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,455/1,455` Dual-Engine Clean-Room Patch Series** (**`730` Chromium M159** `0001`–`0730` + **`725` Gecko 159** `0001`–`0725`) and the **`50`-Symbol Native C-ABI Milestone (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the Wave 26 `1,425/1,425` baseline by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **`createImageBitmap` deterministic color conversion**, **WebGPU `GPUBuffer::mapAsync` timing coarsening**, **CSS `ScrollTimeline` progress quantization**, **`@font-face unicode-range` fallback probe blocking**, **SVG `<feTurbulence>` deterministic rasterization**, **QUIC `max_idle_timeout` (`0x01`) transport-parameter anchor**, **TLS Extended Master Secret (`0x0017`) / Renegotiation Info (`0xff01`) extension ordering**, **Private State Tokens (Trust Tokens) FPI partition**, **Topics API (`document.browsingTopics()`) FPI partition**, **Web Locks (`navigator.locks`) FPI partition**, **WebAudio `WaveShaperNode` oversampling determinism**, **WebRTC DTLS certificate fingerprint hash anchor**, **Wasm Tail-Call (`return_call`) stack depth clamp**, **`Intl.ListFormat` ICU/locale anchor**, and **`PerformanceNavigationTiming::activationStart` RFP timing coarsening**, paired with C++20 overlay enhancements (`webgpu_wgsl`, `webcodecs`, `ua`) and the additive **`48 → 50` C-ABI milestone expansion** (`prism_webgpu_clamp_workgroup_storage_bytes`, `prism_ua_clamp_hardware_concurrency`).

---

## 1. Milestone Baseline & Wave 27 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Wave 26 Baseline (`1,425/1,425` Milestone) | Wave 27 Target (`1,455/1,455` & `50` C-ABI Milestone) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `715` patches (`0001`–`0715`) | **`730` patches (`0001`–`0730`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `710` patches (`0001`–`0710`) | **`725` patches (`0001`–`0725`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,425` clean-room patches | **`1,455` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`webgpu_wgsl`, `webcodecs`, `ua` Wave 27 enhancements) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `48` symbols (`prism_cabi.{h,cc}`) | **`50` symbols (`+2` additive exports — `50` C-ABI Milestone)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0730`) and Gecko (`0001`–`0725`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, reaching **`1,455/1,455`** verified dual-engine clean-room patches and crossing the **`50` exported C-ABI symbols milestone** in Wave 27.

---

## 2. Dual-Engine `1,455/1,455` Patch Series Blueprint (`0716`–`0730` Chromium / `0711`–`0725` Gecko)

Wave 27 introduces zero duplicate surfaces against the Wave 26 `1,425` patch series, closing remaining `createImageBitmap()` ICC/color-space conversion and premultiplied-alpha rounding divergence, WebGPU `GPUBuffer::mapAsync()` DMA/staging-buffer readback timing oracles, CSS Scroll-Driven Animations (`ScrollTimeline` / `animation-timeline: scroll()`) fractional subpixel progress probes, `@font-face` `unicode-range` subsetting fallback probes that leak host font coverage, SVG `<feTurbulence>` Perlin-noise `float32`/SIMD lattice interpolation divergence, QUIC RFC 9000 `max_idle_timeout` (`0x01`) transport-parameter fingerprinting, TLS RFC 7627 `extended_master_secret` (`0x0017`) and RFC 5746 `renegotiation_info` (`0xff01`) ClientHello extension ordering contradictions, Private State Tokens (`Sec-Private-State-Token` / `hasPrivateToken()`) cross-site issuer redemption leakage, Topics API (`document.browsingTopics()` / `Sec-Browsing-Topics`) cross-site cohort inference, Web Locks API (`navigator.locks.request()` / `query()`) unpartitioned contention side channels, WebAudio `WaveShaperNode` `2x`/`4x` FIR oversampling filter and SIMD rounding drift, WebRTC DTLS `a=fingerprint` certificate hash algorithm and key-generation coherence gaps, WebAssembly Tail-Call (`return_call` / `return_call_indirect`) uncapped frame/trampoline depth probing, ICU `Intl.ListFormat` CLDR conjunction/disjunction pattern divergence, and `PerformanceNavigationTiming::activationStart` prerender activation sub-millisecond timing oracles.

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **Canvas: `createImageBitmap` Color Conversion** | `0716-blink-create-image-bitmap-color-conversion-deterministic.patch` | `0711-dom-create-image-bitmap-color-conversion-deterministic.patch` | `third_party/blink/renderer/core/imagebitmap/image_bitmap.cc` / `dom/canvas/ImageBitmap.cpp` | `canvas`, `webcodecs`, `profile_loader` |
| **WebGPU: `GPUBuffer::mapAsync` Coarsen** | `0717-blink-webgpu-buffer-map-async-timing-coarsen.patch` | `0712-dom-webgpu-buffer-map-async-timing-coarsen.patch` | `third_party/blink/renderer/modules/webgpu/gpu_buffer.cc` / `dom/webgpu/Buffer.cpp` | `webgpu`, `webgpu_wgsl`, `timing`, `profile_loader` |
| **CSS: `ScrollTimeline` Progress Quantize** | `0718-blink-css-scroll-timeline-progress-quantize.patch` | `0713-layout-css-scroll-timeline-progress-quantize.patch` | `third_party/blink/renderer/core/animation/scroll_timeline.cc` / `dom/animation/ScrollTimeline.cpp` | `keyboard_css`, `screen`, `profile_loader` |
| **Fonts: `@font-face unicode-range` Probe Block** | `0719-blink-font-face-unicode-range-fallback-probe-block.patch` | `0714-layout-font-face-unicode-range-fallback-probe-block.patch` | `third_party/blink/renderer/core/css/font_face_set.cc` / `gfx/thebes/gfxUserFontSet.cpp` | `fonts`, `profile_loader` |
| **SVG: `feTurbulence` Determinism** | `0720-blink-svg-fe-turbulence-deterministic.patch` | `0715-layout-svg-fe-turbulence-deterministic.patch` | `third_party/blink/renderer/core/svg/svg_fe_turbulence_element.cc` / `dom/svg/SVGFETurbulenceElement.cpp` | `canvas`, `math`, `profile_loader` |
| **QUIC: `max_idle_timeout` Anchor** | `0721-net-quic-max-idle-timeout-anchor.patch` | `0716-netwerk-quic-max-idle-timeout-anchor.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_config.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS: EMS / Renegotiation Info Order** | `0722-net-tls-ems-renegotiation-info-order-anchor.patch` | `0717-security-tls-ems-renegotiation-info-order-anchor.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **FPI: Private State Tokens Partition** | `0723-net-fpi-private-state-tokens-partition.patch` | `0718-netwerk-fpi-private-state-tokens-partition.patch` | `services/network/trust_tokens/trust_token_store.cc` / `netwerk/protocol/http/nsHttpChannel.cpp` | `storage`, `tls`, `profile_loader` |
| **FPI: Topics API Partition** | `0724-blink-fpi-topics-api-partition.patch` | `0719-dom-fpi-topics-api-partition.patch` | `components/browsing_topics/browsing_topics_service_impl.cc` / `dom/base/Document.cpp` | `storage`, `profile_loader` |
| **FPI: Web Locks Partition** | `0725-blink-fpi-web-locks-partition.patch` | `0720-dom-fpi-web-locks-partition.patch` | `content/browser/locks/lock_manager.cc` / `dom/locks/LockManager.cpp` | `storage`, `profile_loader` |
| **WebAudio: `WaveShaperNode` Oversampling** | `0726-blink-webaudio-waveshaper-oversampling-deterministic.patch` | `0721-dom-webaudio-waveshaper-oversampling-deterministic.patch` | `third_party/blink/renderer/modules/webaudio/wave_shaper_dsp_kernel.cc` / `dom/media/webaudio/WaveShaperNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: DTLS Fingerprint Hash Anchor** | `0727-blink-webrtc-dtls-fingerprint-hash-anchor.patch` | `0722-dom-webrtc-dtls-fingerprint-hash-anchor.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_certificate.cc` / `dom/media/webrtc/jsapi/RTCCertificate.cpp` | `webrtc`, `webrtc_codec`, `tls`, `profile_loader` |
| **Wasm: Tail-Call Stack Depth Clamp** | `0728-v8-wasm-tail-call-stack-depth-clamp.patch` | `0723-js-wasm-tail-call-stack-depth-clamp.patch` | `v8/src/wasm/baseline/liftoff-compiler.cc` / `js/src/wasm/WasmBaselineCompile.cpp` | `wasm_simd`, `profile_loader` |
| **Intl: `ListFormat` Locale Anchor** | `0729-v8-intl-list-format-icu-locale-anchor.patch` | `0724-js-intl-list-format-icu-locale-anchor.patch` | `v8/src/objects/js-list-format.cc` / `js/src/builtin/intl/ListFormat.cpp` | `intl`, `profile_loader` |
| **Timing: `activationStart` RFP Coarsen** | `0730-blink-timing-navigation-activation-start-coarsen.patch` | `0725-dom-timing-navigation-activation-start-coarsen.patch` | `third_party/blink/renderer/core/timing/performance_navigation_timing.cc` / `dom/performance/PerformanceNavigationTiming.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 27 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 27 Native Enforcement Mechanism | Backing Overlay Modules | Wave 27 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Coarsens WebGPU `GPUBuffer::mapAsync()` readback settlement and `PerformanceNavigationTiming::activationStart` onto `16.67 ms` (`60 Hz`) RFP compositor ticks, clamps Wasm Tail-Call (`return_call`) recursion/trampoline depth to a deterministic ceiling, pins `Intl.ListFormat` CLDR conjunction/disjunction patterns to the bundled ICU revision, and clamps `navigator.hardwareConcurrency` via `prism_ua_clamp_hardware_concurrency` (`#50`). | `webgpu`, `timing`, `wasm_simd`, `intl`, `ua` | `0717`, `0728`–`0730` / `0712`, `0723`–`0725` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Quantizes CSS `ScrollTimeline` scroll progress onto deterministic `0.005` (`0.5%`) steps and enforces deterministic `createImageBitmap()` color conversion (`sRGB` / `display-p3`) and IEEE-754 `float32` SVG `<feTurbulence>` Perlin-noise rasterization so fractional DPR, host color-management LUTs, or letterbox viewport edges never leak. | `canvas`, `webcodecs`, `keyboard_css`, `math`, `screen` | `0716`, `0718`, `0720` / `0711`, `0713`, `0715` |
| **Tor Browser — First-Party Isolation (FPI)** | Partitions Private State Tokens (Trust Token issuer redemption vaults and `Sec-Private-State-Token` headers), Topics API epoch/history classifiers (`document.browsingTopics()`), and Web Locks (`navigator.locks`) lock-name namespaces strictly under `(profile_id, top_level_site, frame_origin)` with zero cross-site join paths. | `storage`, `tls` | `0723`–`0725` / `0718`–`0720` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Intercepts `@font-face` `unicode-range` subsetted fallback resolution in `FontFaceSet` and `gfxUserFontSet`, preventing attackers from pairing empty/narrow `unicode-range` descriptors with unbundled host fallback fonts to probe installed OS scripts, emoji revisions, or CJK/Indic font packs. | `fonts` | `0719` / `0714` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / WebRTC / Wire Coherence** | Anchors QUIC RFC 9000 `max_idle_timeout` (`0x01`) (`30000 ms` canonical browser ceiling), locks TLS RFC 7627 `extended_master_secret` (`0x0017`) and RFC 5746 `renegotiation_info` (`0xff01`) ClientHello wire ordering, enforces deterministic `WaveShaperNode` `2x`/`4x` FIR oversampling, anchors WebRTC DTLS `a=fingerprint` to `sha-256` ECDSA P-256 certificates, and clamps WebGPU workgroup storage via `prism_webgpu_clamp_workgroup_storage_bytes` (`#49`). | `webgpu_wgsl`, `tls`, `audio`, `webrtc`, `webrtc_codec` | `0721`–`0722`, `0726`–`0727` / `0716`–`0717`, `0721`–`0722` |

---

## 4. Canvas `createImageBitmap`, WebGPU `mapAsync`, CSS `ScrollTimeline`, Fonts `unicode-range` & SVG `feTurbulence` Determinism (`0716`–`0720` / `0711`–`0715`)

### Threat Model
1. **`createImageBitmap()` Color Conversion & Premultiplication Divergence (`0716` / `0711`):** Calling `createImageBitmap(source, { colorSpaceConversion: "default" | "none", premultiplyAlpha: "premultiply" | "none" })` on an ICC-tagged PNG/JPEG, `VideoFrame`, or wide-gamut `Blob` invokes platform color-management transforms (`skcms` / `qcms` / CoreGraphics / Windows WCS) and YUV-to-RGB matrix conversions. Differences in host monitor ICC profiles, `sRGB` vs. `Display-P3` transfer-function LUTs, and premultiplied-alpha rounding (`floor` vs. round-to-nearest-even) cause subsequent `drawImage()` + `getImageData()` readbacks to fingerprint the host display pipeline and OS color engine.
2. **WebGPU `GPUBuffer::mapAsync()` Readback Timing Oracle (`0717` / `0712`):** Even when `GPUQueue::onSubmittedWorkDone()` and `timestamp-query` are coarsened, scripts map `GPUBufferUsage.MAP_READ` staging buffers via `await stagingBuffer.mapAsync(GPUMapMode.READ)` immediately after `copyBufferToBuffer()`. Uncoarsened promise resolution exposes PCIe vs. unified-memory DMA latency (distinguishing Apple Silicon UMA from discrete PCIe GPUs), VRAM bandwidth tiers, and shared-memory IPC wakeup jitter.
3. **CSS `ScrollTimeline` Fractional Progress Probing (`0718` / `0713`):** CSS Scroll-Driven Animations (`new ScrollTimeline({ source, axis })` and `animation-timeline: scroll()`) drive `Animation.currentTime` (`CSSUnitValue` in percent) continuously from scroll offset divided by scrollable overflow range. Subpixel layout differences, OS overlay-scrollbar thickness (`0 px` macOS vs. `15–17 px` Windows), and fractional DPR rounding leak exact viewport dimensions and host scrollbar geometry—undermining `200×100` letterboxing.
4. **`@font-face unicode-range` Fallback Probe Bypass (`0719` / `0714`):** Attackers define a remote `@font-face` whose `unicode-range` covers a single dummy codepoint (e.g., `U+0020`) and stack a target probe codepoint (e.g., obscure Emoji 16.0, macOS `Apple Symbols`, Windows `Segoe Fluent Icons`, or regional CJK extensions) alongside it. When the browser falls back past the `@font-face` range to the host system font stack, measuring glyph advance widths or `FontFaceSet` load triggers enumerates unbundled host OS fonts without ever calling `local()`.
5. **SVG `<feTurbulence>` Deterministic Rasterization Drift (`0720` / `0715`):** SVG `<feTurbulence type="fractalNoise|turbulence" baseFrequency="..." numOctaves="..." seed="...">` synthesizes procedural Perlin gradient noise using a Lehmer PRNG (`16807` multiplier) and bicubic Hermite interpolation ($s(t) = t^2(3 - 2t)$). Subtle divergences in `float32` vs. `double` accumulation, FMA contraction, `stitchTiles="stitch"` wrap-around rounding, and Skia (`SkPerlinNoiseShader`) vs. Moz2D (`FilterNodeSoftware`) SIMD lanes yield distinct SHA-256 pixel hashes per CPU ISA and browser engine.

### Clean-Room C++20 Architecture
Extending `prism::canvas` (`engine/src_overlay/prism/canvas/prism_canvas_farbler.{h,cc}`), `prism::webcodecs` (`engine/src_overlay/prism/webcodecs/prism_webcodecs_hardware.{h,cc}`), `prism::webgpu_wgsl` (`engine/src_overlay/prism/webgpu_wgsl/prism_webgpu_wgsl_limits.{h,cc}`), `prism::timing`, `prism::keyboard_css`, `prism::fonts`, and `prism::math`:
1. **`createImageBitmap()` Deterministic Color Conversion (`0716` / `0711`):** Route all `ImageBitmap` decode and color-space conversion paths in `image_bitmap.cc` and `ImageBitmap.cpp` through `prism::canvas` and `prism::webcodecs`, ignoring host-monitor ICC profiles, canonicalizing `"default"` color conversion to exact IEEE-754 IEC 61966-2-1 `sRGB` (or anchored `display-p3` only when the profile explicitly declares P3 gamut), enforcing deterministic BT.709 YUV-to-RGB coefficients for `VideoFrame` inputs, and applying canonical round-to-nearest-even alpha premultiplication.
2. **WebGPU `GPUBuffer::mapAsync()` Timing Coarsening (`0717` / `0712`):** Gate `GPUBuffer::mapAsync()` completion callbacks inside `gpu_buffer.cc` and `Buffer.cpp` through `prism::timing` (`QuantizeRafTimestampMs` / `CoarsenSubframeCommitMs`), snapping staging-buffer readback promise settlement onto deterministic `16.67 ms` (`60 Hz`) RFP compositor boundaries so DMA/UMA readback latencies cannot separate discrete PCIe GPUs from unified-memory SoCs.
3. **CSS `ScrollTimeline` Progress Quantization (`0718` / `0713`):** Quantize `ScrollTimeline` normalized scroll progress inside `scroll_timeline.cc` and `ScrollTimeline.cpp` via `prism::keyboard_css` and `prism::screen` onto deterministic `0.005` (`0.5%`, `200` discrete buckets within `[0.0, 1.0]`) steps while snapping scroll-range extents to canonical letterbox-coherent integer CSS pixels.
4. **`@font-face unicode-range` Fallback Probe Blocking (`0719` / `0714`):** Route `unicode-range` fallback font selection inside `font_face_set.cc` and `gfxUserFontSet.cpp` through `prism::fonts` (`VerifyBundledOsFontRegistry`), restricting every codepoint falling outside a webfont's `unicode-range` strictly to the profile's bundled OS font catalog (`kStrictBundled` / `kStandardOs`) and returning canonical `.notdef` metrics for unbundled host-only codepoints.
5. **SVG `<feTurbulence>` Deterministic Rasterization (`0720` / `0715`):** Enforce strict IEEE-754 `float32` round-to-nearest-even Perlin-noise evaluation with FMA contraction disabled, canonical Lehmer PRNG state initialization, and deterministic Hermite curve clamping (`[0.0f, 1.0f]` with `-0.0f` normalization) inside `svg_fe_turbulence_element.cc` and `SVGFETurbulenceElement.cpp` via `prism::math` and `prism::canvas`.

---

## 5. QUIC `max_idle_timeout`, TLS Extension Ordering & FPI Private State Tokens / Topics API / Web Locks (`0721`–`0725` / `0716`–`0720`)

### Threat Model
1. **QUIC `max_idle_timeout` (`0x01`) Transport Parameter Fingerprinting (`0721` / `0716`):** Under RFC 9000 §18.2, QUIC endpoints advertise `max_idle_timeout` (transport parameter ID `0x01`, variable-length integer milliseconds) in the Initial packet's TLS `quic_transport_parameters` extension. Non-canonical values (e.g., `10000 ms`, `60000 ms`, `120000 ms`, or `0` disabled) diverge from authentic Chromium M159 QUICHE (`30000 ms` handshake / active ceiling) and Gecko 159 Neqo (`30000 ms`) defaults, enabling passive QUIC edge fingerprinting.
2. **TLS Extended Master Secret (`0x0017`) & Renegotiation Info (`0xff01`) Extension Ordering (`0722` / `0717`):** RFC 7627 `extended_master_secret` (`0x0017`) and RFC 5746 `renegotiation_info` (`0xff01`, empty 1-byte `0x00` payload on initial ClientHello) appear in every authentic browser ClientHello alongside TLS 1.3 `supported_versions`. While Chromium M159 BoringSSL permutes non-GREASE extension positions deterministically per connection (preserving both `0x0017` and `0xff01` presence), Gecko 159 NSS emits `extended_master_secret` (`0x0017`) and `renegotiation_info` (`0xff01`) in a fixed canonical ClientHello wire order (`server_name`, `extended_master_secret`, `renegotiation_info`, `supported_groups`, `ec_point_formats`, ...). Omitting either extension or violating engine-specific ordering breaks JA4 and raw ClientHello parity.
3. **Private State Tokens (Trust Tokens) Cross-Site FPI Leakage (`0723` / `0718`):** Private State Tokens (`fetch(..., { privateToken: { operation: "token-request" | "token-redemption" | "send-redemption-record" } })` and `document.hasPrivateToken(issuer)`) are explicitly designed to carry blind-signed cryptographic tokens issued on Site A and redeemed on Site B to assert anti-fraud status across origins. Without First-Party Isolation, issuer token buckets and redemption records act as cross-site bit channels (e.g., encoding cohort bits across multiple cooperating issuers).
4. **Topics API Cross-Site FPI Cohort Leakage (`0724` / `0719`):** `document.browsingTopics()` and HTTP `Sec-Browsing-Topics` / `Observe-Browsing-Topics` headers compute weekly interest-taxonomy topics from the user's global browsing history across unrelated top-level sites and expose them to embedded third-party callers. Even with 5% random noise, unpartitioned multi-epoch topic vectors accumulate enough entropy across origins to re-identify users across sites.
5. **Web Locks API (`navigator.locks`) Cross-Site Contention Side Channel (`0725` / `0720`):** `navigator.locks.request(name, ...)` and `navigator.locks.query()` coordinate asynchronous mutexes across tabs and workers of the same origin. If third-party iframes share an unpartitioned lock-manager namespace keyed only by `frame_origin`, a third-party tracker embedded on Site A and Site B can hold named locks on Site A and probe `ifAvailable: true` contention on Site B to link simultaneous browsing sessions in real time.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota` (`engine/src_overlay/prism/storage/prism_storage_quota.{h,cc}`):
1. **QUIC `max_idle_timeout` (`0x01`) Anchor (`0721` / `0716`):** Enforce the canonical RFC 9000 `max_idle_timeout = 30000 ms` transport parameter ceiling inside `QuicConfig` (`quic_config.cc`) and `Http3Session` (`Http3Session.cpp`) via `prism::tls`, coherent with `prism_quic_validate_transport_params_order` (`#44`).
2. **TLS `extended_master_secret` (`0x0017`) & `renegotiation_info` (`0xff01`) Order Anchor (`0722` / `0717`):** Enforce mandatory presence of `0x0017` and `0xff01` (with canonical `0x00` initial payload) and verify engine-faithful ClientHello wire positioning (canonical NSS fixed adjacency for Gecko 159; authentic BoringSSL extension set and permutation invariants for Chromium M159) inside `ssl_client_socket_impl.cc` and `nsNSSIOLayer.cpp` via `prism::tls`.
3. **Private State Tokens, Topics API & Web Locks FPI Partition (`0723`–`0725` / `0718`–`0720`):** Bind every Private State Token issuer vault and redemption record (`trust_token_store.cc` / `nsHttpChannel.cpp`), every Topics API observation/epoch store (`browsing_topics_service_impl.cc` / `Document.cpp`, returning an empty cross-site topic set across distinct top-level sites), and every Web Locks manager registry (`lock_manager.cc` / `LockManager.cpp`) to the strict FPI partition key:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$

| Wire / FPI Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **QUIC `max_idle_timeout` (`0x01`)** | `30000 ms` canonical (QUICHE) | `30000 ms` canonical (Neqo) | Validated via `prism::tls` & `#44` |
| **TLS `0x0017` (EMS) & `0xff01` (RI)** | Present, BoringSSL permutation invariants | Present, fixed NSS wire adjacency (`0x0017` → `0xff01`) | Verified via `prism::tls` wire validator |
| **Private State Tokens & Topics API** | FPI-partitioned / cross-site token & topic join blocked | FPI-partitioned / empty cross-site cohort | Enforced via `prism::storage_quota` FPI key |
| **Web Locks (`navigator.locks`)** | FPI-partitioned per `(profile, top_site, frame_origin)` | FPI-partitioned per `(profile, top_site, frame_origin)` | Bound to `ComputePartitionedStorageKeyHash` |

---

## 6. WebAudio `WaveShaperNode`, WebRTC DTLS Fingerprint, Wasm Tail-Call, `Intl.ListFormat` & `activationStart` Hardening (`0726`–`0730` / `0721`–`0725`)

### Threat Model
1. **WebAudio `WaveShaperNode` Oversampling Determinism Drift (`0726` / `0721`):** Setting `WaveShaperNode.oversample = "2x"` or `"4x"` inserts polyphase FIR upsampling and downsampling filters (`UpSampler` / `DownSampler` convolution kernels) around the non-linear waveshaping lookup curve. Because Blink and Gecko use different FFT/direct-convolution FIR paths and SIMD FMA instructions (`vfmadd231ps` on x86-64 AVX2 vs. `fmla` on ARM64 NEON), feeding a deterministic `OscillatorNode` through a `WaveShaperNode` in `OfflineAudioContext` produces hardware-dependent sample hashes.
2. **WebRTC DTLS Certificate Fingerprint Hash Anchor (`0727` / `0722`):** `RTCPeerConnection.generateCertificate()` and SDP `a=fingerprint:<hash-func> <digest>` expose the DTLS certificate's digest algorithm and public-key parameters. Non-canonical digest algorithms (e.g., `sha-1`, `sha-512`), mismatched default key types (RSA-2048 when authentic modern browsers default to ECDSA P-256), or leaked persistent certificate fingerprints across profiles enable cross-session WebRTC identity correlation.
3. **WebAssembly Tail-Call (`return_call`) Stack Depth Probing (`0728` / `0723`):** WebAssembly Tail Calls (`return_call`, `return_call_indirect`, `return_call_ref`) eliminate stack growth on direct Wasm-to-Wasm tail recursion, yet cross-module, host-import, or indirect trampoline paths still consume bounded stack/fuel frames or trigger engine-specific OSR/tier-up thresholds. Probing mixed tail-call + non-tail-call recursion depth exposes host OS thread-stack limits (`1 MiB` Windows vs. `8 MiB` Linux/macOS) and JIT frame-layout geometry.
4. **`Intl.ListFormat` ICU/CLDR Locale Pattern Leakage (`0729` / `0724`):** `Intl.ListFormat` (ECMA-402) formats lists across `type: "conjunction" | "disjunction" | "unit"` and `style: "long" | "short" | "narrow"` using CLDR `listPatterns` tables. Host-linked ICU/CLDR versions diverge on Oxford-comma defaults, narrow unit separators, and non-English conjunction rules (e.g., Spanish `y`/`e`, Arabic, Japanese `、`), exposing host OS ICU build revisions.
5. **`PerformanceNavigationTiming::activationStart` Sub-Millisecond Timing Oracle (`0730` / `0725`):** Under Speculation Rules prerendering, `PerformanceNavigationTiming.activationStart` records the high-resolution timestamp between background prerender fetch start and user-initiated page activation. Uncoarsened sub-millisecond `activationStart` values reveal fine-grained OS compositor/input dispatch latency, background CPU throttling, and whether a site was speculated across navigation boundaries.

### Clean-Room C++20 Architecture
Extending `prism::audio`, `prism::math`, `prism::webrtc`, `prism::webrtc_codec`, `prism::wasm_simd`, `prism::intl`, and `prism::timing`:
1. **WebAudio `WaveShaperNode` Oversampling Determinism (`0726` / `0721`):** Enforce strict IEEE-754 `float32` accumulation with FMA contraction disabled in `WaveShaperDSPKernel` (`wave_shaper_dsp_kernel.cc`) and `WaveShaperNode` (`WaveShaperNode.cpp`) for `"2x"` and `"4x"` oversampling passes via `prism::audio` and `prism::math`, applying canonical `[-1.0f, 1.0f]` curve interpolation clamping and `-0.0f` normalization prior to `AudioBuffer` output.
2. **WebRTC DTLS Fingerprint Hash Anchor (`0727` / `0722`):** Lock default WebRTC DTLS certificates inside `rtc_certificate.cc` and `RTCCertificate.cpp` via `prism::webrtc` and `prism::tls` to ephemeral per-profile ECDSA P-256 (`namedCurve: "P-256"`) keys with canonical `sha-256` `a=fingerprint` digests (rejecting weak `sha-1` or non-canonical hash downgrades and preventing cross-profile certificate reuse).
3. **Wasm Tail-Call Stack Depth Clamp (`0728` / `0723`):** Enforce a deterministic Wasm Tail-Call / mixed-frame recursion ceiling (`kMaxWasmTailCallStackDepth = 4096` logical frames for non-elided/trampoline frames, coherent with Wave 26 EH clamping) inside V8 (`v8/src/wasm/baseline/liftoff-compiler.cc`) and SpiderMonkey (`js/src/wasm/WasmBaselineCompile.cpp`) via `prism::wasm_simd`, ensuring uniform `RangeError` overflow behavior across all host OS thread-stack sizes.
4. **`Intl.ListFormat` ICU/Locale Anchor (`0729` / `0724`):** Pin `Intl.ListFormat` CLDR `listPatterns` resolution inside `v8/src/objects/js-list-format.cc` and `js/src/builtin/intl/ListFormat.cpp` strictly to the bundled Prism ICU data package and anchored profile locale via `prism::intl`.
5. **`PerformanceNavigationTiming::activationStart` RFP Coarsening (`0730` / `0725`):** Route `PerformanceNavigationTiming::activationStart()` inside `performance_navigation_timing.cc` and `PerformanceNavigationTiming.cpp` through `prism::timing` (`QuantizeRafTimestampMs`), snapping non-zero prerender activation offsets onto deterministic `16.67 ms` (`60 Hz`) RFP compositor boundaries while preserving `0.0` for non-prerendered navigations.

---

## 7. C++20 Overlay Enhancements & `50`-Symbol C-ABI Milestone (`libprism_engine.so`)

### Wave 27 C++20 Overlay Enhancements (`engine/src_overlay/prism/`)
1. **`webgpu_wgsl` (`prism_webgpu_wgsl_limits.{h,cc}`):** Builds on `GpuSupportedLimits`, `VerifyShaderSubgroupCoherence()`, `VerifyStorageTextureFormatAnchor()`, and `ClampComputeWorkgroupInvocations()` to add `ClampWorkgroupStorageBytes(std::uint32_t raw_bytes, std::uint32_t* out_bytes)` (backing C-ABI `#49`, `prism_webgpu_clamp_workgroup_storage_bytes`), clamping WebGPU `maxComputeWorkgroupStorageSize` onto canonical real-device tiers (`16384`, `32768`, `49152`, `65536` bytes within `[16384, 65536]` B; snapping non-canonical driver-specific ceilings such as `28672` or `32760` to the nearest lower canonical tier with a `16384` B WebGPU spec floor).
2. **`webcodecs` (`prism_webcodecs_hardware.{h,cc}`):** Builds on `PrismWebCodecsHardwarePolicy`, `NormalizeHardwareProfile()`, `IsHardwareVideoCodecAllowedForOs()`, and `ClampMaxConcurrentDecoders()` to add `VerifyImageBitmapColorConversionCoherence(TargetOs os, std::string_view color_space)` and `CanonicalizeVideoFrameColorMatrix(std::string_view raw_matrix)` ensuring `createImageBitmap()` and `VideoFrame` YUV-to-RGB color conversions adhere strictly to anchored `srgb`/`display-p3` and BT.709 matrices without leaking host GPU color-management LUTs.
3. **`ua` (`prism_ua_metadata.{h,cc}`):** Builds on `BuildUserAgentMetadata()`, `BuildHttpClientHintHeaders()`, `VerifyHttpJsParity()`, `BuildCoherentAcceptLanguageHeader()`, and `VerifyClientHintsOsCoherence()` to add `ClampHardwareConcurrency(std::uint32_t raw_cores, std::uint32_t* out_cores)` (backing C-ABI `#50`, `prism_ua_clamp_hardware_concurrency`), clamping `navigator.hardwareConcurrency` onto canonical real-device logical-core tiers (`2`, `4`, `8`, `16` within `[2, 16]` cores; collapsing unusual physical topologies such as `6`, `10`, `12`, `20`, `24`, or `32+` cores onto coherent mass-market buckets so CPU core counts cannot uniquely stratify users).

### Complete `50`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

`engine/ffi/libprism_engine.so` reaches the **`50`-symbol C-ABI milestone** via a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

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
| 44 | `prism_quic_validate_transport_params_order(params_csv)` | Implemented | `prism_tls_ja4_profile` — validates canonical QUIC RFC 9000 transport parameter ID wire ordering (including `max_idle_timeout` `0x01`, `initial_max_data` `0x04`, and `max_ack_delay` `0x0b`) for Chromium M159 QUICHE and Gecko 159 Neqo with zero duplicates |
| 45 | `prism_canvas_clamp_text_metrics_px(raw_px, out_px)` | Implemented | `prism_canvas_farbler` — clamps and quantizes Canvas 2D `TextMetrics` (`actualBoundingBox*`, `fontBoundingBox*`) values onto deterministic `0.25 px` steps within `[-100000.0, 100000.0] px` |
| 46 | `prism_http3_validate_qpack_table_cap(raw_cap, out_cap)` | Implemented | `prism_tls_ja4_profile` — validates and clamps HTTP/3 RFC 9204 `SETTINGS_QPACK_MAX_TABLE_CAPACITY` (`0x01`) against canonical browser anchors (`65536` B for Chromium M159 QUICHE / Gecko 159 Neqo) |
| 47 | `prism_webgl2_clamp_uniform_vectors(raw_vectors, out_vectors)` | Wave 26 Baseline | `prism_webgl2_shader_precision` — clamps WebGL2 `MAX_VERTEX_UNIFORM_VECTORS` / `MAX_FRAGMENT_UNIFORM_VECTORS` onto canonical real-device power-of-two tiers (`256`, `512`, `1024`, `2048`, `4096`) within `[256, 4096]` |
| 48 | `prism_storage_quantize_quota_mb(raw_mb, out_mb)` | Wave 26 Baseline | `prism_storage_quota` — quantizes reported `navigator.storage.estimate().quota` (in MB) onto deterministic `256 MB` steps within `[256, 1048576] MB` (`256 MB` floor, `1 TB` ceiling) |
| **49** | **`prism_webgpu_clamp_workgroup_storage_bytes(raw_bytes, out_bytes)`** | **Wave 27 Additive** | **`prism_webgpu_wgsl_limits` — clamps WebGPU `maxComputeWorkgroupStorageSize` onto canonical real-device tiers (`16384`, `32768`, `49152`, `65536` B) within `[16384, 65536]` B** |
| **50** | **`prism_ua_clamp_hardware_concurrency(raw_cores, out_cores)`** | **Wave 27 Additive (`50` Milestone)** | **`prism_ua_metadata` — clamps `navigator.hardwareConcurrency` onto canonical real-device logical-core tiers (`2`, `4`, `8`, `16`) within `[2, 16]` cores** |

### Wave 27 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #49: Clamps a raw WebGPU maxComputeWorkgroupStorageSize value
 * (in bytes) onto canonical real-device tiers (16384, 32768, 49152, 65536)
 * within [16384, 65536] bytes (16 KiB WebGPU spec floor, 64 KiB ceiling),
 * writing the anchored tier into *out_bytes.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_bytes is NULL or raw_bytes == 0. */
PRISM_CABI_EXPORT int32_t prism_webgpu_clamp_workgroup_storage_bytes(
    uint32_t raw_bytes,
    uint32_t* out_bytes);

/* Symbol #50 (50-Symbol C-ABI Milestone): Clamps a raw logical CPU core
 * count (navigator.hardwareConcurrency) onto canonical real-device tiers
 * (2, 4, 8, 16) within [2, 16] logical cores, writing the anchored core
 * count into *out_cores.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_cores is NULL or raw_cores == 0. */
PRISM_CABI_EXPORT int32_t prism_ua_clamp_hardware_concurrency(
    uint32_t raw_cores,
    uint32_t* out_cores);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive (`50`-Symbol Milestone):** Symbols `#1`–`#48` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#49`–`#50` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`50` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 27 patch (`0716`–`0730` Chromium, `0711`–`0725` Gecko), overlay enhancement (`webgpu_wgsl`, `webcodecs`, `ua`), and C-ABI symbol addition (`#49`–`#50`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,455/1,455`** patches (**`730` Chromium M159** `0001`–`0730` + **`725` Gecko 159** `0001`–`0725`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `50`-Symbol C-ABI Milestone Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies **`50`** exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/zero C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
