<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 14 Deep Research & Clean-Room Architecture (`1,065/1,065` Dual-Engine Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary DRM blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,065/1,065` Dual-Engine Clean-Room Patch Series** (`535` Chromium M159 `0001`–`0535` + `530` Gecko 159 `0001`–`0530`) and **`24`-Symbol Native C-ABI (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the verified Wave 13 `1,035/1,035` baseline (`v0.1.0-alpha.66`) by `+15` patches per engine (`+30` total) across four high-entropy native surfaces: (1) **HTTP/3 QPACK & TLS 1.3 Session Ticket FPI Isolation**, (2) **WebGPU `mapAsync` & WebGL Context-Loss Timing Coarsening**, (3) **BFCache / Prerender2 FPI Eviction**, and (4) **WebTransport MTU Clamping**, paired with the additive **`24`-symbol C-ABI** design for `libprism_engine.so`.

---

## 1. Milestone Baseline & Wave 14 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter/Kotlin/Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Verified Wave 13 Baseline (`v0.1.0-alpha.66`) | Wave 14 Target | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `520` patches (`0001`–`0520`) | **`535` patches (`0001`–`0535`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `515` patches (`0001`–`0515`) | **`530` patches (`0001`–`0530`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,035` clean-room patches | **`1,065` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (Wave 14 helper extensions) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `22` symbols (`prism_cabi.{h,cc}`) | **`24` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0535`) and Gecko (`0001`–`0530`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep.

---

## 2. Dual-Engine `1,065/1,065` Patch Series Blueprint (`0521`–`0535` Chromium / `0516`–`0530` Gecko)

Wave 14 introduces zero duplicate surfaces against the existing `1,035` patches, extending prior TLS session-ticket profile caches (`0267`/`0262`, `0327`/`0322`), QUIC 0-RTT & connection-migration guards (`0419`/`0414`, `0502`/`0497`), WebGPU pipeline cache isolation (`0506`/`0501`), speculation/prefetch isolation (`0372`/`0367`, `0447`/`0442`), and WebTransport ALPN/session partitioning (`0139`/`0134`, `0318`/`0313`, `0449`/`0444`).

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **HTTP/3 QPACK: Dynamic Table FPI** | `0521-net-http3-qpack-dynamic-table-fpi-partition.patch` | `0516-netwerk-http3-qpack-dynamic-table-fpi-partition.patch` | `net/quic/quic_chromium_client_session.cc` & `net/third_party/quiche/src/quiche/quic/core/qpack/qpack_encoder.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `storage`, `profile_loader` |
| **HTTP/3 QPACK: Capacity & Streams** | `0522-net-http3-qpack-table-capacity-streams-anchor.patch` | `0517-netwerk-http3-qpack-table-capacity-streams-anchor.patch` | `net/quic/quic_session_pool.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS 1.3: Ticket Double-Key FPI** | `0523-net-tls13-session-ticket-double-key-fpi-single-use.patch` | `0518-security-tls13-session-ticket-double-key-fpi-single-use.patch` | `net/ssl/ssl_client_session_cache.cc` & `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `storage`, `profile_loader` |
| **TLS 1.3: Ticket Age & Resumption** | `0524-net-tls13-obfuscated-ticket-age-timing-coarsen.patch` | `0519-security-tls13-obfuscated-ticket-age-timing-coarsen.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `timing`, `profile_loader` |
| **WebGPU: `mapAsync` DMA Timing** | `0525-blink-webgpu-buffer-mapasync-timing-coarsen.patch` | `0520-dom-webgpu-buffer-mapasync-timing-coarsen.patch` | `third_party/blink/renderer/modules/webgpu/gpu_buffer.cc` / `dom/webgpu/Buffer.cpp` | `webgpu`, `webgpu_wgsl`, `timing` |
| **WebGPU: `onSubmittedWorkDone`** | `0526-blink-webgpu-queue-submitted-work-done-coarsen.patch` | `0521-dom-webgpu-queue-submitted-work-done-coarsen.patch` | `third_party/blink/renderer/modules/webgpu/gpu_queue.cc` / `dom/webgpu/Queue.cpp` | `webgpu`, `timing`, `profile_loader` |
| **WebGL: Context-Loss Timing** | `0527-blink-webgl-context-lost-restored-timing-coarsen.patch` | `0522-dom-webgl-context-lost-restored-timing-coarsen.patch` | `third_party/blink/renderer/modules/webgl/webgl_rendering_context_base.cc` / `dom/canvas/ClientWebGLContext.cpp` | `webgl`, `timing`, `profile_loader` |
| **WebGL: Lose-Context Watchdog** | `0528-blink-webgl-lose-context-recovery-delay-normalize.patch` | `0523-dom-webgl-lose-context-recovery-delay-normalize.patch` | `third_party/blink/renderer/modules/webgl/webgl_lose_context.cc` / `dom/canvas/WebGLExtensionLoseContext.cpp` | `webgl`, `webgl2`, `timing` |
| **BFCache: Cross-Site FPI Evict** | `0529-content-bfcache-cross-site-fpi-partition-eviction.patch` | `0524-docshell-bfcache-cross-site-fpi-partition-eviction.patch` | `content/browser/renderer_host/back_forward_cache_impl.cc` / `docshell/shistory/nsSHistory.cpp` | `storage`, `profile_loader` |
| **BFCache: State-Mutation Purge** | `0530-content-bfcache-storage-credential-mutation-purge.patch` | `0525-dom-bfcache-storage-credential-mutation-purge.patch` | `content/browser/renderer_host/back_forward_cache_can_store_document_result.cc` / `dom/base/Document.cpp` | `storage`, `autofill_vault`, `profile_loader` |
| **Prerender2: FPI Activation Gate** | `0531-content-prerender2-fpi-partition-eviction-gate.patch` | `0526-docshell-prerender-speculation-fpi-eviction-gate.patch` | `content/browser/preloading/prerender/prerender_host_registry.cc` / `docshell/base/nsDocShell.cpp` | `storage`, `tls`, `profile_loader` |
| **BFCache/Prerender: Timing** | `0532-blink-bfcache-prerender-activation-timing-coarsen.patch` | `0527-dom-bfcache-prerender-activation-timing-coarsen.patch` | `third_party/blink/renderer/core/timing/performance_navigation_timing.cc` / `dom/performance/PerformanceNavigationTiming.cpp` | `timing`, `profile_loader` |
| **WebTransport: Datagram MTU** | `0533-blink-webtransport-max-datagram-size-mtu-clamp.patch` | `0528-dom-webtransport-max-datagram-size-mtu-clamp.patch` | `third_party/blink/renderer/modules/webtransport/datagram_duplex_stream.cc` / `dom/webtransport/WebTransportDatagramDuplexStream.cpp` | `tls`, `webrtc`, `profile_loader` |
| **WebTransport: DPLPMTUD Guard** | `0534-net-quic-webtransport-dplpmtud-probe-ceiling.patch` | `0529-netwerk-quic-webtransport-dplpmtud-probe-ceiling.patch` | `net/quic/quic_chromium_client_session.cc` & `net/third_party/quiche/src/quiche/quic/core/quic_mtu_discovery.cc` / `netwerk/protocol/http/WebTransportSessionProxy.cpp` | `tls`, `socks5_media_caps`, `profile_loader` |
| **WebTransport: Datagram Pacing** | `0535-blink-webtransport-datagram-age-pacing-coarsen.patch` | `0530-dom-webtransport-datagram-age-pacing-coarsen.patch` | `third_party/blink/renderer/modules/webtransport/web_transport.cc` / `dom/webtransport/WebTransport.cpp` | `timing`, `tls`, `profile_loader` |

---

## 3. HTTP/3 QPACK & TLS 1.3 Session Ticket FPI Isolation

### Threat Model
Waves 1–13 isolated per-profile TLS session caches (`0267`/`0262`, `0327`/`0322`), QUIC 0-RTT early data (`0419`/`0414`), and HTTP/3 Alt-Svc coalescing (`0448`/`0443`). Two subtle protocol-layer linkability vectors remain at the HTTP/3 + TLS 1.3 boundary:
1. **HTTP/3 QPACK Dynamic Table Side Channel (RFC 9204):** When a QUIC/HTTP/3 connection is coalesced or reused across third-party subresources without strict First-Party Isolation (FPI), the QPACK encoder/decoder dynamic table (`SETTINGS_QPACK_MAX_TABLE_CAPACITY`, `SETTINGS_QPACK_BLOCKED_STREAMS`) retains header entries inserted by an earlier top-level site. A server or passive traffic observer can measure compressed header frame sizes or dynamic-table eviction counts to detect whether a cross-site tracker previously populated an identical header (e.g., `cookie`, `etag`, or custom token), and raw QPACK settings (`max_table_capacity` / `blocked_streams`) distinguish engine builds.
2. **TLS 1.3 `NewSessionTicket` / PSK Linkability & `obfuscated_ticket_age` Drift (RFC 8446 §4.6.1):** If a TLS 1.3 session ticket issued while visiting top-level Site A is replayed when connecting to the same CDN/origin from top-level Site B (or reused multiple times within the same partition), the server correlates sessions via the opaque ticket identifier—bypassing cookie partitioning. Furthermore, sub-millisecond `obfuscated_ticket_age` deltas expose local monotonic clock skew across consecutive handshakes.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`), building directly on `ValidateTlsSessionPartitionKey()` and `ComputeFpiTlsPartitionHash()`:
1. **FPI-Keyed QPACK Dynamic Table Partitioning (`0521` / `0516`):** Every HTTP/3 session binds its QPACK encoder and decoder dynamic tables strictly to the composite FPI key:
   $$\text{QpackKey} = H\!\Big(\text{kHttp3Qpack} \;\|\; \text{profile\_id} \;\|\; \text{PartitionKey} \;\|\; \text{origin}\Big)$$
   where $\text{PartitionKey}$ is Chromium's `net::NetworkAnonymizationKey` `(top_level_site, frame_site, is_cross_site)` or Gecko's `OriginAttributes` `(firstPartyDomain, partitionKey, userContextId)`. Connection coalescing across mismatched `PartitionKey` values is denied, and clearing site data for a top-level site flushes all QPACK dynamic table entries and closes idle HTTP/3 sessions in that partition.
