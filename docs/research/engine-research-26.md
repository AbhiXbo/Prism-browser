<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 26 Deep Research & Clean-Room Architecture (`1,425/1,425` Dual-Engine Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,425/1,425` Dual-Engine Clean-Room Patch Series** (**`715` Chromium M159** `0001`–`0715` + **`710` Gecko 159 milestone** `0001`–`0710`, crossing the **`700` Gecko 159 milestone**) and **`48`-Symbol Native C-ABI (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the Wave 25 `1,395/1,395` baseline by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **`OffscreenCanvas::convertToBlob` deterministic PNG/WebP encoding**, **WebGPU `GPUQueue::onSubmittedWorkDone` timing coarsening**, **CSS View Transitions animation/callback timing coarsening**, **`@font-face local()` PostScript/FullName host lookup block**, **SVG `<feDisplacementMap>` deterministic `float32` sampling**, **QUIC `max_ack_delay` (`0x0b`) transport-parameter anchor**, **TLS 1.3 Delegated Credentials (`0x0022`) signature-scheme order anchor**, **Shared Storage Worklet FPI partition**, **Attribution Reporting API FPI partition**, **FedCM IdP Sign-In Status FPI partition**, **WebAudio `DynamicsCompressorNode::reduction` deterministic clamping**, **WebRTC SCTP `RTCSctpTransport.maxMessageSize` anchor**, **Wasm Exception Handling (EH) stack depth clamp**, **`Intl.Segmenter` ICU/locale anchor**, and **First Input Delay (`PerformanceEventTiming` FID) RFP timing coarsening**, paired with C++20 overlay enhancements (`webgl2`, `webrtc_codec`, `storage`) and the additive **`46 → 48` C-ABI expansion** (`prism_webgl2_clamp_uniform_vectors`, `prism_storage_quantize_quota_mb`).

---

## 1. Milestone Baseline & Wave 26 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Wave 25 Baseline (`1,395/1,395` Milestone) | Wave 26 Target (`1,425/1,425` Milestone) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `700` patches (`0001`–`0700`) | **`715` patches (`0001`–`0715`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `695` patches (`0001`–`0695`) | **`710` patches (`0001`–`0710`, `+15` — crosses `700` Milestone)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,395` clean-room patches | **`1,425` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`webgl2`, `webrtc_codec`, `storage` Wave 26 enhancements) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `46` symbols (`prism_cabi.{h,cc}`) | **`48` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0715`) and Gecko (`0001`–`0710`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, crossing the **`700` Gecko 159 milestone** (at patch `0700`) and reaching **`1,425/1,425`** verified dual-engine clean-room patches in Wave 26.

---

## 2. Dual-Engine `1,425/1,425` Patch Series Blueprint (`0701`–`0715` Chromium / `0696`–`0710` Gecko)

Wave 26 introduces zero duplicate surfaces against the Wave 25 `1,395` patch series, closing remaining `OffscreenCanvas::convertToBlob()` worker-thread PNG/WebP encoder and zlib/libwebp metadata divergence, WebGPU `GPUQueue::onSubmittedWorkDone()` GPU command-buffer completion timing oracles, CSS View Transitions (`document.startViewTransition()`) `ready`/`finished` promise and pseudo-element compositor timing probes, `@font-face { src: local("...") }` PostScript name and FullName host font-table enumeration bypasses, SVG `<feDisplacementMap>` subpixel coordinate interpolation and FMA/SIMD rounding drift, QUIC RFC 9000 `max_ack_delay` (`0x0b`) transport-parameter fingerprinting, TLS 1.3 RFC 9345 `delegated_credentials` (`0x0022`) signature-scheme wire-order contradictions, Shared Storage Worklet (`window.sharedStorage.worklet`) cross-site FPI state leakage, Attribution Reporting API (`Attribution-Reporting-Register-Source`/`Trigger`) cross-site conversion correlation, Federated Credential Management (`FedCM` `Set-Login: logged-in` / IdP Sign-In Status) cross-site identity probing, WebAudio `DynamicsCompressorNode::reduction` readback float32/SIMD gain-reduction divergence, WebRTC `RTCSctpTransport.maxMessageSize` dcSCTP/usrsctp negotiation fingerprinting, WebAssembly Exception Handling (`throw`/`catch_all` / `try_table`) uncapped exception-frame stack-depth probing, ICU `Intl.Segmenter` Unicode UAX #29 grapheme/word/sentence break-table revision leakage, and First Input Delay (`PerformanceEventTiming` `processingStart - startTime`) sub-millisecond input-dispatch timing oracles.

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **Canvas: `OffscreenCanvas::convertToBlob`** | `0701-blink-offscreen-canvas-convert-to-blob-deterministic.patch` | `0696-dom-offscreen-canvas-convert-to-blob-deterministic.patch` | `third_party/blink/renderer/core/offscreencanvas/offscreen_canvas.cc` / `dom/canvas/OffscreenCanvas.cpp` | `canvas`, `profile_loader` |
| **WebGPU: `onSubmittedWorkDone` Coarsen** | `0702-blink-webgpu-on-submitted-work-done-timing-coarsen.patch` | `0697-dom-webgpu-on-submitted-work-done-timing-coarsen.patch` | `third_party/blink/renderer/modules/webgpu/gpu_queue.cc` / `dom/webgpu/Queue.cpp` | `webgpu`, `timing`, `profile_loader` |
| **CSS: View Transitions Timing** | `0703-blink-css-view-transitions-timing-coarsen.patch` | `0698-layout-css-view-transitions-timing-coarsen.patch` | `third_party/blink/renderer/core/view_transition/view_transition.cc` / `dom/view-transitions/ViewTransition.cpp` | `timing`, `keyboard_css`, `profile_loader` |
| **Fonts: `@font-face local()` PostScript Block** | `0704-blink-font-face-local-postscript-lookup-block.patch` | `0699-layout-font-face-local-postscript-lookup-block.patch` | `third_party/blink/renderer/core/css/css_font_face_src_value.cc` / `gfx/thebes/gfxPlatformFontList.cpp` | `fonts`, `profile_loader` |
| **SVG: `feDisplacementMap` Determinism** | `0705-blink-svg-fe-displacement-map-deterministic.patch` | `0700-layout-svg-fe-displacement-map-deterministic.patch` | `third_party/blink/renderer/core/svg/svg_fe_displacement_map_element.cc` / `dom/svg/SVGFEDisplacementMapElement.cpp` | `canvas`, `math`, `profile_loader` |
| **QUIC: `max_ack_delay` Anchor** | `0706-net-quic-max-ack-delay-anchor.patch` | `0701-netwerk-quic-max-ack-delay-anchor.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_config.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS 1.3: Delegated Credentials Order** | `0707-net-tls13-delegated-credentials-order-anchor.patch` | `0702-security-tls13-delegated-credentials-order-anchor.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **FPI: Shared Storage Worklet Partition** | `0708-blink-fpi-shared-storage-worklet-partition.patch` | `0703-dom-fpi-shared-storage-worklet-partition.patch` | `third_party/blink/renderer/modules/shared_storage/shared_storage_worklet.cc` / `dom/storage/StorageManager.cpp` | `storage`, `profile_loader` |
| **FPI: Attribution Reporting Partition** | `0709-net-fpi-attribution-reporting-partition.patch` | `0704-netwerk-fpi-attribution-reporting-partition.patch` | `content/browser/attribution_reporting/attribution_manager_impl.cc` / `netwerk/protocol/http/nsHttpChannel.cpp` | `storage`, `tls`, `profile_loader` |
| **FPI: FedCM IdP Sign-In Status Partition** | `0710-blink-fpi-fedcm-idp-signin-status-partition.patch` | `0705-dom-fpi-fedcm-idp-signin-status-partition.patch` | `content/browser/webid/federated_auth_request_impl.cc` / `dom/credentialmanagement/identity/IdentityCredential.cpp` | `storage`, `tls`, `profile_loader` |
| **WebAudio: `DynamicsCompressorNode::reduction`** | `0711-blink-webaudio-dynamics-compressor-reduction-deterministic.patch` | `0706-dom-webaudio-dynamics-compressor-reduction-deterministic.patch` | `third_party/blink/renderer/modules/webaudio/dynamics_compressor_handler.cc` / `dom/media/webaudio/DynamicsCompressorNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: SCTP `maxMessageSize` Anchor** | `0712-blink-webrtc-sctp-max-message-size-anchor.patch` | `0707-dom-webrtc-sctp-max-message-size-anchor.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_sctp_transport.cc` / `dom/media/webrtc/jsapi/PeerConnectionImpl.cpp` | `webrtc_codec`, `webrtc`, `profile_loader` |
| **Wasm: EH Stack Depth Clamp** | `0713-v8-wasm-eh-stack-depth-clamp.patch` | `0708-js-wasm-eh-stack-depth-clamp.patch` | `v8/src/wasm/wasm-js.cc` / `js/src/wasm/WasmException.cpp` | `wasm_simd`, `profile_loader` |
| **Intl: `Segmenter` Locale Anchor** | `0714-v8-intl-segmenter-icu-locale-anchor.patch` | `0709-js-intl-segmenter-icu-locale-anchor.patch` | `v8/src/objects/js-segmenter.cc` / `js/src/builtin/intl/Segmenter.cpp` | `intl`, `profile_loader` |
| **Timing: First Input Delay RFP Coarsen** | `0715-blink-timing-first-input-delay-rfp-coarsen.patch` | `0710-dom-timing-first-input-delay-rfp-coarsen.patch` | `third_party/blink/renderer/core/timing/window_performance.cc` / `dom/performance/PerformanceEventTiming.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 26 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 26 Native Enforcement Mechanism | Backing Overlay Modules | Wave 26 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Coarsens WebGPU `onSubmittedWorkDone` completion callbacks and CSS View Transitions `ready`/`finished` timestamps onto `16.67 ms` (`60 Hz`) RFP compositor ticks, clamps Wasm Exception Handling stack depth to a deterministic frame ceiling, pins `Intl.Segmenter` UAX #29 break tables to the bundled ICU revision, and coarsens First Input Delay (`processingStart - startTime`) onto `8.0 ms` RFP buckets. | `webgpu`, `timing`, `wasm_simd`, `intl` | `0702`–`0703`, `0713`–`0715` / `0697`–`0698`, `0708`–`0710` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Enforces deterministic worker-thread `OffscreenCanvas::convertToBlob()` encoding (canonical PNG filter bytes, stripped ancillary chunks, deterministic RGBA farbling) and deterministic IEEE-754 `float32` sampling in SVG `<feDisplacementMap>` so offscreen raster exports and filter displacement never leak fractional-DPR or letterbox-margin geometry. | `canvas`, `math`, `screen` | `0701`, `0705` / `0696`, `0700` |
| **Tor Browser — First-Party Isolation (FPI)** | Partitions Shared Storage Worklet key-value stores (`window.sharedStorage`), Attribution Reporting source/trigger registries and aggregate report queues, and FedCM IdP Sign-In Status (`Set-Login` / `IdentityProvider`) strictly under `(profile_id, top_level_site, frame_origin)` while quantizing reported storage quotas via `prism_storage_quantize_quota_mb`. | `storage`, `tls` | `0708`–`0710` / `0703`–`0705` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Blocks `@font-face { src: local("...") }` PostScript name (`nameID=6`) and FullName (`nameID=4`) lookups against unbundled host fonts in both Blink's `CSSFontFaceSrcValue` and Gecko's `gfxPlatformFontList`, permitting resolution strictly within the profile's bundled OS font catalog (`kStrictBundled` / `kStandardOs`). | `fonts` | `0704` / `0699` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / WebRTC / Wire Coherence** | Anchors QUIC RFC 9000 `max_ack_delay` (`0x0b`) (`25 ms` canonical browser ceiling), locks TLS 1.3 RFC 9345 `delegated_credentials` (`0x0022`) extension omission/order, clamps WebAudio `DynamicsCompressorNode::reduction` dB readbacks deterministically, locks WebRTC `RTCSctpTransport.maxMessageSize` to coherent dcSCTP/usrsctp bounds, and clamps WebGL2 uniform vectors via `prism_webgl2_clamp_uniform_vectors`. | `webgl2`, `tls`, `audio`, `webrtc_codec` | `0706`–`0707`, `0711`–`0712` / `0701`–`0702`, `0706`–`0707` |

---

## 4. Canvas, WebGPU, CSS View Transitions, Fonts & SVG Determinism (`0701`–`0705` / `0696`–`0700`)

### Threat Model
1. **`OffscreenCanvas::convertToBlob()` Worker-Thread Encoding Divergence (`0701` / `0696`):** Even when main-thread `HTMLCanvasElement::toDataURL()` and `toBlob()` apply deterministic SipHash-2-4 farbling and canonical PNG filter selection, `OffscreenCanvas.convertToBlob({ type, quality })` executes on dedicated/shared Worker threads where separate `SkImageEncoder`/`libpng`/`libwebp` paths can bypass main-thread farbling, emit non-canonical PNG `iCCP`/`sRGB`/`pHYs` chunks, or vary libwebp SIMD quantization across x86-64 AVX2 and ARM64 NEON hosts.
2. **WebGPU `GPUQueue::onSubmittedWorkDone()` Timing Oracle (`0702` / `0697`):** Scripts submit calibrated compute or render passes to `GPUQueue` and `await queue.onSubmittedWorkDone()` bracketed by `performance.now()` or `Atomics.waitAsync` counters. Uncoarsened GPU fence completion callbacks reveal physical shader-core count, boost clock frequency, thermal throttling state, and discrete-vs-integrated GPU execution latency—even when `timestamp-query` is disabled or quantized.
3. **CSS View Transitions Timing Probing (`0703` / `0698`):** `document.startViewTransition()` resolves three lifecycle promises (`updateCallbackDone`, `ready`, `finished`) and spawns pseudo-element animations (`::view-transition-old(root)` / `::view-transition-new(root)`). Measuring the delta between `updateCallbackDone` and `ready` (snapshot capture + GPU texture upload) or inspecting `Animation.currentTime`/`startTime` on the generated pseudo-elements exposes host display refresh cadence (`120 Hz` / `144 Hz` vs. `60 Hz`) and compositor snapshot latency.
4. **`@font-face local()` PostScript & FullName Lookup Bypass (`0704` / `0699`):** Standard font-family allowlists filter `font-family` names, yet CSS Fonts Level 4 `@font-face { src: local("...") }` resolves against platform font registries using OpenType `nameID=6` (PostScript name, e.g., `HelveticaNeue-CondensedBold`, `SegoeUI-Semilight`) and `nameID=4` (FullName) lookup tables (`CTFontCreateWithName`, `IDWriteFontCollection`, Fontconfig `FC_POSTSCRIPT_NAME`). Attackers probe obscure PostScript names via `local()` and measure fallback glyph advance widths to enumerate host-installed OS updates, Adobe/Office suites, and enterprise fonts.
5. **SVG `<feDisplacementMap>` Deterministic Sampling & Rounding Drift (`0705` / `0700`):** SVG `<feDisplacementMap>` remaps source pixels via $P'(x,y) = P\!\left(x + \text{scale}\cdot(X_C(x,y) - 0.5),\; y + \text{scale}\cdot(Y_C(x,y) - 0.5)\right)$. Minor differences in `float32` vs. `double` coordinate offsets, FMA contraction (`fmaf`), half-pixel texel center conventions, and nearest-neighbor tie-breaking at $k + 0.5$ boundaries between Skia and Moz2D (and x86 SSE2 vs. ARM64 NEON) produce reproducible multi-pixel fingerprint hashes when rasterized onto a canvas.

### Clean-Room C++20 Architecture
Extending `prism::canvas` (`engine/src_overlay/prism/canvas/prism_canvas_farbler.{h,cc}`), `prism::webgpu` (`engine/src_overlay/prism/webgpu/prism_webgpu_adapter.{h,cc}`), `prism::timing` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`), `prism::fonts`, and `prism::math`:
1. **`OffscreenCanvas::convertToBlob()` Determinism (`0701` / `0696`):** Route every `OffscreenCanvas::convertToBlob()` encode path in `offscreen_canvas.cc` and `OffscreenCanvas.cpp` (both Window and Worker execution contexts) through `prism::canvas::CanvasFarbler` using the immutable profile seed, forcing `ComputeDeterministicPngFilterByte()` canonical scanline filters, stripping ancillary `pHYs`/`tIME`/`iCCP` chunks, and quantizing `quality` onto deterministic `0.05` steps for lossy WebP/JPEG outputs.
2. **WebGPU `onSubmittedWorkDone` Timing Coarsening (`0702` / `0697`):** Gate `GPUQueue::onSubmittedWorkDone()` promise resolution inside `gpu_queue.cc` and `Queue.cpp` through `prism::timing` (`QuantizeRafTimestampMs` / `CoarsenSubframeCommitMs`), deferring JavaScript microtask settlement onto deterministic `16.67 ms` (`60 Hz`) RFP compositor ticks so GPU fence latency cannot distinguish physical shader-core tiers.
3. **CSS View Transitions Timing Coarsening (`0703` / `0698`):** Route `ViewTransition` `ready` and `finished` promise delivery and pseudo-element `Animation` timeline ticks inside `view_transition.cc` and `ViewTransition.cpp` through `prism::timing`, snapping transition-capture and frame-commit timestamps onto `16.67 ms` (`60 Hz`) RFP boundaries and suppressing sub-frame snapshot timing leaks.
4. **`@font-face local()` PostScript Lookup Block (`0704` / `0699`):** Intercept `CSSFontFaceSrcValue` (`css_font_face_src_value.cc`) and `gfxPlatformFontList::LookupLocalFont` (`gfxPlatformFontList.cpp`) via `prism::fonts` (`VerifyFontFaceSetCheckLoadAllowed` / `VerifyBundledOsFontRegistry`), rejecting any `local()` PostScript name (`nameID=6`), FullName (`nameID=4`), or family alias that does not resolve to an entry in the profile's bundled OS font catalog (`kStrictBundled` / `kStandardOs`).
5. **SVG `<feDisplacementMap>` Determinism (`0705` / `0700` — `700th` Gecko 159 Milestone Patch):** Enforce strict IEEE-754 `float32` round-to-nearest-even displacement evaluation with FMA contraction disabled, canonical `+0.0f` channel-bias centering (`(channel / 255.0f) - 0.5f`), and deterministic floor-plus-tie-break coordinate clamping inside `svg_fe_displacement_map_element.cc` and `SVGFEDisplacementMapElement.cpp` via `prism::math` and `prism::canvas`.

