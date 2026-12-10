<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Team 1 Wave 32 Deep Research & Clean-Room Architecture (`1,605/1,605` Dual-Engine Milestone & `60` C-ABI Symbols)

> **Date:** `2026-12-09`  
> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,605/1,605` Dual-Engine Clean-Room Patch Series** (**`805` Chromium M159** `0001`–`0805` + **`800` Gecko 159** `0001`–`0800`), **`35` ISO C++20 Overlay Modules**, and the **`60`-Symbol Native C-ABI Milestone (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Clean-room technical specification for **Team 1 Wave 32**, advancing Prism Browser from the Wave 31 `1,575/1,575` baseline by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **Canvas `shadowBlur` radius quantization**, **WebGPU texture format tier clamping**, **bundled font `font-synthesis-small-caps` anchor**, **CSS `@media (dynamic-range)` anchor**, **WebGL2 `MAX_DRAW_BUFFERS` anchoring**, **TLS 1.3 `session_id` echo zeroing**, **QUIC `max_idle_timeout` bucketing**, **FPI Web Locks storage-key isolation**, **FPI File System Access origin partitioning**, **HTTP/2 `WINDOW_UPDATE` cadence clamping**, **WebAudio `BiquadFilterNode` frequency response determinism**, **WebRTC SCTP `maxMessageSize` anchor**, **Wasm Exception Handling stack depth clamp**, **`Intl.DurationFormat` locale anchor**, and **LCP subframe `renderTime` coarsening**, paired with C++20 overlay additions (`prism::canvas::ClampShadowBlurRadiusPx`, `prism::timing::CoarsenElementRenderTimeMs`) and the additive **`58 → 60` C-ABI milestone expansion** (`prism_canvas_clamp_shadow_blur_radius_px`, `prism_timing_coarsen_element_render_time_ms`).

---

## 1. Milestone Baseline & Wave 32 Delta (`1,605/1,605` Dual-Engine Patches & `60` C-ABI Milestone)

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Wave 31 Baseline (`1,575/1,575` Milestone) | Wave 32 Target (`1,605/1,605` & `60` C-ABI Milestone) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `790` patches (`0001`–`0790`) | **`805` patches (`0001`–`0805`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `785` patches (`0001`–`0785`) | **`800` patches (`0001`–`0800`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,575` clean-room patches | **`1,605` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`canvas`, `timing` Wave 32 additions/exports) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `58` symbols (`prism_cabi.{h,cc}`) | **`60` symbols (`+2` additive exports — `60` C-ABI Milestone)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0805`) and Gecko (`0001`–`0800`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, reaching **`1,605/1,605`** verified clean-room patches (**`805` Chromium M159** + **`800` Gecko 159**) and **`60` exported C-ABI symbols** in Wave 32.

---

## 2. Dual-Engine `1,605/1,605` Patch Series Blueprint (`0791`–`0805` Chromium / `0786`–`0800` Gecko)

Wave 32 introduces zero duplicate surfaces against the Wave 31 `1,575` patch series, closing remaining Canvas 2D `shadowBlur` Gaussian blur-kernel radius divergence, WebGPU optional/compressed texture format capability-tier leaks (`texture-compression-bc`/`etc2`/`astc`, `rg11b10ufloat-renderable`, `bgra8unorm-storage`, `float32-filterable`), bundled OS font `font-synthesis-small-caps` synthetic fallback metrics, CSS `@media (dynamic-range: high | standard)` HDR display probing, WebGL2 `MAX_DRAW_BUFFERS` (`0x8824`) framebuffer-attachment divergence, TLS 1.3 RFC 8446 middlebox-compatibility `legacy_session_id` echo tracking, QUIC RFC 9000 `max_idle_timeout` (`0x01`) transport-parameter fingerprinting, FPI Web Locks API (`navigator.locks`) cross-site lock contention, FPI File System Access API (`navigator.storage.getDirectory()` / OPFS) origin-partition leakage, HTTP/2 RFC 9113 `WINDOW_UPDATE` flow-control cadence wire signatures, WebAudio `BiquadFilterNode.getFrequencyResponse()` trigonometric floating-point drift, WebRTC `RTCSctpTransport.maxMessageSize` capability-table divergence, Wasm Exception Handling (`try_table` / `throw`) stack-depth boundary probing, ICU `Intl.DurationFormat` locale/numbering-system drift, and Largest Contentful Paint (`LargestContentfulPaint`) subframe `renderTime` compositor timing oracles.

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **Canvas: `shadowBlur` Radius Quantization** | `0791-blink-canvas-shadow-blur-radius-quantize.patch` | `0786-dom-canvas-shadow-blur-radius-quantize.patch` | `third_party/blink/renderer/modules/canvas/canvas2d/base_rendering_context_2d.cc` / `dom/canvas/CanvasRenderingContext2D.cpp` | `canvas`, `math`, `profile_loader` |
| **WebGPU: Texture Format Tier Clamping** | `0792-blink-webgpu-texture-format-tier-clamp.patch` | `0787-dom-webgpu-texture-format-tier-clamp.patch` | `third_party/blink/renderer/modules/webgpu/gpu_adapter.cc` / `dom/webgpu/Adapter.cpp` | `webgpu`, `webgpu_wgsl`, `profile_loader` |
| **Fonts: Bundled `font-synthesis-small-caps`** | `0793-blink-fonts-synthesis-small-caps-bundled-anchor.patch` | `0788-gfx-fonts-synthesis-small-caps-bundled-anchor.patch` | `third_party/blink/renderer/platform/fonts/font_description.cc` / `gfx/thebes/gfxFontGroup.cpp` | `fonts`, `profile_loader` |
| **CSS: `@media (dynamic-range)` Anchor** | `0794-blink-css-media-dynamic-range-anchor.patch` | `0789-layout-css-media-dynamic-range-anchor.patch` | `third_party/blink/renderer/core/css/media_query_evaluator.cc` / `layout/style/nsMediaFeatures.cpp` | `keyboard_css`, `screen`, `profile_loader` |
| **WebGL2: `MAX_DRAW_BUFFERS` Anchor** | `0795-blink-webgl2-max-draw-buffers-anchor.patch` | `0790-dom-webgl2-max-draw-buffers-anchor.patch` | `third_party/blink/renderer/modules/webgl/webgl2_rendering_context_base.cc` / `dom/canvas/ClientWebGLContext.cpp` | `webgl`, `webgl2`, `profile_loader` |
| **TLS 1.3: `session_id` Echo Zeroing** | `0796-net-tls13-session-id-echo-zeroing.patch` | `0791-security-tls13-session-id-echo-zeroing.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **QUIC: `max_idle_timeout` Bucketing** | `0797-net-quic-max-idle-timeout-bucket.patch` | `0792-netwerk-quic-max-idle-timeout-bucket.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_config.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **FPI: Web Locks Storage-Key Isolation** | `0798-blink-fpi-web-locks-storage-key-isolation.patch` | `0793-dom-fpi-web-locks-storage-key-isolation.patch` | `content/browser/locks/lock_manager.cc` / `dom/locks/LockManagerParent.cpp` | `storage`, `tls`, `profile_loader` |
| **FPI: File System Access Origin Partition** | `0799-blink-fpi-fs-access-origin-partition.patch` | `0794-dom-fpi-fs-access-origin-partition.patch` | `content/browser/file_system_access/file_system_access_manager_impl.cc` / `dom/fs/parent/FileSystemManagerParent.cpp` | `storage`, `profile_loader` |
| **HTTP/2: `WINDOW_UPDATE` Cadence Clamp** | `0800-net-http2-window-update-cadence-clamp.patch` | `0795-netwerk-http2-window-update-cadence-clamp.patch` | `net/spdy/spdy_session.cc` / `netwerk/protocol/http/Http2Session.cpp` | `tls`, `profile_loader` |
| **WebAudio: `BiquadFilterNode` Response** | `0801-blink-webaudio-biquad-frequency-response-deterministic.patch` | `0796-dom-webaudio-biquad-frequency-response-deterministic.patch` | `third_party/blink/renderer/platform/audio/biquad.cc` / `dom/media/webaudio/blink/Biquad.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: SCTP `maxMessageSize` Anchor** | `0802-blink-webrtc-sctp-max-message-size-anchor.patch` | `0797-dom-webrtc-sctp-max-message-size-anchor.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_sctp_transport.cc` / `dom/media/webrtc/jsapi/RTCSctpTransport.cpp` | `webrtc`, `webrtc_codec`, `profile_loader` |
| **Wasm: Exception Handling Stack Depth** | `0803-v8-wasm-eh-stack-depth-clamp.patch` | `0798-js-wasm-eh-stack-depth-clamp.patch` | `v8/src/wasm/wasm-js.cc` / `js/src/wasm/WasmInstance.cpp` | `wasm_simd`, `profile_loader` |
| **Intl: `Intl.DurationFormat` Locale Anchor** | `0804-v8-intl-duration-format-locale-anchor.patch` | `0799-js-intl-duration-format-locale-anchor.patch` | `v8/src/objects/js-duration-format.cc` / `js/src/builtin/intl/DurationFormat.cpp` | `intl`, `profile_loader` |
| **Timing: LCP Subframe `renderTime` Coarsen** | `0805-blink-timing-lcp-subframe-render-time-coarsen.patch` | `0800-dom-timing-lcp-subframe-render-time-coarsen.patch` | `third_party/blink/renderer/core/paint/timing/largest_contentful_paint_calculator.cc` / `dom/performance/LargestContentfulPaint.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 32 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 32 Native Enforcement Mechanism | Backing Overlay Modules | Wave 32 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Coarsens `LargestContentfulPaint` subframe `renderTime` onto `4.0 ms` buckets via `prism::timing::CoarsenElementRenderTimeMs` (`#60`), clamps Wasm Exception Handling nested handler stack depth to a deterministic profile-independent ceiling, pins `Intl.DurationFormat` output and `resolvedOptions()` strictly to the bundled ICU/CLDR revision and profile locale, and anchors CSS `@media (dynamic-range)` to `standard` (or profile-anchored SDR/HDR capability) so HDR panel detection cannot split the anonymity set. | `timing`, `wasm_simd`, `intl`, `keyboard_css`, `screen` | `0794`, `0803`–`0805` / `0789`, `0798`–`0800` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Quantizes Canvas 2D `shadowBlur` radii onto deterministic `0.5 px` steps within `[0.0, 256.0] px` via `prism::canvas::ClampShadowBlurRadiusPx` (`#59`) so Gaussian shadow rasterization remains invariant to backing-store DPR and `200×100` letterboxed viewport geometry, and keeps `@media (dynamic-range)` coherent with the letterboxed display color-gamut profile. | `canvas`, `keyboard_css`, `screen` | `0791`, `0794` / `0786`, `0789` |
| **Tor Browser — First-Party Isolation (FPI)** | Isolates Web Locks API (`navigator.locks.request()` / `query()`) lock namespaces and File System Access API (`navigator.storage.getDirectory()` OPFS root handles) strictly under `(profile_id, top_level_site, frame_origin)` storage keys, and zeroes out cross-site TLS 1.3 `legacy_session_id` echo reuse across FPI network partitions. | `storage`, `tls` | `0796`, `0798`–`0799` / `0791`, `0793`–`0794` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Constrains CSS `font-synthesis-small-caps` (`auto` / `none`) fallback evaluation strictly to faces verified in the bundled OS font registry (`VerifyBundledOsFontRegistry`) with deterministic synthetic `0.78×` small-caps scaling when no bundled OpenType `smcp` feature exists, blocking host-installed small-caps font detection. | `fonts` | `0793` / `0788` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / Wire Coherence** | Clamps WebGPU optional/compressed texture format feature tiers (`bc`/`etc2`/`astc`, `float32-filterable`, `bgra8unorm-storage`) to the anchored `WebGpuProfile`, anchors WebGL2 `MAX_DRAW_BUFFERS` (`0x8824`) coherent with `#53` (`prism_webgl2_clamp_max_color_attachments`), buckets QUIC `max_idle_timeout` (`0x01`) and HTTP/2 `WINDOW_UPDATE` flow-control cadences to engine-faithful wire profiles, anchors WebRTC SCTP `maxMessageSize` coherent with `#22` (`prism_webrtc_validate_sctp_profile`), and enforces IEEE-754 deterministic `BiquadFilterNode.getFrequencyResponse()` transfer functions. | `webgpu`, `webgl2`, `tls`, `audio`, `math`, `webrtc_codec` | `0792`, `0795`, `0797`, `0800`–`0802` / `0787`, `0790`, `0792`, `0795`–`0797` |

