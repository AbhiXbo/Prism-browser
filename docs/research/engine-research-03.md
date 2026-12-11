<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
<!-- Copyright (c) 2026 Prism Browser Contributors. -->

# Prism Browser — Team 1 Engine Wave 3 Deep Research & Clean-Room Architectural Mapping

> **License:** `MIT OR Apache-2.0` (100% Clean-Room Native C++20 Technical Reference)
> **Scope:** Team 1 Wave 3 architectural mapping from Tor Browser (SSL client-cert, CORS preflight, `BroadcastChannel`, `SharedWorker`, HTTP auth, and WebLocks First-Party Isolation partitioning; `hardwareConcurrency`, `deviceMemory`, `ResourceTiming`, and `Geolocation` coarsening) and Wayfern-inspired native patterns (`measureText` subpixel coherence, WebGL extension anchoring, `AudioContext` `baseLatency` bucketing, and bundled-only `FontFaceSet.check`) to Prism Browser's **35 C++20 overlay modules** (`engine/src_overlay/prism/`, compiled into `engine/ffi/libprism_engine.so`) and **`735`-patch dual-engine series** (`370` Chromium M159 + `365` Gecko 159; expanding the verified Wave 2 `705`-patch baseline of `355` Chromium M159 + `350` Gecko 159 by `+15` per engine).
> **Invariants:** Zero JavaScript fingerprint injection, zero proprietary DRM, zero copyleft code, zero stock-browser faking. All invariants are enforced natively in C++20 via `--prism-profile=<path/to/prism_profile.json>` and anchored to verified real-device captures (`corpus/anchors/`, `44` physical device anchor profiles).

---

## 1. Upstream & Pattern-to-Prism Wave 3 Architectural Mapping

| Source / Pattern | Core Mechanism | Prism C++20 Overlay Modules (`engine/src_overlay/prism/`) | Chromium M159 Patches | Gecko 159 Patches |
| :--- | :--- | :--- | :--- | :--- |
| **Tor Browser — SSL Client-Cert & HTTP Auth FPI** | Composite `(profile_id, top_level_site, proxy_chain_id)` keying for TLS client-certificate selection caches (`SSLClientAuthCache`) and HTTP Basic/Digest/NTLM/Negotiate auth caches (`HttpAuthCache`) | `profile_loader`, `tls`, `socks5_media_caps`, `storage` | `0005`, `0197`, `0274`, `0356`, `0360` (Wave 3) | `0005`, `0192`, `0269`, `0351`, `0355` (Wave 3) |
| **Tor Browser — CORS Preflight FPI** | First-party-site and `profile_id` partitioning of CORS `PreflightCache` entries so cross-site preflight cache hits cannot leak prior navigation history | `profile_loader`, `tls`, `storage` | `0342`, `0357` (Wave 3) | `0337`, `0352` (Wave 3) |
| **Tor Browser — BroadcastChannel, SharedWorker & WebLocks FPI** | Strict `(profile_id, top_level_site, origin)` storage-key scoping across `BroadcastChannel` message buses, `SharedWorker` instance registries, and `navigator.locks` lock managers | `profile_loader`, `storage` | `0143`, `0170`, `0187`–`0188`, `0196`, `0278`–`0280`, `0358`–`0359`, `0361` (Wave 3) | `0138`, `0165`, `0182`–`0183`, `0191`, `0273`–`0275`, `0353`–`0354`, `0356` (Wave 3) |
| **Tor Browser — `hardwareConcurrency` & `deviceMemory` Coarsening** | Cross-realm (`Window`, `DedicatedWorker`, `SharedWorker`, `ServiceWorker`) core-tier bucketing and `DeviceMemoryTierGb` / `ComputeCoherentHeapSizeLimit()` coherence across JS APIs and Client Hints | `timing`, `ua`, `storage`, `wasm_simd` | `0078`, `0141`, `0161`, `0222`, `0232`, `0362`–`0363` (Wave 3) | `0072`, `0136`, `0156`, `0357`–`0358` (Wave 3) |
| **Tor Browser — `ResourceTiming` & `Geolocation` Coarsening** | `MonotonicTimingClamper` timestamp clamping + body-size quantization for `PerformanceResourceTiming`; proxy-exit-anchored `GeolocationSynthesizer` coordinate/accuracy/drift coarsening | `timing`, `geolocation`, `socks5_media_caps` | `0018`, `0302`, `0336`, `0364`–`0365` (Wave 3) | `0014`, `0139`, `0200`, `0227`, `0297`, `0331`, `0359`–`0360` (Wave 3) |
| **Wayfern-Inspired — `measureText` Subpixel Coherence** | Deterministic seeded subpixel normalization (`kDefaultMaxPerturbationPx = 0.02`) across `CanvasRenderingContext2D` and `OffscreenCanvasRenderingContext2D` `measureText()` bounding-box metrics | `fonts`, `canvas`, `rects` | `0047`, `0174`, `0366` (Wave 3) | `0040`, `0080`, `0169`, `0361` (Wave 3) |
| **Wayfern-Inspired — WebGL Extension Anchoring** | Profile-anchored `getSupportedExtensions()` ordering, `getExtension()` gating, and extension-dependent `getParameter()` coherence via `WebGlProfile` and `VerifyWebGlCoherence()` | `webgl`, `webgl2`, `webgpu` | `0031`, `0158`, `0346`, `0367`–`0368` (Wave 3) | `0026`, `0029`, `0153`, `0341`, `0362`–`0363` (Wave 3) |
| **Wayfern-Inspired — `AudioContext` `baseLatency` Bucketing** | Canonical render-quantum bucketing (`128` frames @ `48000 Hz`, `audio_min_quantum_sec = 0.001`) for `baseLatency`, `outputLatency`, and `getOutputTimestamp()` independent of host audio drivers | `audio`, `timing`, `math` | `0072`, `0103`, `0169`, `0293`, `0347`, `0369` (Wave 3) | `0066`, `0097`, `0164`, `0288`, `0342`, `0364` (Wave 3) |
| **Wayfern-Inspired — Bundled-Only `FontFaceSet.check`** | Strict bundled OS catalog enforcement (`IsBundledFontAllowedForOs()`, `IsFontAllowed()`) in `document.fonts.check()` and `FontFaceSet.load()` so host-installed system fonts never leak | `fonts`, `rects`, `screen` | `0054`, `0167`, `0321`, `0331`, `0370` (Wave 3) | `0046`, `0162`, `0316`, `0326`, `0365` (Wave 3) |

