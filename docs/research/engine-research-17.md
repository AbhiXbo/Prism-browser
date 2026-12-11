<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 17 Deep Research & Clean-Room Architecture (`1,155/1,155` Dual-Engine Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,155/1,155` Dual-Engine Clean-Room Patch Series** (`580` Chromium M159 `0001`–`0580` + `575` Gecko 159 `0001`–`0575`) and **`30`-Symbol Native C-ABI (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the verified Wave 16 `1,125/1,125` baseline (`v0.1.0-alpha.69`) by `+15` patches per engine (`+30` total) across twelve high-entropy native surfaces: **WebGPU storage texture format anchor**, **Canvas 2D blur kernel determinism**, **`FontFaceSet` bundled OS registry visibility**, **CSS `prefers-reduced-transparency` anchor**, **SVG `getPointAtLength` subpixel quantization**, **QUIC Initial padding & HTTP/3 GREASE cadence anchors**, **`fetch` `keepalive` / `ReportingObserver` / Navigation API FPI partitioning**, **WebAudio `DynamicsCompressor` reduction clamp**, **WebRTC stats codec `clockRate` anchor**, **Wasm `Memory` max pages hardware anchor**, **`Intl.Segmenter` ICU anchor**, and **`scrollend` RFP timing coarsening**, paired with C++20 overlay enhancements (`fonts`, `webgpu_wgsl`, `wasm_simd`) and the additive **`28 → 30` C-ABI expansion** (`prism_wasm_clamp_max_memory_pages`, `prism_fonts_verify_bundled_visibility`).

---

## 1. Milestone Baseline & Wave 17 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Verified Wave 16 Baseline (`v0.1.0-alpha.69`) | Wave 17 Target | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `565` patches (`0001`–`0565`) | **`580` patches (`0001`–`0580`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `560` patches (`0001`–`0560`) | **`575` patches (`0001`–`0575`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,125` clean-room patches | **`1,155` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`fonts`, `webgpu_wgsl`, `wasm_simd` Wave 17 enhancements) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `28` symbols (`prism_cabi.{h,cc}`) | **`30` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0580`) and Gecko (`0001`–`0575`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep.

---

## 2. Dual-Engine `1,155/1,155` Patch Series Blueprint (`0566`–`0580` Chromium / `0561`–`0575` Gecko)

Wave 17 introduces zero duplicate surfaces against the verified `1,125` patches, closing remaining GPU, rasterizer, typography, media-query, vector-geometry, QUIC/HTTP/3 wire, FPI navigation/reporting, audio-DSP, WebRTC telemetry, WebAssembly memory-bound, ICU segmentation, and scroll-compositor timing gaps beyond prior WebGPU (`0011`/`0008`, `0045`/`0039`, `0392`/`0387`, `0468`/`0463`, `0552`/`0547`), Canvas blur (`0097`/`0091`, `0112`/`0107`, `0437`/`0432`, `0553`/`0548`), font visibility (`0013`/`0009`, `0054`/`0046`, `0321`/`0316`, `0555`/`0550`), CSS reduced-transparency (`0247`/`0242`), SVG geometry (`0348`/`0343`, `0470`/`0465`), QUIC/HTTP/3 (`0030`/`0025`, `0065`/`0057`, `0262`/`0257`, `0432`/`0427`), FPI fetch/reporting/navigation (`0270`/`0265`, `0404`/`0399`, `0434`/`0429`, `0558`/`0553`), WebAudio (`0546`/`0541`, `0561`/`0556`), WebRTC (`0547`/`0542`, `0562`/`0557`), Wasm (`0022`/`0017`, `0430`/`0425`), `Intl.Segmenter` (`0237`/`0232`), and `visualViewport` timing (`0565`/`0560`).

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **WebGPU: Storage Texture Format** | `0566-blink-webgpu-storage-texture-format-anchor.patch` | `0561-dom-webgpu-storage-texture-format-anchor.patch` | `third_party/blink/renderer/modules/webgpu/gpu_device.cc` / `dom/webgpu/Device.cpp` | `webgpu_wgsl`, `webgpu`, `profile_loader` |
| **Canvas 2D: Blur Kernel** | `0567-blink-canvas2d-blur-kernel-determinism.patch` | `0562-dom-canvas2d-blur-kernel-determinism.patch` | `third_party/blink/renderer/modules/canvas/canvas2d/base_rendering_context_2d.cc` / `dom/canvas/CanvasRenderingContext2D.cpp` | `canvas`, `math`, `profile_loader` |
| **Fonts: `FontFaceSet` Visibility** | `0568-blink-fontfaceset-bundled-os-registry-visibility.patch` | `0563-layout-fontfaceset-bundled-os-registry-visibility.patch` | `third_party/blink/renderer/core/css/font_face_set.cc` / `layout/style/FontFaceSet.cpp` | `fonts`, `profile_loader` |
| **CSS: `prefers-reduced-transparency`** | `0569-blink-css-prefers-reduced-transparency-anchor.patch` | `0564-layout-css-prefers-reduced-transparency-anchor.patch` | `third_party/blink/renderer/core/css/media_values.cc` / `layout/style/nsMediaFeatures.cpp` | `keyboard_css`, `screen`, `profile_loader` |
| **SVG: `getPointAtLength` Quantize** | `0570-blink-svg-get-point-at-length-subpixel-quantize.patch` | `0565-dom-svg-get-point-at-length-subpixel-quantize.patch` | `third_party/blink/renderer/core/svg/svg_geometry_element.cc` / `dom/svg/SVGGeometryElement.cpp` | `rects`, `math`, `profile_loader` |
| **QUIC: Initial Packet Padding** | `0571-net-quic-initial-padding-frame-anchor.patch` | `0566-netwerk-quic-initial-padding-frame-anchor.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_packet_creator.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **HTTP/3: GREASE Cadence** | `0572-net-http3-grease-frame-cadence-anchor.patch` | `0567-netwerk-http3-grease-frame-cadence-anchor.patch` | `net/third_party/quiche/src/quiche/quic/core/http/quic_spdy_session.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **Fetch: `keepalive` FPI Partition** | `0573-content-fetch-keepalive-fpi-partition-key.patch` | `0568-netwerk-fetch-keepalive-fpi-partition-key.patch` | `content/browser/loader/keep_alive_url_loader_service.cc` / `dom/fetch/FetchDriver.cpp` | `storage`, `tls`, `profile_loader` |
| **Reporting: `ReportingObserver` FPI** | `0574-blink-reporting-observer-fpi-queue-isolation.patch` | `0569-dom-reporting-observer-fpi-queue-isolation.patch` | `third_party/blink/renderer/core/frame/reporting_context.cc` / `dom/reporting/ReportingUtils.cpp` | `storage`, `timing`, `profile_loader` |
| **Navigation API: FPI Partition** | `0575-blink-navigation-api-fpi-history-partition.patch` | `0570-dom-navigation-api-fpi-history-partition.patch` | `third_party/blink/renderer/core/navigation_api/navigation_api.cc` / `docshell/base/nsDocShell.cpp` | `storage`, `timing`, `profile_loader` |
| **WebAudio: Compressor Reduction** | `0576-blink-webaudio-dynamics-compressor-reduction-clamp.patch` | `0571-dom-webaudio-dynamics-compressor-reduction-clamp.patch` | `third_party/blink/renderer/modules/webaudio/dynamics_compressor_handler.cc` / `dom/media/webaudio/DynamicsCompressorNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: Stats Codec `clockRate`** | `0577-blink-webrtc-stats-codec-clockrate-anchor.patch` | `0572-dom-webrtc-stats-codec-clockrate-anchor.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_stats_report.cc` / `dom/media/webrtc/jsapi/PeerConnectionImpl.cpp` | `webrtc_codec`, `webrtc`, `profile_loader` |
| **Wasm: `Memory` Max Pages Anchor** | `0578-v8-wasm-memory-max-pages-hardware-anchor.patch` | `0573-js-wasm-memory-max-pages-hardware-anchor.patch` | `v8/src/wasm/wasm-objects.cc` / `js/src/wasm/WasmJS.cpp` | `wasm_simd`, `storage`, `profile_loader` |
| **Intl: `Intl.Segmenter` ICU Anchor** | `0579-v8-intl-segmenter-icu-locale-anchor.patch` | `0574-js-intl-segmenter-icu-locale-anchor.patch` | `v8/src/objects/js-segmenter.cc` / `js/src/builtin/intl/Segmenter.cpp` | `intl`, `timezone`, `profile_loader` |
| **Events: `scrollend` RFP Timing** | `0580-blink-scrollend-rfp-timing-coarsen.patch` | `0575-layout-scrollend-rfp-timing-coarsen.patch` | `third_party/blink/renderer/core/dom/document.cc` / `layout/generic/ScrollContainerFrame.cpp` | `timing`, `screen`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 17 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 17 Native Enforcement Mechanism | Backing Overlay Modules | Wave 17 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Anchors CSS `prefers-reduced-transparency` to canonical `no-preference`, coarsens `scrollend` event timestamps onto `16.67 ms` (`60 Hz`) RFP compositor boundaries, clamps `DynamicsCompressorNode.reduction` and `WebAssembly.Memory` max pages to profile tiers, and locks `Intl.Segmenter` ICU break-iterator behavior to the profile locale. | `keyboard_css`, `timing`, `audio`, `wasm_simd`, `intl` | `0569`, `0576`, `0578`–`0580` / `0564`, `0571`, `0573`–`0575` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Preserves Tor `200×100` letterboxed viewport geometry across `scrollend` scroll-container settlement and `Navigation API` scroll-restoration transitions so programmatic or user scroll commits never expose unquantized host viewport or scrollbar-gutter dimensions. | `screen`, `timing`, `rects` | `0575`, `0580` / `0570`, `0575` |
| **Tor Browser — First-Party Isolation (FPI)** | Extends triple-key FPI partitioning `(profile_id, top_level_site, frame_origin)` to `fetch(..., { keepalive: true })` out-of-band connection pools, `ReportingObserver` deprecation/intervention/CSP queues, and `window.navigation` history entries, closing cross-site beacon and history-state side channels. | `storage`, `tls`, `timing` | `0573`–`0575` / `0568`–`0570` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Enforces strict bundled OS font catalog visibility inside `document.fonts` (`FontFaceSet.check()`, `load()`, `values()`, `size`) so host-installed user fonts and cross-OS families (e.g., macOS `San Francisco` on a Windows 11 profile) are invisible and deterministically mapped to the active `TargetOS` bundle. | `fonts`, `profile_loader` | `0568` / `0563` |
| **Wayfern Clean-Room — Deterministic GPU / Canvas / SVG & Wire Coherence** | Anchors WebGPU storage texture formats to the active `GpuHardwareTier` allowlist, enforces deterministic Gaussian blur kernels in Canvas 2D, quantizes SVG `getPointAtLength()` subpixel coordinates, and aligns QUIC Initial padding and HTTP/3 GREASE cadence with real-device captures. | `webgpu_wgsl`, `canvas`, `rects`, `tls`, `math` | `0566`–`0567`, `0570`–`0572` / `0561`–`0562`, `0565`–`0567` |

