<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 20 Deep Research & Clean-Room Architecture (`1,245/1,245` Dual-Engine Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,245/1,245` Dual-Engine Clean-Room Patch Series** (`625` Chromium M159 `0001`–`0625` + `620` Gecko 159 `0001`–`0620`) and **`36`-Symbol Native C-ABI (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the verified Wave 19 `1,215/1,215` baseline (`v0.1.0-alpha.73`) by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **WebGPU compute workgroup limits anchor**, **Canvas `isPointInPath` subpixel quantization**, **CSS `prefers-reduced-data` OS anchor**, **`font-optical-sizing` bundled OS font coherence**, **SVG `getBBox` subpixel quantization**, **QUIC `ack_delay_exponent` anchor**, **TLS 1.3 `signature_algorithms` order anchor**, **Payment Request FPI isolation**, **FedCM FPI isolation**, **Attribution Reporting FPI isolation**, **WebAudio `WaveShaperNode` deterministic oversampling**, **WebRTC SCTP `maxMessageSize` anchor**, **Wasm Exception Handling timing clamp**, **`Intl.RelativeTimeFormat` locale anchor**, and **Event Timing API RFP coarsening**, paired with C++20 overlay enhancements (`webgpu`, `intl`, `math`) and the additive **`34 → 36` C-ABI expansion** (`prism_timing_clamp_event_duration_ms`, `prism_tls_validate_sigalgs_order`).

---

## 1. Milestone Baseline & Wave 20 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Verified Wave 19 Baseline (`v0.1.0-alpha.73`) | Wave 20 Target (`1,245/1,245` Milestone) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `610` patches (`0001`–`0610`) | **`625` patches (`0001`–`0625`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `605` patches (`0001`–`0605`) | **`620` patches (`0001`–`0620`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,215` clean-room patches | **`1,245` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`webgpu`, `intl`, `math` Wave 20 enhancements) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `34` symbols (`prism_cabi.{h,cc}`) | **`36` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0625`) and Gecko (`0001`–`0620`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, reaching **`1,245/1,245`** verified dual-engine clean-room patches in Wave 20.

---

## 2. Dual-Engine `1,245/1,245` Patch Series Blueprint (`0611`–`0625` Chromium / `0606`–`0620` Gecko)

Wave 20 introduces zero duplicate surfaces against the verified `1,215` patches, closing remaining WebGPU compute-pipeline workgroup dispatch validation, Canvas 2D `isPointInPath()`/`isPointInStroke()` subpixel boundary hit-testing, CSS `prefers-reduced-data` live OS/network media propagation, CSS `font-optical-sizing` variable-axis optical-size shaping, SVG `SVGGraphicsElement.getBBox()` transformed bounding-box quantization, QUIC `ack_delay_exponent` transport parameter wire coherence, TLS 1.3 `signature_algorithms` (`0x000d`) ClientHello ordering, Payment Request / FedCM / Attribution Reporting FPI storage and credential partitioning, WebAudio `WaveShaperNode` `2x`/`4x` oversampling DSP determinism, WebRTC SCTP `maxMessageSize` SDP/association anchoring, WebAssembly Exception Handling (`throw`/`catch_all`) stack-unwinding timing clamping, ICU `Intl.RelativeTimeFormat` relative-unit locale resolution, and Event Timing API (`PerformanceEventTiming.duration` / `processingStart` / `processingEnd`) RFP coarsening gaps beyond prior WebGPU compute workgroup limits (`0045`/`0039`, `0440`/`0435`), SVG `getBBox` (`0348`/`0343`), QUIC transport parameters (`0030`/`0044`, `0262`/`0257`, `0601`/`0596`), Payment Request (`0198`/`0193`, `0418`/`0413`, `0459`/`0454`), FedCM (`0499`/`0494`), Attribution Reporting (`0420`/`0415`, `0498`/`0493`), `WaveShaperNode` (`0532`/`0527`), WebRTC SCTP (`0517`/`0512`), `Intl.RelativeTimeFormat` (`0235`/`0230`, `0472`/`0467`), and Event Timing (`0428`/`0423`, `0580`/`0575`).

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **WebGPU: Compute Workgroup Limits** | `0611-blink-webgpu-compute-workgroup-limits-anchor.patch` | `0606-dom-webgpu-compute-workgroup-limits-anchor.patch` | `third_party/blink/renderer/modules/webgpu/gpu_compute_pipeline.cc` / `dom/webgpu/ComputePipeline.cpp` | `webgpu`, `webgpu_wgsl`, `profile_loader` |
| **Canvas: `isPointInPath` Subpixel** | `0612-blink-canvas-ispointinpath-subpixel-quantize.patch` | `0607-dom-canvas-ispointinpath-subpixel-quantize.patch` | `third_party/blink/renderer/modules/canvas/canvas2d/base_rendering_context_2d.cc` / `dom/canvas/CanvasRenderingContext2D.cpp` | `canvas`, `math`, `profile_loader` |
| **CSS: `prefers-reduced-data` Anchor** | `0613-blink-css-prefers-reduced-data-os-anchor.patch` | `0608-layout-css-prefers-reduced-data-os-anchor.patch` | `third_party/blink/renderer/core/css/media_values.cc` / `layout/style/nsMediaFeatures.cpp` | `keyboard_css`, `profile_loader` |
| **Fonts: `font-optical-sizing` Bundled** | `0614-blink-font-optical-sizing-bundled-coherence.patch` | `0609-layout-font-optical-sizing-bundled-coherence.patch` | `third_party/blink/renderer/platform/fonts/font_description.cc` / `gfx/thebes/gfxFont.cpp` | `fonts`, `canvas`, `profile_loader` |
| **SVG: `getBBox` Subpixel Quantize** | `0615-blink-svg-getbbox-subpixel-quantize.patch` | `0610-dom-svg-getbbox-subpixel-quantize.patch` | `third_party/blink/renderer/core/svg/svg_graphics_element.cc` / `dom/svg/SVGGraphicsElement.cpp` | `rects`, `math`, `canvas`, `profile_loader` |
| **QUIC: `ack_delay_exponent` Anchor** | `0616-net-quic-ack-delay-exponent-anchor.patch` | `0611-netwerk-quic-ack-delay-exponent-anchor.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_config.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS 1.3: `signature_algorithms` Order** | `0617-net-tls13-signature-algorithms-order-anchor.patch` | `0612-netwerk-tls13-signature-algorithms-order-anchor.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **Payment Request: FPI Isolation** | `0618-blink-payment-request-fpi-isolation.patch` | `0613-dom-payment-request-fpi-isolation.patch` | `third_party/blink/renderer/modules/payments/payment_request.cc` / `dom/payments/PaymentRequest.cpp` | `storage`, `tls`, `profile_loader` |
| **FedCM: FPI Isolation** | `0619-blink-fedcm-fpi-partition-isolation.patch` | `0614-dom-fedcm-fpi-partition-isolation.patch` | `third_party/blink/renderer/modules/credentialmanagement/identity_credential.cc` / `dom/credentialmanagement/identity/IdentityCredential.cpp` | `storage`, `tls`, `profile_loader` |
| **Attribution Reporting: FPI Isolation** | `0620-blink-attribution-reporting-fpi-isolation.patch` | `0615-netwerk-attribution-reporting-fpi-isolation.patch` | `content/browser/attribution_reporting/attribution_manager_impl.cc` / `netwerk/protocol/http/nsHttpChannel.cpp` | `storage`, `tls`, `profile_loader` |
| **WebAudio: `WaveShaperNode` Oversample** | `0621-blink-webaudio-waveshaper-deterministic-oversample.patch` | `0616-dom-webaudio-waveshaper-deterministic-oversample.patch` | `third_party/blink/renderer/modules/webaudio/wave_shaper_dsp_kernel.cc` / `dom/media/webaudio/WaveShaperNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: SCTP `maxMessageSize` Anchor** | `0622-net-webrtc-sctp-max-message-size-anchor.patch` | `0617-dom-webrtc-sctp-max-message-size-anchor.patch` | `third_party/webrtc/media/sctp/dcsctp_transport.cc` / `dom/media/webrtc/transport/SctpTransport.cpp` | `webrtc`, `webrtc_codec`, `profile_loader` |
| **Wasm: Exception Handling Timing** | `0623-v8-wasm-exception-handling-timing-clamp.patch` | `0618-js-wasm-exception-handling-timing-clamp.patch` | `v8/src/wasm/wasm-js.cc` / `js/src/wasm/WasmException.cpp` | `wasm_simd`, `timing`, `profile_loader` |
| **Intl: `RelativeTimeFormat` Anchor** | `0624-v8-intl-relative-time-format-locale-anchor.patch` | `0619-js-intl-relative-time-format-locale-anchor.patch` | `v8/src/objects/js-relative-time-format.cc` / `js/src/builtin/intl/RelativeTimeFormat.cpp` | `intl`, `timezone`, `profile_loader` |
| **Timing: Event Timing RFP Coarsen** | `0625-blink-event-timing-api-rfp-coarsen.patch` | `0620-dom-event-timing-api-rfp-coarsen.patch` | `third_party/blink/renderer/core/timing/window_performance.cc` / `dom/performance/PerformanceEventTiming.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 20 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 20 Native Enforcement Mechanism | Backing Overlay Modules | Wave 20 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Anchors CSS `prefers-reduced-data` to canonical `no-preference`, normalizes QUIC `ack_delay_exponent` to RFC 9000 canonical `3`, clamps WebAssembly Exception Handling stack-unwinding timing onto deterministic RFP ticks, locks `Intl.RelativeTimeFormat` to the profile locale, and coarsens Event Timing API durations onto `8 ms` / `16 ms` RFP steps via `prism_timing_clamp_event_duration_ms`. | `keyboard_css`, `tls`, `wasm_simd`, `intl`, `timing` | `0613`, `0616`, `0623`–`0625` / `0608`, `0611`, `0618`–`0620` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Quantizes Canvas 2D `isPointInPath()`/`isPointInStroke()` subpixel hit-test coordinates and SVG `SVGGraphicsElement.getBBox()` bounding boxes onto deterministic `0.125 CSS px` / `0.25 CSS px` grids via `prism::math`, ensuring viewport-scaled vector/canvas geometry remains strictly coherent with Tor `200×100` letterboxed viewports and never leaks fractional host DPR or chrome offsets. | `canvas`, `rects`, `math`, `screen` | `0612`, `0615` / `0607`, `0610` |
| **Tor Browser — First-Party Isolation (FPI)** | Enforces triple-key FPI partitioning `(profile_id, top_level_site, frame_origin)` across Payment Request handler registries and `hasEnrolledInstrument()`/`canMakePayment()` caches, FedCM IdP login-status/account-list caches and assertion tokens, and Attribution Reporting source/trigger SQLite stores and request/response headers, eliminating cross-site correlation. | `storage`, `tls`, `timing` | `0618`–`0620` / `0613`–`0615` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Constrains CSS `font-optical-sizing` (`auto` / `opsz` variation-axis activation) strictly to the bundled OS font registry (`prism::fonts`), rejecting host-installed variable-font optical-size tables and preventing Skia/FreeType, CoreText, and DirectWrite `opsz` glyph-metric divergence. | `fonts`, `canvas` | `0614` / `0609` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / WebRTC / Wire Coherence** | Anchors WebGPU compute-pipeline workgroup limits to `prism::webgpu::GPUSupportedLimits`, validates canonical TLS 1.3 `signature_algorithms` wire ordering (`prism_tls_validate_sigalgs_order`), enforces deterministic `WaveShaperNode` `2x`/`4x` oversampling curves via `prism::math`, and locks WebRTC SCTP `maxMessageSize` to canonical `262144` bytes. | `webgpu`, `tls`, `audio`, `math`, `webrtc_codec` | `0611`, `0617`, `0621`–`0622` / `0606`, `0612`, `0616`–`0617` |

---

## 4. Graphics, Typography, CSS & SVG Determinism (`0611`–`0615` / `0606`–`0610`)

### Threat Model
1. **WebGPU Compute Workgroup Limits Dispatch Probing (`0611` / `0606`):** Even when static `GPUAdapter.limits` values are anchored (`0045`/`0039`, `0440`/`0435`), probes compile WGSL compute shaders with escalating `@workgroup_size(x, y, z)` and `var<workgroup>` shared-memory declarations or invoke `pass.dispatchWorkgroups(x, y, z)` near hardware boundaries. Backend validation errors and pipeline creation failures distinguish Apple Metal threadgroup memory ceilings (`32 KiB`) from Vulkan mobile (`16 KiB`) and desktop D3D12/Vulkan tiers.
2. **Canvas `isPointInPath()` Subpixel Hit-Test Boundary Oracle (`0612` / `0607`):** Unlike pixel readback APIs (`getImageData`/`toDataURL`), `ctx.isPointInPath(path, x, y)` and `ctx.isPointInStroke(path, x, y)` return pure booleans without touching the framebuffer. Probing fractional coordinates along Bezier curves, quadratic arcs, and mitered joins reveals Skia vs. Cairo/Direct2D/CoreGraphics path flattening tolerances and subpixel winding-rule rounding differences.
3. **CSS `prefers-reduced-data` Live-OS / Metered-Network Oracle (`0613` / `0608`):** Evaluating `@media (prefers-reduced-data: reduce)` and `matchMedia("(prefers-reduced-data: reduce)")` (alongside the `Save-Data` hint) propagates host OS metered-connection settings (Windows metered Ethernet/Wi-Fi, macOS Low Data Mode, Android Data Saver) into CSS layout and script listeners, partitioning mobile/roaming hosts from desktop baselines.
4. **CSS `font-optical-sizing` Variable-Axis Shaping Oracle (`0614` / `0609`):** When `font-optical-sizing: auto` is active on variable fonts with an `opsz` axis (e.g., San Francisco on macOS, Segoe UI Variable on Windows 11, Roboto Flex on Android), glyph stem weights, kerning, and horizontal advance widths vary nonlinearly with computed font size. Measuring layout deltas between `font-optical-sizing: auto` and `none` identifies exact host OS version and system-installed variable font builds.
5. **SVG `getBBox()` Transformed Subpixel Geometry Leakage (`0615` / `0610`):** Beyond initial `getBBox()` rounding (`0348`/`0343`), calling `SVGGraphicsElement.getBBox({ fill, stroke, markers, clipped })` on nested `<g>` containers, stroked Bezier `<path>` elements, and `<textPath>` runs returns unquantized `DOMRect` coordinates whose least-significant fractional bits expose Skia/PathKit vs. Moz2D/Cairo stroke-expansion and cubic-flattening implementations.

### Clean-Room C++20 Architecture
Extending `prism::webgpu` (`engine/src_overlay/prism/webgpu/prism_webgpu_adapter.{h,cc}`), `prism::math` (`engine/src_overlay/prism/math/prism_math_float_precision.{h,cc}`), `prism::canvas`, `prism::keyboard_css`, `prism::fonts`, and `prism::rects`:
1. **WebGPU Compute Workgroup Limits Anchor (`0611` / `0606`):** Add `ValidateComputeWorkgroupLimits()` and `ClampComputeWorkgroupLimits()` in `prism::webgpu` enforcing profile-anchored `GPUSupportedLimits` ceilings (`max_compute_workgroup_storage_size = 16384`, `max_compute_invocations_per_workgroup = 256`, `max_compute_workgroup_size_x = 256`, `max_compute_workgroup_size_y = 256`, `max_compute_workgroup_size_z = 64`, `max_compute_workgroups_per_dimension = 65535`) during both `GPUComputePipeline` creation and `dispatchWorkgroups()` validation.
2. **Canvas `isPointInPath` Subpixel Quantization (`0612` / `0607`):** Add `QuantizeSubpixelCoord(raw_coord, step_px)` (`0.125 CSS px` canonical step grid) in `prism::math` and snap `(x, y)` query coordinates and path-flattening tolerances inside `BaseRenderingContext2D::isPointInPath()` / `isPointInStroke()` and `CanvasRenderingContext2D::IsPointInPath()` / `IsPointInStroke()`, eliminating cross-backend Bezier boundary divergence.
3. **CSS `prefers-reduced-data` OS Anchor (`0613` / `0608`):** Lock `MediaValues::PrefersReducedData()` and `nsMediaFeatures` reduced-data evaluation to canonical `no-preference` under RFP across top-level documents and subframes, suppressing live OS metered-network change events.
4. **`font-optical-sizing` Bundled OS Font Coherence (`0614` / `0609`):** Restrict `font-optical-sizing: auto` `opsz` axis activation in `FontDescription` / `gfxFont` strictly to bundled OS fonts registered in `prism::fonts`, pinning canonical `opsz` clamping curves per anchored OS profile and rejecting host-only variable-font fallbacks.
5. **SVG `getBBox` Subpixel Quantization (`0615` / `0610`):** Route `SVGGraphicsElement::getBBox()` (`x`, `y`, `width`, `height` across fill, stroke, marker, and clipped options) through `prism::math::QuantizeSubpixelCoord(value, 0.25)` (`0.25 CSS px` canonical step grid), neutralizing Skia vs. Moz2D/Cairo stroke-expansion LSB drift while maintaining coherence with Tor `200×100` letterboxing.

---

## 5. QUIC / TLS 1.3 Wire Coherence & FPI Payment Request / FedCM / Attribution Reporting Isolation (`0616`–`0620` / `0611`–`0615`)

### Threat Model
1. **QUIC `ack_delay_exponent` Transport Parameter Fingerprinting (RFC 9000 §18.2, `0616` / `0611`):** The QUIC `ack_delay_exponent` (`0x0a`) transport parameter scales `ACK` frame delay fields ($2^{\text{exponent}}\,\mu\text{s}$). Non-default or custom client stacks emit divergent exponents (e.g., `0`, `6`, `10` instead of RFC 9000's canonical `3`), allowing passive middleboxes and HTTP/3 edge servers to distinguish modified stacks from authentic Chromium QUICHE and Gecko Neqo clients.
2. **TLS 1.3 `signature_algorithms` Extension Order Fingerprinting (RFC 8446 §4.2.3, `0617` / `0612`):** JA4 and TLS 1.3 edge classifiers inspect the exact ordered list of `SignatureScheme` code points in the ClientHello `signature_algorithms` extension (`0x000d`). Authentic Chromium M159 (BoringSSL) advertises `0x0403,0x0804,0x0401,0x0503,0x0805,0x0501,0x0806,0x0601` (`ecdsa_secp256r1_sha256` first, no legacy SHA-1 or Ed25519 in default set), whereas Gecko 159 (NSS) advertises its canonical ECDSA/RSA-PSS/PKCS#1 sequence (`0x0403,0x0503,0x0603,0x0804,0x0805,0x0806,0x0401,0x0501,0x0601`). Reordered, truncated, or duplicated `signature_algorithms` lists immediately flag TLS incoherence.
3. **Payment Request Cross-Site Instrument & Handler Correlation (`0618` / `0613`):** Even with `canMakePayment()` privacy gates (`0198`/`0193`, `0418`/`0413`, `0459`/`0454`), `PaymentRequest` handler manifests, `hasEnrolledInstrument()` rate-limit buckets, and payment-method identifier caches can leak enrolled payment apps or correlate user sessions across top-level sites unless bound to strict triple-key FPI.
4. **FedCM Cross-Site IdP Login-Status & Account-List Leakage (`0619` / `0614`):** Federated Credential Management (`navigator.credentials.get({ identity: ... })`) queries identity-provider `/.well-known/web-identity`, `accounts_endpoint`, and `IdP-SignIn-Status` state. Without triple-key FPI partitioning on IdP login-status flags, cooldown timers, and account caches, an embedded or collaborating relying party can infer cross-site authentication state.
5. **Attribution Reporting Cross-Site Source/Trigger Correlation (`0620` / `0615`):** Beyond default API suppression (`0420`/`0415`) and header stripping (`0498`/`0493`), any residual Attribution Reporting (`Attribution-Reporting-Register-Source`, `Attribution-Reporting-Register-Trigger`, debug keys, and SQLite pending-report queues) operating across top-level sites violates Tor-aligned FPI and enables cross-site conversion linkage.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota`:
1. **QUIC `ack_delay_exponent` Anchor (`0616` / `0611`):** Add `ClampQuicAckDelayExponent(raw_exponent)` in `prism::tls` locking QUIC `ack_delay_exponent` (`0x0a`) in QUICHE (`QuicConfig`) and Neqo (`Http3Session`) to RFC 9000 canonical `3` (`8 µs` ACK delay unit, range-validated against `[0, 20]`).
2. **TLS 1.3 `signature_algorithms` Order Anchor (`0617` / `0612`):** Add `VerifyTlsSignatureAlgorithmsOrder(sigalgs_csv)` in `prism::tls` (exported via C-ABI symbol `#36`, `prism_tls_validate_sigalgs_order`) leveraging the existing `kSigAlgEcdsaSecp256r1Sha256` (`0x0403`), `kSigAlgRsaPssRsaeSha256` (`0x0804`), `kSigAlgRsaPkcs1Sha256` (`0x0401`), `kSigAlgEcdsaSecp384r1Sha384` (`0x0503`), `kSigAlgRsaPssRsaeSha384` (`0x0805`), `kSigAlgRsaPkcs1Sha384` (`0x0501`), `kSigAlgRsaPssRsaeSha512` (`0x0806`), and `kSigAlgRsaPkcs1Sha512` (`0x0601`) constants (plus `0x0603` ECDSA-P521-SHA512 for Gecko NSS) to verify exact canonical ClientHello ordering with zero duplicates or unknown schemes.
3. **Triple-Key FPI for Payment Request, FedCM, and Attribution Reporting (`0618`–`0620` / `0613`–`0615`):** Bind every Payment Request handler/enrollment cache, FedCM IdP login-status/account store, and Attribution Reporting source/trigger queue strictly to:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$
   suppressing cross-site attribution headers and isolating payment and federated identity state per `(profile_id, top_level_site, frame_origin)`.

