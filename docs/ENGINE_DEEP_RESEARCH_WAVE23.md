<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 23 Deep Research & Clean-Room Architecture (`1,335/1,335` Dual-Engine Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,335/1,335` Dual-Engine Clean-Room Patch Series** (`670` Chromium M159 `0001`–`0670` + `665` Gecko 159 `0001`–`0665`) and **`42`-Symbol Native C-ABI (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the Wave 22 `1,305/1,305` baseline by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **WebGPU `maxComputeWorkgroupSize`/`maxComputeInvocationsPerWorkgroup` anchor**, **Canvas 2D `Path2D::roundRect` Bezier coherence**, **CSS subgrid track sizing quantization**, **CSS `backdrop-filter` blur kernel coherence**, **SVG `feGaussianBlur` precision coherence**, **QUIC RFC 9000 `active_connection_id_limit` anchor**, **TLS 1.3 RFC 8879 `compress_certificate` algorithm order anchor**, **Protected Audience API FPI isolation**, **`navigator.cookieDeprecationLabel` FPI isolation**, **Storage Access Handle (`StorageAccessHandle`) FPI isolation**, **WebAudio `StereoPannerNode` deterministic equal-power curve**, **WebRTC ICE candidate pair RTT coarsening**, **Wasm Tail Call frame depth clamp**, **`Intl.Collator` sort-key anchor**, and **First Input Delay (FID) RFP coarsening**, paired with C++20 overlay enhancements (`webgpu_wgsl`, `storage`, `webrtc_codec`) and the additive **`40 → 42` C-ABI expansion** (`prism_webrtc_coarsen_ice_rtt_ms`, `prism_tls_validate_cert_compression_algs`).

---

## 1. Milestone Baseline & Wave 23 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Wave 22 Baseline (`1,305/1,305` Milestone) | Wave 23 Target (`1,335/1,335` Milestone) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `655` patches (`0001`–`0655`) | **`670` patches (`0001`–`0670`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `650` patches (`0001`–`0650`) | **`665` patches (`0001`–`0665`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,305` clean-room patches | **`1,335` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`webgpu_wgsl`, `storage`, `webrtc_codec` Wave 23 enhancements) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `40` symbols (`prism_cabi.{h,cc}`) | **`42` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0670`) and Gecko (`0001`–`0665`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, reaching **`1,335/1,335`** verified dual-engine clean-room patches in Wave 23.

---

## 2. Dual-Engine `1,335/1,335` Patch Series Blueprint (`0656`–`0670` Chromium / `0651`–`0665` Gecko)

Wave 23 introduces zero duplicate surfaces against the Wave 22 `1,305` patch series, closing remaining WebGPU `maxComputeWorkgroupSizeX/Y/Z` and `maxComputeInvocationsPerWorkgroup` hardware-dispatch probing, Canvas 2D `Path2D::roundRect()` corner Bezier control-point divergence, CSS subgrid (`grid-template-columns: subgrid` / `grid-template-rows: subgrid`) subpixel track sizing leakage, CSS `backdrop-filter: blur()` Gaussian kernel and edge-padding divergence, SVG `<feGaussianBlur>` separable convolution precision drift, QUIC RFC 9000 `active_connection_id_limit` (`0x0e`) transport parameter fingerprinting, TLS 1.3 RFC 8879 `compress_certificate` (`0x001b`) algorithm-list ordering contradictions, Protected Audience API (`joinAdInterestGroup` / `runAdAuction`), `navigator.cookieDeprecationLabel`, and Storage Access Handle (`document.requestStorageAccess(types)` / `StorageAccessHandle`) cross-site FPI leaks, WebAudio `StereoPannerNode` `libm` equal-power panning drift, WebRTC `RTCIceCandidatePairStats` sub-millisecond RTT topology probing, WebAssembly Tail Call (`return_call` / `return_call_indirect`) stack/trampoline depth probing, ICU `Intl.Collator` UCA sort-key revision leakage, and First Input Delay (`PerformanceEventTiming` `first-input`) event-loop latency oracle gaps beyond prior WebGPU workgroup coherence (`0440`/`0435`, `0611`/`0606`), `CanvasRenderingContext2D.roundRect` determinism (`0127`/`0122`), and `Intl.Collator` locale/sort-order anchoring (`0028`/`0027`, `0233`/`0228`, `0427`/`0422`).

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **WebGPU: Compute Workgroup Size/Invocations** | `0656-blink-webgpu-compute-workgroup-size-invocations-anchor.patch` | `0651-dom-webgpu-compute-workgroup-size-invocations-anchor.patch` | `third_party/blink/renderer/modules/webgpu/gpu_supported_limits.cc` / `dom/webgpu/SupportedLimits.cpp` | `webgpu_wgsl`, `webgpu`, `profile_loader` |
| **Canvas: `Path2D::roundRect` Bezier** | `0657-blink-canvas-path2d-roundrect-bezier-coherence.patch` | `0652-dom-canvas-path2d-roundrect-bezier-coherence.patch` | `third_party/blink/renderer/modules/canvas/canvas2d/canvas_path.cc` / `dom/canvas/CanvasPath.cpp` | `canvas`, `math`, `profile_loader` |
| **CSS: Subgrid Track Sizing Quantize** | `0658-blink-css-subgrid-track-sizing-quantize.patch` | `0653-layout-css-subgrid-track-sizing-quantize.patch` | `third_party/blink/renderer/core/layout/grid/grid_layout_algorithm.cc` / `layout/generic/nsGridContainerFrame.cpp` | `rects`, `keyboard_css`, `profile_loader` |
| **CSS: `backdrop-filter` Blur Kernel** | `0659-blink-css-backdrop-filter-blur-kernel-coherence.patch` | `0654-layout-css-backdrop-filter-blur-kernel-coherence.patch` | `third_party/blink/renderer/core/paint/paint_layer.cc` / `gfx/wr/webrender/src/picture.rs` | `canvas`, `math`, `keyboard_css`, `profile_loader` |
| **SVG: `feGaussianBlur` Precision** | `0660-blink-svg-fegaussianblur-precision-coherence.patch` | `0655-dom-svg-fegaussianblur-precision-coherence.patch` | `third_party/blink/renderer/core/svg/svg_fe_gaussian_blur_element.cc` / `dom/svg/SVGFEGaussianBlurElement.cpp` | `canvas`, `math`, `rects`, `profile_loader` |
| **QUIC: `active_connection_id_limit`** | `0661-net-quic-active-connection-id-limit-anchor.patch` | `0656-netwerk-quic-active-connection-id-limit-anchor.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_config.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS 1.3: RFC 8879 `compress_certificate`** | `0662-net-tls13-rfc8879-compress-certificate-order-anchor.patch` | `0657-security-tls13-rfc8879-compress-certificate-order-anchor.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **FPI: Protected Audience Isolation** | `0663-blink-protected-audience-fpi-isolation.patch` | `0658-dom-protected-audience-fpi-isolation.patch` | `third_party/blink/renderer/modules/ad_auction/navigator_auction.cc` / `dom/base/Navigator.cpp` | `storage`, `tls`, `profile_loader` |
| **FPI: `cookieDeprecationLabel` Isolation** | `0664-blink-cookie-deprecation-label-fpi-isolation.patch` | `0659-dom-cookie-deprecation-label-fpi-isolation.patch` | `third_party/blink/renderer/modules/cookie_deprecation_label/cookie_deprecation_label.cc` / `dom/base/Navigator.cpp` | `storage`, `profile_loader` |
| **FPI: Storage Access Handle Isolation** | `0665-blink-storage-access-handle-fpi-isolation.patch` | `0660-dom-storage-access-handle-fpi-isolation.patch` | `third_party/blink/renderer/modules/storage_access/storage_access_handle.cc` / `dom/base/Document.cpp` | `storage`, `tls`, `profile_loader` |
| **WebAudio: `StereoPannerNode` Curve** | `0666-blink-webaudio-stereopanner-equal-power-deterministic.patch` | `0661-dom-webaudio-stereopanner-equal-power-deterministic.patch` | `third_party/blink/renderer/modules/webaudio/stereo_panner_handler.cc` / `dom/media/webaudio/StereoPannerNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: ICE Candidate Pair RTT** | `0667-blink-webrtc-ice-candidate-pair-rtt-coarsen.patch` | `0662-dom-webrtc-ice-candidate-pair-rtt-coarsen.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_stats_report.cc` / `dom/media/webrtc/jsapi/PeerConnectionImpl.cpp` | `webrtc_codec`, `webrtc`, `timing`, `profile_loader` |
| **Wasm: Tail Call Frame Depth Clamp** | `0668-v8-wasm-tail-call-frame-depth-clamp.patch` | `0663-js-wasm-tail-call-frame-depth-clamp.patch` | `v8/src/wasm/baseline/liftoff-compiler.cc` / `js/src/wasm/WasmBaselineCompile.cpp` | `wasm_simd`, `profile_loader` |
| **Intl: `Collator` Sort-Key Anchor** | `0669-v8-intl-collator-sort-key-anchor.patch` | `0664-js-intl-collator-sort-key-anchor.patch` | `v8/src/objects/js-collator.cc` / `js/src/builtin/intl/Collator.cpp` | `intl`, `profile_loader` |
| **Timing: First Input Delay (FID) RFP** | `0670-blink-first-input-delay-rfp-coarsen.patch` | `0665-dom-first-input-delay-rfp-coarsen.patch` | `third_party/blink/renderer/core/timing/window_performance.cc` / `dom/performance/PerformanceEventTiming.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 23 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 23 Native Enforcement Mechanism | Backing Overlay Modules | Wave 23 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Coarsens WebRTC ICE candidate pair RTT metrics onto `5.0 ms` steps via `prism_webrtc_coarsen_ice_rtt_ms`, clamps Wasm Tail Call frame/trampoline depth against host stack probing, locks `Intl.Collator` UCA sort-key tables to the bundled ICU revision, and coarsens First Input Delay (`first-input` `PerformanceEventTiming`) onto `8.0 ms` / `16.67 ms` RFP boundaries. | `webrtc_codec`, `wasm_simd`, `intl`, `timing` | `0667`–`0670` / `0662`–`0665` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Quantizes CSS subgrid (`grid-template-columns: subgrid` / `grid-template-rows: subgrid`) resolved track sizes onto deterministic `0.5 CSS px` steps and enforces deterministic `backdrop-filter: blur()` and SVG `<feGaussianBlur>` kernel radii so nested grid geometry and compositor filter bounds never expose fractional letterbox margins or host DPR zoom. | `rects`, `keyboard_css`, `canvas`, `math` | `0658`–`0660` / `0653`–`0655` |
| **Tor Browser — First-Party Isolation (FPI)** | Isolates and disables cross-site Protected Audience interest groups/auctions (`navigator.joinAdInterestGroup` / `runAdAuction`), disables `navigator.cookieDeprecationLabel` cohort exposure, and strictly partitions `StorageAccessHandle` non-cookie storage (`localStorage`, `indexedDB`, `locks`, `caches`, `BroadcastChannel`, `SharedWorker`) under the `(profile_id, top_level_site, frame_origin)` FPI key. | `storage`, `tls` | `0663`–`0665` / `0658`–`0660` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Preserves Canvas 2D `Path2D::roundRect` Bezier path coherence, CSS subgrid intrinsic sizing, and SVG `feGaussianBlur` filter rasterization against the bundled OS font registry (`prism::fonts`) and `prism::canvas` farbler so rounded containers and blurred text-backed filters never leak host font-metric or rasterizer artifacts. | `canvas`, `rects`, `fonts` | `0657`–`0660` / `0652`–`0655` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / WebRTC / Wire Coherence** | Anchors WebGPU `maxComputeWorkgroupSizeX/Y/Z` and `maxComputeInvocationsPerWorkgroup` to the `GpuHardwareTier`, normalizes QUIC RFC 9000 `active_connection_id_limit` (`0x0e`) and TLS 1.3 RFC 8879 `compress_certificate` (`0x001b`) order via `prism_tls_validate_cert_compression_algs`, and enforces deterministic double-promoted float32 `StereoPannerNode` equal-power curves. | `webgpu_wgsl`, `tls`, `audio`, `webrtc_codec` | `0656`, `0661`–`0662`, `0666`–`0667` / `0651`, `0656`–`0657`, `0661`–`0662` |

---

## 4. Graphics, Canvas, CSS & SVG Determinism (`0656`–`0660` / `0651`–`0655`)

### Threat Model
1. **WebGPU `maxComputeWorkgroupSize` & `maxComputeInvocationsPerWorkgroup` Hardware-Dispatch Probing (`0656` / `0651`):** Beyond general workgroup-limit coherence (`0440`/`0435`, `0611`/`0606`), `GPUAdapter.limits` and `GPUDevice.limits` expose the exact 4-tuple `(maxComputeWorkgroupSizeX, maxComputeWorkgroupSizeY, maxComputeWorkgroupSizeZ, maxComputeInvocationsPerWorkgroup)` alongside WGSL `@workgroup_size(x, y, z)` pipeline compilation validation. Desktop NVIDIA/AMD GPUs commonly expose `(1024, 1024, 64, 1024)`, Apple Silicon Metal exposes `(1024, 1024, 64, 1024)` or `(256, 256, 64, 256)` depending on tier, and integrated Intel/mobile Mali/Adreno drivers expose asymmetric limits (`512`, `768`, `1024`). Requesting elevated `requiredLimits` via `requestDevice()` or probing pipeline validation failure boundaries reveals the underlying physical GPU driver.
2. **Canvas 2D `Path2D::roundRect` Corner Bezier Divergence (`0657` / `0652`):** While direct `CanvasRenderingContext2D.roundRect()` subpixel rounding is anchored (`0127`/`0122`), constructing reusable `Path2D` instances via `path.roundRect(x, y, w, h, radii)` and combining them with `addPath()`, `isPointInPath()`, `isPointInStroke()`, or `clip()` exercises distinct corner cubic-Bezier control-point constants ($\kappa = \frac{4}{3}(\sqrt{2}-1) \approx 0.55228475$) and radius-clamping math in Skia (`SkPath::addRRect`) vs. Moz2D (`PathBuilder`), producing measurable hit-test and anti-aliased edge pixel differences across CPU/GPU backends.
3. **CSS Subgrid Track Sizing Subpixel Leakage (`0658` / `0653`):** Nested CSS Grid containers using `grid-template-columns: subgrid` or `grid-template-rows: subgrid` inherit fractional parent track sizes and gutters across multiple nesting levels. Reading `getComputedStyle(subgridEl).gridTemplateColumns` or `getBoundingClientRect()` on subgrid children exposes engine-specific `LayoutUnit` (1/64 px fixed-point in Blink vs. `nscoord` 1/60 CSS px in Gecko) rounding residuals and fractional viewport/letterbox remainders.
4. **CSS `backdrop-filter: blur()` Kernel & Edge-Padding Divergence (`0659` / `0654`):** Compositing `backdrop-filter: blur(Npx)` over high-contrast checkerboard or gradient backdrops executes backend-specific Gaussian blur shaders (Skia Ganesh/Graphite vs. Gecko WebRender) with divergent sigma-to-kernel-radius truncation, downsampling mip-thresholds, and border-clamping modes. Measuring rendered output via timing or pixel capture reveals the exact GPU compositor backend and driver shader precision.
5. **SVG `feGaussianBlur` Separable Convolution Precision Drift (`0660` / `0655`):** `<feGaussianBlur stdDeviation="x y" edgeMode="...">` switches between exact Gaussian convolution (for small $\sigma < 2.0$) and 3-pass box-blur approximation (for larger $\sigma \ge 2.0$) per W3C Filter Effects §9.14. Implementation differences in the switching threshold, float32 SIMD vs. scalar accumulation, and subnormal handling cause deterministic pixel-value divergence when SVG filters are rasterized into `<canvas>` via `drawImage()`.

### Clean-Room C++20 Architecture
Extending `prism::webgpu_wgsl` (`engine/src_overlay/prism/webgpu_wgsl/prism_webgpu_wgsl_limits.{h,cc}`), `prism::canvas`, `prism::privacy` (`rects`), `prism::keyboard_css`, and `prism::math`:
1. **WebGPU Compute Workgroup Size & Invocations Anchor (`0656` / `0651`):** Add `VerifyComputeWorkgroupSizeAndInvocations(...)` and `ClampComputeWorkgroupLimits(...)` in `prism::webgpu_wgsl` pinning `(maxComputeWorkgroupSizeX, maxComputeWorkgroupSizeY, maxComputeWorkgroupSizeZ, maxComputeInvocationsPerWorkgroup)` to canonical `GpuHardwareTier` ceilings (`(256, 256, 64, 256)` WebGPU baseline or `(1024, 1024, 64, 1024)` desktop tier) inside `GPUSupportedLimits` and `dom::webgpu::SupportedLimits`, and enforcing identical bounds during `requestDevice()` `requiredLimits` negotiation and WGSL `@workgroup_size` validation.
2. **Canvas 2D `Path2D::roundRect` Bezier Coherence (`0657` / `0652`):** Normalize corner radii scaling (`min(1.0, w / (rTL + rTR), ...)`) and cubic-Bezier $\kappa$ control-point coordinates in double precision with canonical rounding inside `CanvasPath::roundRect` and `dom::CanvasPath::RoundRect` via `prism::canvas` and `prism::math`, ensuring bit-coherent `Path2D` geometry for `fill()`, `stroke()`, `clip()`, and `isPointInPath()`.
3. **CSS Subgrid Track Sizing Quantization (`0658` / `0653`):** Quantize resolved subgrid track breadths and serialized `getComputedStyle()` track lists in `GridLayoutAlgorithm` and `nsGridContainerFrame` onto deterministic `0.5 CSS px` steps via `prism::privacy`, neutralizing Blink `1/64 px` vs. Gecko `1/60 px` subgrid rounding divergence and preserving Tor `200×100` letterboxing invariants.
4. **CSS `backdrop-filter` Blur Kernel Coherence (`0659` / `0654`):** Clamp `backdrop-filter: blur()` standard deviation $\sigma$ to canonical `0.5 px` steps (capped at `64.0 px`) with normalized clamp-to-edge sampling and deterministic shader precision hints inside Blink `PaintLayer` and Gecko WebRender picture compositing via `prism::canvas` and `prism::keyboard_css`.
5. **SVG `feGaussianBlur` Precision Coherence (`0660` / `0655`):** Quantize `SVGFEGaussianBlurElement` `stdDeviationX`/`stdDeviationY` onto deterministic `0.25` steps (clamped to `[0.0, 64.0]`), unify the Gaussian-vs-box-blur approximation threshold, and flush subnormal convolution intermediates to `+0.0f` via `prism::math` and `prism::canvas`.

---

## 5. QUIC / TLS 1.3 Wire Coherence & FPI Protected Audience / `cookieDeprecationLabel` / Storage Access Handle Isolation (`0661`–`0665` / `0656`–`0660`)

### Threat Model
1. **QUIC RFC 9000 `active_connection_id_limit` Transport Parameter Fingerprinting (`0661` / `0656`):** The QUIC `active_connection_id_limit` (`0x0e`) transport parameter (RFC 9000 §18.2) specifies the maximum number of connection IDs from the peer that an endpoint is willing to store (minimum `2`). Authentic Chromium M159 QUICHE advertises `2` (or `8` under multi-path/migration profiles), whereas authentic Gecko 159 Neqo advertises `8`. Emitting non-canonical values (`< 2`, `16`, `64`, or omitted when expected) creates a deterministic QUIC Initial-packet stack fingerprint at CDN edge nodes.
2. **TLS 1.3 RFC 8879 `compress_certificate` (`0x001b`) Algorithm Order Fingerprinting (`0662` / `0657`):** The RFC 8879 `compress_certificate` (`0x001b`) ClientHello extension advertises supported certificate compression algorithms in preference order: `zlib` (`0x0001`), `brotli` (`0x0002`), and `zstd` (`0x0003`). Authentic Chromium M159 (BoringSSL) advertises `brotli` (`0x0002`) only, whereas authentic Gecko 159 (NSS) advertises `zlib,brotli,zstd` (`0x0001,0x0002,0x0003`). Duplicate entries, unknown algorithm IDs, or cross-engine ordering mismatches immediately trigger JA4/TLS wire-coherence contradictions.
3. **Protected Audience API Cross-Site Interest-Group Leakage (`0663` / `0658`):** `navigator.joinAdInterestGroup()`, `navigator.leaveAdInterestGroup()`, `navigator.runAdAuction()`, and `navigator.updateAdInterestGroups()` persist cross-site behavioral interest groups in browser-managed storage and execute on-device ad auctions across unrelated first-party origins, directly violating Tor First-Party Isolation (FPI) and enabling cross-site cohort fingerprinting.
4. **`navigator.cookieDeprecationLabel` Cross-Site Cohort Exposure (`0664` / `0659`):** `navigator.cookieDeprecationLabel.getValue()` returns an experiment-arm cohort string assigned by browser telemetry/rollout infrastructure to third-party cookie deprecation testing groups. Even a short cohort label leaks browser experiment membership and stable cross-site entropy across unrelated top-level origins.
5. **Storage Access Handle (`StorageAccessHandle`) Non-Cookie FPI Bypass (`0665` / `0660`):** `document.requestStorageAccess({ all: true })` returns a `StorageAccessHandle` exposing unpartitioned third-party `sessionStorage`, `localStorage`, `indexedDB`, `locks`, `caches`, `getDirectory()`, `createObjectURL()`, `BroadcastChannel`, `SharedWorker`, and `estimate()`. Granting unpartitioned handles inside embedded third-party iframes breaks Tor FPI storage boundaries and allows cross-site identity linkage without cookies.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota` (`engine/src_overlay/prism/storage/prism_storage_quota.{h,cc}`):
1. **QUIC RFC 9000 `active_connection_id_limit` Anchor (`0661` / `0656`):** Add `ClampQuicActiveConnectionIdLimit(raw_limit)` in `prism::tls` clamping QUIC `active_connection_id_limit` (`0x0e`) inside QUICHE (`QuicConfig`) and Neqo (`Http3Session`) strictly to RFC 9000 canonical browser bounds `[2, 8]` (`2` Chromium M159 QUICHE default; `8` Gecko 159 Neqo default).
2. **TLS 1.3 RFC 8879 `compress_certificate` Algorithm Order Anchor (`0662` / `0657`):** Add `ValidateTlsCertCompressionAlgs(algs_csv)` in `prism::tls` (exported via C-ABI symbol `#42`, `prism_tls_validate_cert_compression_algs`) validating canonical RFC 8879 `compress_certificate` (`0x001b`) algorithm lists (`brotli` for Chromium M159 BoringSSL; `zlib,brotli,zstd` for Gecko 159 NSS) with zero duplicates and zero unrecognized algorithm identifiers inside `SSLClientSocketImpl` and `nsNSSIOLayer`.
3. **Strict FPI Isolation for Protected Audience, `cookieDeprecationLabel`, and `StorageAccessHandle` (`0663`–`0665` / `0658`–`0660`):** Add `IsProtectedAudienceOrDeprecationLabelAllowed(...)` and `VerifyStorageAccessHandleFpiScope(...)` in `prism::storage_quota` (`prism_storage_quota.{h,cc}`): reject `joinAdInterestGroup()` / `runAdAuction()` with zero interest-group persistence or auction network traffic, resolve `navigator.cookieDeprecationLabel.getValue()` to `undefined`/empty with zero cohort assignment, and bind every `StorageAccessHandle` storage/worker/channel handle strictly to the FPI partition key:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$