---

## 4. Graphics, Typography, CSS & SVG Determinism (`0566`–`0570` / `0561`–`0565`)

### Threat Model
1. **WebGPU Storage Texture Format Fingerprinting (`0566` / `0561`):** While Wave 10 (`0468`/`0463`) clamped `maxStorageTexturesPerShaderStage`, probing `createBindGroupLayout()` and `createTexture({ usage: GPUTextureUsage.STORAGE_BINDING })` across optional storage formats (`bgra8unorm`, `rg32float`, `rgba16float`, `r32uint`, `rg11b10ufloat` read-write access) still distinguishes Metal Apple Silicon from Direct3D 12 NVIDIA/AMD and Vulkan Mesa drivers.
2. **Canvas 2D Blur Kernel & SIMD/GPU Drift (`0567` / `0562`):** Prior blur patches (`0097`/`0091`, `0437`/`0432`) addressed baseline `ctx.filter = "blur(...)"` readbacks, but multi-pass separable Gaussian blur kernels (`SkBlurImageFilter` in Skia/Chromium vs. `FilterNodeGaussianBlur` in Moz2D/Gecko) diverge across AVX2, NEON, Direct2D, and Metal backends on fractional radii (`blur(1.3px)`, `blur(2.7px)`), leaking host CPU/GPU rasterizer identity.
3. **`FontFaceSet` Bundled OS Registry Leakage (`0568` / `0563`):** Probing `document.fonts.check("12px 'Segoe UI'")`, `document.fonts.load()`, or iterating `document.fonts` in workers and iframes can reveal user-installed local fonts or host OS fonts that contradict the profile's `TargetOS` (`Windows 11`, `macOS 15 Sequoia`, `Ubuntu Linux`, `Android 15`).
4. **CSS `prefers-reduced-transparency` OS Accessibility Oracle (`0569` / `0564`):** Beyond Wave 5 (`0247`/`0242`), dynamic OS theme toggles (Windows Transparency Effects, macOS Reduce Transparency) propagated into `@media (prefers-reduced-transparency: reduce)` and `matchMedia()` across subframes expose host accessibility preferences.
5. **SVG `getPointAtLength` Subpixel Curve-Flattening Drift (`0570` / `0565`):** Calling `SVGGeometryElement.getPointAtLength(d)` on cubic Bézier `<path>` elements triggers engine- and FMA-dependent curve subdivision (`SkPathMeasure` vs. `gfx::Path::ComputePointAtLength`), leaking floating-point contraction differences across x86-64 and ARM64 CPUs.

