<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 28 Deep Research & Clean-Room Architecture (`1,485/1,485` Dual-Engine & `52` C-ABI Symbols Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,485/1,485` Dual-Engine Clean-Room Patch Series** (**`745` Chromium M159** `0001`–`0745` + **`740` Gecko 159** `0001`–`0740`) and the **`52`-Symbol Native C-ABI Milestone (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the Wave 27 `1,455/1,455` baseline by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **`Path2D` winding-rule hit-testing determinism**, **WebGPU `minStorageBufferOffsetAlignment` clamping**, **OpenType `COLRv1` / `CPAL` palette entry clamping**, **CSS `scroll-timeline` progress coarsening**, **WebGL2 Transform Feedback varyings cap**, **QUIC `max_udp_payload_size` (`0x03`) transport-parameter anchor**, **TLS ALPS (`0x44cd` / `0x4469`) codepoint ordering**, **FPI Attribution Reporting partitioning**, **FPI Shared Storage partitioning**, **FPI FedCM IDP account-hint partitioning**, **WebAudio `ConvolverNode` impulse-response normalization determinism**, **WebRTC SCTP `maxMessageSize` anchor**, **Wasm `memory64` page cap**, **`Intl.DurationFormat` ICU/locale anchor**, and **`ViewTransition.ready` RFP timing coarsening**, paired with C++20 overlay enhancements (`webgpu/prism_webgpu_adapter`, `fonts/prism_fonts_metrics`, `rects/prism_client_rects`) and the additive **`50 → 52` C-ABI milestone expansion** (`prism_webgpu_clamp_storage_buffer_alignment`, `prism_fonts_clamp_colr_palette_entries`).

---

## 1. Milestone Baseline & Wave 28 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Wave 27 Baseline (`1,455/1,455` Milestone) | Wave 28 Target (`1,485/1,485` & `52` C-ABI Milestone) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `730` patches (`0001`–`0730`) | **`745` patches (`0001`–`0745`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `725` patches (`0001`–`0725`) | **`740` patches (`0001`–`0740`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,455` clean-room patches | **`1,485` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`webgpu`, `fonts`, `rects` Wave 28 enhancements) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `50` symbols (`prism_cabi.{h,cc}`) | **`52` symbols (`+2` additive exports — `52` C-ABI Milestone)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0745`) and Gecko (`0001`–`0740`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, reaching **`1,485/1,485`** verified dual-engine clean-room patches and **`52` exported C-ABI symbols** in Wave 28.

---

## 2. Dual-Engine `1,485/1,485` Patch Series Blueprint (`0731`–`0745` Chromium / `0726`–`0740` Gecko)

Wave 28 introduces zero duplicate surfaces against the Wave 27 `1,455` patch series, closing remaining `Path2D` `nonzero`/`evenodd` winding-rule boundary hit-testing divergence, WebGPU `minStorageBufferOffsetAlignment` driver-specific tier stratification, OpenType `COLRv1` / `CPAL` color-font palette-entry and paint-graph fingerprinting, CSS `scroll-timeline` / `view()` range progress and subpixel inset coarsening gaps, WebGL2 Transform Feedback varyings and interleaved-component hardware limit leaks, QUIC RFC 9000 `max_udp_payload_size` (`0x03`) transport-parameter fingerprinting, TLS Application-Layer Protocol Settings (ALPS `0x44cd` / `0x4469`) ClientHello codepoint ordering contradictions, Attribution Reporting API cross-site source/trigger join channels, Shared Storage API (`window.sharedStorage`) cross-origin worklet state leakage, FedCM (`IdentityProvider`) IDP account-hint and login-status cross-site correlation, WebAudio `ConvolverNode` RMS impulse-response normalization and FFT-partition rounding drift, WebRTC SCTP `maxMessageSize` / SDP `a=max-message-size` tier discrepancies, WebAssembly `memory64` (`i64`) uncapped page allocation probing, ICU `Intl.DurationFormat` CLDR digital/unit pattern divergence, and `Document.startViewTransition()` `ViewTransition.ready` sub-millisecond compositor timing oracles.

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **Canvas: `Path2D` Winding Rule** | `0731-blink-canvas-path2d-winding-rule-deterministic.patch` | `0726-dom-canvas-path2d-winding-rule-deterministic.patch` | `third_party/blink/renderer/modules/canvas/canvas2d/canvas_path.cc` / `dom/canvas/CanvasPath.cpp` | `canvas`, `rects`, `profile_loader` |
| **WebGPU: Storage Buffer Alignment** | `0732-blink-webgpu-storage-buffer-alignment-clamp.patch` | `0727-dom-webgpu-storage-buffer-alignment-clamp.patch` | `third_party/blink/renderer/modules/webgpu/gpu_supported_limits.cc` / `dom/webgpu/SupportedLimits.cpp` | `webgpu`, `webgpu_wgsl`, `profile_loader` |
| **Fonts: `COLRv1` Palette Clamp** | `0733-blink-fonts-colrv1-palette-clamp.patch` | `0728-gfx-fonts-colrv1-palette-clamp.patch` | `third_party/blink/renderer/platform/fonts/font_palette.cc` / `gfx/thebes/gfxFont.cpp` | `fonts`, `profile_loader` |
| **CSS: `scroll-timeline` Progress Coarsen** | `0734-blink-css-scroll-timeline-progress-coarsen.patch` | `0729-layout-css-scroll-timeline-progress-coarsen.patch` | `third_party/blink/renderer/core/animation/view_timeline.cc` / `dom/animation/ScrollTimeline.cpp` | `rects`, `keyboard_css`, `screen`, `profile_loader` |
| **WebGL2: Transform Feedback Varyings Cap** | `0735-blink-webgl2-transform-feedback-varyings-cap.patch` | `0730-dom-webgl2-transform-feedback-varyings-cap.patch` | `third_party/blink/renderer/modules/webgl/webgl2_rendering_context_base.cc` / `dom/canvas/ClientWebGLContext.cpp` | `webgl`, `webgl2`, `profile_loader` |
| **QUIC: `max_udp_payload_size` Anchor** | `0736-net-quic-max-udp-payload-size-anchor.patch` | `0731-netwerk-quic-max-udp-payload-size-anchor.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_config.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS: ALPS Codepoint Order** | `0737-net-tls-alps-codepoint-order-anchor.patch` | `0732-security-tls-alps-codepoint-order-anchor.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **FPI: Attribution Reporting Partition** | `0738-net-fpi-attribution-reporting-partition.patch` | `0733-netwerk-fpi-attribution-reporting-partition.patch` | `content/browser/attribution_reporting/attribution_manager_impl.cc` / `netwerk/protocol/http/nsHttpChannel.cpp` | `storage`, `tls`, `profile_loader` |
| **FPI: Shared Storage Partition** | `0739-blink-fpi-shared-storage-partition.patch` | `0734-dom-fpi-shared-storage-partition.patch` | `content/browser/shared_storage/shared_storage_document_service_impl.cc` / `dom/storage/StorageManager.cpp` | `storage`, `profile_loader` |
| **FPI: FedCM IDP Account Hint Partition** | `0740-blink-fpi-fedcm-idp-account-hint-partition.patch` | `0735-dom-fpi-fedcm-idp-account-hint-partition.patch` | `content/browser/webid/federated_auth_request_impl.cc` / `dom/credentialmanagement/identity/IdentityCredential.cpp` | `storage`, `tls`, `profile_loader` |
| **WebAudio: `ConvolverNode` Impulse Norm** | `0741-blink-webaudio-convolver-impulse-norm-deterministic.patch` | `0736-dom-webaudio-convolver-impulse-norm-deterministic.patch` | `third_party/blink/renderer/platform/audio/reverb_convolver.cc` / `dom/media/webaudio/ConvolverNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: SCTP `maxMessageSize` Anchor** | `0742-blink-webrtc-sctp-max-message-size-anchor.patch` | `0737-dom-webrtc-sctp-max-message-size-anchor.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_sctp_transport.cc` / `dom/media/webrtc/jsapi/PeerConnectionImpl.cpp` | `webrtc`, `webrtc_codec`, `profile_loader` |
| **Wasm: `memory64` Page Cap** | `0743-v8-wasm-memory64-page-cap.patch` | `0738-js-wasm-memory64-page-cap.patch` | `v8/src/wasm/wasm-objects.cc` / `js/src/wasm/WasmMemory.cpp` | `wasm_simd`, `profile_loader` |
| **Intl: `DurationFormat` Locale Anchor** | `0744-v8-intl-duration-format-locale-anchor.patch` | `0739-js-intl-duration-format-locale-anchor.patch` | `v8/src/objects/js-duration-format.cc` / `js/src/builtin/intl/DurationFormat.cpp` | `intl`, `profile_loader` |
| **Timing: `ViewTransition.ready` Coarsen** | `0745-blink-timing-view-transition-ready-coarsen.patch` | `0740-dom-timing-view-transition-ready-coarsen.patch` | `third_party/blink/renderer/core/view_transition/view_transition.cc` / `dom/view-transitions/ViewTransition.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 28 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 28 Native Enforcement Mechanism | Backing Overlay Modules | Wave 28 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Coarsens `ViewTransition.ready` / `finished` promise settlement onto `16.67 ms` (`60 Hz`) RFP compositor boundaries, caps WebAssembly `memory64` (`i64`) maximum page allocations against anchored `device_memory_gb`, and pins `Intl.DurationFormat` CLDR unit and digital-separator patterns strictly to the bundled ICU revision and profile locale. | `timing`, `wasm_simd`, `intl` | `0743`–`0745` / `0738`–`0740` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Quantizes `Path2D` winding-rule (`nonzero` / `evenodd`) hit-testing coordinates onto a deterministic `0.25 CSS px` grid and coarsens CSS `scroll-timeline` / `view()` normalized progress onto `0.005` (`0.5%`) buckets with integer letterbox-coherent inset extents so subpixel layout geometry never leaks. | `canvas`, `rects`, `keyboard_css`, `screen` | `0731`, `0734` / `0726`, `0729` |
| **Tor Browser — First-Party Isolation (FPI)** | Partitions Attribution Reporting source/trigger storage and headers, Shared Storage origin key-value stores and worklet operations, and FedCM IDP account-hint / `Set-Login` status caches strictly under `(profile_id, top_level_site, frame_origin)` with zero cross-site join paths. | `storage`, `tls` | `0738`–`0740` / `0733`–`0735` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Clamps OpenType `COLRv1` / `CPAL` color-font palette entry counts onto deterministic `[1, 256]` bounds via `prism_fonts_clamp_colr_palette_entries` (`#52`) and restricts `font-palette-values` overrides to the bundled OS color-font catalog so host emoji/color-font revisions cannot stratify profiles. | `fonts` | `0733` / `0728` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / WebRTC / Wire Coherence** | Clamps WebGPU `minStorageBufferOffsetAlignment` onto canonical power-of-two tiers (`32`, `64`, `128`, `256` B) via `prism_webgpu_clamp_storage_buffer_alignment` (`#51`), caps WebGL2 Transform Feedback varyings to canonical GPU tiers, anchors QUIC `max_udp_payload_size` (`0x03`) and TLS ALPS (`0x44cd`/`0x4469`) codepoint wire ordering, enforces IEEE-754 deterministic `ConvolverNode` RMS normalization, and anchors WebRTC SCTP `maxMessageSize`. | `webgpu`, `webgl`, `webgl2`, `tls`, `audio`, `webrtc`, `webrtc_codec` | `0732`, `0735`–`0737`, `0741`–`0742` / `0727`, `0730`–`0732`, `0736`–`0737` |

