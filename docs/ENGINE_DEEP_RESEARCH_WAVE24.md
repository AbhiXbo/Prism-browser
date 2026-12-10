<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 24 Deep Research & Clean-Room Architecture (`1,365/1,365` Dual-Engine Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,365/1,365` Dual-Engine Clean-Room Patch Series** (`685` Chromium M159 `0001`–`0685` + `680` Gecko 159 `0001`–`0680`) and **`44`-Symbol Native C-ABI (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the Wave 23 `1,335/1,335` baseline by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **WebGPU texture format tier anchor**, **Canvas 2D `getContextAttributes` `desynchronized`/`colorSpace` anchor**, **CSS `prefers-contrast` & `forced-colors` OS anchor**, **`FontFaceSet::check`/`load` bundled OS font registry clamp**, **SVG `feDisplacementMap` subpixel quantization**, **QUIC `max_idle_timeout`/`initial_max_data` transport parameter anchor**, **TLS 1.3 `status_request` OCSP & SCT extension order anchor**, **Attribution Reporting FPI header strip**, **Shared Storage worklet FPI disable**, **`fetchLater`/`keepalive` FPI partition**, **WebAudio `AnalyserNode` FFT bin quantization**, **WebRTC `RTCSctpTransport` `maxMessageSize` anchor**, **Wasm Exception Handling stack trace clamp**, **`Intl.Segmenter` ICU/locale boundary anchor**, and **`PerformanceNavigationTiming` `activationStart`/`criticalCHRestart` RFP coarsening**, paired with C++20 overlay enhancements (`audio`, `fonts`, `tls`) and the additive **`42 → 44` C-ABI expansion** (`prism_webaudio_clamp_fft_bin_db`, `prism_quic_validate_transport_params_order`).

---

## 1. Milestone Baseline & Wave 24 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Wave 23 Baseline (`1,335/1,335` Milestone) | Wave 24 Target (`1,365/1,365` Milestone) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `670` patches (`0001`–`0670`) | **`685` patches (`0001`–`0685`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `665` patches (`0001`–`0665`) | **`680` patches (`0001`–`0680`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,335` clean-room patches | **`1,365` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`audio`, `fonts`, `tls` Wave 24 enhancements) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `42` symbols (`prism_cabi.{h,cc}`) | **`44` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0685`) and Gecko (`0001`–`0680`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, reaching **`1,365/1,365`** verified dual-engine clean-room patches in Wave 24.

---

## 2. Dual-Engine `1,365/1,365` Patch Series Blueprint (`0671`–`0685` Chromium / `0666`–`0680` Gecko)

Wave 24 introduces zero duplicate surfaces against the Wave 23 `1,335` patch series, closing remaining WebGPU texture format capability-tier probing (`texture-compression-bc`/`etc2`/`astc`, `rg11b10ufloat-renderable`, `bgra8unorm-storage`, `float32-filterable`, `texture-formats-tier1`/`tier2`), Canvas 2D `getContextAttributes()` `desynchronized` scanout-path and `colorSpace` swapchain negotiation leaks, coupled CSS `prefers-contrast` + `forced-colors` + system-color keyword OS accessibility probes, `FontFaceSet::check()` / `FontFaceSet::load()` host-font presence probing, SVG `<feDisplacementMap>` fractional subpixel bilinear interpolation drift, QUIC RFC 9000 `max_idle_timeout` (`0x01`) / `initial_max_data` (`0x04`) ceiling and transport-parameter wire-order fingerprinting, TLS 1.3 `status_request` (`0x0005`, OCSP stapling) and `signed_certificate_timestamp` (`0x0012`, CT SCT) ClientHello extension ordering contradictions, network-layer Attribution Reporting FPI header leakage, Shared Storage worklet (`addModule`/`run`/`selectURL`) cross-site FPI bypasses, `fetchLater()` / `fetch(..., { keepalive: true })` cross-site deferred-beacon quota and connection-pool leaks, WebAudio `AnalyserNode` FFT bin micro-ULP divergence, WebRTC `RTCSctpTransport.maxMessageSize` JS/SDP buffer-size fingerprinting, WebAssembly Exception Handling (`WebAssembly.Exception` `{ traceStack: true }`) JIT/tiering stack-trace leakage, ICU `Intl.Segmenter` UAX #29 break-iterator dictionary revision leakage, and `PerformanceNavigationTiming` `activationStart` / `criticalCHRestart` sub-millisecond prerender and Critical-CH timing oracles beyond prior storage-texture anchors (`0468`/`0463`, `0566`/`0561`), individual `prefers-contrast`/`forced-colors` guards (`0241`/`0236`, `0242`/`0237`, `0438`/`0433`, `0455`/`0450`), `feDisplacementMap` determinism (`0470`/`0465`), QUIC transport parameter baselines (`0030`/`0044`, `0262`/`0257`), OCSP/SCT cache isolation (`0268`/`0263`, `0272`/`0267`, `0417`/`0412`), Attribution/Shared Storage/keepalive guards (`0404`/`0399`, `0420`/`0415`, `0496`/`0491`, `0498`/`0493`), `AnalyserNode` FFT floor determinism (`0059`/`0052`, `0229`/`0224`, `0347`/`0342`), SCTP data-channel guards (`0517`/`0512`), `Intl.Segmenter` locale anchoring (`0237`/`0232`, `0442`/`0437`), and navigation timing / Critical-CH guards (`0183`/`0178`, `0413`/`0408`, `0511`/`0506`).

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **WebGPU: Texture Format Tier** | `0671-blink-webgpu-texture-format-tier-anchor.patch` | `0666-dom-webgpu-texture-format-tier-anchor.patch` | `third_party/blink/renderer/modules/webgpu/gpu_adapter.cc` / `dom/webgpu/Adapter.cpp` | `webgpu_wgsl`, `webgpu`, `profile_loader` |
| **Canvas: `getContextAttributes` Anchor** | `0672-blink-canvas-getcontextattributes-desync-colorspace-anchor.patch` | `0667-dom-canvas-getcontextattributes-desync-colorspace-anchor.patch` | `third_party/blink/renderer/modules/canvas/canvas2d/canvas_rendering_context_2d.cc` / `dom/canvas/CanvasRenderingContext2D.cpp` | `canvas`, `screen`, `profile_loader` |
| **CSS: `prefers-contrast` & `forced-colors`** | `0673-blink-css-prefers-contrast-forced-colors-os-anchor.patch` | `0668-layout-css-prefers-contrast-forced-colors-os-anchor.patch` | `third_party/blink/renderer/core/css/media_values.cc` / `layout/style/nsMediaFeatures.cpp` | `keyboard_css`, `screen`, `profile_loader` |
| **Fonts: `FontFaceSet::check`/`load` Clamp** | `0674-blink-fontfaceset-check-load-bundled-os-registry-clamp.patch` | `0669-layout-fontfaceset-check-load-bundled-os-registry-clamp.patch` | `third_party/blink/renderer/core/css/font_face_set.cc` / `layout/style/FontFaceSet.cpp` | `fonts`, `profile_loader` |
| **SVG: `feDisplacementMap` Subpixel** | `0675-blink-svg-fedisplacementmap-subpixel-quantize.patch` | `0670-dom-svg-fedisplacementmap-subpixel-quantize.patch` | `third_party/blink/renderer/core/svg/svg_fe_displacement_map_element.cc` / `dom/svg/SVGFEDisplacementMapElement.cpp` | `canvas`, `math`, `rects`, `profile_loader` |
| **QUIC: `max_idle_timeout` / `initial_max_data`** | `0676-net-quic-idle-timeout-initial-max-data-anchor.patch` | `0671-netwerk-quic-idle-timeout-initial-max-data-anchor.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_config.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS 1.3: `status_request` OCSP & SCT Order** | `0677-net-tls13-status-request-ocsp-sct-order-anchor.patch` | `0672-security-tls13-status-request-ocsp-sct-order-anchor.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **FPI: Attribution Reporting Header Strip** | `0678-net-attribution-reporting-fpi-header-strip.patch` | `0673-netwerk-attribution-reporting-fpi-header-strip.patch` | `services/network/attribution/attribution_request_helper.cc` / `netwerk/protocol/http/nsHttpChannel.cpp` | `storage`, `tls`, `profile_loader` |
| **FPI: Shared Storage Worklet Disable** | `0679-blink-shared-storage-worklet-fpi-disable.patch` | `0674-dom-shared-storage-worklet-fpi-disable.patch` | `third_party/blink/renderer/modules/shared_storage/shared_storage_worklet.cc` / `dom/base/Window.cpp` | `storage`, `profile_loader` |
| **FPI: `fetchLater` / `keepalive` Partition** | `0680-blink-fetchlater-keepalive-fpi-partition.patch` | `0675-dom-fetchlater-keepalive-fpi-partition.patch` | `third_party/blink/renderer/core/fetch/fetch_manager.cc` / `dom/fetch/Fetch.cpp` | `storage`, `tls`, `profile_loader` |
| **WebAudio: `AnalyserNode` FFT Quantize** | `0681-blink-webaudio-analyser-fft-bin-quantize.patch` | `0676-dom-webaudio-analyser-fft-bin-quantize.patch` | `third_party/blink/renderer/modules/webaudio/analyser_handler.cc` / `dom/media/webaudio/AnalyserNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: `RTCSctpTransport` `maxMessageSize`** | `0682-blink-webrtc-sctp-transport-max-message-size-anchor.patch` | `0677-dom-webrtc-sctp-transport-max-message-size-anchor.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_sctp_transport.cc` / `dom/media/webrtc/jsapi/RTCSctpTransport.cpp` | `webrtc_codec`, `webrtc`, `profile_loader` |
| **Wasm: Exception Handling Stack Clamp** | `0683-v8-wasm-exception-handling-stack-trace-clamp.patch` | `0678-js-wasm-exception-handling-stack-trace-clamp.patch` | `v8/src/wasm/wasm-objects.cc` / `js/src/wasm/WasmException.cpp` | `wasm_simd`, `profile_loader` |
| **Intl: `Segmenter` ICU Boundary Anchor** | `0684-v8-intl-segmenter-icu-locale-boundary-anchor.patch` | `0679-js-intl-segmenter-icu-locale-boundary-anchor.patch` | `v8/src/objects/js-segmenter.cc` / `js/src/builtin/intl/Segmenter.cpp` | `intl`, `profile_loader` |
| **Timing: `activationStart` / `criticalCHRestart`** | `0685-blink-perf-nav-timing-activation-criticalch-rfp-coarsen.patch` | `0680-dom-perf-nav-timing-activation-criticalch-rfp-coarsen.patch` | `third_party/blink/renderer/core/timing/performance_navigation_timing.cc` / `dom/performance/PerformanceNavigationTiming.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 24 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 24 Native Enforcement Mechanism | Backing Overlay Modules | Wave 24 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Anchors CSS `prefers-contrast` (`no-preference`) & `forced-colors` (`none`) with canonical system colors, clamps Wasm Exception Handling stack traces (`<= 32` frames, zero JIT tier labels), pins `Intl.Segmenter` UAX #29 break iterators to the bundled ICU revision, and coarsens `PerformanceNavigationTiming` `activationStart` / `criticalCHRestart` onto `16.67 ms` / `0.1 ms` RFP ticks. | `keyboard_css`, `wasm_simd`, `intl`, `timing` | `0673`, `0683`–`0685` / `0668`, `0678`–`0680` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Anchors Canvas 2D `getContextAttributes()` (`desynchronized: false`, OS-coherent `colorSpace`) and quantizes SVG `<feDisplacementMap>` displacement offsets and bilinear sampling coordinates onto deterministic `0.25 px` steps so offscreen/filtered compositing never exposes fractional letterbox margins or host display scanout characteristics. | `canvas`, `screen`, `math`, `rects` | `0672`, `0675` / `0667`, `0670` |
| **Tor Browser — First-Party Isolation (FPI)** | Strips all `Attribution-Reporting-*` headers at the network layer across redirects and pings, unconditionally disables `SharedStorageWorklet` (`addModule`/`run`/`selectURL`) with zero cross-site persistence, and partitions `fetchLater()` / `keepalive` deferred beacon queues and `64 KiB` byte budgets under `(profile_id, top_level_site, frame_origin)`. | `storage`, `tls` | `0678`–`0680` / `0673`–`0675` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Clamps `FontFaceSet::check()` and `FontFaceSet::load()` queries against `prism::fonts` (`VerifyFontFaceSetCheckLoadAllowed` / `VerifyBundledOsFontRegistry`) so local `@font-face` and Unicode-range availability probes expose strictly the profile's bundled OS font tier (`kStrictBundled` / `kStandardOs`) with zero cross-OS or host-installed font leakage. | `fonts` | `0674` / `0669` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / WebRTC / Wire Coherence** | Anchors WebGPU texture format capability tiers to `GpuHardwareTier`, validates QUIC RFC 9000 transport parameter wire order (`max_idle_timeout`/`initial_max_data`) via `prism_quic_validate_transport_params_order`, locks TLS 1.3 `status_request` (`0x0005`) & SCT (`0x0012`) extension ordering, quantizes WebAudio `AnalyserNode` FFT bins via `prism_webaudio_clamp_fft_bin_db`, and anchors `RTCSctpTransport.maxMessageSize` (`262144` bytes). | `webgpu_wgsl`, `tls`, `audio`, `webrtc_codec` | `0671`, `0676`–`0677`, `0681`–`0682` / `0666`, `0671`–`0672`, `0676`–`0677` |

---

## 4. Graphics, Canvas, CSS, Fonts & SVG Determinism (`0671`–`0675` / `0666`–`0670`)

### Threat Model
1. **WebGPU Texture Format Capability-Tier Probing (`0671` / `0666`):** Beyond storage-texture limits (`0468`/`0463`) and storage-texture format lists (`0566`/`0561`), `GPUAdapter.features` and `GPUDevice.createTexture()` expose fine-grained texture format capability tiers: compressed formats (`texture-compression-bc` on desktop D3D12/Vulkan/Metal vs. `texture-compression-etc2`/`astc` on mobile/Apple Silicon), `rg11b10ufloat-renderable`, `bgra8unorm-storage`, `float32-filterable`, `float32-blendable`, `depth32float-stencil8`, and `texture-formats-tier1`/`tier2`. Enumerating the exact bitmask of supported texture format features or probing `createTexture()` validation failures fingerprints the exact physical GPU architecture and driver generation.
2. **Canvas 2D `getContextAttributes()` `desynchronized` & `colorSpace` Swapchain Probing (`0672` / `0667`):** Calling `canvas.getContext("2d", { desynchronized: true, colorSpace: "display-p3" })` followed by `ctx.getContextAttributes()` returns the actual runtime-negotiated attributes. Low-latency `desynchronized` scanout succeeds only on specific OS/compositor combinations (Windows DirectComposition overlays, ChromeOS, Android SurfaceFlinger) and falls back to `false` on macOS/Wayland/software renderers; similarly, `colorSpace` negotiation reveals whether the host display and GPU swapchain support wide-gamut P3 rendering.
3. **CSS `prefers-contrast` & `forced-colors` Coupled OS Accessibility Probing (`0673` / `0668`):** While individual media-query overrides exist (`0241`/`0236`, `0242`/`0237`, `0438`/`0433`, `0455`/`0450`), fingerprinters cross-check `matchMedia("(prefers-contrast: more)")`, `matchMedia("(forced-colors: active)")`, and computed CSS system color keywords (`Canvas`, `CanvasText`, `LinkText`, `Highlight`, `AccentColor`, `ButtonFace`) on hidden probe elements. Any inconsistency between media-query state and resolved system-color RGB triples exposes Windows High Contrast themes, macOS Increase Contrast, or Linux GTK/Qt accessibility palettes.
4. **`FontFaceSet::check()` & `FontFaceSet::load()` Host Font Registry Probing (`0674` / `0669`):** Even when local font enumeration APIs are restricted, scripts invoke `document.fonts.check("12px 'HostInstalledFont'")` or `document.fonts.load("12px 'HostInstalledFont'", "A")` alongside `src: local(...)` CSS `@font-face` rules to test whether arbitrary host-installed or cross-OS fonts exist in the system font resolver. Response timing and boolean/Promise resolution leak exact host OS font installations and user-installed creative/enterprise font packs.
5. **SVG `feDisplacementMap` Subpixel Bilinear Interpolation Drift (`0675` / `0670`):** Beyond basic `feDisplacementMap` determinism (`0470`/`0465`), evaluating $P'(x, y) \leftarrow P(x + \text{scale} \cdot (X_C(x, y) - 0.5),\; y + \text{scale} \cdot (Y_C(x, y) - 0.5))$ with fractional `scale` attributes and gradient displacement maps produces subpixel sampling offsets where Skia's fixed-point bilinear filter, Moz2D's float32 interpolation, and platform SIMD rounding diverge by `1`–`3` LSBs per RGBA channel when rasterized to `<canvas>`.

### Clean-Room C++20 Architecture
Extending `prism::fonts` (`engine/src_overlay/prism/fonts/prism_fonts_metrics.{h,cc}`), `prism::webgpu_wgsl`, `prism::canvas`, `prism::keyboard_css`, `prism::screen`, and `prism::math`:
1. **WebGPU Texture Format Tier Anchor (`0671` / `0666`):** Pin `GPUAdapter.features` texture format tier flags (`texture-compression-bc`, `texture-compression-etc2`, `texture-compression-astc`, `rg11b10ufloat-renderable`, `bgra8unorm-storage`, `float32-filterable`, `texture-formats-tier1`/`tier2`) and `GPUDevice::createTexture()` format-usage validation strictly to the profile's `GpuHardwareTier` matrix inside `GPUAdapter` and `dom::webgpu::Adapter` via `prism::webgpu_wgsl`.
2. **Canvas 2D `getContextAttributes` `desynchronized`/`colorSpace` Anchor (`0672` / `0667`):** Force `desynchronized: false` (disabling low-latency OS scanout oracle paths) and anchor `colorSpace` negotiation strictly to the OS-coherent profile setting (`srgb` on Windows/Ubuntu/Android baseline, `srgb` or `display-p3` on anchored macOS Sequoia captures verified via `prism_canvas_validate_color_space`) inside `CanvasRenderingContext2D::getContextAttributes` and `dom::CanvasRenderingContext2D::GetContextAttributes`.
3. **CSS `prefers-contrast` & `forced-colors` OS Anchor (`0673` / `0668`):** Lock `prefers-contrast` to `no-preference`, `forced-colors` to `none`, and resolve CSS system color keywords (`Canvas`, `CanvasText`, `LinkText`, `Highlight`, `AccentColor`) to a canonical OS-anchored light-theme palette inside `MediaValues` and `nsMediaFeatures` via `prism::keyboard_css`, suppressing host accessibility theme change broadcasts.
4. **`FontFaceSet::check`/`load` Bundled OS Font Registry Clamp (`0674` / `0669`):** Add `VerifyFontFaceSetCheckLoadAllowed(TargetOS target_os, std::string_view font_family, FontRegistryTier tier)` and `ClampFontFaceSetQueryResult(...)` in `prism::fonts` (`prism_fonts_metrics.{h,cc}`) gating `FontFaceSet::check()` and `FontFaceSet::load()` inside `font_face_set.cc` and `FontFaceSet.cpp` strictly to the profile's bundled OS font catalog (`kStrictBundled` / `kStandardOs`) plus document-loaded web fonts, returning `false` / empty resolved set for any unbundled or cross-OS font family.
5. **SVG `feDisplacementMap` Subpixel Quantization (`0675` / `0670`):** Quantize `feDisplacementMap` `scale` and computed per-pixel displacement offsets onto deterministic `0.25 px` subpixel steps with unified clamp-to-edge coordinate bounds and `+0.0f` subnormal flushing inside `SVGFEDisplacementMapElement` via `prism::math` and `prism::canvas`.

---

## 5. QUIC / TLS 1.3 Wire Coherence & FPI Attribution / Shared Storage / `fetchLater` Isolation (`0676`–`0680` / `0671`–`0675`)

### Threat Model
1. **QUIC `max_idle_timeout` / `initial_max_data` & Transport Parameter Order Fingerprinting (`0676` / `0671`):** During the QUIC Initial handshake (RFC 9000 §18.2), clients advertise `max_idle_timeout` (`0x01`) and `initial_max_data` (`0x04`) alongside stream-limit and migration parameters in an engine-distinct wire order. Authentic Chromium M159 QUICHE advertises `max_idle_timeout = 30000 ms` and `initial_max_data = 15728640` (`15 MiB`), whereas authentic Gecko 159 Neqo advertises `max_idle_timeout = 30000 ms` and `initial_max_data = 10485760` (`10 MiB`). Permuted, duplicated, or out-of-range transport parameter sequences immediately expose modified or non-standard QUIC stacks at edge load balancers.
2. **TLS 1.3 `status_request` (OCSP) & `signed_certificate_timestamp` (SCT) Extension Order Fingerprinting (`0677` / `0672`):** ClientHello extensions `status_request` (`0x0005`, RFC 6066) and `signed_certificate_timestamp` (`0x0012`, RFC 6962) carry engine-specific presence and ordering signatures: Chromium M159 (BoringSSL) advertises both `0x0005` and `0x0012` (subject to BoringSSL's deterministic per-handshake extension permutation), whereas Gecko 159 (NSS) emits `0x0005` in a fixed canonical position and omits `0x0012` unless CT is explicitly negotiated. Missing, duplicated, or cross-engine-mismatched OCSP/SCT extensions break JA4/TLS wire coherence.
3. **Attribution Reporting FPI Header Leakage (`0678` / `0673`):** Even when JS-level Attribution Reporting APIs are suppressed (`0420`/`0415`), HTML `attributionsrc` attributes, `fetch(..., { attributionReporting })`, and HTTP redirect chains emit `Attribution-Reporting-Eligible` and `Attribution-Reporting-Support` request headers and process `Attribution-Reporting-Register-Source` / `Attribution-Reporting-Register-Trigger` response headers, enabling cross-site conversion tracking outside Tor FPI boundaries.
4. **Shared Storage Worklet Cross-Site FPI Bypass (`0679` / `0674`):** `window.sharedStorage.worklet.addModule()`, `run()`, and `selectURL()` execute cross-origin JavaScript inside an isolated worklet with read/write access to origin-scoped shared storage persisted across unrelated first-party top-level sites, leaking cross-site identity bits through fenced-frame selection and aggregation budgets.
5. **`fetchLater()` / `keepalive` Deferred-Beacon Cross-Site FPI Leakage (`0680` / `0675`):** `window.fetchLater(url, { activateAfter })` queues deferred HTTP beacons that fire after document unload or timeout, sharing a browser-wide `64 KiB` pending-beacon quota and HTTP/2/HTTP/3 connection pools with `fetch(..., { keepalive: true })`. Unpartitioned beacon queues allow an embedded third-party iframe to probe cross-site quota exhaustion or correlate unload beacons across unrelated top-level origins.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota` (`engine/src_overlay/prism/storage/prism_storage_quota.{h,cc}`):
1. **QUIC `max_idle_timeout` / `initial_max_data` & Wire-Order Anchor (`0676` / `0671`):** Add `ValidateQuicTransportParamsOrder(params_csv)` (exported via C-ABI symbol `#44`, `prism_quic_validate_transport_params_order`) and `ClampQuicIdleTimeoutAndInitialMaxData(...)` in `prism::tls`, enforcing canonical RFC 9000 transport parameter ID lists (`0x01,0x04,0x05,0x06,0x07,0x08,0x09,0x0e,0x0f,0x20` Chromium QUICHE / `0x01,0x04,0x05,0x06,0x07,0x08,0x09,0x0e,0x20` Gecko Neqo, zero duplicates) and canonical `max_idle_timeout` (`30000 ms`) / `initial_max_data` (`15728640` Chromium / `10485760` Gecko) ceilings inside `QuicConfig` and `Http3Session`.
2. **TLS 1.3 `status_request` OCSP & SCT Extension Order Anchor (`0677` / `0672`):** Add `ValidateTlsOcspSctExtensionOrder(...)` in `prism::tls` locking `status_request` (`0x0005`) and `signed_certificate_timestamp` (`0x0012`) ClientHello wire presence, empty-responder-list OCSP payload format, and canonical ordering inside `SSLClientSocketImpl` and `nsNSSIOLayer`.
3. **Network-Layer Attribution Reporting Strip, Shared Storage Worklet Disable & `fetchLater`/`keepalive` FPI Partition (`0678`–`0680` / `0673`–`0675`):** Strip all `Attribution-Reporting-*` request and response headers in `AttributionRequestHelper` and `nsHttpChannel`; reject `SharedStorageWorklet` `addModule`/`run`/`selectURL` with zero network fetch or SQLite state; and partition every `fetchLater()` / `keepalive` pending queue, `64 KiB` byte budget, and socket pool under the strict FPI partition key:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$