---

## 4. Graphics, WebGPU, Fonts, CSS & WebGL2 (`0791`–`0795` / `0786`–`0790`)

### Threat Model
1. **Canvas `shadowBlur` Gaussian Kernel Radius Divergence (`0791` / `0786`):** Assigning fractional or extreme `ctx.shadowBlur` values (e.g., `3.37`, `11.83`, `512.0`) invokes Skia GPU/CPU separable Gaussian blur shaders on Chromium and Moz2D/WebRender/Direct2D/CoreGraphics blur filters on Gecko. Different backends apply distinct sigma-to-kernel-radius rounding (`sigma = blur / 2.0`), maximum radius clamping, and subpixel tap weights, turning shadowed canvas primitives into high-entropy per-GPU / per-OS pixel hashes.
2. **WebGPU Texture Format Tier Capability Leaks (`0792` / `0787`):** Probing `adapter.features` and `device.createTexture({ format })` for hardware-dependent formats (`texture-compression-bc`, `texture-compression-etc2`, `texture-compression-astc`, `rg11b10ufloat-renderable`, `bgra8unorm-storage`, `float32-filterable`, `depth32float-stencil8`) immediately separates desktop D3D12/Vulkan/Metal GPUs from mobile TBDR GPUs and software fallback adapters (SwiftShader/WARP), contradicting the anchored `WebGpuProfile` if left unclamped.
3. **Bundled Font `font-synthesis-small-caps` Host-Font Leakage (`0793` / `0788`):** CSS Fonts Level 4 `font-synthesis-small-caps: auto | none` controls whether the engine synthesizes scaled uppercase glyphs when a family lacks an OpenType `smcp` lookup table. If a host-installed extended font variant supplies native `smcp` glyphs outside the bundled OS font registry, `getBoundingClientRect()` width ratios between `font-variant-caps: small-caps` with `font-synthesis-small-caps: none` vs. `auto` expose host-installed font packages and OS patch levels.
4. **CSS `@media (dynamic-range)` HDR Display Fingerprinting (`0794` / `0789`):** Media Queries Level 5 `(dynamic-range: high | standard)` and `(video-dynamic-range: high | standard)` directly reveal whether the host monitor is an HDR/XDR OLED/mini-LED panel (`high`) vs. standard SDR (`standard`), partitioning high-end laptops and external displays from the baseline anonymity set and leaking display hardware changes across sessions.
5. **WebGL2 `MAX_DRAW_BUFFERS` Framebuffer-Attachment Fingerprinting (`0795` / `0790`):** Querying `gl.getParameter(gl.MAX_DRAW_BUFFERS)` (`0x8824`) and attempting `gl.drawBuffers([...])` with `N` color attachments reveals driver MRT (Multiple Render Targets) ceilings (`4` on legacy mobile ES 3.0, `8` on standard desktop ANGLE/Metal/OpenGL, `16` on high-end Vulkan/D3D12). Any mismatch between `MAX_DRAW_BUFFERS` and `MAX_COLOR_ATTACHMENTS` (`0x8CDF`, anchored via `#53`) creates an immediate WebGL2 specification contradiction.