---

## 2. Tor Browser Wave 3 Clean-Room Adaptations

Building on Wave 1 (core RFP, letterboxing, TLS/HSTS/Alt-Svc FPI, `FontVisibility::Base`) and Wave 2 (DNS/HTTP/OCSP/ServiceWorker FPI, NEL suppression, Intl/PDF/Keyboard/Gamepad hygiene), Wave 3 eliminates the remaining cross-site state-sharing channels and high-entropy hardware/timing/location coarsening surfaces natively in C++20:

### 2.1 First-Party Isolation (FPI) Partitioning Across Network & Origin Coordination Primitives

1. **SSL Client-Certificate FPI Partitioning (`0356` Chromium / `0351` Gecko)**:
   - Mutual-TLS client-certificate decisions cached globally by `(host, port)` can be abused as cross-site supercookies when a third-party subresource requests a client certificate across multiple top-level sites.
   - Extending `0197` (Chromium) and `0192` (Gecko), Wave 3 partitions `SSLClientAuthCache` (Chromium `net/ssl/`) and NSS client-auth decision caches (Gecko `security/manager/ssl/`) by `(profile_id, top_level_site, host_port_pair, proxy_chain_id)` and strips unpartitioned session-resumption shortcuts across first-party boundaries.
2. **CORS Preflight Cache FPI Partitioning (`0357` Chromium / `0352` Gecko)**:
   - Unpartitioned `OPTIONS` preflight caches allow a third-party origin embedded on Site B to infer whether Site A previously issued a credentialed or custom-header CORS request to the same endpoint by measuring preflight latency.
   - Wave 3 keys Blink/NetworkService `cors::PreflightCache` and Gecko `nsCORSListenerProxy` preflight cache entries by `(profile_id, NetworkAnonymizationKey / OriginAttributes, origin, target_url)` with bounded per-profile capacity so preflight state never crosses first-party boundaries.