2. **Profile-Anchored QPACK Settings (`0522` / `0517`):** Clamp `SETTINGS_QPACK_MAX_TABLE_CAPACITY` to the coherent engine anchor (`65536` bytes for Chromium M159; `65536` bytes for Gecko 159 `neqo-http3` when dynamic table is active, or `0` in strict-RFP static-only mode) and `SETTINGS_QPACK_BLOCKED_STREAMS` to `100` (`0` in static-only mode), preventing non-standard host memory heuristics from altering wire `SETTINGS` frames.
3. **Double-Keyed Single-Use TLS 1.3 Tickets (`0523` / `0518`):** Key `SSLClientSessionCache` (Chromium) and NSS SSL session resumption (Gecko) by `(profile_id, top_level_site, server_host, port)`. Each stored `NewSessionTicket` is popped atomically on first resumption (strict single-use PSK semantics) and purged on partition eviction or proxy rotation.
4. **Ticket-Age Coarsening (`0524` / `0519`):** Quantize ticket issuance/resumption age deltas prior to computing `obfuscated_ticket_age = (age_ms + ticket_age_add) mod 2^32` onto `10 ms` buckets via `prism::timing::MonotonicTimingClamper`, preventing fine-grained host clock-drift correlation across handshakes without breaking RFC 8446 server freshness windows.