| Wire / FPI Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **QUIC `max_idle_timeout` (`0x01`) / `initial_max_data` (`0x04`)** | `30000 ms` / `15728640 B` (QUICHE) | `30000 ms` / `10485760 B` (Neqo) | Validated by `prism_quic_validate_transport_params_order` |
| **TLS 1.3 `status_request` (`0x0005`) & SCT (`0x0012`)** | Both `0x0005` + `0x0012` (BoringSSL) | `0x0005` canonical (NSS) | Verified by `ValidateTlsOcspSctExtensionOrder` |
| **Attribution Reporting & Shared Storage Worklet** | Headers stripped / Worklet disabled | Headers stripped / Worklet disabled | Enforced via `prism::storage_quota` & network hooks |
| **`fetchLater()` / `keepalive` Deferred Beacons** | Partitioned `64 KiB` per FPI key | Partitioned `64 KiB` per FPI key | Bound to `(profile_id, top_site, origin)` FPI key |

---

## 6. Audio, WebRTC, WebAssembly, ICU & Navigation Timing Hardening (`0681`–`0685` / `0676`–`0680`)

### Threat Model
1. **WebAudio `AnalyserNode` FFT Bin Micro-ULP Divergence (`0681` / `0676`):** Beyond FFT noise-floor anchoring (`0347`/`0342`), `AnalyserNode.getFloatFrequencyData()` and `getByteFrequencyData()` compute Blackman-windowed radix-2 FFT magnitudes converted to decibels ($20 \log_{10}(|X_k|)$) with exponential time-constant smoothing (`smoothingTimeConstant`). Different FFT backends (FFmpeg/PFFFT in Chromium vs. KissFFT/vDSP in Gecko), AVX2/NEON FMA contractions, and platform `log10f` implementations produce deterministic sub-`0.01 dB` bin-value fingerprints on synthetic oscillator/dynamics-compressor graphs.
2. **WebRTC `RTCSctpTransport.maxMessageSize` Buffer-Size Probing (`0682` / `0677`):** Reading `pc.sctp.maxMessageSize` and `pc.sctp.maxChannels` (and inspecting the SDP `a=max-message-size` attribute in `createOffer()`/`createAnswer()`) exposes engine- and OS-dependent SCTP transport buffer configurations (dcSCTP vs. usrsctp build defaults, OS kernel `SO_SNDBUF`/`SO_RCVBUF` ceilings, and `65536` vs. `262144` vs. `1073741823` divergences).
3. **WebAssembly Exception Handling Stack Trace Probing (`0683` / `0678`):** Creating or catching a `WebAssembly.Exception` with `{ traceStack: true }` exposes `exception.stack` containing engine-specific Wasm bytecode offsets, JIT compiler tiering/inlining frames (Liftoff vs. TurboFan vs. SpiderMonkey Baseline/Ion), and OS-dependent maximum stack-capture depths, leaking both engine internals and host memory/stack geometry.
4. **`Intl.Segmenter` ICU Break-Iterator Dictionary Revision Leakage (`0684` / `0679`):** Beyond resolved locale anchoring (`0237`/`0232`, `0442`/`0437`), `Intl.Segmenter.prototype.segment()` evaluates UAX #29 grapheme, word, and sentence boundary rules across Emoji ZWJ sequences, Indic conjunct clusters, and Thai/Khmer/Lao/CJK dictionary-based word segmentation. Divergent host-linked ICU data packages produce distinct segment boundaries on recently standardized Unicode sequences, revealing the host OS ICU revision.
5. **`PerformanceNavigationTiming` `activationStart` & `criticalCHRestart` RFP Timing Oracle (`0685` / `0680`):** `PerformanceNavigationTiming.activationStart` (speculation-rules Prerender2 activation offset) and `criticalCHRestart` (HTTP `Critical-CH` Client Hints connection-restart timestamp) expose sub-millisecond navigation-lifecycle and speculative-execution latency, enabling cross-site timing correlation and Client Hints negotiation probing.