---

## 4. `Path2D` Winding Rule, WebGPU Storage Alignment, `COLRv1` Palette, CSS `scroll-timeline` & WebGL2 Transform Feedback (`0731`–`0735` / `0726`–`0730`)

### Threat Model
1. **`Path2D` Winding-Rule Hit-Testing Divergence (`0731` / `0726`):** Scripts construct self-intersecting cubic/quadratic Bezier `Path2D` contours and probe `ctx.isPointInPath(path, x, y, "nonzero" | "evenodd")` and `ctx.isPointInStroke(path, x, y)` along subpixel inflection edges. Divergences in Skia (`SkPath::contains`) vs. Moz2D (`Path::ContainsPoint`) Bezier flattening tolerances, FMA contraction in winding-number ray casting, and subpixel stroke-join miter cutoffs produce distinct boolean bitmasks per CPU microarchitecture and graphics backend.
2. **WebGPU `minStorageBufferOffsetAlignment` Driver Stratification (`0732` / `0727`):** `GPUAdapter.limits.minStorageBufferOffsetAlignment` exposes fine-grained hardware/driver storage-buffer offset granularity (`32` B on Apple Metal / modern Vulkan, `64` B on AMD RDNA/Intel, `128` B on select mobile GPUs, `256` B on D3D12 / WebGPU spec default, or exotic non-canonical driver values). Unclamped alignment reporting contradicts the anchored GPU preset and leaks the underlying host graphics API (Metal vs. Vulkan vs. D3D12).
3. **OpenType `COLRv1` / `CPAL` Color-Font Palette Fingerprinting (`0733` / `0728`):** Modern OS emoji and icon fonts (`Noto Color Emoji` COLRv1, `Segoe UI Emoji`, `Apple Color Emoji`) expose differing `CPAL` palette counts, `COLRv1` paint-graph gradient stops, and `@font-palette-values` `override-colors` index ceilings. Probing high palette indices or rendering `COLRv1` radial/sweep gradients onto an offscreen canvas leaks exact OS minor builds (e.g., Windows 11 23H2 vs. 24H2, Android 14 vs. 15, macOS 14 vs. 15).
4. **CSS `scroll-timeline` / `view()` Progress & Inset Oracles (`0734` / `0729`):** Declarative CSS `scroll-timeline-name`, `view-timeline-name`, and `animation-range` (`entry`, `exit`, `contain`, `cover`) compute continuous `[0.0, 1.0]` progress across viewport scrollport intersections. Subpixel fractional layout offsets, scrollbar-gutter variations, and uncoarsened `view-timeline-inset` boundaries leak exact host viewport height and fractional DPR—undermining `200×100` letterboxing.
5. **WebGL2 Transform Feedback Varyings Hardware Probing (`0735` / `0730`):** Querying `gl.getParameter()` for `MAX_TRANSFORM_FEEDBACK_INTERLEAVED_COMPONENTS`, `MAX_TRANSFORM_FEEDBACK_SEPARATE_ATTRIBS`, and `MAX_TRANSFORM_FEEDBACK_SEPARATE_COMPONENTS` (plus `transformFeedbackVaryings()` link limits) exposes GPU-vendor-specific register-file ceilings (`64` vs. `128` vs. `256` interleaved components across ANGLE D3D11, Metal, Vulkan, and Mesa) that stratify real hardware beyond standard `MAX_VERTEX_ATTRIBS` caps.

