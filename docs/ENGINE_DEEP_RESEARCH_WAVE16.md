<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 16 Deep Research & Clean-Room Architecture (`1,125/1,125` Dual-Engine Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary DRM blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,125/1,125` Dual-Engine Clean-Room Patch Series** (`565` Chromium M159 `0001`–`0565` + `560` Gecko 159 `0001`–`0560`) and **`28`-Symbol Native C-ABI (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the verified Wave 15 `1,095/1,095` baseline (`v0.1.0-alpha.68`) by `+15` patches per engine (`+30` total) across five high-entropy native surfaces: (1) **HTTP/2 `WINDOW_UPDATE` & TLS ALPN Ordering Coherence**, (2) **WebGL2 Instanced Draw Determinism**, (3) **Pointer Lock DPI Coarsening**, (4) **VisualViewport Letterbox Clamping**, and (5) **CacheStorage / IndexedDB FPI Isolation**, paired with the additive **`28`-symbol C-ABI** design for `libprism_engine.so`.

---

## 1. Milestone Baseline & Wave 16 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Verified Wave 15 Baseline (`v0.1.0-alpha.68`) | Wave 16 Target | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `550` patches (`0001`–`0550`) | **`565` patches (`0001`–`0565`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `545` patches (`0001`–`0545`) | **`560` patches (`0001`–`0560`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,095` clean-room patches | **`1,125` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (Wave 16 helper extensions) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `26` symbols (`prism_cabi.{h,cc}`) | **`28` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0565`) and Gecko (`0001`–`0560`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep.

---

## 2. Dual-Engine `1,125/1,125` Patch Series Blueprint (`0551`–`0565` Chromium / `0546`–`0560` Gecko)

Wave 16 introduces zero duplicate surfaces against the verified `1,095` patches, closing remaining wire, GPU, input, viewport, and storage-side-channel gaps beyond prior HTTP/2 & ALPN (`0029`/`0023`, `0068` Gecko, `0261`/`0256`, `0263`/`0258`, `0373`/`0368`, `0512`/`0507`), WebGL2 instanced arrays (`0052`/`0048`, `0111`/`0106`, `0536`/`0531`), pointer coarsening (`0338`/`0333`), Tor letterboxing (`0074`/`0067`, `0485`/`0480`, `0495`/`0490`, `0500`/`0495`, `0508`/`0503`, `0520`/`0515`, `0534`/`0529`, `0535`/`0530`, `0550`/`0545`), and CacheStorage/IndexedDB isolation (`0095`/`0089`, `0175`/`0170`, `0185`/`0180`, `0186`/`0181`, `0281`/`0276`, `0282`/`0277`, `0337`/`0332`, `0401`/`0396`, `0544`/`0539`).

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **HTTP/2: `WINDOW_UPDATE` Cadence** | `0551-net-http2-window-update-increment-coherence.patch` | `0546-netwerk-http2-window-update-increment-coherence.patch` | `net/spdy/spdy_session.cc` / `netwerk/protocol/http/Http2Session.cpp` | `tls`, `profile_loader` |
| **TLS ALPN: Ordering & JA4 Parity** | `0552-net-tls-alpn-ordering-ja4-coherence.patch` | `0547-security-nss-tls-alpn-ordering-ja4-coherence.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **HTTP/2 + ALPN: Initial Flight** | `0553-net-http2-initial-flight-alpn-downgrade-parity.patch` | `0548-netwerk-http2-initial-flight-alpn-downgrade-parity.patch` | `net/http/http_network_transaction.cc` / `netwerk/protocol/http/nsHttpConnection.cpp` | `tls`, `socks5_media_caps`, `profile_loader` |
| **WebGL2: Instanced Draw Raster** | `0554-blink-webgl2-instanced-draw-raster-determinism.patch` | `0549-dom-webgl2-instanced-draw-raster-determinism.patch` | `third_party/blink/renderer/modules/webgl/webgl2_rendering_context_base.cc` / `dom/canvas/WebGLContextDraw.cpp` | `webgl2`, `webgl`, `canvas` |
| **WebGL2: Multi-Draw Instanced** | `0555-blink-webgl2-multi-draw-instanced-readback-parity.patch` | `0550-dom-webgl2-multi-draw-instanced-readback-parity.patch` | `third_party/blink/renderer/modules/webgl/webgl_multi_draw.cc` / `dom/canvas/WebGLExtensionMultiDraw.cpp` | `webgl2`, `webgl`, `profile_loader` |
| **WebGL2: Instanced Timer Query** | `0556-blink-webgl2-instanced-timer-query-coarsen.patch` | `0551-dom-webgl2-instanced-timer-query-coarsen.patch` | `third_party/blink/renderer/modules/webgl/ext_disjoint_timer_query_webgl2.cc` / `dom/canvas/WebGLQuery.cpp` | `webgl2`, `timing`, `profile_loader` |
| **Pointer Lock: Delta DPI Clamp** | `0557-blink-pointer-lock-movement-dpi-coarsen.patch` | `0552-dom-pointer-lock-movement-dpi-coarsen.patch` | `third_party/blink/renderer/core/input/pointer_event_manager.cc` / `dom/events/MouseEvent.cpp` | `cursor_biometrics`, `screen`, `profile_loader` |
| **Pointer Lock: Unadjusted Gate** | `0558-blink-pointer-lock-unadjusted-movement-os-gate.patch` | `0553-dom-pointer-lock-unadjusted-movement-os-gate.patch` | `third_party/blink/renderer/core/page/pointer_lock_controller.cc` / `dom/base/PointerLockManager.cpp` | `cursor_biometrics`, `sensors`, `profile_loader` |
| **Pointer Lock: Coalesced Cadence** | `0559-blink-pointer-lock-coalesced-events-timing-coarsen.patch` | `0554-dom-pointer-lock-coalesced-events-timing-coarsen.patch` | `third_party/blink/renderer/core/events/pointer_event.cc` / `dom/events/PointerEvent.cpp` | `cursor_biometrics`, `timing`, `profile_loader` |
| **VisualViewport: Letterbox Grid** | `0560-blink-visual-viewport-letterbox-geometry-clamp.patch` | `0555-dom-visual-viewport-letterbox-geometry-clamp.patch` | `third_party/blink/renderer/core/frame/dom_visual_viewport.cc` / `dom/base/VisualViewport.cpp` | `screen`, `rects`, `timing` |
| **VisualViewport: Scale & DPR** | `0561-blink-visual-viewport-scale-dpr-coherence-clamp.patch` | `0556-layout-visual-viewport-scale-dpr-coherence-clamp.patch` | `third_party/blink/renderer/core/frame/visual_viewport.cc` / `layout/base/MobileViewportManager.cpp` | `screen`, `profile_loader` |
| **VisualViewport: Resize Timing** | `0562-blink-visual-viewport-resize-scroll-timing-coarsen.patch` | `0557-dom-visual-viewport-resize-scroll-timing-coarsen.patch` | `third_party/blink/renderer/core/frame/dom_visual_viewport.cc` / `dom/base/VisualViewport.cpp` | `screen`, `timing`, `profile_loader` |
| **CacheStorage: Triple-Key FPI** | `0563-content-cache-storage-fpi-opaque-size-padding.patch` | `0558-dom-cache-storage-fpi-opaque-size-padding.patch` | `content/browser/cache_storage/cache_storage_manager.cc` / `dom/cache/Manager.cpp` | `storage`, `profile_loader` |
| **IndexedDB: FPI Lock & Backing** | `0564-content-indexeddb-fpi-backing-version-lock-isolation.patch` | `0559-dom-indexeddb-fpi-backing-version-lock-isolation.patch` | `content/browser/indexed_db/indexed_db_context_impl.cc` / `dom/indexedDB/ActorsParent.cpp` | `storage`, `profile_loader` |
| **Storage Quota: FPI Details Cap** | `0565-storage-cache-indexeddb-fpi-quota-timing-coarsen.patch` | `0560-dom-quota-cache-indexeddb-fpi-timing-coarsen.patch` | `storage/browser/quota/quota_manager_impl.cc` / `dom/quota/ActorsParent.cpp` | `storage`, `timing`, `profile_loader` |

---

## 3. HTTP/2 `WINDOW_UPDATE` & TLS ALPN Ordering Coherence

### Threat Model
Prior waves aligned HTTP/2 `SETTINGS` ordering (`0029`/`0023`, `0261`/`0256`), TLS ALPN protocol allowlists (`0263`/`0258`), and HTTP/2 connection coalescing (`0373`/`0368`). Edge bot-management proxies (Akamai HTTP/2 fingerprinting, Cloudflare JA4+H2 correlation) still flag two subtle transport-layer mismatches:
1. **Connection-Level & Stream-Level `WINDOW_UPDATE` Drift (RFC 9113 §6.9):** The Akamai HTTP/2 fingerprint tuple `S|WU|P|PS` encodes the initial connection-level `WINDOW_UPDATE` increment (`WU`) immediately following the client's `SETTINGS` frame. Chromium M159 emits `15,663,105` bytes (`15 MiB` window minus the RFC 9113 `65,535`-byte default, already modeled in `prism::tls::kChromiumH2ConnectionWindowUpdate`), whereas Gecko 159 emits `12,517,377` bytes (`12 MiB` window minus `65,535`). Mid-stream `WINDOW_UPDATE` replenishment thresholds and proxy-buffered socket reads can also cause early or fragmented `WINDOW_UPDATE` frames that diverge from genuine desktop captures.
2. **TLS ALPN Ordering & `JA4_a` Cross-Layer Mismatch (RFC 7301):** `JA4_a` encodes the first advertised ALPN token (e.g., `h2` → `h2`, `http/1.1` → `h1`). If a SOCKS5/HTTP proxy downgrade, Alt-Svc retry, or TLS resumption path reorders `alpn_protocols` (e.g., placing `http/1.1` before `h2` or leaking `h3` on a TCP ClientHello), `JA4_a` contradicts the subsequent HTTP/2 `SETTINGS` and `User-Agent` profile.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`), building directly on `Http2SettingsProfile`, `TlsClientHelloProfile`, `ComputeAkamaiH2Fingerprint()`, `ComputeJa4Detailed()`, `VerifyTlsHttp2Parity()`, and `IsAlpsProtocolAllowed()`:
1. **Canonical `WINDOW_UPDATE` Cadence (`0551` / `0546`):** Enforce engine-authentic initial connection `WINDOW_UPDATE` increments (`kChromiumH2ConnectionWindowUpdate = 15663105` on Chromium M159; `kGeckoH2ConnectionWindowUpdate = 12517377` on Gecko 159) and coalesce subsequent stream/connection `WINDOW_UPDATE` frames strictly at `>= 50%` window consumption, preventing proxy-induced micro-update fragmentation.
2. **Strict TLS ALPN Protocol Ordering (`0552` / `0547`):** Validate `TlsClientHelloProfile::alpn_protocols` prior to BoringSSL `SSL_set_alpn_protos()` / NSS `SSL_SetNextProtoNego()` serialization so TCP TLS ClientHellos strictly emit `["h2", "http/1.1"]` (never `["http/1.1", "h2"]` and never advertising `h3` over TCP) and match `VerifyTlsHttp2Parity()`.
3. **Initial-Flight & Downgrade Parity (`0553` / `0548`):** Guarantee that the first TCP flight after TLS `Finished` emits `MAGIC → SETTINGS → WINDOW_UPDATE` in atomic wire order, and that any ALPS (`0x44cd` / `0x4469`) extension payload is emitted only when `h2` is first in the ALPN list (`IsAlpsProtocolAllowed("h2")`).

| Transport Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **TLS TCP ALPN Order** | `["h2", "http/1.1"]` | `["h2", "http/1.1"]` | Rejects inverted or `h3`-on-TCP lists |
| **Initial `WINDOW_UPDATE` (`WU`)** | `15,663,105` (`15 MiB - 65,535`) | `12,517,377` (`12 MiB - 65,535`) | Verified by `ComputeAkamaiH2Fingerprint()` |
| **`SETTINGS_INITIAL_WINDOW_SIZE`** | `6,291,456` (`6 MiB`) | `131,072` (`128 KiB`) | Locked to `Http2SettingsProfile` |
| **Pseudo-Header Order (`PS`)** | `m,a,s,p` | `m,p,a,s` | Enforced in `VerifyTlsHttp2Parity()` |

---

## 4. WebGL2 Instanced Draw Determinism & Pointer Lock DPI Coarsening

### Threat Model
1. **WebGL2 Instanced Draw & Multi-Draw GPU Fingerprinting:** Prior patches covered baseline `drawArraysInstanced` readback (`0052`/`0048`), divisor limits (`0111`/`0106`), and transform-feedback timing (`0536`/`0531`). Fingerprinters increasingly use **large-batch instanced rendering** (`drawArraysInstanced`, `drawElementsInstanced`, and `WEBGL_multi_draw` `multiDrawArraysInstancedWEBGL`) with per-instance `vertexAttribDivisor` transforms and `gl_InstanceID`-indexed fragment math to amplify subpixel rasterizer differences (Direct3D11/ANGLE vs. Metal vs. Vulkan RADV vs. Adreno) and measure per-instance GPU dispatch latency via `EXT_disjoint_timer_query_webgl2`.
2. **Pointer Lock High-CPI Mouse & Trackpad DPI Fingerprinting (W3C Pointer Lock 2.0):** When a page acquires Pointer Lock (`element.requestPointerLock({ unadjustedMovement: true })`), `MouseEvent.movementX` and `movementY` bypass OS cursor acceleration and report raw hardware HID counts. Polling `movementX`/`movementY` histograms and `getCoalescedEvents()` inter-event deltas exposes physical mouse CPI (`400` / `800` / `1600` / `3200` / `20000` DPI), USB HID polling rate (`125 Hz` vs. `1000 Hz` vs. `8000 Hz`), and laptop trackpad vs. discrete gaming mouse hardware—bypassing Wave 1–15 screen/DPR and cursor-biometrics protections.

### Clean-Room C++20 Architecture
Extending `prism::webgl2` (`engine/src_overlay/prism/webgl2/prism_webgl2_shader_precision.{h,cc}`), `prism::cursor_biometrics` (`engine/src_overlay/prism/cursor_biometrics/prism_cursor_biometrics.{h,cc}`), and `prism::timing`:
1. **Instanced Draw Raster & Readback Determinism (`0554`–`0555` / `0549`–`0550`):** Tag every framebuffer touched by `drawArraysInstanced`, `drawElementsInstanced`, or `WEBGL_multi_draw` instanced draws as profile-seeded so subsequent `readPixels` / `toDataURL` / `transferToImageBitmap` readbacks apply deterministic per-`(profile_seed, origin)` bounded LSB perturbation (consistent with `prism::canvas::CanvasFarbler` and `WebGL2ShaderPrecision::GetCapabilityLimits()`), while clamping `WEBGL_multi_draw` extension exposure strictly to the active `GpuProfile` allowlist.
2. **Instanced Timer-Query Quantization (`0556` / `0551`):** Route `EXT_disjoint_timer_query_webgl2` `QUERY_RESULT` nanoseconds through `prism::webgl2::VerifyTransformFeedbackTimingCoherence()` (`kTransformFeedbackRfpGranularityMs = 16.67 ms` step), preventing GPU core-count and instanced-dispatch throughput profiling.
3. **Pointer Lock DPI Quantization & `unadjustedMovement` Gate (`0557`–`0558` / `0552`–`0553`):** Quantize locked `movementX` / `movementY` deltas onto canonical integer CSS-pixel buckets scaled by the profile's `device_pixel_ratio` (clamping fractional/sub-pixel accumulator leakage and capping single-event step magnitude to authentic desktop mouse bounds). When `unadjustedMovement: true` is requested, honor the active `PlatformClass` capability table (`kWindows` / `kMacOS` / `kLinux`) without exposing raw unaccelerated HID counts—folding residual sub-step fractions into a session-local accumulator quantized to `1.0` CSS px.
4. **Coalesced Pointer-Lock Event Cadence (`0559` / `0554`):** Clamp `getCoalescedEvents()` / `getPredictedEvents()` inside Pointer Lock to a canonical `120 Hz` (`8.33 ms`, matching `TrajectoryConfig::sample_rate_hz = 120.0`) or `60 Hz` RFP cadence via `prism::timing::QuantizeRafTimestampMs()`, masking `1000 Hz` / `8000 Hz` gaming-mouse polling signatures.

---

## 5. VisualViewport Letterbox Clamping

### Threat Model
Waves 11–15 enforced Tor `200×100` letterboxing across `window.outerWidth/Height` (`0485`/`0480`), `IntersectionObserver` (`0495`/`0490`), Document PiP (`0500`/`0495`), CSS Container Queries (`0508`/`0503`), Window Controls Overlay (`0520`/`0515`), EditContext (`0534`/`0529`), VirtualKeyboard (`0535`/`0530`), CSS Anchor Positioning (`0539`/`0534`), and Fullscreen API (`0550`/`0545`). However, **`window.visualViewport`** (W3C Visual Viewport API) remains an independent geometry side channel:
1. **Unclamped `visualViewport.width` / `height` & Scrollbar Gutter Leakage:** When the user resizes a desktop window or triggers a pinch-zoom / browser find-bar / OS overlay scrollbar, `visualViewport.width` and `visualViewport.height` can report the raw unletterboxed layout viewport minus exact OS scrollbar width (`15 px` macOS classic, `17 px` Windows Win32, `0 px` overlay), leaking both the unquantized window dimensions and host OS toolkit.
2. **Fractional `visualViewport.scale` & DPR Correlation:** Comparing `visualViewport.scale` against `window.devicePixelRatio` and `visualViewport.offsetLeft`/`offsetTop` during zoom or virtual-keyboard shifts reveals fractional host display scaling (`1.25x`, `1.5x`, `1.75x` Windows HiDPI) even when `screen.width/height` is anchored.
3. **`visualViewport` Event Timing Side Channel:** High-resolution timestamps on `visualViewport.onresize` and `onscroll` leak compositor commit frequency (`60 Hz` vs. `120 Hz` ProMotion vs. `144 Hz` / `240 Hz` gaming panels).

### Clean-Room C++20 Architecture
Extending `prism::screen` (`engine/src_overlay/prism/screen/prism_screen_viewport.{h,cc}`) and `prism::timing` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`):
1. **Tor `200×100` Letterbox Clamping (`0560` / `0555`):** Route `DOMVisualViewport::width()` and `height()` (Chromium) and `VisualViewport::Width()` / `Height()` (Gecko) through `prism::screen::QuantizeLetterboxViewport(raw_w, raw_h, &lb_w, &lb_h)` (and `prism::timing::ComputeLetterboxedViewport()`), ensuring exact parity with `window.innerWidth/Height` and `ScreenViewportMetrics::visual_viewport_width/height` while zeroing OS-specific scrollbar-gutter deltas.
2. **Scale & DPR Coherence Clamp (`0561` / `0556`):** Clamp `visualViewport.scale` to canonical zoom buckets validated by `prism::screen::VerifyViewportScaleCoherence(lb_w, lb_h, dpr)` (default `1.0` at rest on desktop presets), and snap `offsetLeft`, `offsetTop`, `pageLeft`, and `pageTop` to integer CSS pixels bounded within `[0, max_scroll]`.
3. **Compositor Event Timing Coarsening (`0562` / `0557`):** Align `visualViewport` `resize`, `scroll`, and `scrollend` event timestamps onto canonical `60 Hz` (`kTorRfpDefaultGranularityMs = 16.67 ms`) boundaries via `prism::timing::AlignSubframeCommitTimestamp()`, masking `120 Hz` / `144 Hz` / `240 Hz` host refresh rates.