---

## 5. QUIC, TLS 1.3 Delegated Credentials & FPI Shared Storage / Attribution Reporting / FedCM Isolation (`0706`–`0710` / `0701`–`0705`)

### Threat Model
1. **QUIC `max_ack_delay` (`0x0b`) Transport Parameter Fingerprinting (`0706` / `0701`):** Under RFC 9000 §18.2, endpoints advertise `max_ack_delay` (parameter ID `0x0b`, integer milliseconds, default `25 ms` if omitted) during the QUIC handshake. Divergent `max_ack_delay` values (e.g., `0 ms`, `10 ms`, `50 ms`, or omitting `0x0b` when the authentic engine explicitly serializes `25 ms`) allow passive QUIC observers and edge CDNs to separate modified stacks from authentic Chromium M159 QUICHE and Gecko 159 Neqo clients.
2. **TLS 1.3 Delegated Credentials (`0x0022`) Order Fingerprinting (`0707` / `0702`):** RFC 9345 defines TLS 1.3 extension `delegated_credentials` (`0x0022`), carrying an ordered `SignatureSchemeList`. Authentic Gecko 159 NSS advertises `0x0022` with canonical signature-scheme ordering (`ecdsa_secp256r1_sha256` `0x0403`, `ecdsa_secp384r1_sha384` `0x0503`, `ecdsa_secp521r1_sha512` `0x0603`, `ecdsa_sha1` `0x0203`), whereas authentic Chromium M159 BoringSSL omits `0x0022` on standard public HTTPS ClientHellos. Advertising `0x0022` on a Chromium profile, omitting it on a Gecko profile, or scrambling its signature-scheme list breaks JA4/TLS wire coherence.
3. **Shared Storage Worklet Cross-Site FPI Leakage (`0708` / `0703`):** `window.sharedStorage` and `sharedStorage.worklet.addModule()` are designed to share per-origin key-value data across unrelated top-level sites while restricting raw readback to opaque URL selection (`selectURL()`) or Private Aggregation. Even with output budgets, unpartitioned shared-storage databases allow third-party scripts to correlate cross-site navigation graphs, timing-side-channel budget exhaustion, and persistent cross-site identifiers.
4. **Attribution Reporting API Cross-Site FPI Correlation (`0709` / `0704`):** HTTP `Attribution-Reporting-Register-Source` and `Attribution-Reporting-Register-Trigger` headers store ad-click/view impressions on Site A and fire event-level or aggregatable attribution reports when the user converts on Site B. Without strict First-Party Isolation, the attribution storage database acts as a browser-native cross-site join channel across unrelated top-level sites.
5. **FedCM IdP Sign-In Status Cross-Site FPI Probing (`0710` / `0705`):** The Federated Credential Management (FedCM) Login Status API (`Set-Login: logged-in` / `logged-out` HTTP header and `navigator.login.setStatus()`) persists a per-IdP-origin boolean sign-in state inside the browser to gate `navigator.credentials.get({ identity: ... })` fetches. An unpartitioned IdP Sign-In Status table allows any relying party across unrelated top-level sites to detect whether a user holds an active session at a given IdP (and distinguish logged-in vs. logged-out cohorts via timing or UI prompt behavior).

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota` (`engine/src_overlay/prism/storage/prism_storage_quota.{h,cc}`):
1. **QUIC `max_ack_delay` (`0x0b`) Anchor (`0706` / `0701`):** Enforce the canonical RFC 9000 `max_ack_delay = 25 ms` ceiling and engine-faithful serialization presence inside `QuicConfig` (`quic_config.cc`) and `Http3Session` (`Http3Session.cpp`) via `prism::tls`, coherent with `prism_quic_validate_transport_params_order` (`#44`).
2. **TLS 1.3 Delegated Credentials (`0x0022`) Order Anchor (`0707` / `0702`):** Lock RFC 9345 `delegated_credentials` (`0x0022`) ClientHello presence and exact `SignatureSchemeList` ordering (`0x0403,0x0503,0x0603,0x0203` for Gecko 159 NSS; omitted for Chromium M159 BoringSSL) inside `SSLClientSocketImpl` (`ssl_client_socket_impl.cc`) and `nsNSSIOLayer` (`nsNSSIOLayer.cpp`) via `prism::tls`.
3. **Shared Storage Worklet, Attribution Reporting & FedCM IdP Sign-In Status FPI Partition (`0708`–`0710` / `0703`–`0705`):** Bind every Shared Storage SQLite/worklet store (`shared_storage_worklet.cc` / `StorageManager.cpp`), every Attribution Reporting source/trigger registry and report scheduler (`attribution_manager_impl.cc` / `nsHttpChannel.cpp`, stripping cross-site trigger joins), and every FedCM IdP Sign-In Status entry (`federated_auth_request_impl.cc` / `IdentityCredential.cpp`) to the strict FPI partition key:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$