### Clean-Room C++20 Architecture
Extending `prism::webgpu` (`engine/src_overlay/prism/webgpu/prism_webgpu_adapter.{h,cc}`), `prism::fonts` (`engine/src_overlay/prism/fonts/prism_fonts_metrics.{h,cc}`), `prism::privacy` (`engine/src_overlay/prism/rects/prism_client_rects.{h,cc}`), `prism::canvas`, `prism::keyboard_css`, `prism::webgl`, and `prism::webgl2`:
1. **`Path2D` Winding-Rule Determinism (`0731` / `0726`):** Route `Path2D` hit-test coordinates in `canvas_path.cc` and `CanvasPath.cpp` through `prism::privacy::QuantizePath2dHitPointPx` (`0.25 CSS px` deterministic grid) with canonical Bezier flattening tolerance (`0.25 px`), strict IEEE-754 `float32` ray-crossing accumulation (FMA contraction disabled), and deterministic `nonzero` / `evenodd` tie-breaking on exact boundary edges.
2. **WebGPU `minStorageBufferOffsetAlignment` Clamping (`0732` / `0727`):** Clamp `minStorageBufferOffsetAlignment` inside `gpu_supported_limits.cc` and `SupportedLimits.cpp` via `prism::webgpu::ClampStorageBufferAlignment` (backing C-ABI `#51`), snapping raw values onto canonical power-of-two tiers (`32`, `64`, `128`, `256` B within `[32, 256]` B) strictly coherent with the active `WebGpuProfile` preset and backend (`256` B canonical D3D12/spec ceiling, `32` B Metal/Vulkan tier when anchored).
3. **`COLRv1` / `CPAL` Palette Entry Clamping (`0733` / `0728`):** Gate `FontPalette` and `CPAL` palette resolution in `font_palette.cc` and `gfxFont.cpp` through `prism::fonts::ClampColrPaletteEntries` (backing C-ABI `#52`), bounding exposed palette entries strictly to `[1, 256]`, restricting `COLRv1` glyphs to the bundled OS font catalog (`VerifyBundledOsFontRegistry`), and enforcing deterministic `sRGB` gradient-stop interpolation.
4. **CSS `scroll-timeline` Progress Coarsening (`0734` / `0729`):** Quantize `ViewTimeline` and `scroll-timeline` progress inside `view_timeline.cc` and `ScrollTimeline.cpp` via `prism::privacy::QuantizeScrollTimelineProgress` onto deterministic `0.005` (`0.5%`, `200` buckets in `[0.0, 1.0]`) steps while snapping `view-timeline-inset` scrollport extents to canonical integer CSS pixels coherent with Tor `200×100` letterboxing.
5. **WebGL2 Transform Feedback Varyings Cap (`0735` / `0730`):** Clamp `MAX_TRANSFORM_FEEDBACK_INTERLEAVED_COMPONENTS` (`64` floor / `128` canonical ceiling), `MAX_TRANSFORM_FEEDBACK_SEPARATE_ATTRIBS` (`4` canonical anchor), and `MAX_TRANSFORM_FEEDBACK_SEPARATE_COMPONENTS` (`4` canonical anchor) inside `webgl2_rendering_context_base.cc` and `ClientWebGLContext.cpp` via `prism::webgl` / `prism::webgl2`, rejecting shader links that probe above the anchored GPU tier.