### Clean-Room C++20 Architecture
Extending `prism::webgpu_wgsl` (`engine/src_overlay/prism/webgpu_wgsl/prism_webgpu_wgsl_limits.{h,cc}`), `prism::fonts` (`engine/src_overlay/prism/fonts/prism_fonts_metrics.{h,cc}`), `prism::canvas`, `prism::keyboard_css`, and `prism::rects`:
1. **WebGPU Storage Texture Format Anchor (`0566` / `0561`):** Add `StorageTextureFormatPolicy` and `VerifyStorageTextureFormatAnchor(tier, format, access_mode)` in `prism::webgpu_wgsl` so `GPUDevice::createBindGroupLayout` / `createTexture` validates storage-texture formats strictly against the active `GpuHardwareTier` and `GpuSupportedFeatures` mask (e.g., permitting `bgra8unorm` storage only when `GpuFeatureName::kBgra8unormStorage` is enabled for the anchored profile).
2. **Canvas 2D Blur Kernel Determinism (`0567` / `0562`):** Quantize `ctx.filter` Gaussian blur sigma onto `0.25 px` canonical steps, clamp maximum blur radius to a deterministic ceiling, disable FMA-dependent fast-box approximations in favor of canonical separable weights, and apply seeded domain-separated LSB perturbation via `prism::canvas::CanvasFarbler` on readback.
3. **`FontFaceSet` Bundled OS Registry Visibility (`0568` / `0563`):** Enhance `prism::fonts` with `VerifyFontFaceSetBundledVisibility(target_os, font_family, tier)` building on `VerifyBundledOsFontRegistry()`, `IsCrossOsFontLeak()`, and `kStrictBundledMaxFontCount = 24` / `kMaxExposedFontCount = 64`. Gate `FontFaceSet::check()`, `load()`, and local `src: local(...)` resolution so only fonts in the active `TargetOS` bundled catalog (plus page-downloaded `@font-face` web fonts) report visible, rejecting cross-OS leaks with zero fallback leakage.
4. **CSS `prefers-reduced-transparency` Anchor (`0569` / `0564`):** Lock `MediaValues::PrefersReducedTransparency()` (Chromium) and `nsMediaFeatures` reduced-transparency evaluation (Gecko) to `no-preference` under RFP, suppressing live host OS accessibility change broadcasts across top-level and subframe realms.
5. **SVG `getPointAtLength` Subpixel Quantization (`0570` / `0565`):** Route returned `DOMPoint` `(x, y)` coordinates from `SVGGeometryElement::getPointAtLength()` through `prism::rects` deterministic subpixel quantization (`1/64 px` grid with profile-seeded tie-breaking), eliminating FMA and curve-flattening divergence between x86-64 and ARM64 hosts.