---

## 6. CacheStorage & IndexedDB FPI Isolation

### Threat Model
Waves 1–15 isolated baseline origin storage (`0026`/`0020`), per-profile directories (`0095`/`0089`), storage buckets (`0465`/`0460`, `0544`/`0539`), and BroadcastChannel FPI (`0545`/`0540`). Three cross-site tracking and XS-Leak primitives remain in **CacheStorage** and **IndexedDB**:
1. **Third-Party Opaque Response Size & Quota Oracle in `CacheStorage`:** If a third-party iframe on Top-Level Site A caches a cross-origin opaque response (`Response.type == "opaque"`) via `caches.open()`, and Top-Level Site B embeds the same third-party origin, any shared cache key or unpadded quota delta in `navigator.storage.estimate().usageDetails.caches` enables both cross-site correlation and cross-origin resource-size inference (XS-Leak).
2. **IndexedDB `versionchange` & Transaction-Lock Cross-Site Oracle:** Even when directories are profile-scoped, an unpartitioned `indexedDB.open(name, version)` or `indexedDB.databases()` registry allows an embedded origin on Site A to hold a readwrite transaction lock or trigger `onblocked`/`onversionchange` observable from Site B—creating a covert cross-site signaling channel independent of cookies.
3. **Storage Quota & Commit-Latency Side Channels:** Precise `usageDetails.indexedDB` / `usageDetails.caches` byte counts and microsecond `IDBTransaction.oncomplete` / `Cache.put()` timings leak disk-backed vs. memory-backed state, host SSD speed, and cross-site cache occupancy.