### Clean-Room C++20 Architecture
Extending `prism::canvas` (`engine/src_overlay/prism/canvas/prism_canvas_farbler.{h,cc}`), `prism::webgpu`, `prism::webgpu_wgsl`, `prism::fonts`, `prism::keyboard_css`, `prism::webgl`, and `prism::webgl2`:
1. **Canvas `shadowBlur` Radius Quantization (`0791` / `0786`):** Intercept `shadowBlur` state writes and blur-sigma derivation inside `base_rendering_context_2d.cc` and `CanvasRenderingContext2D.cpp` via `prism::canvas::ClampShadowBlurRadiusPx(raw_px)` (backing C-ABI `#59`), clamping non-finite or `<= 0.0` inputs to `0.0`, capping positive blur radii at `256.0 px`, and snapping onto deterministic `0.5 px` steps (`std::round(clamped * 2.0) * 0.5`) so Gaussian tap counts remain identical across backends.
2. **WebGPU Texture Format Tier Clamping (`0792` / `0787`):** Filter advertised `GPUAdapter.features` and validate `GPUTextureDescriptor.format` inside `gpu_adapter.cc` and `Adapter.cpp` via `prism::webgpu` and `prism::webgpu_wgsl`, restricting optional compressed and extended-precision texture formats strictly to the canonical tier bitmask of the active `WebGpuProfile` (e.g., `texture-compression-bc` on desktop x86-64 ANGLE/Metal/Vulkan profiles vs. `texture-compression-etc2`/`astc` on anchored mobile ARM64 profiles, never exposing contradictory mixed-vendor combinations).
3. **Bundled Font `font-synthesis-small-caps` Anchor (`0793` / `0788`):** Gate `font-synthesis-small-caps` OpenType `smcp` lookup and synthetic small-caps fallback inside `font_description.cc` and `gfxFontGroup.cpp` through `prism::fonts`, consulting only faces verified in `VerifyBundledOsFontRegistry` and applying a canonical deterministic `0.78×` uppercase scale factor whenever synthesis is permitted.
4. **CSS `@media (dynamic-range)` Anchor (`0794` / `0789`):** Anchor `(dynamic-range)` and `(video-dynamic-range)` media-query evaluation inside `media_query_evaluator.cc` and `nsMediaFeatures.cpp` via `prism::keyboard_css` and `prism::screen` to `standard` by default (coherent with SDR `srgb` / anchored `display-p3` profiles and `200×100` letterboxing), preventing HDR panel probes from splitting the anonymity set.
5. **WebGL2 `MAX_DRAW_BUFFERS` Anchoring (`0795` / `0790`):** Clamp `gl.getParameter(gl.MAX_DRAW_BUFFERS)` (`0x8824`) and `gl.drawBuffers()` length validation inside `webgl2_rendering_context_base.cc` and `ClientWebGLContext.cpp` via `prism::webgl2` (`ClampMaxColorAttachments`, `#53`), enforcing strict parity `MAX_DRAW_BUFFERS == MAX_COLOR_ATTACHMENTS` on canonical power-of-two real-device tiers (`4`, `8`, `16` within `[4, 16]`).