| Wire / FPI Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **QUIC `active_connection_id_limit` (`0x0e`)** | `2` (canonical QUICHE) | `8` (canonical Neqo) | Clamped to `[2, 8]` by `ClampQuicActiveConnectionIdLimit` |
| **TLS 1.3 RFC 8879 `compress_certificate` (`0x001b`)** | `brotli` (`0x0002`, BoringSSL) | `zlib,brotli,zstd` (`0x0001,0x0002,0x0003`, NSS) | Validated by `prism_tls_validate_cert_compression_algs` |
| **Protected Audience & `cookieDeprecationLabel`** | Disabled / zero interest groups or labels | Disabled / zero interest groups or labels | Blocked by `IsProtectedAudienceOrDeprecationLabelAllowed` |
| **`StorageAccessHandle` Non-Cookie Surfaces** | Partitioned to `(profile_id, top_site, origin)` | Partitioned to `(profile_id, top_site, origin)` | Verified by `VerifyStorageAccessHandleFpiScope` |

---

## 6. Audio, WebRTC, WebAssembly, ICU & First Input Delay Hardening (`0666`–`0670` / `0661`–`0665`)

### Threat Model
1. **WebAudio `StereoPannerNode` Equal-Power Curve `libm` Drift (`0666` / `0661`):** `StereoPannerNode` computes left/right channel equal-power panning gains from `pan` $\in [-1, 1]$ via $x = (\text{pan} + 1)/2$ (mono) or piecewise $x \in [0, 1]$ (stereo) using $\cos(x \cdot \frac{\pi}{2})$ and $\sin(x \cdot \frac{\pi}{2})$. Platform `libm` transcendental implementations (glibc, musl, UCRT, Apple libSystem) and SIMD/FMA contractions produce ULP-level float32 divergence across OfflineAudioContext renders, forming a deterministic OS/CPU audio fingerprint.
2. **WebRTC ICE Candidate Pair RTT Topology Probing (`0667` / `0662`):** `RTCPeerConnection.getStats()` exposes `RTCIceCandidatePairStats.currentRoundTripTime` and `totalRoundTripTime` with sub-millisecond resolution (`1e-4 s` to `1e-6 s`). High-precision RTT measurements across STUN/TURN candidate pairs reveal local LAN latency, VPN/proxy hop distance, Wi-Fi vs. wired jitter signatures, and physical proximity to TURN relays.
3. **Wasm Tail Call (`return_call` / `return_call_indirect`) Frame Depth Probing (`0668` / `0663`):** Although WebAssembly Tail Calls eliminate caller stack frames in optimized tiers, baseline compilers (V8 Liftoff, SpiderMonkey WasmBaseline) and cross-module/indirect tail-call trampolines enforce engine- and OS-dependent stack/frame guard limits. Probing mixed tail-call and non-tail-call recursion thresholds exposes host OS thread stack size (`1 MiB` Windows vs. `8 MiB` Linux vs. `512 KiB` macOS secondary threads), CPU architecture pointer width, and JIT tiering behavior.
4. **`Intl.Collator` UCA Sort-Key Revision Leakage (`0669` / `0664`):** Beyond locale resolution (`0233`/`0228`) and basic sort-order anchoring (`0427`/`0422`), `Intl.Collator.prototype.compare()` evaluates Unicode Collation Algorithm (UCA) primary/secondary/tertiary weight tables across edge-case code points (diacritics, emoji sequences, CJK radical extensions, `numeric: true`, `caseFirst`, `ignorePunctuation`). Host-linked or OS-patched ICU libraries produce distinct collation ordering on recently updated Unicode blocks, revealing the host OS ICU build revision.
5. **First Input Delay (FID) RFP Latency Oracle (`0670` / `0665`):** `PerformanceObserver({ type: "first-input", buffered: true })` reports the first user interaction's `startTime`, `processingStart`, `processingEnd`, and `duration`. Uncoarsened First Input Delay ($\text{FID} = \text{processingStart} - \text{startTime}$) exposes sub-millisecond OS input-queue scheduling latency, main-thread event-loop saturation, and hardware HID polling cadence.