### Clean-Room C++20 Architecture
Extending `prism::storage_quota` (`engine/src_overlay/prism/storage/prism_storage_quota.{h,cc}`), building directly on `ComputePartitionedStorageKeyHash()`, `ClampReportedStorageQuotaBytes()`, `StorageUsageDetails`, and `VerifyBroadcastChannelFpiScope()`:
1. **Triple-Key FPI Partitioning (`0563`–`0564` / `0558`–`0559`):** Bind every `CacheStorage` namespace and `IndexedDB` factory/backing store strictly to the triple-key FPI hash:
   $$\text{StorageFpiKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$
   ensuring that `caches.open()`, `caches.keys()`, `indexedDB.open()`, `indexedDB.databases()`, and `IDBDatabase` `versionchange`/lock queues are 100% disjoint whenever either `profile_id` or `top_level_site` differs.
2. **Opaque Response Deterministic Padding (`0563` / `0558`):** Pad reported `CacheStorage` usage for opaque cross-origin responses using a deterministic per-`(profile_seed, top_level_site, url)` bucket (minimum `7 MiB` opaque padding floor matching Chromium/Gecko anti-XS-Leak bounds, never leaking exact transfer byte length).
3. **Per-Partition Quota & Timing Coarsening (`0565` / `0560`):** Restrict `navigator.storage.estimate()` `usage` and `usageDetails` (`indexedDB`, `caches`) strictly to the active FPI partition, quantize reported quota via `SynthesizeStorageEstimate()` / `ClampReportedStorageQuotaBytes()`, and coarsen `Cache.match()` / `IDBRequest.onsuccess` completion timestamps via `prism::timing::MonotonicTimingClamper` (`kTorRfpMinGranularityMs = 0.1 ms` floor).

---

## 7. `28`-Symbol C-ABI Design (`libprism_engine.so`)

`engine/ffi/libprism_engine.so` exposes a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). All `26` existing exports are empirically verified via `nm -D --defined-only engine/ffi/libprism_engine.so`. Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