| Wire / Partition Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **QUIC `ack_delay_exponent` (`0x0a`)** | `3` (`8 µs` canonical QUICHE) | `3` (`8 µs` canonical Neqo) | Clamped by `ClampQuicAckDelayExponent` |
| **TLS 1.3 `signature_algorithms` (`0x000d`)** | `0x0403,0x0804,0x0401,0x0503,0x0805,0x0501,0x0806,0x0601` | `0x0403,0x0503,0x0603,0x0804,0x0805,0x0806,0x0401,0x0501,0x0601` | Verified by `prism_tls_validate_sigalgs_order` |
| **Payment Request & FedCM Scope** | Triple-key FPI handler & IdP isolation | Triple-key FPI handler & IdP isolation | Zero cross-site enrollment or IdP login leaks |
| **Attribution Reporting Store & Headers** | Triple-key FPI isolated / headers stripped | Triple-key FPI isolated / headers stripped | Eliminates cross-site conversion correlation |

---

## 6. Audio, WebRTC, WebAssembly, ICU & Event Timing Hardening (`0621`–`0625` / `0616`–`0620`)

### Threat Model
1. **WebAudio `WaveShaperNode` `2x`/`4x` Oversampling DSP Drift (`0621` / `0616`):** Even with deterministic waveshaper curve lookup (`0532`/`0527`), enabling `waveShaper.oversample = "2x"` or `"4x"` engages platform-specific SIMD up-sampler and down-sampler FIR polyphase filters (SSE2/AVX2 vs. ARM NEON vs. Apple vDSP). Tiny FMA contraction and denormal-flushing differences across architectures yield distinct `OfflineAudioContext` float32 hashes.
2. **WebRTC SCTP `maxMessageSize` SDP & Association Fingerprinting (`0622` / `0617`):** Beyond prior DataChannel SCTP guards (`0517`/`0512`), `RTCSctpTransport.maxMessageSize` and the SDP `a=max-message-size:` attribute expose stack- and OS-dependent socket buffer ceilings (`65536`, `262144`, `1073741823`, or dynamic host memory derivatives), letting remote WebRTC peers distinguish Chromium dcSCTP, Gecko usrsctp, and mobile memory-constrained builds.
3. **WebAssembly Exception Handling (`throw`/`catch_all`) Timing Oracle (`0623` / `0618`):** Tight loops throwing and catching `WebAssembly.Exception` objects across Wasm/JS boundaries exhibit measurable microsecond timing differences across CPU microarchitectures (Intel vs. AMD vs. Apple Silicon) and OS unwind tables (Windows SEH vs. DWARF `.eh_frame`), creating a subtle host-ABI timing side channel.
4. **`Intl.RelativeTimeFormat` Host Locale & CLDR Unit Fallback (`0624` / `0619`):** Even with prior `Intl.RelativeTimeFormat` locale checks (`0235`/`0230`, `0472`/`0467`), invoking `new Intl.RelativeTimeFormat(undefined, { numeric: "auto", style: "short" | "narrow" }).format(-1, "day")` inside Dedicated/Shared Workers or detached iframes can fall back to the host OS locale or system ICU CLDR relative-time tables when `icudtl.dat` resolution is not pinned to `PrismRuntimeProfile::locale`.
5. **Event Timing API (`PerformanceEventTiming`) High-Resolution Input Latency Oracle (`0625` / `0620`):** The Event Timing API (`PerformanceObserver({ type: "event" })`) exposes `processingStart`, `processingEnd`, `startTime`, and `duration` on pointer, keyboard, and click events. Even with `8 ms` spec rounding on `duration`, uncoarsened `processingStart`/`processingEnd` deltas and inconsistent `duration` clamping across platforms leak CPU single-thread speed, main-thread scheduling jitter, and input-device polling cadence.