| Wire / FPI Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **QUIC `max_ack_delay` (`0x0b`)** | `25 ms` canonical (QUICHE) | `25 ms` canonical (Neqo) | Validated via `prism::tls` & `#44` |
| **TLS 1.3 `delegated_credentials` (`0x0022`)** | Omitted (BoringSSL) | `0x0403,0x0503,0x0603,0x0203` (NSS) | Verified via `prism::tls` wire validator |
| **Shared Storage Worklet & Attribution Reporting** | FPI-partitioned / cross-site join blocked | FPI-partitioned / cross-site join blocked | Enforced via `prism::storage_quota` FPI key |
| **FedCM IdP Sign-In Status (`Set-Login`)** | FPI-partitioned per `(profile, top_site, idp)` | FPI-partitioned per `(profile, top_site, idp)` | Bound to `ComputePartitionedStorageKeyHash` |

---

## 6. Audio, WebRTC, WebAssembly, ICU & First Input Delay Hardening (`0711`–`0715` / `0706`–`0710`)

### Threat Model
1. **WebAudio `DynamicsCompressorNode::reduction` Readback Divergence (`0711` / `0706`):** `DynamicsCompressorNode.reduction` is a read-only float returning the current gain reduction in decibels (typically `[-20.0, 0.0] dB`) computed by the lookahead envelope detector (`DynamicsCompressorKernel`). Because the envelope follower uses transcendental `expf`/`powf`/`log10f` approximations and SIMD vectorization that differ across libm, x86-64 AVX2, ARM64 NEON, and Blink vs. Gecko audio threads, polling `.reduction` during a fixed `OfflineAudioContext` oscillator sweep yields a compact, high-entropy hardware/engine fingerprint.
2. **WebRTC SCTP `RTCSctpTransport.maxMessageSize` Fingerprinting (`0712` / `0707`):** `RTCSctpTransport.maxMessageSize` reflects the negotiated `a=max-message-size` SDP attribute and local SCTP stack capability (`dcSCTP` in Chromium vs. `usrsctp`/`dcSCTP` in Gecko). Exposing out-of-range, host-buffer-derived, or cross-engine-inconsistent `maxMessageSize` values (e.g., `65536` vs. `262144` vs. `1073741823` or `Infinity` on mismatched profiles) leaks the underlying transport implementation and memory configuration.
3. **WebAssembly Exception Handling (EH) Stack Depth Probing (`0713` / `0708`):** With WebAssembly Exception Handling (`try_table`, `throw`, `catch`), scripts recursively invoke Wasm functions that throw and unwind until a `RangeError: Maximum call stack size exceeded` occurs, then inspect the exact recursion depth reached before stack overflow. Because native C++ stack-frame sizes, Liftoff/TurboFan vs. Baseline/Ion codegen, OS default thread-stack limits (`1 MiB` Windows vs. `8 MiB` Linux/macOS), and guard-page geometry vary by platform, EH recursion depth leaks host OS, ABI, and JIT tier.
4. **`Intl.Segmenter` ICU/CLDR Locale Break-Table Leakage (`0714` / `0709`):** `Intl.Segmenter` (ECMA-402) segments Unicode text into `grapheme`, `word`, and `sentence` units using ICU `BreakIterator` rules (`UAX #29`, `UAX #14`, dictionary-based Thai/Khmer/Lao/CJK word breaking). Host-linked ICU versions diverge on newer Unicode Emoji ZWJ sequences (Unicode 15.1 vs. 16.0) and locale-specific sentence-suppression lists, exposing the host OS ICU revision.
5. **First Input Delay (`PerformanceEventTiming` FID) Sub-Millisecond Timing Oracle (`0715` / `0710`):** `PerformanceObserver` observing `first-input` (and `event` entries) exposes `startTime` (hardware event timestamp), `processingStart` (main-thread dispatch), and `processingEnd`. Computing `FID = processingStart - startTime` at sub-millisecond resolution leaks host CPU scheduling jitter, OS input-queue coalescing cadence, and background main-thread load across origins.