3. **BroadcastChannel FPI Partitioning (`0358` Chromium / `0353` Gecko)**:
   - Extending `0143`/`0187`/`0279` (Chromium) and `0138`/`0182`/`0274` (Gecko), Wave 3 enforces composite `(profile_id, top_level_site, origin, ancestor_chain_bit)` routing inside the browser-process `BroadcastChannelService` and Gecko `BroadcastChannelParent` so same-origin iframes embedded under distinct top-level sites cannot exchange `postMessage()` payloads.
4. **SharedWorker FPI Partitioning (`0359` Chromium / `0354` Gecko)**:
   - Extending `0196`/`0278` (Chromium) and `0191`/`0273` (Gecko), Wave 3 isolates `SharedWorkerServiceImpl` (Chromium) and `RemoteWorkerManager` (Gecko) instance lookup, script fetching, and `MessagePort` attachment by `(profile_id, top_level_site, origin)`. Cross-site embeds attempting to attach to a named `SharedWorker` spawn isolated per-top-level-site worker instances without breaking same-site multi-tab sharing.
5. **HTTP Auth Cache FPI Partitioning (`0360` Chromium / `0355` Gecko)**:
   - Extending proxy-auth isolation (`0005`/`0274` Chromium; `0005`/`0269` Gecko), Wave 3 partitions `net::HttpAuthCache` and `nsHttpAuthCache` origin/realm credentials and `Authorization` replay state by `(profile_id, NetworkAnonymizationKey, proxy_chain_id)`. Third-party subresources cannot silently replay cached HTTP Basic/Digest/NTLM/Negotiate credentials across top-level domains.
6. **WebLocks FPI Partitioning (`0361` Chromium / `0356` Gecko)**:
   - Extending `0170`/`0188`/`0280` (Chromium) and `0165`/`0183`/`0275` (Gecko), Wave 3 scopes `LockManager` queues (`navigator.locks.request()` and `navigator.locks.query()`) strictly to the partitioned `(profile_id, top_level_site, origin)` storage key, eliminating cross-site exclusive-lock contention and `query()` state-leakage side channels.

### 2.2 RFP Coarsening Anchored to Real-Device Profiles

1. **`hardwareConcurrency` Coarsening (`0362` Chromium / `0357` Gecko)**:
   - Building on `0078`/`0161` (Chromium) and `0072`/`0156` (Gecko), Wave 3 enforces uniform `navigator.hardwareConcurrency` tiering (`4`, `8`, `12`, `16` logical cores matching the active real-device anchor) across `Window`, `DedicatedWorker`, `SharedWorker`, and `ServiceWorker` realms, synchronized with `prism::wasm_simd` thread-pool concurrency limits so WebAssembly worker-pool timing cannot expose host CPU core counts.
2. **`deviceMemory` Coarsening (`0363` Chromium / `0358` Gecko)**:
   - `prism::timing` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`) provides `DeviceMemoryTierGb`, `NormalizeDeviceMemoryGb()`, `ComputeCoherentHeapSizeLimit(device_memory_gb, os_bitness)`, and `PerformanceMemorySynthesizer` (`heap_bucket_bytes = 262144ULL`).
   - Building on `0141`/`0222`/`0232` (Chromium) and `0136` (Gecko), Wave 3 aligns `navigator.deviceMemory`, `Device-Memory` / `Sec-CH-Device-Memory` HTTP Client Hints (`prism::ua`), and `performance.memory` JS heap ceilings to a single coarsened tier (`2`, `4`, or `8` GB) consistent with the profile's OS bitness and device class.
3. **`ResourceTiming` Coarsening (`0364` Chromium / `0359` Gecko)**:
   - `prism::timing::MonotonicTimingClamper` (`perf_quantum_ms = 0.1`, `perf_max_jitter_ms = 0.025`, `preserve_zero_origin = true`) enforces monotonic quantized timestamps across `performance.now()` and timing observers.
   - Wave 3 applies `MonotonicTimingClamper` to every `PerformanceResourceTiming` milestone (`redirectStart`, `domainLookupStart`, `connectStart`, `secureConnectionStart`, `requestStart`, `responseStart`, `responseEnd`), enforces monotonic phase ordering, buckets reported `transferSize` / `encodedBodySize` / `decodedBodySize` for cross-origin resources, and restricts sub-millisecond `Timing-Allow-Origin` precision to the profile's quantum floor.
4. **`Geolocation` Coarsening (`0365` Chromium / `0360` Gecko)**:
   - `prism::geolocation::GeolocationSynthesizer` (`engine/src_overlay/prism/geolocation/prism_geolocation_coords.{h,cc}`) binds synthesized coordinates to `ProxyExitGeo`, `DeviceClass`, `kDefaultDesktopAccuracyMeters = 35.0`, `kDefaultMobileAccuracyMeters = 12.0`, and `drift_bucket_ms = 30'000` with `ClampLatitude()` / `NormalizeLongitude()`.
   - Building on `0018`/`0302` (Chromium) and `0014`/`0200`/`0297` (Gecko), Wave 3 routes `Geolocation.getCurrentPosition()` and `watchPosition()` through `GeolocationSynthesizer`, coarsening latitude/longitude precision to match the profile's accuracy radius, quantizing `GeolocationPosition.timestamp` to the drift bucket, and suppressing raw host GPS/Wi-Fi/cell-tower providers.