### Clean-Room C++20 Architecture
Extending `prism::math` (`engine/src_overlay/prism/math/prism_math_float_precision.{h,cc}`), `prism::intl` (`engine/src_overlay/prism/intl/prism_intl_collator_locale.{h,cc}`), `prism::timing` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`), `prism::audio`, `prism::webrtc_codec`, and `prism::wasm_simd`:
1. **WebAudio `WaveShaperNode` Deterministic Oversampling (`0621` / `0616`):** Add `ClampWaveShaperSample(raw_sample)` and deterministic scalar-equivalent polyphase filter rounding in `prism::math` (`[-1.0, 1.0]` clamped, denormals flushed to `+0.0`, `1e-6` IEEE-754 quantization step) inside `WaveShaperDSPKernel` / `WaveShaperNode` for `none`, `2x`, and `4x` oversampling modes, neutralizing AVX2/NEON/vDSP drift.
2. **WebRTC SCTP `maxMessageSize` Anchor (`0622` / `0617`):** Lock `RTCSctpTransport::maxMessageSize()` and SDP `a=max-message-size:` emission in `DcSctpTransport` / `SctpTransport` to the canonical `262144` bytes (`256 KiB`) ceiling validated by `prism_webrtc_validate_sctp_profile`, eliminating host socket-buffer leakage.
3. **Wasm Exception Handling Timing Clamp (`0623` / `0618`):** Route `WebAssembly.Exception` unwind-boundary timestamps in V8 (`wasm-js.cc`) and SpiderMonkey (`WasmException.cpp`) through `prism::timing::MonotonicTimingClamper` (`0.1 ms` RFP floor with monotonic progression), preventing sub-millisecond SEH/DWARF unwind profiling.
4. **`Intl.RelativeTimeFormat` Locale Anchor (`0624` / `0619`):** Add `ResolveRelativeTimeFormatLocale()` and `ValidateRelativeTimeFormatUnit()` in `prism::intl` pinning `Intl.RelativeTimeFormat` locale resolution, `numeric` (`always`/`auto`), and CLDR unit formatting exclusively to `PrismRuntimeProfile::locale` and bundled `icudtl.dat` across main-thread, iframe, and Worker contexts.
5. **Event Timing API RFP Coarsening (`0625` / `0620`):** Add `ClampEventTimingDurationMs(raw_duration_ms)` in `prism::timing` (exported via C-ABI symbol `#35`, `prism_timing_clamp_event_duration_ms`) rounding `PerformanceEventTiming.duration` onto deterministic `8.0 ms` RFP steps (with `0.0 ms` floor and `10000.0 ms` sanity ceiling) and coarsening `processingStart`/`processingEnd` onto `16.67 ms` (`60 Hz`) compositor ticks inside `WindowPerformance` / `PerformanceEventTiming`.