### Complete `28`-Symbol Export Table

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
| **27** | **`prism_tls_verify_h2_window_alpn(conn_window_update, alpn_first, alpn_second)`** | **Wave 16 Additive** | **`prism_tls_ja4_profile` — validates authentic HTTP/2 connection `WINDOW_UPDATE` increment (`15663105` / `12517377`) & canonical TLS TCP ALPN ordering (`"h2"` before `"http/1.1"`)** |
| **28** | **`prism_input_coarsen_pointer_lock_delta(raw_dx, raw_dy, dpr, out_dx, out_dy)`** | **Wave 16 Additive** | **`prism_cursor_biometrics` & `prism_screen_viewport` — quantizes raw Pointer Lock `movementX`/`movementY` deltas onto DPI-normalized integer CSS-pixel steps** |

### Wave 16 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #27: Validates HTTP/2 connection-level WINDOW_UPDATE increment against authentic
 * engine anchors (15663105 for Chromium M159; 12517377 for Gecko 159) and verifies canonical
 * TLS TCP ALPN ordering (alpn_first == "h2", alpn_second == "http/1.1" or NULL).
 * Returns 1 if coherent, 0 if mismatched/non-canonical,
 * PRISM_ERR_INVALID_ARG (-1) if alpn_first is NULL/empty or conn_window_update == 0. */