---

## 5. Network, TLS 1.3, QUIC, HTTP/2 & First-Party Isolation (`0796`–`0800` / `0791`–`0795`)

### Threat Model
1. **TLS 1.3 `session_id` Echo Tracking (`0796` / `0791`):** Under RFC 8446 §4.1.2 (middlebox compatibility mode), clients send a 32-byte `legacy_session_id` in `ClientHello` that servers echo in `ServerHello`. If a TLS stack reuses, caches, or derives `legacy_session_id` from persistent session state across connections or FPI partitions—or echoes a non-ephemeral identifier when middlebox compatibility is disabled—servers and passive observers can link TLS handshakes across first-party sites.
2. **QUIC `max_idle_timeout` Transport-Parameter Fingerprinting (`0797` / `0792`):** QUIC RFC 9000 §18.2 transmits `max_idle_timeout` (`0x01`) in milliseconds during the initial handshake. Non-canonical or dynamically tuned idle timeouts (e.g., `17,500 ms` or `45,000 ms` from custom proxies or power-saving heuristics) distinguish modified clients from stock Chromium M159 QUICHE (`30,000 ms` / `60,000 ms` buckets) and Gecko 159 Neqo (`30,000 ms` / `60,000 ms` buckets).
3. **FPI Web Locks Cross-Site Contention & Covert Channel (`0798` / `0793`):** The Web Locks API (`navigator.locks.request(name, ...)` and `navigator.locks.query()`) coordinates exclusive/shared locks across browsing contexts sharing an origin. Without strict FPI storage-key isolation, an embedded third-party iframe on `site-a.example` can acquire or observe locks held by the same origin embedded on `site-b.example`, creating an instantaneous cross-site tracking and covert signaling channel.
4. **FPI File System Access API Origin-Partition Leakage (`0799` / `0794`):** `navigator.storage.getDirectory()` (Origin Private File System / OPFS) and `FileSystemDirectoryHandle` persistence allow web apps to create, enumerate, and lock high-throughput virtual files. If OPFS storage roots are keyed solely by `(origin)` rather than the full FPI storage key, embedded third-party frames can persist supercookies and read cross-site files invisible to cookie clearing.
5. **HTTP/2 `WINDOW_UPDATE` Cadence Wire Fingerprinting (`0800` / `0795`):** RFC 9113 §6.9 uses connection-level and stream-level `WINDOW_UPDATE` frames to replenish flow-control windows. Emitting `WINDOW_UPDATE` frames at irregular byte thresholds (e.g., after every small `1 KiB` DATA chunk vs. canonical `>= 50%` window consumption thresholds of `65,535 B` / `6 MiB` / `15 MiB` browser windows) produces a distinct packet-timing and frame-size fingerprint observable by reverse proxies and CDN edge analyzers.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota` (`engine/src_overlay/prism/storage/prism_storage_quota.{h,cc}`):
1. **TLS 1.3 `session_id` Echo Zeroing (`0796` / `0791`):** Intercept TLS 1.3 `ClientHello` / `ServerHello` `legacy_session_id` handling inside `ssl_client_socket_impl.cc` and `nsNSSIOLayer.cpp` via `prism::tls`, strictly isolating and zeroing out any cached/persisted session-ID echo state across FPI partitions and ensuring fresh per-handshake CSPRNG middlebox-compatibility bytes (or zero-length when strict RFC 8446 non-compat mode is configured) with zero cross-connection echo reuse.
2. **QUIC `max_idle_timeout` Bucketing (`0797` / `0792`):** Clamp and bucket QUIC `max_idle_timeout` (`0x01`) inside `quic_config.cc` (QUICHE) and `Http3Session.cpp` (Neqo) via `prism::tls`, snapping values strictly onto canonical real-browser millisecond buckets (`30,000 ms`, `60,000 ms`, `120,000 ms` within `[30000, 120000] ms`), coherent with `#44` QUIC transport parameter ordering and `#54` `ack_delay_exponent`.
3. **FPI Web Locks & File System Access Origin Partitioning (`0798`–`0799` / `0793`–`0794`):** Bind every Web Locks manager bucket (`lock_manager.cc` / `LockManagerParent.cpp`) and every File System Access / OPFS directory root (`file_system_access_manager_impl.cc` / `FileSystemManagerParent.cpp`) strictly to the FPI storage partition key:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$
   guaranteeing zero cross-site lock visibility, zero cross-site OPFS handle sharing, and clean per-profile teardown.