### Clean-Room C++20 Architecture
Extending `prism::webrtc_codec` (`engine/src_overlay/prism/webrtc_codec/prism_webrtc_codec_caps.{h,cc}`), `prism::audio`, `prism::math`, `prism::wasm_simd`, `prism::intl`, and `prism::timing`:
1. **WebAudio `DynamicsCompressorNode::reduction` Determinism (`0711` / `0706`):** Clamp and quantize `DynamicsCompressorNode::reduction()` inside `dynamics_compressor_handler.cc` and `DynamicsCompressorNode.cpp` via `prism::audio` and `prism::math` onto deterministic `0.1 dB` steps within `[-60.0, 0.0] dB` with `-0.0f` normalization, eliminating `expf`/`log10f` ULP and SIMD reduction drift across architectures.
2. **WebRTC SCTP `maxMessageSize` Anchor (`0712` / `0707`):** Route `RTCSctpTransport::maxMessageSize()` and SDP `a=max-message-size` clamping inside `rtc_sctp_transport.cc` and `PeerConnectionImpl.cpp` through `prism::webrtc_codec::ClampSctpMaxMessageSizeBytes(...)` (extending `VerifySctpDataChannelCoherence()` and `kDefaultSctpMaxMessageSizeBytes = 262144`), locking negotiated values to canonical RFC 8831/8841 bounds (`[16384, 16777216]` B, default `262144` B).
3. **Wasm EH Stack Depth Clamp (`0713` / `0708`):** Enforce a deterministic Wasm Exception Handling recursion and exception-frame depth ceiling (`kMaxWasmEhStackDepth = 4096` frames) inside V8 (`v8/src/wasm/wasm-js.cc`) and SpiderMonkey (`js/src/wasm/WasmException.cpp`) via `prism::wasm_simd`, ensuring identical `RangeError` overflow thresholds across Windows, macOS, Linux, and mobile targets regardless of host OS thread-stack size.
4. **`Intl.Segmenter` ICU/Locale Anchor (`0714` / `0709`):** Pin `Intl.Segmenter` `grapheme`/`word`/`sentence` ICU `BreakIterator` tables and Unicode UAX #29 emoji/grapheme cluster definitions inside `v8/src/objects/js-segmenter.cc` and `js/src/builtin/intl/Segmenter.cpp` strictly to the bundled Prism ICU data package via `prism::intl`.
5. **First Input Delay RFP Coarsening (`0715` / `0710`):** Route `first-input` `PerformanceEventTiming` `startTime`, `processingStart`, and `processingEnd` deltas inside `window_performance.cc` and `PerformanceEventTiming.cpp` through `prism::timing` (coherent with `prism_timing_clamp_event_duration_ms` `#35`), coarsening First Input Delay onto deterministic `8.0 ms` RFP steps within `[0.0, 10000.0] ms` while preserving monotonic ordering (`startTime <= processingStart <= processingEnd`).