---

## 5. QUIC `max_udp_payload_size`, TLS ALPS Ordering & FPI Attribution Reporting / Shared Storage / FedCM (`0736`–`0740` / `0731`–`0735`)

### Threat Model
1. **QUIC `max_udp_payload_size` (`0x03`) Transport Parameter Fingerprinting (`0736` / `0731`):** Under RFC 9000 §18.2, QUIC endpoints advertise `max_udp_payload_size` (transport parameter ID `0x03`, minimum `1200` B, default `65527` B if omitted). Chromium M159 QUICHE advertises `1472` B (or `1452` B over IPv6/MTU-clamped paths) while Gecko 159 Neqo advertises `1472` B / `1452` B within `[1200, 1472]` B. Emitting host-interface-derived jumbo MTU sizes (e.g., `1500`, `4096`, `9000` B) or omitting `0x03` inconsistently exposes the local NIC/VPN tunnel MTU and breaks QUIC transport-parameter parity.
2. **TLS ALPS (`0x44cd` / `0x4469`) Codepoint & Wire Ordering (`0737` / `0732`):** Application-Layer Protocol Settings (ALPS, BoringSSL extension `application_settings_new` `0x44cd` / legacy `0x4469` carrying `h2` settings) is emitted by authentic Chromium M159 BoringSSL ClientHellos alongside ALPN `h2`, whereas authentic Gecko 159 NSS ClientHellos omit ALPS entirely. Emitting legacy `0x4469` when Chromium M159 expects `0x44cd`, advertising ALPS on a Gecko 159 profile, or misordering ALPS relative to ALPN (`0x0010`) causes immediate JA4 / raw ClientHello mismatch.
3. **Attribution Reporting API Cross-Site FPI Leakage (`0738` / `0733`):** `Attribution-Reporting-Register-Source`, `Attribution-Reporting-Register-Trigger`, and `<a attributionsrc>` / `fetch(..., { attributionReporting })` are explicitly engineered to join ad-impression events on Publisher Site A with conversion events on Advertiser Site B via event-level and aggregatable reports. Even with randomized response noise, cross-site trigger matching leaks user linkability across first-party boundaries.
4. **Shared Storage API (`window.sharedStorage`) Cross-Site Leakage (`0739` / `0734`):** `window.sharedStorage.set()` / `append()` / `selectURL()` / `run()` provide an unpartitioned origin-scoped key-value store writable from third-party contexts on Site A and readable inside a `SharedStorageWorklet` on Site B. Attackers encode cross-site tracking bits into `selectURL()` fenced-frame selection indices or timing side channels across unrelated top-level sites.
5. **FedCM IDP Account-Hint & Login-Status Cross-Site Leakage (`0740` / `0735`):** Federated Credential Management (`navigator.credentials.get({ identity: { providers: [...] } })`) combines the IDP `Set-Login: logged-in` header state, `loginHint` / `domainHint` account filters, and IDP accounts-list fetches. Without First-Party Isolation, an IDP login-status bit set while visiting Site A is observable as an account-hinted FedCM mediation prompt on Site B, creating a cross-site login-state oracle.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota` (`engine/src_overlay/prism/storage/prism_storage_quota.{h,cc}`):
1. **QUIC `max_udp_payload_size` (`0x03`) Anchor (`0736` / `0731`):** Anchor `max_udp_payload_size` inside `QuicConfig` (`quic_config.cc`) and `Http3Session` (`Http3Session.cpp`) via `prism::tls` to canonical `[1200, 1472]` B bounds (`1472` B IPv4 / `1452` B IPv6 ceiling, coherent with `#24` `prism_webtransport_clamp_mtu` and `#44` `prism_quic_validate_transport_params_order`), stripping host-NIC jumbo MTU values.
2. **TLS ALPS (`0x44cd` / `0x4469`) Codepoint Order Anchor (`0737` / `0732`):** Enforce engine-faithful ALPS ClientHello emission inside `ssl_client_socket_impl.cc` and `nsNSSIOLayer.cpp` via `prism::tls`: Chromium M159 BoringSSL emits canonical `0x44cd` (`h2`) coherent with ALPN `h2,http/1.1` (`#28`) without duplicate legacy `0x4469` codepoints; Gecko 159 NSS omits ALPS strictly.
3. **Attribution Reporting, Shared Storage & FedCM IDP Account-Hint FPI Partition (`0738`–`0740` / `0733`–`0735`):** Bind every Attribution Reporting source/trigger vault (`attribution_manager_impl.cc` / `nsHttpChannel.cpp`), Shared Storage key-value store & worklet (`shared_storage_document_service_impl.cc` / `StorageManager.cpp`), and FedCM IDP `Set-Login` / account-hint cache (`federated_auth_request_impl.cc` / `IdentityCredential.cpp`) strictly to the FPI partition key:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$