---

## 7. C++20 Overlay Enhancements & `36`-Symbol C-ABI Design (`libprism_engine.so`)

### Wave 20 C++20 Overlay Enhancements (`engine/src_overlay/prism/`)
1. **`webgpu` (`prism_webgpu_adapter.{h,cc}`):** Builds on `GPUSupportedLimits`, `SynthesizeWebGpuProfile()`, and `VerifyWebGpuWebGlParity()` to add `ClampComputeWorkgroupLimits(requested, profile_limits)` and `ValidateComputeWorkgroupDispatch(wg_x, wg_y, wg_z, storage_bytes, limits)` enforcing deterministic workgroup-size (`256×256×64`, `256` invocations, `16384` B shared storage, `65535` dispatches/dimension) ceilings across D3D12, Vulkan, and Metal.
2. **`intl` (`prism_intl_collator_locale.{h,cc}`):** Builds on `LocaleProfile`, `CanonicalizeBcp47Tag()`, and `VerifyLocaleTimezoneCoherence()` to add `ResolveRelativeTimeFormatLocale(requested_tag, profile)` and `ValidateRelativeTimeFormatUnit(unit_name)` pinning `Intl.RelativeTimeFormat` resolution across main-thread and Worker contexts strictly to the profile's anchored BCP-47 locale and bundled `icudtl.dat`.
3. **`math` (`prism_math_float_precision.{h,cc}`):** Builds on `FloatPrecisionEngine`, `CanonicalizeNaN()`, and `OsLibmProfile` to add `QuantizeSubpixelCoord(raw_coord, step_px)` (`0.125 px` for Canvas `isPointInPath`, `0.25 px` for SVG `getBBox`) and `ClampWaveShaperSample(raw_sample)` (denormal-flushed `[-1.0, 1.0]` deterministic `1e-6` rounding for `WaveShaperNode` `2x`/`4x` oversampling).
4. **C-ABI Backing Helpers (`timing` & `tls`):** Extends `prism::timing` (`prism_performance_timing.{h,cc}`) with `ClampEventTimingDurationMs(raw_duration_ms)` (backing C-ABI `#35`, `prism_timing_clamp_event_duration_ms`) and extends `prism::tls` (`prism_tls_ja4_profile.{h,cc}`) with `ClampQuicAckDelayExponent(raw_exponent)` and `VerifyTlsSignatureAlgorithmsOrder(sigalgs_csv)` (backing C-ABI `#36`, `prism_tls_validate_sigalgs_order`).