### Clean-Room C++20 Architecture
Extending `prism::audio` (`engine/src_overlay/prism/audio/prism_audio_farbler.{h,cc}`), `prism::webrtc_codec`, `prism::wasm_simd`, `prism::intl`, and `prism::timing`:
1. **WebAudio `AnalyserNode` FFT Bin Quantization (`0681` / `0676`):** Add `ClampAnalyserFftBinDb(double raw_db)` (exported via C-ABI symbol `#43`, `prism_webaudio_clamp_fft_bin_db`) and `QuantizeAnalyserFftBins(std::span<float> bins)` in `prism::audio` (`prism_audio_farbler.{h,cc}`), clamping `AnalyserNode` dB bins to `[-120.0, 0.0] dB` and quantizing onto deterministic `0.1 dB` steps inside `AnalyserHandler` and `dom::AnalyserNode` with NaN/Inf/subnormal sanitization.
2. **WebRTC `RTCSctpTransport.maxMessageSize` Anchor (`0682` / `0677`):** Anchor `RTCSctpTransport.maxMessageSize` to `262144` bytes (`256 KiB`) and `maxChannels` to `1024` inside `RTCSctpTransport` (`rtc_sctp_transport.cc` / `RTCSctpTransport.cpp`) and SDP `a=max-message-size` generation via `prism::webrtc_codec` (`prism_webrtc_validate_sctp_profile`).
3. **Wasm Exception Handling Stack Trace Clamp (`0683` / `0678`):** Clamp `WebAssembly.Exception` stack trace capture to a deterministic ceiling of `<= 32` frames inside V8 (`v8/src/wasm/wasm-objects.cc`) and SpiderMonkey (`js/src/wasm/WasmException.cpp`) via `prism::wasm_simd`, stripping JIT tiering/inlining metadata and normalizing frame identifiers.
4. **`Intl.Segmenter` ICU/Locale Boundary Anchor (`0684` / `0679`):** Pin `Intl.Segmenter` UAX #29 grapheme/word/sentence break-iterator rules and dictionary tables inside `v8/src/objects/js-segmenter.cc` and `js/src/builtin/intl/Segmenter.cpp` exclusively to the bundled Prism ICU data package via `prism::intl`, guaranteeing bit-identical segmentation across Chromium M159 and Gecko 159.
5. **`PerformanceNavigationTiming` `activationStart`/`criticalCHRestart` RFP Coarsening (`0685` / `0680`):** Route `activationStart` and `criticalCHRestart` inside `PerformanceNavigationTiming` (`performance_navigation_timing.cc` / `PerformanceNavigationTiming.cpp`) through `prism::timing`, clamping suppressed FPI prerender/Critical-CH restarts to `0.0` and coarsening active timestamps onto deterministic `16.67 ms` (`60 Hz`) / `0.1 ms` RFP boundaries.