| Wire / FPI Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **QUIC `max_udp_payload_size` (`0x03`)** | `1472` B canonical (`[1200, 1472]` B) | `1472` B canonical (`[1200, 1472]` B) | Validated via `prism::tls`, `#24` & `#44` |
| **TLS ALPS (`0x44cd` / `0x4469`)** | `0x44cd` (`h2`) present, zero legacy dup | Omitted (authentic NSS ClientHello) | Verified via `prism::tls` wire validator |
| **Attribution Reporting & Shared Storage** | FPI-partitioned / cross-site join blocked | FPI-partitioned / isolated worklet store | Enforced via `prism::storage_quota` FPI key |
| **FedCM IDP Account Hint / `Set-Login`** | FPI-partitioned per `(profile, top_site, idp)` | FPI-partitioned per `(profile, top_site, idp)` | Bound to `ComputePartitionedStorageKeyHash` |

---

## 6. WebAudio `ConvolverNode`, WebRTC SCTP `maxMessageSize`, Wasm `memory64`, `Intl.DurationFormat` & `ViewTransition.ready` Hardening (`0741`–`0745` / `0736`–`0740`)

### Threat Model
1. **WebAudio `ConvolverNode` Impulse-Response Normalization Drift (`0741` / `0736`):** When `ConvolverNode.normalize = true` (default), the engine computes an RMS power gain factor over the impulse-response `AudioBuffer` ($\text{scale} = \text{GainCalibration} / \sqrt{\frac{1}{N}\sum x_i^2}$) and performs partitioned FFT overlap-add convolution (`ReverbConvolver`). Differences in platform FFT libraries (FFMPEG/PFFFT/vDSP/KissFFT), SIMD FMA contraction, and subnormal flush-to-zero behavior produce hardware-identifying sample hashes in `OfflineAudioContext`.
2. **WebRTC SCTP `maxMessageSize` Tier Divergence (`0742` / `0737`):** `RTCSctpTransport.maxMessageSize` and SDP `a=max-message-size:<bytes>` expose the underlying `usrsctp` / `dcsctp` transport ceiling. Divergent or host-memory-scaled ceilings (e.g., `65536` vs. `262144` vs. `1073741823` B) create cross-engine and cross-OS fingerprint bits alongside `RTCPeerConnection` SDP attributes.
3. **WebAssembly `memory64` (`i64`) Uncapped Page Probing (`0743` / `0738`):** The WebAssembly Memory64 proposal (`new WebAssembly.Memory({ index: "i64", initial, maximum })`) removes the 32-bit `65536`-page (`4 GiB`) architectural ceiling, allowing scripts to binary-search `maximum` page allocations until `RangeError` or OOM failure occurs. This directly leaks host physical RAM capacity (`8 GiB` vs. `16 GiB` vs. `32 GiB` vs. `64 GiB`) and OS virtual-address-space reservation policies.
4. **`Intl.DurationFormat` ICU/CLDR Locale Pattern Divergence (`0744` / `0739`):** `Intl.DurationFormat` (ECMA-402) formats multi-unit durations across `style: "long" | "short" | "narrow" | "digital"` using CLDR `durationUnits` and `unitPatterns` tables. Host-linked ICU builds diverge on `digital` colon/dot separators, fractional-second grouping (`fractionalDigits`), and localized narrow unit abbreviations, exposing host OS ICU revisions.
5. **`ViewTransition.ready` Sub-Millisecond Compositor Timing Oracle (`0745` / `0740`):** Calling `document.startViewTransition(updateCallback)` resolves `transition.updateCallbackDone`, `transition.ready`, and `transition.finished` promises tied directly to GPU snapshot capture and compositor frame readiness. Measuring `performance.now()` delta at `transition.ready` resolution exposes host GPU texture-readback speed, compositor thread scheduling latency, and display refresh rates (`120 Hz` / `144 Hz` / `240 Hz`).