---

## 7. C++20 Overlay Enhancements & `48`-Symbol C-ABI Design (`libprism_engine.so`)

### Wave 26 C++20 Overlay Enhancements (`engine/src_overlay/prism/`)
1. **`webgl2` (`prism_webgl2_shader_precision.{h,cc}`):** Builds on `WebGL2ShaderPrecision`, `VerifyBackendShaderPrecisionCoherence()`, `DefaultHighFloatPrecisionForBackend()`, and `VerifyTransformFeedbackTimingCoherence()` to add `ClampWebGl2UniformVectors(std::uint32_t raw_vectors, std::uint32_t* out_clamped_vectors)` (backing C-ABI `#47`, `prism_webgl2_clamp_uniform_vectors`) clamping WebGL2 `MAX_VERTEX_UNIFORM_VECTORS` (`0x8DFB`) and `MAX_FRAGMENT_UNIFORM_VECTORS` (`0x8DFD`) onto canonical power-of-two / real-device GPU tiers (`[256, 4096]` vectors, snapping non-canonical driver-specific ceilings such as `1023` or `4095` to deterministic anchored buckets: `256`, `512`, `1024`, `2048`, `4096`).
2. **`webrtc_codec` (`prism_webrtc_codec_caps.{h,cc}`):** Builds on `IsProfileCoherent()`, `SanitizeCapabilities()`, `VerifySctpDataChannelCoherence()`, and `CoarsenIceCandidatePairRttMs()` to add `ClampSctpMaxMessageSizeBytes(std::int32_t raw_bytes)` and `AnchorSctpMaxMessageSizeForOs(TargetOs os)` locking `RTCSctpTransport.maxMessageSize` and SDP `a=max-message-size` onto coherent RFC 8831/8841 real-device ceilings (`[16384, 16777216]` B, canonical `262144` B default).
3. **`storage` (`prism_storage_quota.{h,cc}`):** Builds on `SynthesizeStorageEstimate()`, `ComputePartitionedStorageKeyHash()`, `ClampReportedStorageQuotaBytes()`, `VerifyBroadcastChannelFpiScope()`, and `BuildFpiStorageAccessPartitionKey()` to add `QuantizeStorageQuotaMb(std::uint64_t raw_mb, std::uint64_t* out_quantized_mb)` (backing C-ABI `#48`, `prism_storage_quantize_quota_mb`), snapping reported `navigator.storage.estimate().quota` (in MB) onto coarse deterministic `256 MB` steps within `[256, 1048576] MB` (`256 MB` floor, `1 TB` ceiling) so exact host disk free-space fluctuations cannot fingerprint users across Shared Storage, Attribution Reporting, or FedCM partitions.