---

## 5. QUIC / HTTP/3 Wire Coherence & FPI Navigation/Reporting Partitioning (`0571`–`0575` / `0566`–`0570`)

### Threat Model
1. **QUIC Initial Packet Padding Fingerprint (RFC 9000 §14.1, `0571` / `0566`):** RFC 9000 requires QUIC Initial UDP datagrams to be padded to at least `1,200` bytes, but real-world clients differ in exact Initial datagram size (`1,200` vs. `1,252` vs. `1,357` bytes) and `PADDING` frame placement. Proxy MTU clamping or non-canonical padding sizes create a passive UDP/QUIC fingerprint independent of TLS `JA4`.
2. **HTTP/3 GREASE Frame & Settings Cadence (RFC 9114 §7.2.8, `0572` / `0567`):** Chromium M159 and Gecko 159 emit reserved HTTP/3 GREASE `SETTINGS` identifiers (`0x1f * N + 0x21`) and GREASE frame types on control/request streams at distinct frequencies. Randomizing GREASE identifiers without matching engine cadence or emitting GREASE values outside the canonical `31*N + 33` progression diverges from genuine desktop captures.
3. **`fetch` `keepalive` Cross-Site Connection & Quota Leakage (`0573` / `0568`):** `fetch(url, { keepalive: true })` and `navigator.sendBeacon()` survive document unload via the browser-process `KeepAliveURLLoaderService` / `FetchDriver`. Without strict triple-key FPI scoping of the `64 KiB` inflight keepalive budget and socket pool, an embedded third-party origin can correlate pending keepalive quotas or connection reuse across Site A and Site B.
4. **`ReportingObserver` Cross-Partition Queue Leakage (`0574` / `0569`):** Unpartitioned deprecation, intervention, and CSP violation queues in `ReportingContext` / `ReportingUtils` can coalesce reports across same-origin iframes embedded under different top-level sites or leak precise delivery timestamps.
5. **Navigation API History-State Side Channel (`0575` / `0570`):** `window.navigation.entries()`, `currentEntry.id`, and `traverseTo()` in the W3C Navigation API must never share entry sequences, key UUIDs, or session-history state across FPI boundaries or profile switches, and must preserve letterboxed viewport metrics on history restoration.