PRISM_CABI_EXPORT int32_t prism_tls_verify_h2_window_alpn(
    uint32_t conn_window_update,
    const char* alpn_first,
    const char* alpn_second);

/* Symbol #28: Quantizes raw Pointer Lock movementX/movementY hardware deltas onto canonical
 * DPI-normalized integer CSS-pixel steps (clamping high-CPI subpixel/spike leakage) and writes
 * the coarsened deltas into *out_dx and *out_dy.
 * Returns PRISM_OK (0) on success,
 * PRISM_ERR_INVALID_ARG (-1) if out_dx/out_dy is NULL, dpr <= 0.0, or any input is NaN/Inf. */
PRISM_CABI_EXPORT int32_t prism_input_coarsen_pointer_lock_delta(
    double raw_dx,
    double raw_dy,
    double dpr,
    int32_t* out_dx,
    int32_t* out_dy);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive:** Symbols `#1`–`#26` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#27`–`#28` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`28` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 16 patch (`0551`–`0565` Chromium, `0546`–`0560` Gecko), overlay helper, and C-ABI symbol addition must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,125/1,125`** patches (`565` Chromium `0001`–`0565` + `560` Gecko `0001`–`0560`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/DRM/JS-injection patterns.
2. **Native C++20 & `28`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies `28` exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/NaN C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