### Complete `36`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

`engine/ffi/libprism_engine.so` exposes a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). All `34` existing exports are empirically verified in `engine/ffi/prism_cabi.h` and `nm -D --defined-only engine/ffi/libprism_engine.so`. Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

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
| **35** | **`prism_timing_clamp_event_duration_ms(raw_duration_ms, out_clamped_ms)`** | **Wave 20 Additive** | **`prism_performance_timing` — clamps and rounds `PerformanceEventTiming.duration` onto deterministic `8.0 ms` RFP steps (`[0.0, 10000.0] ms` bounds)** |
| **36** | **`prism_tls_validate_sigalgs_order(sigalgs_csv)`** | **Wave 20 Additive** | **`prism_tls_ja4_profile` — validates canonical TLS 1.3 ClientHello `signature_algorithms` (`0x000d`) wire order for Chromium M159 BoringSSL and Gecko 159 NSS with zero duplicates** |

### Wave 20 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #35: Clamps and rounds a raw Event Timing API duration (in ms) onto
 * deterministic 8.0 ms RFP steps within [0.0, 10000.0] ms, writing the
 * coarsened duration into *out_clamped_ms.
 * Returns PRISM_OK (0) on success,
 * PRISM_ERR_INVALID_ARG (-1) if out_clamped_ms is NULL, or if raw_duration_ms
 * is NaN, Inf, or < 0.0. */