4. **HTTP/2 `WINDOW_UPDATE` Cadence Clamping (`0800` / `0795`):** Enforce engine-faithful HTTP/2 RFC 9113 `WINDOW_UPDATE` emission thresholds inside `spdy_session.cc` (Chromium) and `Http2Session.cpp` (Gecko) via `prism::tls`, clamping window replenishment triggers to canonical `50%` half-window consumption boundaries coherent with `#32` (`prism_http2_validate_settings_order`) so micro-chunk flow-control bursts never leak host socket-buffer sizing.

| Wire / FPI Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **TLS 1.3 `legacy_session_id` Echo** | Zero cross-handshake persistence; isolated per FPI partition | Zero cross-handshake persistence; isolated per FPI partition | Enforced via `prism::tls` & `#23` |
| **QUIC `max_idle_timeout` (`0x01`)** | Bucketed `{30000, 60000, 120000} ms` (`30000 ms` default) | Bucketed `{30000, 60000, 120000} ms` (`30000 ms` default) | Coherent with `#44` & `#54` |
| **FPI Web Locks (`navigator.locks`)** | Strict `(profile, top_site, origin)` lock namespace | Strict `(profile, top_site, origin)` lock namespace | Verified via `prism::storage_quota` |
| **FPI File System Access (OPFS)** | Strict `(profile, top_site, origin)` OPFS directory root | Strict `(profile, top_site, origin)` OPFS directory root | Coherent with `#48` `256 MB` quota grid |
| **HTTP/2 `WINDOW_UPDATE` Cadence** | Canonical `>= 50%` window consumption threshold (`15 MiB` / `6 MiB`) | Canonical `>= 50%` window consumption threshold (`12 MiB` / `128 KiB`) | Validated via `prism::tls` & `#32` |

---

## 6. WebAudio, WebRTC, WebAssembly, Intl & Performance Timing (`0801`–`0805` / `0796`–`0800`)

