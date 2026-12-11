<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 13 Deep Research & Clean-Room Architecture (`1,035/1,035` Dual-Engine Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary DRM blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,035/1,035` Dual-Engine Clean-Room Patch Series** (`520` Chromium M159 `0001`–`0520` + `515` Gecko 159 `0001`–`0515`) and **`22`-Symbol Native C-ABI (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the verified Wave 12 `1,005/1,005` baseline (`v0.1.0-alpha.65`) by `+15` patches per engine (`+30` total) across four high-entropy native surfaces: (1) **Tor Letterboxing for CSS Container Queries & Window Controls Overlay**, (2) **WebGPU Pipeline Cache Isolation**, (3) **`CompressionStream` Timing Side-Channel Coarsening**, and (4) **WebRTC SCTP DataChannel Coherence**, paired with the additive **`22`-symbol C-ABI** design for `libprism_engine.so`.

---

## 1. Milestone Baseline & Wave 13 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter/Kotlin/Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Verified Wave 12 Baseline (`v0.1.0-alpha.65`) | Wave 13 Target | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `505` patches (`0001`–`0505`) | **`520` patches (`0001`–`0520`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `500` patches (`0001`–`0500`) | **`515` patches (`0001`–`0515`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,005` clean-room patches | **`1,035` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (Wave 13 helper extensions) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `20` symbols (`prism_cabi.{h,cc}`) | **`22` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0520`) and Gecko (`0001`–`0515`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep.

---

## 2. Dual-Engine `1,035/1,035` Patch Series Blueprint (`0506`–`0520` Chromium / `0501`–`0515` Gecko)

Wave 13 introduces zero duplicate surfaces against the existing `1,005` patches (building on prior shader-cache directory isolation `0100`/`0094`, outer-dimension and PiP letterboxing `0485`/`0480` & `0500`/`0495`, WGSL f32 determinism `0493`/`0488`, and WebRTC ICE/SDP guards `0007`/`0019`/`0062`/`0147`/`0334`/`0424`).

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **Letterbox: CSS Container Queries** | `0506-blink-css-container-queries-letterbox-quantize.patch` | `0501-layout-css-container-queries-letterbox-quantize.patch` | `third_party/blink/renderer/core/css/container_query_evaluator.cc` / `layout/style/ServoStyleSet.cpp` | `screen`, `timing`, `profile_loader` |
| **Letterbox: Window Controls Overlay** | `0507-blink-window-controls-overlay-letterbox-clamp.patch` | `0502-dom-window-controls-overlay-letterbox-clamp.patch` | `third_party/blink/renderer/modules/window_controls_overlay/window_controls_overlay.cc` / `dom/base/nsGlobalWindowInner.cpp` | `screen`, `keyboard_css`, `profile_loader` |
| **Letterbox: Dynamic Viewport & Safe Area** | `0508-blink-dynamic-viewport-safe-area-letterbox-coherence.patch` | `0503-layout-dynamic-viewport-safe-area-letterbox-coherence.patch` | `third_party/blink/renderer/core/frame/visual_viewport.cc` / `layout/base/PresShell.cpp` | `screen`, `rects`, `profile_loader` |
| **WebGPU: Pipeline Cache FPI Keying** | `0509-gpu-webgpu-pipeline-cache-fpi-partition-key.patch` | `0504-dom-webgpu-pipeline-cache-fpi-partition-key.patch` | `gpu/ipc/service/gpu_disk_cache.cc` & `third_party/dawn/src/dawn/native/BlobCache.cpp` / `dom/webgpu/ipc/WebGPUParent.cpp` | `webgpu`, `webgpu_wgsl`, `storage` |
| **WebGPU: Async Pipeline Timing Coarsen** | `0510-blink-webgpu-async-pipeline-timing-coarsen.patch` | `0505-dom-webgpu-async-pipeline-timing-coarsen.patch` | `third_party/blink/renderer/modules/webgpu/gpu_device.cc` / `dom/webgpu/Device.cpp` | `webgpu`, `timing`, `profile_loader` |
| **WebGPU: IR Blob Teardown & No-Dedup** | `0511-gpu-webgpu-ir-blob-cache-ephemeral-eviction.patch` | `0506-gfx-webgpu-ir-blob-cache-ephemeral-eviction.patch` | `content/browser/gpu/gpu_disk_cache_factory.cc` / `gfx/wgpu_bindings/src/server.rs` (C++ IPC boundary `WebGPUParent.cpp`) | `webgpu`, `storage`, `profile_loader` |
| **WebGPU: Shader & Layout Domain Salt** | `0512-blink-webgpu-pipeline-layout-seed-domain-salt.patch` | `0507-dom-webgpu-pipeline-layout-seed-domain-salt.patch` | `third_party/blink/renderer/modules/webgpu/gpu_shader_module.cc` / `dom/webgpu/ShaderModule.cpp` | `webgpu_wgsl`, `profile_loader` |
| **Compression: Stream Flush Timing** | `0513-blink-compression-stream-flush-timing-coarsen.patch` | `0508-dom-compression-stream-flush-timing-coarsen.patch` | `third_party/blink/renderer/modules/compression/deflate_transformer.cc` / `dom/compression/CompressionStream.cpp` | `timing`, `profile_loader` |
| **Compression: Decompression Timing** | `0514-blink-decompression-stream-timing-and-simd-normalize.patch` | `0509-dom-decompression-stream-timing-and-simd-normalize.patch` | `third_party/blink/renderer/modules/compression/inflate_transformer.cc` / `dom/compression/DecompressionStream.cpp` | `timing`, `wasm_simd`, `profile_loader` |
| **Compression: Chunk Boundary Coarsen** | `0515-blink-compression-stream-chunk-backpressure-clamp.patch` | `0510-dom-compression-stream-chunk-backpressure-clamp.patch` | `third_party/blink/renderer/modules/compression/compression_stream.cc` / `dom/compression/BaseCompressionStream.cpp` | `timing`, `storage`, `profile_loader` |
| **WebRTC: SCTP SDP Canonicalization** | `0516-media-webrtc-sctp-sdp-max-message-size-anchor.patch` | `0511-dom-webrtc-sctp-sdp-max-message-size-anchor.patch` | `third_party/webrtc/pc/media_session.cc` / `dom/media/webrtc/sdp/SdpMediaSection.cpp` | `webrtc`, `profile_loader` |
| **WebRTC: DataChannel Buffered Timing** | `0517-blink-webrtc-datachannel-buffered-amount-coarsen.patch` | `0512-dom-webrtc-datachannel-buffered-amount-coarsen.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_data_channel.cc` / `dom/media/webrtc/jsapi/RTCDataChannel.cpp` | `webrtc`, `timing`, `profile_loader` |
| **WebRTC: SCTP INIT Chunk Normalize** | `0518-net-webrtc-dcsctp-init-rwnd-streams-normalize.patch` | `0513-netwerk-webrtc-sctp-init-rwnd-streams-normalize.patch` | `third_party/webrtc/net/dcsctp/socket/dcsctp_socket.cc` / `netwerk/sctp/datachannel/DataChannel.cpp` | `webrtc`, `tls`, `profile_loader` |
| **WebRTC: DCEP & Transport Ceilings** | `0519-blink-webrtc-sctp-transport-max-channels-coherence.patch` | `0514-dom-webrtc-sctp-transport-max-channels-coherence.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_sctp_transport.cc` / `dom/media/webrtc/jsapi/RTCSctpTransport.cpp` | `webrtc`, `webrtc_codec`, `profile_loader` |
| **WebRTC: DataChannel Stats & Proxy** | `0520-blink-webrtc-datachannel-getstats-coarsen-proxy-guard.patch` | `0515-dom-webrtc-datachannel-getstats-coarsen-proxy-guard.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_stats_report.cc` / `dom/media/webrtc/jsapi/PeerConnectionImpl.cpp` | `webrtc`, `socks5_media_caps`, `timing` |

---

## 3. Tor Letterboxing for CSS Container Queries & Window Controls Overlay

### Threat Model
Traditional letterboxing (`0323`/`0318`, `0485`/`0480`, `0500`/`0495`) rounds `window.innerWidth`/`innerHeight`, `outerWidth`/`outerHeight`, `VisualViewport`, and Document Picture-in-Picture dimensions onto a quantized grid. However, modern CSS and PWA surfaces bypass viewport-only clamping:
- **CSS Container Queries (`@container (min-width: ...)`, `cqw`/`cqh`/`cqi`/`cqb`):** A root element with `container-type: inline-size` or `size` resolves its layout box against the unrounded compositor content rect if the layout engine evaluates container query units before letterbox padding is subtracted. Binary-searching `@container` breakpoints recovers exact host window width to 1 CSS pixel with zero JavaScript.
- **Window Controls Overlay (WCO):** `navigator.windowControlsOverlay.getTitlebarAreaRect()` and CSS environment variables `env(titlebar-area-x)`, `env(titlebar-area-y)`, `env(titlebar-area-width)`, and `env(titlebar-area-height)` expose host OS caption-button geometry (Windows 11 `138px` right-aligned controls vs. macOS `78px` left-aligned traffic lights vs. Linux WM decorations) and exact unrounded titlebar width, leaking both host OS and raw monitor/window dimensions.
- **Dynamic Viewport & Safe-Area Units (`dvw`/`dvh`/`svw`/`svh`/`lvw`/`lvh`, `env(safe-area-inset-*)`):** Mobile/desktop browser chrome transitions expose raw physical cutout geometry when not synchronized with the letterboxed `ScreenViewportMetrics`.

### Clean-Room C++20 Architecture
1. **Quantized Root Containment (`0506` / `0501`):** Both Chromium (`ContainerQueryEvaluator`) and Gecko (`ServoStyleSet` / `nsPresContext`) query `prism::timing::ComputeLetterboxedViewport(inner_w, inner_h, step_x, step_y)` (default desktop step `200px × 100px`, narrow/PiP step `100px × 100px`) before caching root container physical dimensions. Container query length units (`100cqw`, `100cqh`) and `ResizeObserver` callbacks on root-sized containers strictly equal the letterboxed viewport box.
2. **OS-Anchored WCO Synthesis (`0507` / `0502`):** In standard `DisplayMode::kBrowser`, `windowControlsOverlay.visible` is forced `false` and `getTitlebarAreaRect()` returns `{0, 0, 0, 0}` with zeroed `env(titlebar-area-*)` variables. When `DisplayMode::kStandalone` / WCO is explicitly active in `prism::screen::ScreenViewportMetrics`, caption insets are synthesized deterministically from `PlatformClass` rather than host window-manager metrics:

| `PlatformClass` | `DisplayMode::kBrowser` | WCO Active (`titlebar-area-x`) | WCO Active (`titlebar-area-height`) | Caption Controls Inset | Invariant |
| :--- | :--- | :---: | :---: | :---: | :--- |
| `kWindows` (Win10/11) | `visible = false`, `{0,0,0,0}` | `0 px` | `32 px` | `138 px` (right) | `width == letterbox_w - 138` |
| `kMacOS` | `visible = false`, `{0,0,0,0}` | `78 px` | `28 px` | `78 px` (left) | `x + width == letterbox_w` |
| `kLinux` | `visible = false`, `{0,0,0,0}` | `0 px` | `0 px` (`visible = false`) | `0 px` | Disabled in Linux anchor profiles |
| `kAndroid` | `visible = false`, `{0,0,0,0}` | `0 px` | `0 px` (`visible = false`) | `0 px` | Mobile safe-area uses preset notch |

3. **Viewport Unit Coherence (`0508` / `0503`):** `svw`/`lvw`/`dvw` and `env(safe-area-inset-*)` are derived exclusively from the clamped `ScreenViewportMetrics` in `prism_screen_viewport.{h,cc}`, ensuring `VerifyScreenCoherence()` holds across CSS media queries, container queries, WCO, and `VisualViewport`.

---

## 4. WebGPU Pipeline Cache Isolation

### Threat Model
Waves 1–12 isolated the on-disk GPU shader cache directory per profile (`0100`/`0094`), quantized `GPUQuerySet` timestamps (`0181`/`0176`, `0377`/`0372`), coarsened `GPUShaderModule.getCompilationInfo()` (`0425`/`0420`), and locked WGSL subgroup/f32 determinism (`0493`/`0488`). However, **in-memory and disk-backed WebGPU pipeline caches** (`GPURenderPipeline` and `GPUComputePipeline` compiled to D3D12 DXIL, Vulkan SPIR-V, or Metal AIR) remain a cross-origin tracking and timing vector:
1. **Cross-Origin Cache-Hit Timing Oracle:** Site A compiles a distinctive WGSL shader pipeline (`createRenderPipelineAsync()` takes `15–80 ms`). Site B requests an identical WGSL pipeline; if Dawn (`BlobCache`) or Gecko wgpu shares a global or profile-wide pipeline cache without First-Party Isolation (FPI), Site B observes a `< 1 ms` cache hit, proving the user visited Site A.
2. **Persistent Cross-Session Hardware Fingerprint:** Driver-versioned binary pipeline blobs persist across browsing sessions and leak host GPU driver patch levels if not salted and evicted on partition teardown.

### Clean-Room C++20 Architecture
1. **4-Tuple FPI Pipeline Cache Key (`0509` / `0504`):** Every Dawn `BlobCache` entry (`gpu/ipc/service/gpu_disk_cache.cc`, `dawn::native::BlobCache`) and Gecko wgpu pipeline cache entry (`dom/webgpu/ipc/WebGPUParent.cpp`) is keyed by a SipHash-2-4 / SHA-256 composite digest over:
   $$\text{CacheKey} = H\!\Big(\text{kWebGpuPipeline} \;\|\; \text{profile\_id} \;\|\; \text{PartitionKey} \;\|\; \text{ComputeProfileFingerprint}(\text{adapter}) \;\|\; \text{IRHash}\Big)$$
   where $\text{PartitionKey}$ is Chromium's `net::NetworkAnonymizationKey` `(top_level_site, frame_site, is_cross_site)` or Gecko's `OriginAttributes` `(firstPartyDomain, partitionKey, userContextId)`, and `ComputeProfileFingerprint()` is sourced from `prism::webgpu_wgsl`.
2. **Async Pipeline Timing Coarsening (`0510` / `0505`):** `GPUDevice::createRenderPipelineAsync()` and `createComputePipelineAsync()` pass promise settlement timestamps through `prism::timing::MonotonicTimingClamper` (`kTorRfpMinGranularityMs = 0.1 ms` floor with deterministic per-partition jitter bucket), preventing sub-millisecond differentiation between warm cache hits and cold shader compilation.
3. **Ephemeral Partition Eviction & Domain Salt (`0511`–`0512` / `0506`–`0507`):** Clearing site data for a top-level site purges all matching `(profile_id, PartitionKey)` pipeline blobs in both RAM and disk caches, while `kWebGpuPipeline` (`0x5745424750555043ULL`, additive to `prism::seed_domain`) guarantees zero key reuse with Canvas2D, WebGL, WebAudio, or ClientRects seeds.

---

## 5. `CompressionStream` Timing Side-Channel Coarsening

### Threat Model
The WHATWG Streams `CompressionStream` and `DecompressionStream` APIs (`gzip`, `deflate`, `deflate-raw`) execute native C/C++ zlib/miniz compression inside the renderer or worker thread and resolve ReadableStream/WritableStream promises as chunks complete:
- **CPU Microarchitecture & SIMD Fingerprinting:** Feeding deterministic high-entropy vs. repetitive buffers (`64 KiB–4 MiB`) and timing `writer.write()` / `reader.read()` deltas differentiates host CPU ISA paths (x86 AVX-512 vs. AVX2 vs. SSE4.2 vs. ARM64 NEON/CRC32), L1/L2 cache line sizes, and thermal frequency scaling—even when `navigator.hardwareConcurrency` and `performance.now()` are clamped.
- **Cross-Origin Entropy & Backpressure Leakage:** Fine-grained chunk flush intervals and `WritableStreamDefaultWriter.desiredSize` transitions expose compression ratio transitions and internal deflate block boundaries.

### Clean-Room C++20 Architecture
1. **Quantized Stream Flush & Promise Settlement (`0513`–`0514` / `0508`–`0509`):** Both Chromium (`DeflateTransformer` / `InflateTransformer` in `third_party/blink/renderer/modules/compression/`) and Gecko (`CompressionStream` / `DecompressionStream` in `dom/compression/`) gate chunk enqueueing and `flush()` completion callbacks through `prism::timing::AlignSubframeCommitTimestamp()` / `MonotonicTimingClamper` using a deterministic `1.0 ms`–`16.67 ms` profile-anchored cadence (`kTorRfpDefaultGranularityMs`) when operating under RFP.
2. **Canonical Framing & SIMD-Invariant Defaults (`0514` / `0509`):** Lock zlib compression level (`Z_DEFAULT_COMPRESSION = 6`), window bits (`15` for `deflate`, `31` for `gzip`, `-15` for `deflate-raw`), and `memLevel = 8` with zero OS-header byte leakage (`gzip` OS byte normalized to `0xFF` unknown / canonical profile byte instead of leaking host OS `0x03` Unix vs. `0x00`/`0x0B` Windows NTFS).
3. **Chunk-Boundary & Backpressure Coarsening (`0515` / `0510`):** Output buffers are coalesced to fixed `4096`-byte (`4 KiB`) release boundaries (except on final `flush()`), preventing byte-level observation of deflate Huffman/LZ77 block flushes via stream `pull()` timing or `desiredSize` oscillation.

---

## 6. WebRTC SCTP DataChannel Coherence

### Threat Model
Prior waves hardened WebRTC ICE policies, mDNS obfuscation, private LAN IP stripping, RTP codec capabilities, and `getStats()` IP sanitization (`0007`, `0019`, `0062`, `0101`, `0147`, `0176`, `0291`, `0334`, `0379`, `0424` in Chromium and Gecko counterparts). However, **WebRTC SCTP DataChannels** (`RTCDataChannel` over DTLS/SCTP, RFC 8831/8832) expose a distinct native fingerprint surface:
- **SDP `m=application` Divergence:** Chromium `dcsctp` and Gecko `usrsctp` emit distinct `a=max-message-size` values (`262144` vs. `1073741823`), `a=sctp-port` defaults, and `a=sctpmap` legacy attributes, which can contradict the claimed OS/browser profile.
- **SCTP `INIT` / `INIT-ACK` & Transport Ceilings:** Raw `a_rwnd` (advertised receiver window), outbound/inbound stream ceilings (`RTCSctpTransport.maxChannels`), and initial TSN generation leak underlying SCTP stack parameters and host socket buffer defaults.
- **`bufferedAmount` Timing & Proxy Bypass Risk:** Uncoarsened `RTCDataChannel.bufferedAmount` drain callbacks reveal host NIC/MTU pacing, and misconfigured ICE/DTLS paths could attempt direct UDP SCTP transport outside the profile's SOCKS5/HTTP proxy chain.

### Clean-Room C++20 Architecture
Extending `prism::webrtc_sdp` (`engine/src_overlay/prism/webrtc/prism_webrtc_sdp.{h,cc}`):
1. **Canonical SDP & `RTCSctpTransport` Anchoring (`0516`, `0519` / `0511`, `0514`):** Normalize `m=application` offers/answers to `UDP/DTLS/SCTP webrtc-datachannel`, `a=sctp-port:5000`, and profile-anchored `a=max-message-size:262144` (`256 KiB`), clamping `RTCSctpTransport.maxMessageSize` to `262144` and `RTCSctpTransport.maxChannels` to the coherent ceiling (`1024` channels) across both Chromium (`dcsctp`) and Gecko (`usrsctp`).
2. **SCTP `INIT` Parameter Normalization (`0518` / `0513`):** Clamp advertised receiver window (`a_rwnd = 262144` bytes), normalize negotiated inbound/outbound stream count (`1024`), and seed initial TSN / DCEP negotiation via CSPRNG per `RTCPeerConnection` without reusing profile-global state.
3. **`bufferedAmount` & `getStats()` Coarsening + Proxy Enforcement (`0517`, `0520` / `0512`, `0515`):** Quantize `bufferedamountlow` dispatch timing via `prism::timing::MonotonicTimingClamper`, bucketize `RTCDataChannelStats` (`bytesSent`, `bytesReceived`, `messagesSent`, `messagesReceived`) timestamps to RFP granularity, and enforce `disable_non_proxied_udp` / proxy-only transport binding before any DTLS/SCTP association transitions to `connecting`.

---

## 7. 22-Symbol C-ABI Design (`libprism_engine.so`)

`engine/ffi/libprism_engine.so` exposes a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). All functions are `noexcept`-guarded across the C boundary and return standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

### Complete 22-Symbol Export Table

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
| **21** | **`prism_screen_compute_letterbox_viewport(raw_w, raw_h, step_x, step_y, out_w, out_h)`** | **Wave 13 Additive** | **`prism_performance_timing` / `prism_screen_viewport` — computes quantized letterbox bounds for CSS Container Queries & WCO** |
| **22** | **`prism_webrtc_validate_sctp_profile(os_family, max_msg_bytes, max_channels)`** | **Wave 13 Additive** | **`prism_webrtc_sdp` — validates coherent WebRTC SCTP DataChannel `maxMessageSize` & `maxChannels` bounds** |

### Wave 13 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #21: Quantizes raw viewport dimensions onto the Tor-style letterbox grid
 * for CSS Container Queries, Window Controls Overlay, and daemon/FFI diagnostics.
 * Returns 1 on success, PRISM_ERR_INVALID_ARG (-1) if pointers are NULL or dims/steps <= 0. */
PRISM_CABI_EXPORT int32_t prism_screen_compute_letterbox_viewport(
    int32_t raw_width,
    int32_t raw_height,
    int32_t step_x,
    int32_t step_y,
    int32_t* out_width,
    int32_t* out_height);

/* Symbol #22: Validates WebRTC SCTP DataChannel transport ceilings against coherent
 * OS/engine bounds (canonical max_message_size <= 262144 bytes, max_channels in [1, 1024]).
 * Returns 1 if coherent, 0 if out of profile bounds, PRISM_ERR_INVALID_ARG (-1) on invalid input. */
PRISM_CABI_EXPORT int32_t prism_webrtc_validate_sctp_profile(
    const char* os_family,
    uint32_t max_message_size,
    uint16_t max_channels);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive:** Symbols `#1`–`#20` remain binary-compatible with zero signature or enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates on stack-local or `const` static tables with zero global mutable state.
- **Client Synchronization:** Adding `#21`–`#22` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart` and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`22` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 13 patch (`0506`–`0520` Chromium, `0501`–`0515` Gecko), overlay helper, and C-ABI symbol addition must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,035/1,035`** patches (`520` Chromium `0001`–`0520` + `515` Gecko `0001`–`0515`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/DRM/JS-injection patterns.
2. **Native C++20 & `22`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies `22` exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