---

## 4. WebGPU `mapAsync` & WebGL Context-Loss Timing Coarsening

### Threat Model
Waves 1–13 locked WebGPU adapter/subgroup/WGSL limits (`0493`/`0488`), pipeline cache FPI (`0506`/`0501`), and WebGL shader precision/limits (`0035`/`0029`, `0466`/`0461`). However, two asynchronous GPU-synchronization timing oracles bypass static limit anchoring:
1. **WebGPU `GPUBuffer.mapAsync()` & `GPUQueue.onSubmittedWorkDone()` DMA Oracle:** Submitting a synthetic compute workload followed by `copyBufferToBuffer()` into a `MAP_READ` staging buffer and timing `mapAsync()` or `onSubmittedWorkDone()` settlement reveals host GPU interconnect topology (PCIe Gen3/Gen4/Gen5 discrete DMA round-trip vs. Apple Silicon / Intel / AMD unified memory zero-copy) and real shader execution throughput, contradicting the anchored `GpuAdapterInfo` / `GpuHardwareTier`.
2. **WebGL `webglcontextlost` / `webglcontextrestored` & `WEBGL_lose_context` Timing Oracle:** Calling `WEBGL_lose_context.loseContext()` / `restoreContext()` or provoking GPU command-buffer resets exposes host OS/driver TDR (Windows WDDM Timeout Detection and Recovery vs. Linux DRM/Mesa reset vs. macOS Metal context teardown) and context-recreation latency distributions, leaking both underlying OS graphics stack and GPU driver latency.