---

## 7. C++20 Overlay Enhancements & `44`-Symbol C-ABI Design (`libprism_engine.so`)

### Wave 24 C++20 Overlay Enhancements (`engine/src_overlay/prism/`)
1. **`audio` (`prism_audio_farbler.{h,cc}`):** Builds on `AudioFarbler`, `ComputeDeterministicFftFloorDb()`, `QuantizeBiquadGainDb()`, `ClampCompressorReductionDb()`, and `VerifyWaveShaperOversampleCoherence()` to add `ClampAnalyserFftBinDb(double raw_db)` (backing C-ABI `#43`, `prism_webaudio_clamp_fft_bin_db`) and `QuantizeAnalyserFftBins(std::span<float> bins)` clamping and quantizing `AnalyserNode` FFT frequency bins onto deterministic `0.1 dB` steps within `[-120.0, 0.0] dB`.
2. **`fonts` (`prism_fonts_metrics.{h,cc}`):** Builds on `GetSystemFontCatalog()`, `IsFontAllowed()`, `IsCrossOsFontLeak()`, `VerifyBundledOsFontRegistry()`, and `VerifyBundledFontRegistryVisibility()` to add `VerifyFontFaceSetCheckLoadAllowed(TargetOS target_os, std::string_view font_family, FontRegistryTier tier)` and `ClampFontFaceSetQueryResult(...)` enforcing strict bundled OS font registry membership on `FontFaceSet::check()` and `FontFaceSet::load()` with zero cross-OS or host-installed font leakage.
3. **`tls` (`prism_tls_ja4_profile.{h,cc}`):** Builds on `VerifyTlsKeyShareGroupOrder()`, `ValidateTlsCertCompressionAlgs()`, and `ClampQuicActiveConnectionIdLimit()` to add `ValidateQuicTransportParamsOrder(std::string_view params_csv)` (backing C-ABI `#44`, `prism_quic_validate_transport_params_order`), `ClampQuicIdleTimeoutAndInitialMaxData(...)` anchoring QUIC RFC 9000 `max_idle_timeout` (`0x01`) and `initial_max_data` (`0x04`), and `ValidateTlsOcspSctExtensionOrder(...)` enforcing canonical TLS 1.3 `status_request` (`0x0005`) and `signed_certificate_timestamp` (`0x0012`) ClientHello extension ordering.