### Threat Model
1. **WebAudio `BiquadFilterNode` Frequency Response Floating-Point Drift (`0801` / `0796`):** `BiquadFilterNode.getFrequencyResponse(frequencyHz, magResponse, phaseResponse)` evaluates complex rational transfer functions $H(e^{j\omega}) = \frac{b_0 + b_1 z^{-1} + b_2 z^{-2}}{1 + a_1 z^{-1} + a_2 z^{-2}}$ using `cos`/`sin`/`atan2`/`sqrt` across caller-supplied frequency arrays. Host `libm` differences (glibc vs. musl vs. macOS libSystem vs. MSVC UCRT) and x86-64 FMA vs. ARM64 NEON contraction introduce last-ULP differences in `magResponse` and `phaseResponse` `Float32Array` buffers that reliably fingerprint OS + CPU architecture.
2. **WebRTC SCTP `maxMessageSize` Capability Divergence (`0802` / `0797`):** `RTCSctpTransport.maxMessageSize` (negotiated via SDP `a=max-message-size` and usrsctp/dcsctp defaults) exposes browser-stack and build-specific DataChannel payload limits (`262,144 B` on Chromium dcsctp vs. `1,073,741,823 B` or `262,144 B` on Gecko usrsctp/dcsctp configurations, and custom values on patched WebRTC builds). Unanchored values contradict the profile's WebRTC capability tier.
3. **Wasm Exception Handling Stack Depth Probing (`0803` / `0798`):** Recursively invoking WebAssembly functions with `try_table` / `throw` exception-handling frames until a `RangeError: Maximum call stack size exceeded` is caught exposes exact native C++ stack-frame byte sizes, OS default thread-stack reservations (`1 MiB` Windows vs. `8 MiB` Linux/macOS), and JIT/baseline compiler frame layouts across V8 and SpiderMonkey.
4. **`Intl.DurationFormat` Locale & Numbering-System Drift (`0804` / `0799`):** `new Intl.DurationFormat(locale, options).format({ years, months, days, hours, minutes, seconds })` relies on CLDR 45+ duration-unit patterns, list-separator rules, and default numbering systems. Host-linked ICU builds or unanchored fallback locales produce subtle separator and pluralization differences (e.g., `"1 hr, 30 min"` vs. `"1 hr 30 min"`), leaking host OS ICU versions.
5. **LCP Subframe `renderTime` Compositor Timing Oracle (`0805` / `0800`):** `PerformanceObserver({ type: "largest-contentful-paint" })` exposes `renderTime` (and `loadTime` fallback) for hero images and text blocks inside same-origin and cross-origin subframes. Uncoarsened sub-millisecond `renderTime` values leak exact GPU compositing pipeline latency, display refresh phase (`120 Hz`/`144 Hz`/`240 Hz`), and cross-origin resource decode timing.

### Clean-Room C++20 Architecture
Extending `prism::audio`, `prism::math`, `prism::webrtc`, `prism::webrtc_codec`, `prism::wasm_simd`, `prism::intl`, and `prism::timing` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`):
1. **WebAudio `BiquadFilterNode` Frequency Response Determinism (`0801` / `0796`):** Route `Biquad::GetFrequencyResponse()` inside `biquad.cc` and `Biquad.cpp` through `prism::audio` and `prism::math` using strict IEEE-754 double-precision polynomial `sin`/`cos`/`atan2`/`sqrt` evaluation with FMA contraction disabled, canonical subnormal flushing (`|x| < 1e-30 -> 0.0`), and deterministic rounding to `float32`, yielding bit-identical `magResponse` and `phaseResponse` buffers across x86-64 and ARM64 hosts.
2. **WebRTC SCTP `maxMessageSize` Anchor (`0802` / `0797`):** Clamp and anchor `RTCSctpTransport.maxMessageSize` inside `rtc_sctp_transport.cc` and `RTCSctpTransport.cpp` via `prism::webrtc_codec` (coherent with `#22` `prism_webrtc_validate_sctp_profile`), anchoring advertised and negotiated `maxMessageSize` strictly to canonical real-browser limits (`262144` bytes = `256 KiB` default anchor) regardless of host OS socket or SCTP stack defaults.
3. **Wasm Exception Handling Stack Depth Clamp (`0803` / `0798`):** Enforce a deterministic Wasm Exception Handling (`try_table`/`throw`) nested handler frame ceiling inside `v8/src/wasm/wasm-js.cc` and `js/src/wasm/WasmInstance.cpp` via `prism::wasm_simd`, trapping consistently at a canonical profile-independent depth (`1,024` nested exception-handling frames) before host OS thread-stack limits are reached.
4. **`Intl.DurationFormat` Locale Anchor (`0804` / `0799`):** Pin `Intl.DurationFormat` unit-pattern tables, numbering systems, and `resolvedOptions()` inside `v8/src/objects/js-duration-format.cc` and `js/src/builtin/intl/DurationFormat.cpp` strictly to the bundled Prism ICU/CLDR package and anchored profile locale via `prism::intl` (coherent with `#20` `prism_intl_validate_locale_coherence`).
5. **LCP Subframe `renderTime` Coarsening (`0805` / `0800`):** Coarsen `LargestContentfulPaint.renderTime` (and `loadTime` fallback) on subframes inside `largest_contentful_paint_calculator.cc` and `LargestContentfulPaint.cpp` via `prism::timing::CoarsenElementRenderTimeMs(raw_ms)` (backing C-ABI `#60`), snapping timestamps onto deterministic `4.0 ms` buckets clamped within `[0.0, 86400000.0] ms` (`0.0` floor for non-positive/non-finite inputs).