### Clean-Room C++20 Architecture
Extending `prism::webrtc_codec` (`engine/src_overlay/prism/webrtc_codec/prism_webrtc_codec_caps.{h,cc}`), `prism::audio`, `prism::wasm_simd`, `prism::intl`, and `prism::timing`:
1. **WebAudio `StereoPannerNode` Deterministic Equal-Power Curve (`0666` / `0661`):** Evaluate equal-power panning gains $\cos(x \cdot \frac{\pi}{2})$ and $\sin(x \cdot \frac{\pi}{2})$ inside `StereoPannerHandler::Process` and `StereoPannerNodeEngine::ProcessBlock` using double-promoted, FMA-disabled canonical polynomial/table evaluation in `prism::audio` and `prism::math`, flushing subnormals to `+0.0f` and quantizing gain multipliers to deterministic `1e-6f` steps.
2. **WebRTC ICE Candidate Pair RTT Coarsening (`0667` / `0662`):** Add `CoarsenIceCandidatePairRttMs(raw_rtt_ms)` in `prism::webrtc_codec` (`prism_webrtc_codec_caps.{h,cc}`, exported via C-ABI symbol `#41`, `prism_webrtc_coarsen_ice_rtt_ms`) quantizing `RTCIceCandidatePairStats.currentRoundTripTime` and `totalRoundTripTime` onto deterministic `5.0 ms` steps within `[0.0, 60000.0] ms` inside `RTCStatsReport` and `PeerConnectionImpl`.
3. **Wasm Tail Call Frame Depth Clamp (`0668` / `0663`):** Enforce a deterministic profile-anchored maximum call/trampoline frame depth ceiling (`<= 8192` canonical frames) inside V8 Liftoff (`liftoff-compiler.cc`) and SpiderMonkey WasmBaseline (`WasmBaselineCompile.cpp`) via `prism::wasm_simd`, eliminating host OS stack-size and architecture probing via `return_call` / `return_call_indirect`.
4. **`Intl.Collator` Sort-Key Anchor (`0669` / `0664`):** Pin `Intl.Collator` UCA collation weight resolution and sort-key normalization inside `v8/src/objects/js-collator.cc` and `js/src/builtin/intl/Collator.cpp` exclusively to the bundled Prism ICU UCA data table via `prism::intl`, guaranteeing identical sort-key ordering across Chromium M159 and Gecko 159 independent of host OS ICU packages.
5. **First Input Delay (FID) RFP Coarsening (`0670` / `0665`):** Route `first-input` `PerformanceEventTiming` `startTime`, `processingStart`, `processingEnd`, and `duration` inside `WindowPerformance` and `dom::PerformanceEventTiming` through `prism::timing`, snapping timestamps to `16.67 ms` (`60 Hz`) / `0.1 ms` RFP ticks and clamping `processingStart - startTime` delay onto deterministic `8.0 ms` steps.