---

## 3. Wayfern-Inspired Wave 3 Clean-Room Native Patterns

All four Wave 3 Wayfern-inspired native patterns are authored from scratch in ISO C++20 (`MIT OR Apache-2.0`) with zero external copyleft dependencies and full Chromium M159 + Gecko 159 parity:

1. **`measureText` Subpixel Coherence (`0366` Chromium / `0361` Gecko)**:
   - `prism::fonts` (`engine/src_overlay/prism/fonts/prism_fonts_metrics.{h,cc}`) provides `TextMetrics`, `MetricsPerturbationKey`, `kDefaultMaxPerturbationPx = 0.02`, and `NormalizeTextMetrics(raw_metrics, key, max_delta_px)`.
   - Native font rasterizers (Windows DirectWrite, macOS CoreText, Linux FreeType/HarfBuzz) produce subpixel divergences in `TextMetrics.width`, `actualBoundingBoxLeft`, `actualBoundingBoxRight`, `actualBoundingBoxAscent`, `actualBoundingBoxDescent`, and `fontBoundingBoxAscent`/`Descent`. Building on `0047`/`0174` (Chromium) and `0040`/`0080`/`0169` (Gecko), Wave 3 routes both main-thread `CanvasRenderingContext2D.measureText()` and worker `OffscreenCanvasRenderingContext2D.measureText()` through `NormalizeTextMetrics()` keyed by `(profile_seed, origin, font_descriptor, text_hash)`, guaranteeing cross-host subpixel coherence aligned with `prism::privacy::DomRect` invariants.
2. **WebGL Extension Anchoring (`0367`–`0368` Chromium / `0362`–`0363` Gecko)**:
   - `prism::webgl` (`engine/src_overlay/prism/webgl/prism_webgl_limits.{h,cc}`) models `TargetOs`, `GpuPreset`, `WebGlVersion`, `GraphicsBackend`, `WebGlLimits`, and `WebGlProfile` with `ExtensionsFor(WebGlVersion)`, `SynthesizeWebGlProfile(TargetOs, GpuPreset)`, and `VerifyWebGlCoherence(TargetOs, const WebGlProfile&)`.
   - Building on `0031`/`0158`/`0346` (Chromium) and `0026`/`0029`/`0153`/`0341` (Gecko), Wave 3 splits extension anchoring across two coordinated patches per engine:
     - **Allowlist & Canonical Ordering (`0367` / `0362`)**: Filters and orders `getSupportedExtensions()` identically to `WebGlProfile::ExtensionsFor(version)` and returns `null` from `getExtension()` for any host-driver extension absent from the anchored GPU preset.
     - **Extension Parameter & Limit Coherence (`0368` / `0363`)**: Synchronizes extension-exposed `getParameter()` constants (`MAX_TEXTURE_MAX_ANISOTROPY_EXT`, `UNMASKED_VENDOR_WEBGL`, `UNMASKED_RENDERER_WEBGL`, compressed texture format enums, and draw-buffer/multisample caps) with `WebGlLimits` and `prism::webgl2::WebGL2ShaderPrecision` so extension availability never contradicts reported GPU limits.