---

## 7. C++20 Overlay Additions & `60`-Symbol C-ABI Milestone (`libprism_engine.so`)

### Wave 32 C++20 Overlay Additions & Exports (`engine/src_overlay/prism/`)
1. **`canvas/prism_canvas_farbler` (`engine/src_overlay/prism/canvas/prism_canvas_farbler.{h,cc}`):** Builds on `VerifyCanvasColorSpaceCoherence()`, `ComputeDeterministicPngFilterByte()`, `QuantizeSvgTextLength()`, `QuantizeCanvasTextMetric()`, and `ClampTextMetricsSubpixelPx()` to add `prism::canvas::ClampShadowBlurRadiusPx(double raw_px) noexcept` (backing C-ABI `#59`, `prism_canvas_clamp_shadow_blur_radius_px`), returning `0.0` for non-finite or `<= 0.0` inputs, clamping positive values to `[0.0, 256.0]` CSS px (`256.0 px` canonical Gaussian blur ceiling), and quantizing onto deterministic `0.5 px` steps (`std::round(clamped * 2.0) * 0.5`).
2. **`timing/prism_performance_timing` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`):** Exposes `prism::timing::CoarsenElementRenderTimeMs(double raw_ms) noexcept` through C-ABI `#60` (`prism_timing_coarsen_element_render_time_ms`), building alongside `QuantizeRafTimestampMs()`, `CoarsenSubframeCommitMs()`, `CoarsenIntersectionObserverTimeMs()`, `CoarsenLoafDurationMs()`, `CoarsenNavigationActivationMs()`, and `CoarsenSoftNavigationMs()` to floor finite positive `PerformanceElementTiming` and `LargestContentfulPaint` subframe `renderTime` values onto deterministic `4.0 ms` buckets (`std::floor(std::min(raw_ms, 86400000.0) / 4.0) * 4.0`, returning `0.0` for non-finite or `<= 0.0` inputs).

### Complete `60`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