### Complete `44`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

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
| 37 | `prism_timing_coarsen_loaf_ms(raw_ms, out_ms)` | Implemented | `prism_performance_timing` — coarsens Long Animation Frames (LoAF) timestamps and durations onto deterministic `16.67 ms` (`60 Hz`) RFP compositor ticks (`[0.0, 60000.0] ms` bounds) |
| 38 | `prism_quic_clamp_datagram_frame_size(raw_bytes, out_clamped_bytes)` | Implemented | `prism_tls_ja4_profile` — clamps QUIC RFC 9221 `max_datagram_frame_size` (`0x20`) to canonical `0` (disabled) or `[1200, 65536]` byte ceiling (`65536` anchored browser default) |
| 39 | `prism_svg_quantize_path_length_px(raw_px, out_quantized_px)` | Implemented | `prism_client_rects` — quantizes SVG `getPointAtLength()` / `getTotalLength()` path distances and coordinates onto deterministic `0.25 CSS px` steps (`[0.0, 1000000.0] px` bounds) |
| 40 | `prism_tls_clamp_record_size_limit(raw_bytes, out_clamped_bytes)` | Implemented | `prism_tls_ja4_profile` — clamps TLS 1.3 RFC 8449 `record_size_limit` (`0x001c`) to canonical `0` (omitted, BoringSSL) or `[64, 16385]` bytes (`16385` canonical Gecko 159 NSS ceiling) |
| 41 | `prism_webrtc_coarsen_ice_rtt_ms(raw_rtt_ms, out_coarsened_ms)` | Wave 23 Baseline | `prism_webrtc_codec_caps` — coarsens WebRTC `RTCIceCandidatePairStats` round-trip time (`currentRoundTripTime` / `totalRoundTripTime`) onto deterministic `5.0 ms` steps (`[0.0, 60000.0] ms` bounds) |
| 42 | `prism_tls_validate_cert_compression_algs(algs_csv)` | Wave 23 Baseline | `prism_tls_ja4_profile` — validates canonical TLS 1.3 RFC 8879 `compress_certificate` (`0x001b`) algorithm order (`brotli` Chromium M159 BoringSSL / `zlib,brotli,zstd` Gecko 159 NSS) with zero duplicates |
| **43** | **`prism_webaudio_clamp_fft_bin_db(raw_db, out_clamped_db)`** | **Wave 24 Additive** | **`prism_audio_farbler` — clamps and quantizes WebAudio `AnalyserNode` FFT frequency bin magnitude (in decibels) onto deterministic `0.1 dB` steps within `[-120.0, 0.0] dB`** |
| **44** | **`prism_quic_validate_transport_params_order(params_csv)`** | **Wave 24 Additive** | **`prism_tls_ja4_profile` — validates canonical QUIC RFC 9000 transport parameter ID wire ordering (including `max_idle_timeout` `0x01` and `initial_max_data` `0x04`) for Chromium M159 QUICHE and Gecko 159 Neqo with zero duplicates** |