3. **`AudioContext` `baseLatency` Bucketing (`0369` Chromium / `0364` Gecko)**:
   - `AudioContext.baseLatency` and `outputLatency` directly leak host OS audio-stack buffer sizes (e.g., WASAPI `10 ms`, CoreAudio `5.33 ms` / `256` frames, PipeWire/PulseAudio variable quantum, Android AAudio burst sizes).
   - Combining `prism::timing::TimingConfig` (`audio_sample_rate_hz = 48000.0`, `audio_render_quantum_frames = 128`, `audio_min_quantum_sec = 0.001`) with `prism::audio::AudioFarbler` (`engine/src_overlay/prism/audio/prism_audio_farbler.{h,cc}`), Wave 3 (`0369` Chromium / `0364` Gecko) buckets `AudioContext.baseLatency`, `outputLatency`, and `getOutputTimestamp()` to canonical OS-anchored multiples of the 128-frame render quantum (`2.666... ms` step, rounded to the profile's target OS audio stack tier) without altering DSP graph playback stability.
4. **Bundled-Only `FontFaceSet.check` Enforcement (`0370` Chromium / `0365` Gecko)**:
   - `prism::fonts` (`engine/src_overlay/prism/fonts/prism_fonts_metrics.{h,cc}`) defines `TargetOS` (`kWindows11`, `kMacOS15Sequoia`, `kUbuntuLinux`, `kAndroid15`), `GetSystemFontCatalog(TargetOS)`, `IsGenericFontFamily()`, `IsFontAllowed(TargetOS, font_family, allow_generic)`, and `IsBundledFontAllowedForOs(os_family, font_family)`.
   - Fingerprinting scripts probe `document.fonts.check("12px 'Host Installed Font'")` and `FontFaceSet.load()` to enumerate local fonts without triggering canvas measurement. Building on `0054`/`0167`/`0321`/`0331` (Chromium) and `0046`/`0162`/`0316`/`0326` (Gecko), Wave 3 intercepts `FontFaceSet::check()` and `FontFaceSet::load()` across `Document` and `WorkerGlobalScope`, allowing only CSS generic families, page-declared `@font-face` web fonts, and fonts verified by `IsBundledFontAllowedForOs()` for the active profile OS—returning `false` for all non-bundled host fonts.

---

## 4. Complete 35 C++20 Overlay Module Map (`engine/src_overlay/prism/`)

All 35 modules compile cleanly under `-std=c++20 -Wall -Wextra -Wpedantic -Werror` into `engine/ffi/libprism_engine.so` and are shared identically by Chromium M159 and Gecko 159 patches (`*` denotes primary Wave 3 architectural touchpoints):

| Domain | Count | Overlay Modules (`engine/src_overlay/prism/<dir>/<file>.cc`) |
| :--- | :---: | :--- |
| **Core Loader & Identity** | 4 | `profile_loader/prism_profile_loader`*, `ua/prism_ua_metadata`*, `intl/prism_intl_collator_locale`, `timezone/prism_timezone_icu` |
| **Graphics, Canvas & GPU** | 5 | `canvas/prism_canvas_farbler`*, `webgl/prism_webgl_limits`*, `webgl2/prism_webgl2_shader_precision`*, `webgpu/prism_webgpu_adapter`, `webgpu_wgsl/prism_webgpu_wgsl_limits` |
| **Fonts, Layout & Display** | 4 | `fonts/prism_fonts_metrics`*, `rects/prism_client_rects`*, `screen/prism_screen_viewport`, `keyboard_css/prism_keyboard_css_color` |
| **Timing, Math & Biometrics** | 4 | `timing/prism_performance_timing`*, `math/prism_math_float_precision`*, `cursor_biometrics/prism_cursor_biometrics`, `wasm_simd/prism_wasm_simd_threads`* |
| **Network, TLS & WebRTC** | 4 | `tls/prism_tls_ja4_profile`*, `socks5_media_caps/prism_socks5_rfc1929_media_caps`*, `webrtc/prism_webrtc_sdp`, `webrtc_codec/prism_webrtc_codec_caps` |
| **Audio, Media & Speech** | 5 | `audio/prism_audio_farbler`*, `media/prism_media_devices`, `webcodecs/prism_webcodecs_hardware`, `speech/prism_speech_voices_synth`, `plugins/prism_pdf_plugin_mime` |
| **Storage, Vault & Hardware Gates** | 9 | `storage/prism_storage_quota`*, `autofill_vault/prism_autofill_isolation`, `clipboard/prism_clipboard_notifications`, `geolocation/prism_geolocation_coords`*, `sensors/prism_sensor_permission_api`, `secondary/prism_battery_gamepad_speech`, `peripheral/prism_usb_hid_bluetooth`, `hardware_bus/prism_nfc_serial_midi_guard`, `webauthn_fido2/prism_webauthn_fido2_guard` |

---

## 5. Dual-Engine `735`-Patch Series Blueprint (`370` Chromium M159 + `365` Gecko 159)

| Series Segment | Chromium M159 (`engine/chromium_patches/`) | Gecko 159 (`engine/gecko_patches/`) | Architectural Coverage |
| :--- | :--- | :--- | :--- |
| **Core & Cross-Layer Foundation** | `0001`–`0100` (100) | `0001`–`0100` (100) | Profile loader, process propagation, JA4/HTTP2/QUIC, Canvas/WebGL/WebGPU/Audio determinism, fonts, screen, WebRTC, isolated-world CDP/BiDi |
| **Extended DOM, Media & Storage** | `0101`–`0260` (160) | `0101`–`0255` (155) | WebGL2/WebGPU limits, Intl/Locale parity, CSS media queries (`prefers-*`, gamut, pointer), Client Hints, Worker/ServiceWorker cross-realm coherence |
| **FPI, Hardware Bus & Tor/Wayfern Base** | `0261`–`0325` (65) | `0256`–`0320` (65) | Network/storage FPI partitioning, WebUSB/HID/Bluetooth/Serial/MIDI/NFC/XR gates, bundled OS font registry (`0321`/`0316`), portable key derivation (`0322`/`0317`), letterboxing (`0323`/`0318`), shader cache warmup (`0324`/`0319`), telemetry guard (`0325`/`0320`) |
| **Team 1 Wave 1 Expansion (`+30`)** | `0326`–`0340` (+15) | `0321`–`0335` (+15) | HSTS/TLS ticket/Alt-Svc FPI, RFP CSS media & screen orientation, cross-OS font fallback, WebGL/WebGPU/OffscreenCanvas, WebRTC mDNS, RAF/pointer coarsening, IndexedDB/connection/portable cookie DB key |
| **Team 1 Wave 2 Expansion (`+30`)** | `0341`–`0355` (+15) | `0336`–`0350` (+15) | DNS/HTTP/OCSP/ServiceWorker FPI, NEL suppression, WebGL2 shader precision coherence, WebAudio FFT floor, SVG subpixel quantization, Speech/Gamepad/PDF/Intl/Clipboard/WebAuthn/Keyboard hygiene |
| **Verified Wave 2 Baseline** | **`355` patches** | **`350` patches** | **`705` verified clean-room patches (`series.txt` + `series`)** |
| **Team 1 Wave 3 Expansion (`+30`)** | `0356`–`0370` (+15) | `0351`–`0365` (+15) | **FPI Partitioning** (`0356`–`0361` / `0351`–`0356`): SSL client-cert, CORS preflight, `BroadcastChannel`, `SharedWorker`, HTTP auth, WebLocks; **RFP Coarsening** (`0362`–`0365` / `0357`–`0360`): `hardwareConcurrency`, `deviceMemory`, `ResourceTiming`, `Geolocation`; **Wayfern-Inspired Native Patterns** (`0366`–`0370` / `0361`–`0365`): `measureText` subpixel coherence, WebGL extension allowlist & parameter anchoring, `AudioContext` `baseLatency` bucketing, bundled-only `FontFaceSet.check` |
| **Team 1 Wave 3 Target Total** | **`370` patches** | **`365` patches** | **`735` unified clean-room dual-engine patches** |

### Wave 3 Slot Allocation Detail (`+15` Chromium M159 / `+15` Gecko 159)

| Wave 3 Slot | Chromium M159 Patch Target | Gecko 159 Patch Target | Subsystem & Invariant |
| :---: | :--- | :--- | :--- |
| **1** | `0356` (`net/ssl/ssl_client_auth_cache.cc`) | `0351` (`security/manager/ssl/nsNSSComponent.cpp`) | SSL client-certificate selection cache FPI + `profile_id` partitioning |
| **2** | `0357` (`services/network/cors/preflight_cache.cc`) | `0352` (`netwerk/protocol/http/nsCORSListenerProxy.cpp`) | CORS preflight cache FPI keying by `(profile_id, NetworkAnonymizationKey, origin)` |
| **3** | `0358` (`content/browser/broadcast_channel/`) | `0353` (`dom/broadcastchannel/BroadcastChannelParent.cpp`) | `BroadcastChannel` message-bus isolation by `(profile_id, top_level_site, origin)` |
| **4** | `0359` (`content/browser/worker_host/shared_worker_service_impl.cc`) | `0354` (`dom/workers/remoteworkers/RemoteWorkerManager.cpp`) | `SharedWorker` instance registry & `MessagePort` FPI partitioning |
| **5** | `0360` (`net/http/http_auth_cache.cc`) | `0355` (`netwerk/protocol/http/nsHttpAuthCache.cpp`) | HTTP auth credential & challenge cache FPI + proxy-chain isolation |
| **6** | `0361` (`content/browser/locks/lock_manager.cc`) | `0356` (`dom/locks/LockManager.cpp`) | WebLocks (`navigator.locks`) FPI storage-key scoping across tabs/iframes |
| **7** | `0362` (`third_party/blink/renderer/core/frame/navigator_concurrent_hardware.cc`) | `0357` (`dom/base/Navigator.cpp` & `dom/workers/WorkerNavigator.cpp`) | Cross-realm `navigator.hardwareConcurrency` coarsening to anchored core tiers |
| **8** | `0363` (`third_party/blink/renderer/core/frame/navigator_device_memory.cc`) | `0358` (`dom/base/Navigator.cpp` & `netwerk/protocol/http/`) | `navigator.deviceMemory`, `Device-Memory` hints, and JS heap tier coarsening |
| **9** | `0364` (`third_party/blink/renderer/core/timing/performance_resource_timing.cc`) | `0359` (`dom/performance/PerformanceResourceTiming.cpp`) | `PerformanceResourceTiming` monotonic quantum clamping & body-size coarsening |
| **10** | `0365` (`third_party/blink/renderer/modules/geolocation/`) | `0360` (`dom/geolocation/Geolocation.cpp`) | `Geolocation` coordinate, accuracy-radius, and drift-bucket coarsening |
| **11** | `0366` (`third_party/blink/renderer/modules/canvas/canvas2d/`) | `0361` (`dom/canvas/CanvasRenderingContext2D.cpp`) | `measureText()` & `OffscreenCanvas` subpixel coherence via `NormalizeTextMetrics()` |
| **12** | `0367` (`third_party/blink/renderer/modules/webgl/webgl_rendering_context_base.cc`) | `0362` (`dom/canvas/ClientWebGLContext.cpp`) | WebGL 1/2 `getSupportedExtensions()` ordering & `getExtension()` preset anchoring |
| **13** | `0368` (`gpu/command_buffer/service/` & `third_party/blink/renderer/modules/webgl/`) | `0363` (`dom/canvas/WebGLContextExtensions.cpp`) | WebGL extension-gated `getParameter()` limits & `VerifyWebGlCoherence()` parity |
| **14** | `0369` (`third_party/blink/renderer/modules/webaudio/audio_context.cc`) | `0364` (`dom/media/webaudio/AudioContext.cpp`) | `AudioContext.baseLatency`, `outputLatency`, and `getOutputTimestamp()` quantum bucketing |
| **15** | `0370` (`third_party/blink/renderer/core/css/font_face_set.cc`) | `0365` (`layout/style/FontFaceSet.cpp`) | Bundled-only `FontFaceSet.check()` / `load()` enforcement via `IsBundledFontAllowedForOs()` |

---

## 6. Clean-Room Compliance & Verification Gates

Every overlay module, patch file, and technical document in Prism Browser must satisfy all six repository CI gates with zero exceptions:

1. **License Purity**: `MIT OR Apache-2.0` SPDX headers across all source and documentation files; zero copyleft dependencies or upstream source copying.
2. **Native-Only Enforcement**: Zero JavaScript preload injection, zero spoofing browser extensions, and zero proprietary DRM build flags (`engine/build/args/*.gn`, `engine/build/mozconfig.*`).
3. **Automated Verification**:
   ```bash
   make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
   ```
   All 35 C++20 overlay modules must compile `-Werror` clean, `tools/verify_patch_series.py` must validate all Chromium M159 (`370`) and Gecko 159 (`365`) series entries once Wave 3 patches land, and `tools/audit_repo_qa.py` must report `0` compliance violations.