---

## 7. C++20 Overlay Enhancements & `42`-Symbol C-ABI Design (`libprism_engine.so`)

### Wave 23 C++20 Overlay Enhancements (`engine/src_overlay/prism/`)
1. **`webgpu_wgsl` (`prism_webgpu_wgsl_limits.{h,cc}`):** Builds on `GpuSupportedLimits`, `NegotiateDevice()`, `VerifyShaderSubgroupCoherence()`, and `VerifyStorageTextureFormatAnchor()` to add `VerifyComputeWorkgroupSizeAndInvocations(...)` and `ClampComputeWorkgroupLimits(...)` pinning `(maxComputeWorkgroupSizeX, maxComputeWorkgroupSizeY, maxComputeWorkgroupSizeZ, maxComputeInvocationsPerWorkgroup)` to coherent `GpuHardwareTier` bounds across adapter discovery, device negotiation, and WGSL `@workgroup_size` validation.
2. **`storage` (`prism_storage_quota.{h,cc}`):** Builds on `ComputePartitionedStorageKeyHash()`, `IsPartitionedCookieAllowed()`, `ShouldPurgeBounceTrackerState()`, and `VerifyBroadcastChannelFpiScope()` to add `IsProtectedAudienceOrDeprecationLabelAllowed(...)` (strictly disabling cross-site Protected Audience interest groups/auctions and `cookieDeprecationLabel` cohorts) and `VerifyStorageAccessHandleFpiScope(...)` enforcing `(profile_id, top_level_site, frame_origin)` FPI isolation across all `StorageAccessHandle` non-cookie storage surfaces.
3. **`webrtc_codec` (`prism_webrtc_codec_caps.{h,cc}`):** Builds on `SanitizeCapabilities()` and `VerifySctpDataChannelCoherence()` to add `CoarsenIceCandidatePairRttMs(raw_rtt_ms)` (backing C-ABI `#41`, `prism_webrtc_coarsen_ice_rtt_ms`) quantizing `RTCIceCandidatePairStats` RTT values onto deterministic `5.0 ms` steps within `[0.0, 60000.0] ms`.
4. **C-ABI Backing Helpers (`tls`):** Extends `prism::tls` (`prism_tls_ja4_profile.{h,cc}`) with `ValidateTlsCertCompressionAlgs(algs_csv)` (backing C-ABI `#42`, `prism_tls_validate_cert_compression_algs`) enforcing canonical RFC 8879 `compress_certificate` (`0x001b`) algorithm order (`brotli` Chromium M159 BoringSSL / `zlib,brotli,zstd` Gecko 159 NSS, zero duplicates) and `ClampQuicActiveConnectionIdLimit(raw_limit)` anchoring QUIC RFC 9000 `active_connection_id_limit` (`0x0e`) to `[2, 8]`.