### Clean-Room C++20 Architecture
Extending `prism::tls`, `prism::storage_quota`, and `prism::timing`:
1. **QUIC Initial Padding Anchor (`0571` / `0566`):** Lock outbound QUIC Initial UDP datagrams to engine-authentic padded sizes within the verified `[1200, 1452]` MTU envelope (`1252` bytes on Chromium M159 QUICHE; `1200` bytes on Gecko 159 Neqo) with contiguous trailing `PADDING` (`0x00`) frames.
2. **HTTP/3 GREASE Cadence Anchor (`0572` / `0567`):** Enforce valid RFC 9114 `0x1f * N + 0x21` GREASE `SETTINGS` identifiers and deterministic per-connection GREASE frame cadence derived from `(profile_seed, top_level_site)` matching Chromium M159 / Gecko 159 wire captures.
3. **Triple-Key FPI for `keepalive`, `ReportingObserver`, and Navigation API (`0573`–`0575` / `0568`–`0570`):** Bind the `64 KiB` keepalive inflight byte counter, `ReportingObserver` delivery queues, and `NavigationHistoryEntry` partitions strictly to:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$
   coarsening report delivery and `navigate` / `navigatesuccess` timestamps via `prism::timing::MonotonicTimingClamper`.

| Wire / Partition Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **QUIC Initial Datagram Size** | `1,252` bytes (contiguous trailing `0x00`) | `1,200` bytes (contiguous trailing `0x00`) | Bounded within `[1200, 1452]` MTU ceiling |
| **HTTP/3 GREASE Identifier Formula** | `0x1f * N + 0x21` (1 control `SETTINGS` + stream cadence) | `0x1f * N + 0x21` (canonical Neqo control `SETTINGS`) | Validated per RFC 9114 §7.2.8 |
| **`fetch` `keepalive` Budget Scope** | `64 KiB` per `(profile_id, top_level_site, origin)` | `64 KiB` per `(profile_id, top_level_site, origin)` | Zero cross-site quota or socket sharing |
| **`ReportingObserver` / Navigation API** | Triple-key FPI queue & entry isolation | Triple-key FPI queue & entry isolation | Coarsened delivery/transition timestamps |

---

## 6. Audio, WebRTC, WebAssembly, ICU & Event Timing Hardening (`0576`–`0580` / `0571`–`0575`)