`engine/ffi/libprism_engine.so` reaches the **`60`-symbol C-ABI milestone** via a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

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
| 45 | `prism_canvas_clamp_text_metrics_px(raw_px, out_px)` | Implemented | `prism_canvas_farbler` — clamps and quantizes Canvas 2D `TextMetrics` (`actualBoundingBox*`, `fontBoundingBox*`) values onto deterministic `0.25 px` steps within `[-65536.0, 65536.0] px` |
| 46 | `prism_http3_validate_qpack_table_cap(raw_cap, out_cap)` | Implemented | `prism_tls_ja4_profile` — validates and clamps HTTP/3 RFC 9204 `SETTINGS_QPACK_MAX_TABLE_CAPACITY` (`0x01`) against canonical browser anchors (`65536` B for Chromium M159 QUICHE / Gecko 159 Neqo) |
| 47 | `prism_webgl2_clamp_uniform_vectors(raw_limit, tier_max, out_limit)` | Implemented | `prism_webgl2_shader_precision` — clamps WebGL2 `MAX_VERTEX_UNIFORM_VECTORS` / `MAX_FRAGMENT_UNIFORM_VECTORS` onto canonical real-device power-of-two tiers (`256`, `512`, `1024`, `2048`, `4096`) within `[256, 4096]` |
| 48 | `prism_storage_quantize_quota_mb(raw_mb, out_mb)` | Implemented | `prism_storage_quota` — quantizes reported `navigator.storage.estimate().quota` (in MB) onto deterministic `256 MB` steps within `[256, 1048576] MB` (`256 MB` floor, `1 TB` ceiling) |
| 49 | `prism_webgpu_clamp_workgroup_storage_bytes(raw_bytes, tier_max_bytes, out_bytes)` | Implemented | `prism_webgpu_wgsl_limits` — clamps WebGPU `maxComputeWorkgroupStorageSize` onto canonical real-device tiers (`16384`, `32768`, `49152`, `65536` B) within `[16384, 65536]` B |
| 50 | `prism_ua_clamp_hardware_concurrency(raw_cores, out_cores)` | Implemented | `prism_ua_metadata` — clamps `navigator.hardwareConcurrency` onto canonical real-device logical-core tiers (`2`, `4`, `8`, `16`) within `[2, 16]` cores |
| 51 | `prism_webgpu_clamp_storage_buffer_alignment(raw_alignment, tier_min_alignment, out_alignment)` | Implemented | `prism_webgpu_adapter` — clamps WebGPU `minStorageBufferOffsetAlignment` onto canonical real-device power-of-two tiers (`64`, `128`, `256` B) within `[64, 256]` B |
| 52 | `prism_fonts_clamp_colr_palette_entries(raw_entries, out_entries)` | Implemented | `prism_fonts_metrics` — clamps OpenType `COLRv1` / `CPAL` color-font palette entry counts onto deterministic `[1, 256]` bounds (`1` floor, `256` ceiling) |
| 53 | `prism_webgl2_clamp_max_color_attachments(raw_attachments, out_attachments)` | Implemented | `prism_webgl2_shader_precision` — clamps WebGL2 `MAX_COLOR_ATTACHMENTS` (`0x8CDF`) / `MAX_DRAW_BUFFERS` (`0x8824`) onto canonical real-device power-of-two tiers (`4`, `8`, `16`) within `[4, 16]` |
| 54 | `prism_quic_clamp_ack_delay_exponent(raw_exponent, out_exponent)` | Implemented | `prism_tls_ja4_profile` — clamps QUIC RFC 9000 `ack_delay_exponent` (`0x0a`) transport parameter onto valid RFC 9000 `[0, 20]` wire bounds (`3` canonical Chromium M159 QUICHE / Gecko 159 Neqo anchor) |
| 55 | `prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(raw_limit, tier_max, out_limit)` | Implemented | `prism_webgpu_adapter` — clamps WebGPU `maxBindGroupsPlusVertexBuffers` onto canonical real-device tiers (`24`, `32`) via `std::min(clamp_to_tier(raw_limit), clamp_to_tier(tier_max))` |
| 56 | `prism_webrtc_coarsen_ice_pair_jitter_ms(raw_ms, out_ms)` | Implemented | `prism_webrtc_sdp` — coarsens WebRTC `RTCIceCandidatePairStats` jitter timing onto deterministic `2.0 ms` buckets within `[0.0, 10000.0] ms` (`0.0` floor for non-positive/non-finite inputs) |
| 57 | `prism_webgpu_clamp_sampler_max_anisotropy(raw_anisotropy, tier_max, out_anisotropy)` | Wave 31 Baseline | `prism_webgpu_adapter` — clamps WebGPU `GPUSamplerDescriptor.maxAnisotropy` onto canonical power-of-two real-device tiers (`1`, `2`, `4`, `8`, `16`) within `[1, 16]` via `std::min(clamp_to_tier(raw_anisotropy), clamp_to_tier(tier_max))` |
| 58 | `prism_tls_clamp_key_update_record_cadence(raw_records, out_records)` | Wave 31 Baseline | `prism_tls_ja4_profile` — clamps TLS 1.3 RFC 8446 `KeyUpdate` record cadence onto `[65536, 16777216]` records aligned to deterministic `65536`-record (`2^16`) steps |
| **59** | **`prism_canvas_clamp_shadow_blur_radius_px(raw_px, out_px)`** | **Wave 32 Additive** | **`prism_canvas_farbler` — clamps Canvas 2D `shadowBlur` radius onto `[0.0, 256.0] px` quantized to deterministic `0.5 px` steps (`0.0` floor for non-positive/non-finite inputs)** |
| **60** | **`prism_timing_coarsen_element_render_time_ms(raw_ms, out_ms)`** | **Wave 32 Additive (`60` Milestone)** | **`prism_performance_timing` — coarsens `PerformanceElementTiming` / `LargestContentfulPaint` subframe `renderTime` onto deterministic `4.0 ms` buckets within `[0.0, 86400000.0] ms` (`0.0` floor for non-positive/non-finite inputs)** |

### Wave 32 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #59: Clamps a raw Canvas 2D shadowBlur radius (in CSS pixels)
 * onto [0.0, 256.0] px quantized to deterministic 0.5 px steps (returning
 * 0.0 for non-positive or non-finite inputs) and writes the result into
 * *out_px.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_px is NULL. */
PRISM_CABI_EXPORT int32_t prism_canvas_clamp_shadow_blur_radius_px(
    double raw_px,
    double* out_px);

/* Symbol #60 (60-Symbol C-ABI Milestone): Coarsens a raw
 * PerformanceElementTiming / LargestContentfulPaint subframe renderTime
 * (in milliseconds) onto deterministic 4.0 ms buckets within
 * [0.0, 86400000.0] ms (returning 0.0 for non-positive or non-finite
 * inputs) and writes the coarsened timestamp into *out_ms.
 * Returns PRISM_OK (0) on success, or PRISM_ERR_INVALID_ARG (-1) if
 * out_ms is NULL. */
PRISM_CABI_EXPORT int32_t prism_timing_coarsen_element_render_time_ms(
    double raw_ms,
    double* out_ms);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive (`60`-Symbol Milestone):** Symbols `#1`–`#58` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#59`–`#60` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`60` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 32 patch (`0791`–`0805` Chromium, `0786`–`0800` Gecko), overlay addition/export (`prism::canvas::ClampShadowBlurRadiusPx`, `prism::timing::CoarsenElementRenderTimeMs`), and C-ABI symbol addition (`#59`–`#60`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,605/1,605`** patches (**`805` Chromium M159** `0001`–`0805` + **`800` Gecko 159** `0001`–`0800`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `60`-Symbol C-ABI Milestone Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies **`60`** exported `prism_*` symbols across **`35`** C++20 overlay modules, and passes multi-threaded stress, latency, and adversarial null/boundary C-ABI tests for `prism_canvas_clamp_shadow_blur_radius_px` and `prism_timing_coarsen_element_render_time_ms`.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