### Complete `42`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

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
| 39 | `prism_svg_quantize_path_length_px(raw_px, out_quantized_px)` | Wave 22 Baseline | `prism_client_rects` — quantizes SVG `getPointAtLength()` / `getTotalLength()` path distances and coordinates onto deterministic `0.25 CSS px` steps (`[0.0, 1000000.0] px` bounds) |
| 40 | `prism_tls_clamp_record_size_limit(raw_bytes, out_clamped_bytes)` | Wave 22 Baseline | `prism_tls_ja4_profile` — clamps TLS 1.3 RFC 8449 `record_size_limit` (`0x001c`) to canonical `0` (omitted, BoringSSL) or `[64, 16385]` bytes (`16385` canonical Gecko 159 NSS ceiling) |
| **41** | **`prism_webrtc_coarsen_ice_rtt_ms(raw_rtt_ms, out_coarsened_ms)`** | **Wave 23 Additive** | **`prism_webrtc_codec_caps` — coarsens WebRTC `RTCIceCandidatePairStats` round-trip time (`currentRoundTripTime` / `totalRoundTripTime`) onto deterministic `5.0 ms` steps (`[0.0, 60000.0] ms` bounds)** |
| **42** | **`prism_tls_validate_cert_compression_algs(algs_csv)`** | **Wave 23 Additive** | **`prism_tls_ja4_profile` — validates canonical TLS 1.3 RFC 8879 `compress_certificate` (`0x001b`) algorithm order (`brotli` Chromium M159 BoringSSL / `zlib,brotli,zstd` Gecko 159 NSS) with zero duplicates** |