### Complete `48`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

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
| 45 | `prism_canvas_clamp_text_metrics_px(raw_px, out_px)` | Wave 25 Baseline | `prism_canvas_farbler` — clamps and quantizes Canvas 2D `TextMetrics` (`actualBoundingBox*`, `fontBoundingBox*`) values onto deterministic `0.25 px` steps within `[-100000.0, 100000.0] px` |
| 46 | `prism_http3_validate_qpack_table_cap(raw_cap, out_cap)` | Wave 25 Baseline | `prism_tls_ja4_profile` — validates and clamps HTTP/3 RFC 9204 `SETTINGS_QPACK_MAX_TABLE_CAPACITY` (`0x01`) against canonical browser anchors (`65536` B for Chromium M159 QUICHE / Gecko 159 Neqo) |
| **47** | **`prism_webgl2_clamp_uniform_vectors(raw_vectors, out_vectors)`** | **Wave 26 Additive** | **`prism_webgl2_shader_precision` — clamps WebGL2 `MAX_VERTEX_UNIFORM_VECTORS` / `MAX_FRAGMENT_UNIFORM_VECTORS` onto canonical real-device power-of-two tiers (`256`, `512`, `1024`, `2048`, `4096`) within `[256, 4096]`** |
| **48** | **`prism_storage_quantize_quota_mb(raw_mb, out_mb)`** | **Wave 26 Additive** | **`prism_storage_quota` — quantizes reported `navigator.storage.estimate().quota` (in MB) onto deterministic `256 MB` steps within `[256, 1048576] MB` (`256 MB` floor, `1 TB` ceiling)** |