### Clean-Room C++20 Architecture
Extending `prism::webgpu_wgsl` (`engine/src_overlay/prism/webgpu_wgsl/prism_webgpu_wgsl_limits.{h,cc}`), `prism::webgl` (`engine/src_overlay/prism/webgl/prism_webgl_limits.{h,cc}`), and `prism::timing` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`):
1. **`GPUBuffer.mapAsync()` Completion Coarsening (`0525` / `0520`):** Gate `GPUBuffer::OnMapAsyncCallback()` (Chromium) and `webgpu::Buffer::MapAsync()` resolution (Gecko) through `prism::timing::AlignSubframeCommitTimestamp()` / `MonotonicTimingClamper` using a profile-anchored quantum (`kTorRfpMinGranularityMs = 0.1 ms` floor; `1.0 ms`–`4.0 ms` bucket for `MAP_READ` staging buffers larger than `64 KiB`). Deterministic per-partition jitter prevents sub-millisecond separation of UMA vs. discrete PCIe readback latency while keeping interactive frame budgets intact.
2. **`GPUQueue.onSubmittedWorkDone()` Quantization (`0526` / `0521`):** Coarsen `onSubmittedWorkDone()` promise settlement timestamps onto the same monotonic frame-aligned clock as `GPUQuerySet` timestamps (`0181`/`0176`, `0377`/`0372`), eliminating differential timing between GPU timestamp queries and CPU-side queue-completion callbacks.
3. **WebGL Context-Loss & Restoration Latency Normalization (`0527`–`0528` / `0522`–`0523`):** Quantize event dispatch for `webglcontextlost`, `webglcontextrestored`, and `WEBGL_lose_context.{loseContext,restoreContext}()` onto canonical `16.67 ms` (`kTorRfpDefaultGranularityMs`) frame boundaries, normalize synthetic `restoreContext()` completion delay to a bounded profile-anchored floor (`16.67 ms`–`33.33 ms`), and ensure `getContextAttributes()` and `getError()` return identical post-restoration state anchored to `prism::webgl::WebGlProfile`.

---

## 5. BFCache / Prerender2 FPI Eviction

### Threat Model
Modern navigation optimizations—**Back/Forward Cache (BFCache)** and **Prerender2 / Speculation Rules**—preserve live DOM trees, JS heap state, and speculative document contexts across navigations:
1. **Cross-Site BFCache State Persistence & Restoration Oracle:** If a document stored in BFCache survives a cross-site navigation or a change in FPI partition state (e.g., third-party storage/cookie clear, proxy/profile boundary switch, or credential logout in another tab), history-back restoration resurrects stale in-memory tokens (`window.name`, closures, WebSocket/BroadcastChannel listeners, or cached subresource references) and exposes a `< 5 ms` `pageshow` (`event.persisted === true`) timing delta that reveals cross-site browsing history.
2. **Prerender2 Cross-Partition Speculative Leakage:** Speculative prerendering triggered via `<script type="speculationrules">` (`"prerender"`) can pre-execute subresource fetches, populate HTTP/DNS/TLS caches, or retain an unactivated prerendered `Document` across a partition boundary; measuring `PerformanceNavigationTiming.activationStart` leaks whether a prior origin triggered prerendering.

### Clean-Room C++20 Architecture
Extending `prism::storage_quota` (`engine/src_overlay/prism/storage/prism_storage_quota.{h,cc}`) and `prism::timing`:
1. **Strict FPI BFCache Partition Keying & Cross-Site Eviction (`0529` / `0524`):** Bind every BFCache entry in `BackForwardCacheImpl` (Chromium) and `nsSHistory` (Gecko) to the immutable tuple `(profile_id, NetworkAnonymizationKey / OriginAttributes, proxy_generation_id)`. Any cross-site top-level navigation outside the same `firstPartyDomain`, or any `proxy_generation_id` increment from `daemon/prismd`, immediately evicts incompatible BFCache entries before navigation commit.
2. **Eager Purge on Storage, Cookie, or Credential Mutation (`0530` / `0525`):** Hook `BrowsingDataRemover` / `ClearSiteData` and `prism::autofill` credential-scope transitions so clearing cookies, IndexedDB, OPFS, or CacheStorage for a partition synchronously flushes all matching BFCache documents (preventing in-memory JS resurrection of cleared identifiers).
3. **Prerender2 / Speculation Rules FPI Gate (`0531` / `0526`):** Restrict `PrerenderHostRegistry` (Chromium) and speculative prefetch/prerender hosts (Gecko) strictly to same-site, same-`PartitionKey` navigations; cross-site prerender candidates are cancelled at parse/enqueue time with zero speculative network or TLS ticket side effects.
4. **Restoration & Activation Timing Coarsening (`0532` / `0527`):** Quantize `PerformanceNavigationTiming.activationStart` and `pageshow` `timeStamp` values through `prism::timing::MonotonicTimingClamper`, preventing microsecond-level BFCache/Prerender2 hit-vs-miss probing.

---

## 6. WebTransport MTU Clamping

### Threat Model
WebTransport over HTTP/3 (`WebTransport.datagrams`, RFC 9221 / W3C WebTransport) exposes `WebTransportDatagramDuplexStream.maxDatagramSize` directly to untrusted JavaScript and performs QUIC Datagram Packetization Layer Path MTU Discovery (DPLPMTUD, RFC 8899 / RFC 9000 §14):
1. **VPN, Proxy Tunnel & Host NIC Fingerprinting:** Standard Ethernet yields `~1252–1452` bytes, PPPoE yields `~1244–1444` bytes, WireGuard/OpenVPN/IPsec tunnels reduce path MTU to `1280`–`1380` bytes (or lower with nested SOCKS5/UDP encapsulation), and datacenter jumbo frames exceed `1500` bytes. Reading `transport.datagrams.maxDatagramSize` immediately leaks whether the user is behind a VPN/tunnel, residential PPPoE, cellular CGNAT, or datacenter NIC—directly undermining proxy anonymity.
2. **Datagram Queue & Pacing Side Channel:** Uncoarsened `incomingMaxAge`, `outgoingMaxAge`, and `writable` backpressure release timing expose host kernel UDP socket buffer sizing and NIC pacing cadence.

### Clean-Room C++20 Architecture
1. **Profile-Anchored `maxDatagramSize` Clamping (`0533` / `0528`):** Clamp `WebTransportDatagramDuplexStream::maxDatagramSize()` in both Chromium (`datagram_duplex_stream.cc`) and Gecko (`WebTransportDatagramDuplexStream.cpp`) to a deterministic, tunnel-invariant ceiling derived from `PrismRuntimeProfile`:

| Network / Profile Mode | Raw Host/Path MTU | Clamped `maxDatagramSize` | Rationale |
| :--- | :---: | :---: | :--- |
| **Strict RFP / Proxied Default** | Any (`>= 1200`) | **`1200` bytes** | RFC 9000 §14.1 mandatory IPv4/IPv6 minimum QUIC datagram floor; invariant across WireGuard, OpenVPN, PPPoE, cellular, and Ethernet |
| **Standard Real-Device Anchor** | `>= 1252` | **`1200` bytes** (max cap `1252`) | Prevents jumbo-frame, PPPoE (`1492`), or VPN (`1280`–`1420`) differentiation |
| **Sub-Floor Path Error** | `< 1200` | Reject / clamp to `0` (datagrams unavailable) | Complies with RFC 9000 §14.1; never leaks exact sub-1200 tunnel overhead |

2. **DPLPMTUD Probe Ceiling (`0534` / `0529`):** Cap QUIC `QuicMtuDiscovery` / `neqo-transport` maximum probe size to the profile-anchored MTU ceiling (`1200` bytes in proxied/RFP mode, never exceeding `1252` bytes) so active MTU probe packets never expose host path MTU to remote QUIC endpoints or cause asymmetric blackholing over SOCKS5 UDP relays.
3. **Datagram Age & Pacing Coarsening (`0535` / `0530`):** Quantize `incomingMaxAge`/`outgoingMaxAge` expiry checks and `datagrams.writable` backpressure callbacks onto `prism::timing::MonotonicTimingClamper` boundaries, normalizing `incomingHighWaterMark` and `outgoingHighWaterMark` defaults (`1`–`64` datagram buckets) across both engines.

---

## 7. 24-Symbol C-ABI Design (`libprism_engine.so`)

`engine/ffi/libprism_engine.so` exposes a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). All functions are `noexcept`-guarded across the C boundary and return standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

### Complete 24-Symbol Export Table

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
| 21 | `prism_screen_quantize_letterbox(raw_w, raw_h, out_w, out_h)` | Implemented | `prism_screen_viewport` — quantizes raw viewport dimensions onto Tor letterbox grid |
| 22 | `prism_webrtc_validate_sctp_profile(max_msg_size, max_channels)` | Implemented | `prism_webrtc_sdp` — validates coherent WebRTC SCTP `maxMessageSize` & `maxChannels` |
| **23** | **`prism_tls_validate_qpack_ticket_fpi(profile_id, top_level_site, qpack_max_table, qpack_blocked_streams)`** | **Wave 14 Additive** | **`prism_tls_ja4_profile` — validates HTTP/3 QPACK dynamic-table bounds & TLS 1.3 session-ticket FPI key** |
| **24** | **`prism_webtransport_clamp_datagram_mtu(raw_path_mtu, out_max_datagram_size)`** | **Wave 14 Additive** | **`prism_tls_ja4_profile` / `prism_webrtc_sdp` — clamps WebTransport `maxDatagramSize` to tunnel-invariant ceiling (`1200`–`1252` B)** |

### Wave 14 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #23: Validates HTTP/3 QPACK dynamic table bounds (max_table_capacity <= 65536,
 * blocked_streams <= 100) and TLS 1.3 session ticket FPI partition key coherence.
 * Returns 1 if coherent, 0 if out of policy bounds, PRISM_ERR_INVALID_ARG (-1) on NULL/empty input. */
PRISM_CABI_EXPORT int32_t prism_tls_validate_qpack_ticket_fpi(
    const char* profile_id,
    const char* top_level_site,
    uint32_t qpack_max_table_capacity,
    uint32_t qpack_blocked_streams);

/* Symbol #24: Clamps raw QUIC/WebTransport path MTU to the coherent, tunnel-invariant
 * maxDatagramSize ceiling (1200 bytes RFC 9000 floor under proxied/RFP mode; 0 if raw_path_mtu < 1200).
 * Returns 1 on success, PRISM_ERR_INVALID_ARG (-1) if out_max_datagram_size is NULL or raw_path_mtu == 0. */
PRISM_CABI_EXPORT int32_t prism_webtransport_clamp_datagram_mtu(
    uint32_t raw_path_mtu,
    uint32_t* out_max_datagram_size);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive:** Symbols `#1`–`#22` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#23`–`#24` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart` and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`24` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 14 patch (`0521`–`0535` Chromium, `0516`–`0530` Gecko), overlay helper, and C-ABI symbol addition must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,065/1,065`** patches (`535` Chromium `0001`–`0535` + `530` Gecko `0001`–`0530`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/DRM/JS-injection patterns.
2. **Native C++20 & `24`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies `24` exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