### Threat Model
1. **WebAudio `DynamicsCompressorNode.reduction` Hardware Drift (`0576` / `0571`):** Classic AudioContext fingerprinting feeds a `TriangleOscillator` into a `DynamicsCompressorNode` and reads both rendered samples and the live `reduction` dB getter. Subtle SIMD/FMA differences in envelope-follower `exp()`/`pow()` arithmetic cause reproducible host-specific `reduction` values even when final `OfflineAudioContext` samples are farbled.
2. **WebRTC `RTCStatsReport` Codec `clockRate` Oracle (`0577` / `0572`):** Inspecting `RTCCodecStats` (`clockRate`, `channels`, `sdpFmtpLine`, `mimeType`) via `RTCPeerConnection.getStats()` can expose host-specific hardware encoder/decoder registrations (e.g., non-standard Opus/AV1/H.264/HEVC `clockRate` or channel descriptors) that contradict the profile's `webrtc_codec` capability table.
3. **WebAssembly `Memory` Max Pages Hardware RAM Probe (`0578` / `0573`):** Binary-searching `new WebAssembly.Memory({ initial: 1, maximum: N })` or `memory.grow()` until a `RangeError` is thrown reveals physical host RAM, 32-bit vs. 64-bit address-space guard-page reservations, and OS commit limits—bypassing `navigator.deviceMemory` anchoring.
4. **`Intl.Segmenter` ICU Version & Break-Iterator Fingerprinting (`0579` / `0574`):** Calling `new Intl.Segmenter(locale, { granularity: "grapheme" | "word" | "sentence" }).segment(probe)` on boundary Unicode sequences (Unicode 15/16 emoji ZWJ sequences, Thai/CJK word breaks) leaks the exact host ICU library version and locale fallback chain when `locale` is omitted or unsupported.
5. **`scrollend` Event Compositor Refresh-Rate Leakage (`0580` / `0575`):** The W3C `scrollend` event fires on the compositor frame immediately following inertial scroll completion. Measuring `scrollend.timeStamp - lastScroll.timeStamp` exposes host display refresh cadence (`60 Hz` vs. `120 Hz` ProMotion vs. `144 Hz` / `240 Hz` panels) and OS-specific kinetic deceleration curves.

### Clean-Room C++20 Architecture
Extending `prism::audio`, `prism::webrtc_codec`, `prism::wasm_simd` (`engine/src_overlay/prism/wasm_simd/prism_wasm_simd_threads.{h,cc}`), `prism::intl`, and `prism::timing`:
1. **WebAudio `DynamicsCompressor` Reduction Clamp (`0576` / `0571`):** Clamp `DynamicsCompressorNode.reduction` strictly to `[-20.0, 0.0]` dB and quantize to canonical `0.01 dB` deterministic buckets seeded by `(profile_seed, origin)` in `prism::audio`, eliminating FMA envelope-follower drift without distorting audible playback.
2. **WebRTC Stats Codec `clockRate` Anchor (`0577` / `0572`):** Normalize `RTCCodecStats.clockRate` inside `RTCStatsReport` / `PeerConnectionImpl` against `prism::webrtc_codec` canonical rates (`48000 Hz` for Opus, `90000 Hz` for VP8/VP9/AV1/H.264 video, `8000 Hz` for PCMU/PCMA), stripping host-only codec entries outside the anchored profile.
3. **Wasm `Memory` Max Pages Hardware Anchor (`0578` / `0573`):** Enhance `prism::wasm_simd` with `ClampWasmMaxMemoryPages(requested_pages, device_memory_gb, is_shared)` building on `kWasmPageSizeBytes = 65536U`, `kWasm32SpecMaxPages = 65536U`, and `WasmMemoryPolicy`. Cap non-shared and shared `WebAssembly.Memory` maximum page counts strictly to deterministic hardware-tier ceilings (`2 GiB` / `32,768` pages for `<= 4 GiB` profiles; `4 GiB` / `65,536` pages for `>= 8 GiB` non-shared profiles; `<= 16,384` pages for shared memories), preventing RAM-size binary-search probing.
4. **`Intl.Segmenter` ICU Anchor (`0579` / `0574`):** Resolve default `Intl.Segmenter` locales exclusively from `PrismRuntimeProfile::locale` via `prism::intl` and pin grapheme/word/sentence break rules to the bundled canonical ICU data table (`icudtl.dat`), never consulting host system ICU libraries.
5. **`scrollend` RFP Timing Coarsening (`0580` / `0575`):** Snap `scrollend` dispatch scheduling and `Event.timeStamp` onto canonical `60 Hz` (`16.67 ms`) RFP boundaries via `prism::timing::AlignSubframeCommitTimestamp()`, preserving letterboxed scroll-offset bounds and masking high-refresh-rate display cadences.