### Wave 26 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #47: Clamps a raw WebGL2 uniform vector limit
 * (MAX_VERTEX_UNIFORM_VECTORS / MAX_FRAGMENT_UNIFORM_VECTORS) onto canonical
 * real-device power-of-two tiers (256, 512, 1024, 2048, 4096) within
 * [256, 4096] vectors, writing the anchored tier into *out_vectors.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_vectors is NULL or raw_vectors == 0. */
PRISM_CABI_EXPORT int32_t prism_webgl2_clamp_uniform_vectors(
    uint32_t raw_vectors,
    uint32_t* out_vectors);

/* Symbol #48: Quantizes a raw storage quota estimate (in megabytes) onto
 * deterministic 256 MB steps within [256, 1048576] MB (256 MB floor,
 * 1 TB ceiling), preventing exact host free-disk-space fingerprinting
 * across FPI partitions, and writes the quantized value into *out_mb.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_mb is NULL. */
PRISM_CABI_EXPORT int32_t prism_storage_quantize_quota_mb(
    uint64_t raw_mb,
    uint64_t* out_mb);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive:** Symbols `#1`–`#46` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#47`–`#48` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`48` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 26 patch (`0701`–`0715` Chromium, `0696`–`0710` Gecko), overlay enhancement (`webgl2`, `webrtc_codec`, `storage`), and C-ABI symbol addition (`#47`–`#48`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,425/1,425`** patches (**`715` Chromium M159** `0001`–`0715` + **`710` Gecko 159 milestone** `0001`–`0710`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `48`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies `48` exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/zero C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