### Clean-Room C++20 Architecture
Extending `prism::audio`, `prism::math`, `prism::webrtc`, `prism::webrtc_codec`, `prism::wasm_simd`, `prism::intl`, and `prism::timing`:
1. **WebAudio `ConvolverNode` Impulse-Response Normalization Determinism (`0741` / `0736`):** Enforce strict IEEE-754 `float32` RMS power accumulation with FMA contraction disabled, canonical `-0.0f` and subnormal flushing, and deterministic radix-2 FFT overlap-add rounding inside `reverb_convolver.cc` and `ConvolverNode.cpp` via `prism::audio` and `prism::math`.
2. **WebRTC SCTP `maxMessageSize` Anchor (`0742` / `0737`):** Anchor `RTCSctpTransport.maxMessageSize` and SDP `a=max-message-size` inside `rtc_sctp_transport.cc` and `PeerConnectionImpl.cpp` to the canonical browser tier (`262144` B / `256 KiB` anchored default, validated via `prism::webrtc_codec` and C-ABI `#22` `prism_webrtc_validate_sctp_profile`).
3. **Wasm `memory64` Page Cap (`0743` / `0738`):** Route `i64`-indexed `WebAssembly.Memory` creation and `memory.grow` requests inside `v8/src/wasm/wasm-objects.cc` and `js/src/wasm/WasmMemory.cpp` through `prism::wasm_simd` (coherent with `#29` `prism_wasm_clamp_max_memory_pages`), capping `memory64` allocations strictly to the anchored `device_memory_gb` tier (`<= 65536` pages / `4 GiB` for `<= 8 GiB` profiles; `<= 131072` pages / `8 GiB` ceiling) so host RAM capacity cannot be probed.
4. **`Intl.DurationFormat` ICU/Locale Anchor (`0744` / `0739`):** Pin `Intl.DurationFormat` CLDR `durationUnits` and `digital` separator resolution inside `v8/src/objects/js-duration-format.cc` and `js/src/builtin/intl/DurationFormat.cpp` strictly to the bundled Prism ICU data package and anchored profile locale via `prism::intl`.
5. **`ViewTransition.ready` RFP Timing Coarsening (`0745` / `0740`):** Gate `ViewTransition` `updateCallbackDone`, `ready`, and `finished` promise resolution inside `view_transition.cc` and `ViewTransition.cpp` through `prism::timing` (`QuantizeRafTimestampMs` / `CoarsenSubframeCommitMs`), snapping compositor snapshot readiness onto deterministic `16.67 ms` (`60 Hz`) RFP ticks.