PRISM_CABI_EXPORT int32_t prism_timing_clamp_event_duration_ms(
    double raw_duration_ms,
    double* out_clamped_ms);

/* Symbol #36: Validates that a TLS 1.3 ClientHello signature_algorithms
 * (0x000d) sequence (comma-separated IANA hex scheme IDs, e.g.
 * "0x0403,0x0804,0x0401,0x0503,0x0805,0x0501,0x0806,0x0601" for Chromium M159
 * or "0x0403,0x0503,0x0603,0x0804,0x0805,0x0806,0x0401,0x0501,0x0601" for
 * Gecko 159) matches an authentic anchored engine wire order with zero
 * duplicate or unknown signature schemes.
 * Returns 1 if valid/coherent, 0 if incoherent/reordered,
 * PRISM_ERR_INVALID_ARG (-1) if sigalgs_csv is NULL or empty. */
PRISM_CABI_EXPORT int32_t prism_tls_validate_sigalgs_order(
    const char* sigalgs_csv);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive:** Symbols `#1`–`#34` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#35`–`#36` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`36` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 20 patch (`0611`–`0625` Chromium, `0606`–`0620` Gecko), overlay enhancement (`webgpu`, `intl`, `math`, `timing`, `tls`), and C-ABI symbol addition (`#35`–`#36`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,245/1,245`** patches (`625` Chromium `0001`–`0625` + `620` Gecko `0001`–`0620`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `36`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies `36` exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/NaN C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