### Wave 23 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #41: Coarsens a raw WebRTC ICE candidate pair round-trip time
 * (in milliseconds) onto deterministic 5.0 ms steps within [0.0, 60000.0] ms,
 * writing the coarsened value into *out_coarsened_ms.
 * Returns PRISM_OK (0) on success,
 * PRISM_ERR_INVALID_ARG (-1) if out_coarsened_ms is NULL, or if raw_rtt_ms is
 * NaN, Inf, or < 0.0. */
PRISM_CABI_EXPORT int32_t prism_webrtc_coarsen_ice_rtt_ms(
    double raw_rtt_ms,
    double* out_coarsened_ms);

/* Symbol #42: Validates a comma-separated TLS 1.3 RFC 8879 compress_certificate
 * (0x001b) algorithm list (e.g., "brotli" for Chromium M159 BoringSSL or
 * "zlib,brotli,zstd" for Gecko 159 NSS) with zero duplicates or unknown IDs.
 * Returns 1 if canonical and coherent, 0 if rejected/non-canonical, or
 * PRISM_ERR_INVALID_ARG (-1) if algs_csv is NULL or empty. */
PRISM_CABI_EXPORT int32_t prism_tls_validate_cert_compression_algs(
    const char* algs_csv);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive:** Symbols `#1`–`#40` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#41`–`#42` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`42` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 23 patch (`0656`–`0670` Chromium, `0651`–`0665` Gecko), overlay enhancement (`webgpu_wgsl`, `storage`, `webrtc_codec`, `tls`), and C-ABI symbol addition (`#41`–`#42`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,335/1,335`** patches (`670` Chromium `0001`–`0670` + `665` Gecko `0001`–`0665`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `42`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies `42` exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/NaN C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