---

## 7. C++20 Overlay Enhancements & `52`-Symbol C-ABI Milestone (`libprism_engine.so`)

### Wave 28 C++20 Overlay Enhancements (`engine/src_overlay/prism/`)
1. **`webgpu/prism_webgpu_adapter` (`engine/src_overlay/prism/webgpu/prism_webgpu_adapter.{h,cc}`):** Builds on `GPUSupportedLimits`, `SynthesizeWebGpuProfile()`, `VerifyWebGpuWebGlParity()`, `QuantizeWebGpuTimestampNs()`, `VerifyComputeWorkgroupLimitsAnchor()`, and `ClampAdapterFeatureTierMask()` to add `ClampStorageBufferAlignment(std::uint32_t raw_alignment, std::uint32_t* out_alignment)` (backing C-ABI `#51`, `prism_webgpu_clamp_storage_buffer_alignment`), clamping WebGPU `minStorageBufferOffsetAlignment` onto canonical real-device power-of-two tiers (`32`, `64`, `128`, `256` bytes within `[32, 256]` B; snapping non-power-of-two or exotic driver-specific alignments upward to the nearest conservative canonical power-of-two tier, capped at the `256` B WebGPU spec default, and rejecting `0` or `nullptr` with `PRISM_ERR_INVALID_ARG`).
2. **`fonts/prism_fonts_metrics` (`engine/src_overlay/prism/fonts/prism_fonts_metrics.{h,cc}`):** Builds on `GetSystemFontCatalog()`, `NormalizeTextMetrics()`, `VerifyBundledOsFontRegistry()`, `VerifyBundledFontRegistryVisibility()`, and `ClampExposedFontCount()` to add `ClampColrPaletteEntries(std::uint32_t raw_entries, std::uint32_t* out_entries)` (backing C-ABI `#52`, `prism_fonts_clamp_colr_palette_entries`), clamping OpenType `COLRv1` / `CPAL` color-font palette entry counts onto deterministic `[1, 256]` bounds (`1` entry floor, `256` entries canonical ceiling; rejecting `0` or `nullptr` with `PRISM_ERR_INVALID_ARG`) so oversized host color-font tables cannot fingerprint OS builds.
3. **`rects/prism_client_rects` (`engine/src_overlay/prism/rects/prism_client_rects.{h,cc}`):** Builds on `FarbleBoundingClientRect()`, `FarbleClientRects()`, `VerifyDomRectInvariants()`, `VerifyContainerQueryRectCoherence()`, `QuantizeSvgPathCoordinate()`, and `QuantizeSvgPathLengthPx()` to add `QuantizePath2dHitPointPx(double raw_coord)` (snapping `Path2D` winding-rule hit-test coordinates onto deterministic `0.25 CSS px` steps within `[-1000000.0, 1000000.0] px`) and `QuantizeScrollTimelineProgress(double raw_progress)` (snapping CSS `scroll-timeline` / `view()` normalized progress onto deterministic `0.005` steps within `[0.0, 1.0]`).

### Complete `52`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