---

## 7. C++20 Overlay Enhancements & `30`-Symbol C-ABI Design (`libprism_engine.so`)

### Wave 17 C++20 Overlay Enhancements (`engine/src_overlay/prism/`)
1. **`fonts` (`prism_fonts_metrics.{h,cc}`):** Adds `VerifyFontFaceSetBundledVisibility(os_family, font_family, strict_bundled)` to validate `FontFaceSet` exposure strictly against the active `TargetOS` bundled catalog (`kStrictBundledMaxFontCount = 24`, `kMaxExposedFontCount = 64`) and reject cross-OS leaks (`IsCrossOsFontLeak()`).
2. **`webgpu_wgsl` (`prism_webgpu_wgsl_limits.{h,cc}`):** Adds `StorageTextureFormat` validation helpers anchoring `GPUTextureUsage.STORAGE_BINDING` format/access-mode support to `GpuHardwareTier` and `GpuSupportedFeatures` (`kBgra8unormStorage`, `kFloat32Filterable`).
3. **`wasm_simd` (`prism_wasm_simd_threads.{h,cc}`):** Adds `ClampWasmMaxMemoryPages(requested_pages, device_memory_gb, is_shared)` mapping `WebAssembly.Memory` page ceilings deterministically to anchored `device_memory_gb` tiers (`[1, 65536]` pages, `64 KiB` per page) independently of host physical RAM.

### Complete `30`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

`engine/ffi/libprism_engine.so` exposes a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). All `28` existing exports are empirically verified in `engine/ffi/prism_cabi.h` and `nm -D --defined-only engine/ffi/libprism_engine.so`. Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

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
| **29** | **`prism_wasm_clamp_max_memory_pages(requested_pages, device_memory_gb, is_shared, out_clamped_pages)`** | **Wave 17 Additive** | **`prism_wasm_simd_threads` — clamps `WebAssembly.Memory` max pages (`64 KiB`/page) to anchored `device_memory_gb` hardware-tier bounds** |
| **30** | **`prism_fonts_verify_bundled_visibility(os_family, font_name, strict_bundled)`** | **Wave 17 Additive** | **`prism_fonts_metrics` — verifies `FontFaceSet` bundled OS font visibility and rejects cross-OS font leaks** |

### Wave 17 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #29: Clamps a requested WebAssembly.Memory maximum page count (64 KiB/page)
 * to the deterministic hardware-tier ceiling for the anchored device_memory_gb profile
 * (respecting shared vs. non-shared bounds and kWasm32SpecMaxPages = 65536) and writes
 * the clamped page count into *out_clamped_pages.
 * Returns PRISM_OK (0) on success,
 * PRISM_ERR_INVALID_ARG (-1) if out_clamped_pages is NULL, requested_pages == 0,
 * or device_memory_gb <= 0. */
PRISM_CABI_EXPORT int32_t prism_wasm_clamp_max_memory_pages(
    uint32_t requested_pages,
    int32_t device_memory_gb,
    int32_t is_shared,
    uint32_t* out_clamped_pages);

/* Symbol #30: Verifies whether font_name is permitted to be visible through FontFaceSet
 * under the anchored os_family bundled OS font registry (rejecting cross-OS font leaks
 * and enforcing strict bundled catalog bounds when strict_bundled != 0).
 * Returns 1 if visible/coherent, 0 if hidden/blocked,
 * PRISM_ERR_INVALID_ARG (-1) if os_family or font_name is NULL or empty. */
PRISM_CABI_EXPORT int32_t prism_fonts_verify_bundled_visibility(
    const char* os_family,
    const char* font_name,
    int32_t strict_bundled);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive:** Symbols `#1`–`#28` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#29`–`#30` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`30` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 17 patch (`0566`–`0580` Chromium, `0561`–`0575` Gecko), overlay enhancement (`fonts`, `webgpu_wgsl`, `wasm_simd`), and C-ABI symbol addition (`#29`–`#30`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,155/1,155`** patches (`580` Chromium `0001`–`0580` + `575` Gecko `0001`–`0575`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `30`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies `30` exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/NaN C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