### Wave 24 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #43: Clamps and quantizes a raw WebAudio AnalyserNode FFT frequency
 * bin magnitude (in decibels) onto deterministic 0.1 dB steps within
 * [-120.0, 0.0] dB, writing the quantized value into *out_clamped_db.
 * Returns PRISM_OK (0) on success,
 * PRISM_ERR_INVALID_ARG (-1) if out_clamped_db is NULL, or if raw_db is
 * NaN or +Inf (-Inf clamps to -120.0 dB). */
PRISM_CABI_EXPORT int32_t prism_webaudio_clamp_fft_bin_db(
    double raw_db,
    double* out_clamped_db);

/* Symbol #44: Validates a comma-separated QUIC RFC 9000 transport parameter
 * ID list (e.g., "0x01,0x04,0x05,0x06,0x07,0x08,0x09,0x0e,0x0f,0x20" for
 * Chromium M159 QUICHE or "0x01,0x04,0x05,0x06,0x07,0x08,0x09,0x0e,0x20"
 * for Gecko 159 Neqo) with zero duplicates or unrecognized parameter IDs.
 * Returns 1 if canonical and coherent, 0 if rejected/non-canonical, or
 * PRISM_ERR_INVALID_ARG (-1) if params_csv is NULL or empty. */
PRISM_CABI_EXPORT int32_t prism_quic_validate_transport_params_order(
    const char* params_csv);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive:** Symbols `#1`–`#42` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#43`–`#44` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`44` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 24 patch (`0671`–`0685` Chromium, `0666`–`0680` Gecko), overlay enhancement (`audio`, `fonts`, `tls`), and C-ABI symbol addition (`#43`–`#44`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,365/1,365`** patches (`685` Chromium `0001`–`0685` + `680` Gecko `0001`–`0680`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `44`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies `44` exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/NaN C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