`engine/ffi/libprism_engine.so` advances to the **`52`-symbol C-ABI milestone** via a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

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
| 44 | `prism_quic_validate_transport_params_order(params_csv)` | Implemented | `prism_tls_ja4_profile` — validates canonical QUIC RFC 9000 transport parameter ID wire ordering (including `max_idle_timeout` `0x01`, `max_udp_payload_size` `0x03`, `initial_max_data` `0x04`, and `max_ack_delay` `0x0b`) for Chromium M159 QUICHE and Gecko 159 Neqo with zero duplicates |
| 45 | `prism_canvas_clamp_text_metrics_px(raw_px, out_px)` | Implemented | `prism_canvas_farbler` — clamps and quantizes Canvas 2D `TextMetrics` (`actualBoundingBox*`, `fontBoundingBox*`) values onto deterministic `0.25 px` steps within `[-100000.0, 100000.0] px` |
| 46 | `prism_http3_validate_qpack_table_cap(raw_cap, out_cap)` | Implemented | `prism_tls_ja4_profile` — validates and clamps HTTP/3 RFC 9204 `SETTINGS_QPACK_MAX_TABLE_CAPACITY` (`0x01`) against canonical browser anchors (`65536` B for Chromium M159 QUICHE / Gecko 159 Neqo) |
| 47 | `prism_webgl2_clamp_uniform_vectors(raw_vectors, out_vectors)` | Implemented | `prism_webgl2_shader_precision` — clamps WebGL2 `MAX_VERTEX_UNIFORM_VECTORS` / `MAX_FRAGMENT_UNIFORM_VECTORS` onto canonical real-device power-of-two tiers (`256`, `512`, `1024`, `2048`, `4096`) within `[256, 4096]` |
| 48 | `prism_storage_quantize_quota_mb(raw_mb, out_mb)` | Implemented | `prism_storage_quota` — quantizes reported `navigator.storage.estimate().quota` (in MB) onto deterministic `256 MB` steps within `[256, 1048576] MB` (`256 MB` floor, `1 TB` ceiling) |
| 49 | `prism_webgpu_clamp_workgroup_storage_bytes(raw_bytes, out_bytes)` | Wave 27 Baseline | `prism_webgpu_wgsl_limits` — clamps WebGPU `maxComputeWorkgroupStorageSize` onto canonical real-device tiers (`16384`, `32768`, `49152`, `65536` B) within `[16384, 65536]` B |
| 50 | `prism_ua_clamp_hardware_concurrency(raw_cores, out_cores)` | Wave 27 Baseline | `prism_ua_metadata` — clamps `navigator.hardwareConcurrency` onto canonical real-device logical-core tiers (`2`, `4`, `8`, `16`) within `[2, 16]` cores |
| **51** | **`prism_webgpu_clamp_storage_buffer_alignment(raw_alignment, out_alignment)`** | **Wave 28 Additive** | **`prism_webgpu_adapter` — clamps WebGPU `minStorageBufferOffsetAlignment` onto canonical real-device power-of-two tiers (`32`, `64`, `128`, `256` B) within `[32, 256]` B** |
| **52** | **`prism_fonts_clamp_colr_palette_entries(raw_entries, out_entries)`** | **Wave 28 Additive (`52` Milestone)** | **`prism_fonts_metrics` — clamps OpenType `COLRv1` / `CPAL` color-font palette entry counts onto deterministic `[1, 256]` bounds (`1` floor, `256` ceiling)** |

### Wave 28 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #51: Clamps a raw WebGPU minStorageBufferOffsetAlignment value
 * (in bytes) onto canonical real-device power-of-two tiers (32, 64, 128,
 * 256) within [32, 256] bytes (32 B floor, 256 B WebGPU spec ceiling),
 * snapping non-power-of-two values conservatively upward to the next
 * canonical tier and writing the result into *out_alignment.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_alignment is NULL or raw_alignment == 0. */
PRISM_CABI_EXPORT int32_t prism_webgpu_clamp_storage_buffer_alignment(
    uint32_t raw_alignment,
    uint32_t* out_alignment);

/* Symbol #52 (52-Symbol C-ABI Milestone): Clamps an OpenType COLRv1 /
 * CPAL color-font palette entry count onto deterministic [1, 256] bounds
 * (1 entry floor, 256 entries ceiling), writing the anchored count into
 * *out_entries.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_entries is NULL or raw_entries == 0. */
PRISM_CABI_EXPORT int32_t prism_fonts_clamp_colr_palette_entries(
    uint32_t raw_entries,
    uint32_t* out_entries);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive (`52`-Symbol Milestone):** Symbols `#1`–`#50` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#51`–`#52` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`52` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 28 patch (`0731`–`0745` Chromium, `0726`–`0740` Gecko), overlay enhancement (`webgpu/prism_webgpu_adapter`, `fonts/prism_fonts_metrics`, `rects/prism_client_rects`), and C-ABI symbol addition (`#51`–`#52`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,485/1,485`** patches (**`745` Chromium M159** `0001`–`0745` + **`740` Gecko 159** `0001`–`0740`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `52`-Symbol C-ABI Milestone Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies **`52`** exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/zero C-ABI tests for `prism_webgpu_clamp_storage_buffer_alignment` and `prism_fonts_clamp_colr_palette_entries`.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
