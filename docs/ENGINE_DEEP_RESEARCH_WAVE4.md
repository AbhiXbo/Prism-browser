<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
<!-- Copyright (c) 2026 Prism Browser Contributors. -->

# Prism Browser — Team 1 Engine Wave 4 Deep Research & Clean-Room Architectural Mapping

> **License:** `MIT OR Apache-2.0` (100% Clean-Room Native C++20 Technical Reference)
> **Scope:** Team 1 Wave 4 architectural mapping from Tor Browser (preconnect, HTTP/2 connection pooling, `103 Early Hints`, `SpeculationRules`, `NavigationPreload`, and `sendBeacon` First-Party Isolation partitioning; `ScreenDetails`, `IdleDetection`, `LocalFontAccess`, and peripheral guards) and Wayfern-inspired native patterns (WebGL2 transform feedback coherence, WebGPU timestamp coarsening, canvas `ImageData` alpha premultiplication coherence, WebRTC RTP header extension ordering, and CSS font metrics ascent/descent anchoring) to Prism Browser's **35 C++20 overlay modules** (`engine/src_overlay/prism/`, compiled into `engine/ffi/libprism_engine.so`) and **`765`-patch dual-engine series** (`385` Chromium M159 + `380` Gecko 159; expanding the verified Wave 3 `735`-patch baseline of `370` Chromium M159 + `365` Gecko 159 by `+15` per engine).
> **Invariants:** Zero JavaScript fingerprint injection, zero proprietary DRM, zero copyleft code, zero stock-browser faking. All invariants are enforced natively in C++20 via `--prism-profile=<path/to/prism_profile.json>` and anchored to verified real-device captures (`corpus/anchors/`, `44` physical device anchor profiles).

---

## 1. Upstream & Pattern-to-Prism Wave 4 Architectural Mapping

| Source / Pattern | Core Mechanism | Prism C++20 Overlay Modules (`engine/src_overlay/prism/`) | Chromium M159 Patches | Gecko 159 Patches |
| :--- | :--- | :--- | :--- | :--- |
| **Tor Browser — Preconnect & HTTP/2 Pool FPI** | Composite `(profile_id, top_level_site, frame_site, proxy_chain_id)` keying for `<link rel="preconnect">` socket warmups and HTTP/2 (`SpdySessionPool` / `Http2Session`) connection coalescing | `profile_loader`, `tls`, `socks5_media_caps` | `0029`, `0341`–`0342`, `0371`–`0372` (Wave 4) | `0023`, `0068`, `0256`, `0336`–`0337`, `0366`–`0367` (Wave 4) |
| **Tor Browser — `103 Early Hints` & `SpeculationRules` FPI** | Strict `NetworkAnonymizationKey` / `OriginAttributes` isolation for `103 Early Hints` subresource preloads and `SpeculationRules` prefetch/prerender pools, preventing cross-site speculative cache leaks | `profile_loader`, `tls`, `storage` | `0342`, `0357`, `0373`–`0374` (Wave 4) | `0337`, `0352`, `0368`–`0369` (Wave 4) |
| **Tor Browser — `NavigationPreload` & `sendBeacon` FPI** | Partitioned ServiceWorker `NavigationPreloadManager` request keying and keepalive `navigator.sendBeacon()` credential/connection isolation by `(profile_id, top_level_site, origin)` | `profile_loader`, `storage`, `tls` | `0344`, `0359`, `0375`–`0376` (Wave 4) | `0339`, `0354`, `0370`–`0371` (Wave 4) |
| **Tor Browser — `ScreenDetails` & `IdleDetection` Guards** | Single-anchored virtual monitor geometry in `window.getScreenDetails()` (`ScreenViewportMetrics`) and profile-scoped permission/state gating for `IdleDetector` (`PrismSensorPermissionApi`) | `screen`, `sensors`, `profile_loader` | `0014`, `0118`, `0136`, `0200`, `0211`, `0377`–`0378` (Wave 4) | `0010`, `0113`, `0131`, `0195`, `0206`, `0372`–`0373` (Wave 4) |
| **Tor Browser — `LocalFontAccess` & Peripheral Guards** | Bundled OS catalog enforcement (`IsBundledFontAllowedForOs()`) in `window.queryLocalFonts()` and unified profile-isolated gating (`PeripheralGateController`, `HardwareBusIsolationGuard`) across WebUSB/HID/Bluetooth/Serial/MIDI/NFC | `fonts`, `peripheral`, `hardware_bus` | `0075`, `0113`, `0201`–`0207`, `0213`, `0379`–`0380` (Wave 4) | `0009`, `0196`, `0208`, `0316`, `0374`–`0375` (Wave 4) |
| **Wayfern-Inspired — WebGL2 Transform Feedback Coherence** | Profile-anchored transform-feedback varying limits, buffer alignment, and deterministic float-output quantization across `beginTransformFeedback()` and `getBufferSubData()` | `webgl2`, `webgl`, `math` | `0102`, `0116`, `0134`, `0346`, `0381` (Wave 4) | `0096`, `0111`, `0129`, `0341`, `0376` (Wave 4) |
| **Wayfern-Inspired — WebGPU Timestamp Coarsening** | `MonotonicTimingClamper` quantum coarsening and `kTimestampQuery` feature gating on `GPUQuerySet` (`timestamp`) resolution buffers so GPU micro-timing cannot identify host silicon | `webgpu`, `webgpu_wgsl`, `timing` | `0063`, `0181`, `0333`, `0382` (Wave 4) | `0058`, `0176`, `0292`, `0328`, `0377` (Wave 4) |
| **Wayfern-Inspired — Canvas `ImageData` Alpha Premul Coherence** | Deterministic unpremultiplied/premultiplied RGBA round-trip coherence (`max_alpha_delta = 0`, bounded channel delta) in `getImageData()` / `putImageData()` via `CanvasFarbler` | `canvas`, `math` | `0009`, `0093`, `0227`, `0335`, `0383` (Wave 4) | `0007`, `0087`, `0222`, `0330`, `0378` (Wave 4) |
| **Wayfern-Inspired — WebRTC RTP Header Order** | Canonical OS/codec-anchored `RtpHeaderExtensionCapability` ordering and SDP `a=extmap` normalization across `RTCRtpSender`/`Receiver.getCapabilities()` and offer/answer generation | `webrtc_codec`, `webrtc` | `0019`, `0147`, `0176`, `0334`, `0384` (Wave 4) | `0005`, `0142`, `0171`, `0329`, `0379` (Wave 4) |
| **Wayfern-Inspired — CSS Font Metrics Ascent/Descent Anchoring** | Profile-anchored `font_bounding_box_ascent` / `descent` and CSS line-box ascent/descent normalization (`NormalizeTextMetrics()`) eliminating host rasterizer vertical-metric drift | `fonts`, `rects`, `screen` | `0013`, `0086`, `0174`, `0178`, `0361`, `0385` (Wave 4) | `0009`, `0080`, `0169`, `0173`, `0356`, `0380` (Wave 4) |

---

## 2. Tor Browser Wave 4 Clean-Room Adaptations

Building on Wave 1 (core RFP, letterboxing, TLS/HSTS/Alt-Svc FPI, `FontVisibility::Base`), Wave 2 (DNS/HTTP/OCSP/ServiceWorker FPI, NEL suppression, Intl/PDF/Keyboard/Gamepad hygiene), and Wave 3 (SSL client-cert, CORS preflight, `BroadcastChannel`, `SharedWorker`, HTTP auth, WebLocks FPI; `hardwareConcurrency`, `deviceMemory`, `ResourceTiming`, `Geolocation` coarsening), Wave 4 closes speculative networking side channels and high-entropy hardware/display/font enumeration surfaces natively in C++20:

### 2.1 First-Party Isolation (FPI) Across Speculative Networking, Connection Pools & Beacons

1. **Preconnect FPI Partitioning (`0371` Chromium / `0366` Gecko)**:
   - `<link rel="preconnect">` and `Link: <...>; rel=preconnect` response headers warm up DNS, TCP, and TLS sockets ahead of subresource fetches. Without composite keying, a preconnected socket opened under Site A can be reused or timed by an embedded resource on Site B.
   - Wave 4 keys `net::ClientSocketPoolManager` preconnect requests (Chromium) and `SpeculativeConnect` / `nsHttpConnectionMgr` warmups (Gecko) by `(profile_id, NetworkAnonymizationKey / OriginAttributes, proxy_chain_id)` and strips unpartitioned anonymous preconnect reuse across top-level sites.
2. **HTTP/2 Connection-Coalescing & Session Pool FPI Partitioning (`0372` Chromium / `0367` Gecko)**:
   - HTTP/2 (`RFC 9113`) permits connection coalescing across distinct hostnames covered by a shared TLS SAN certificate and IP address. Cross-site coalescing leaks active connection state, HPACK dynamic-table size, and flow-control window contention between unrelated first-party origins.
   - Extending `0029`/`0341`–`0342` (Chromium) and `0023`/`0068`/`0256` (Gecko), Wave 4 scopes `net::SpdySessionPool` (Chromium) and `Http2Session` coalescing checks (Gecko) strictly to `(profile_id, top_level_site, proxy_chain_id)` while preserving `prism::tls::Http2SettingsProfile` wire-level `SETTINGS` and `WINDOW_UPDATE` coherence (`ComputeAkamaiH2Fingerprint()`).
3. **`103 Early Hints` Preload Cache FPI Partitioning (`0373` Chromium / `0368` Gecko)**:
   - `103 Early Hints` responses trigger speculative `preload` and `preconnect` fetches before the final `200 OK` headers arrive. If the Early Hints preload cache is keyed solely by resource URL, cross-site navigations or subframes can probe prior cached hints.
   - Wave 4 binds `EarlyHintsManager` (Chromium `content/browser/loader/`) and Gecko `EarlyHintPreloader` (`netwerk/protocol/http/`) strictly to the navigation's `(profile_id, NetworkAnonymizationKey / OriginAttributes)` and discards speculative Early Hints entries on cross-site redirect or profile boundary change.
4. **`SpeculationRules` Prefetch & Prerender FPI Partitioning (`0374` Chromium / `0369` Gecko)**:
   - `<script type="speculationrules">` initiates background document prefetches and prerendered browsing contexts that can leak cookies, HTTP cache presence, or proxy-exit timing if shared across partitions.
   - Wave 4 enforces `(profile_id, top_level_site, target_origin, proxy_chain_id)` isolation across `PrefetchService` / `PrerenderHostRegistry` (Chromium) and Gecko speculative document prefetch queues, blocking cross-site credentialed speculation when top-level site isolation boundaries differ.
5. **`NavigationPreload` FPI Partitioning (`0375` Chromium / `0370` Gecko)**:
   - Building on ServiceWorker partition-key isolation (`0344` Chromium / `0339` Gecko), Wave 4 partitions `NavigationPreloadManager` parallel network requests and `Service-Worker-Navigation-Preload` header dispatch by `(profile_id, StorageKey / OriginAttributes, proxy_chain_id)` so preloaded navigation responses cannot bridge first-party isolation boundaries.
6. **`sendBeacon` FPI Partitioning (`0376` Chromium / `0371` Gecko)**:
   - `navigator.sendBeacon()` dispatches asynchronous `keepalive` POST requests during page unload that may outlive the originating document context.
   - Wave 4 pins the originating document's `(profile_id, NetworkAnonymizationKey / OriginAttributes, proxy_chain_id)` onto the browser-process keepalive loader (`KeepAliveURLLoaderService` in Chromium; `Navigator::SendBeaconInternal` / `nsHttpChannel` in Gecko), ensuring unload beacons never fall back to an unpartitioned default network context or leak cross-site cookies.

### 2.2 High-Entropy Surface & Peripheral Guards Anchored to Real-Device Profiles

1. **`ScreenDetails` Multi-Monitor Guard (`0377` Chromium / `0372` Gecko)**:
   - `window.getScreenDetails()` exposes multi-monitor topology, per-display EDID-derived labels, exact taskbar insets, color depth, and secondary monitor DPI—a severe cross-session identifier.
   - Backed by `prism::screen` (`engine/src_overlay/prism/screen/prism_screen_viewport.{h,cc}`: `ScreenViewportMetrics`, `DisplayPresetId`, `PlatformClass`, `CoherenceReport`), Wave 4 builds on `0014`/`0136`/`0211` (Chromium) and `0010`/`0131`/`0206` (Gecko) to collapse `getScreenDetails()` to a single profile-anchored primary `ScreenDetailed` descriptor whose dimensions, `availWidth`/`availHeight`, `devicePixelRatio`, and `orientation` match `window.screen` and CSS media queries with zero multi-monitor leakage.
2. **`IdleDetection` Guard (`0378` Chromium / `0373` Gecko)**:
   - `IdleDetector` (`userState`, `screenState`) exposes host screensaver lock timing and physical user-presence patterns across sites.
   - Backed by `prism::sensors::PrismSensorPermissionApi` (`engine/src_overlay/prism/sensors/prism_sensor_permission_api.{h,cc}`: `PermissionName`, `PermissionState`, `PrivacyPolicyTier`), Wave 4 extends `0118`/`0200` (Chromium) and `0113`/`0195` (Gecko) to enforce profile-scoped permission isolation, reject cross-origin idle observers, and prevent host OS lock-screen state from leaking into renderer processes.
3. **`LocalFontAccess` (`queryLocalFonts`) Guard (`0379` Chromium / `0374` Gecko)**:
   - `window.queryLocalFonts()` directly enumerates PostScript names, full names, and raw SFNT font tables of every font installed on the host OS.
   - Backed by `prism::fonts` (`engine/src_overlay/prism/fonts/prism_fonts_metrics.{h,cc}`: `TargetOS`, `GetSystemFontCatalog()`, `IsBundledFontAllowedForOs()`), Wave 4 extends `0075`/`0213` (Chromium) and `0009`/`0208` (Gecko) to filter `FontData` enumeration strictly through the active profile's bundled OS font catalog and strip host-specific SFNT `name`/variation table fingerprints.
4. **Unified Peripheral Guards (`0380` Chromium / `0375` Gecko)**:
   - Direct hardware-bus APIs (WebUSB, WebHID, WebBluetooth, WebSerial, WebMIDI, WebNFC) expose USB VID/PID pairs, HID collection descriptors, Bluetooth adapter availability, and serial/MIDI port names.
   - Backed by `prism::peripheral::PeripheralGateController` (`engine/src_overlay/prism/peripheral/prism_usb_hid_bluetooth.{h,cc}`) and `prism::hardware_bus::HardwareBusIsolationGuard` (`engine/src_overlay/prism/hardware_bus/prism_nfc_serial_midi_guard.{h,cc}`), Wave 4 consolidates `0113`/`0201`–`0207` (Chromium) and `0196` (Gecko) into a single profile-scoped policy gate enforcing `GatePolicy`, `BluetoothAvailabilityMode`, and `BusPolicyMode` with deterministic empty/denied responses and zero cross-profile device-grant persistence.

---

## 3. Wayfern-Inspired Wave 4 Clean-Room Native Patterns

All five Wave 4 Wayfern-inspired native patterns are written from scratch in ISO C++20 (`MIT OR Apache-2.0`) with zero external copyleft dependencies and full Chromium M159 + Gecko 159 parity:

1. **WebGL2 Transform Feedback Coherence (`0381` Chromium / `0376` Gecko)**:
   - WebGL2 transform feedback captures vertex-shader outputs directly into GPU buffers (`beginTransformFeedback()`, `getBufferSubData()`), bypassing fragment-stage rasterization and allowing fingerprinting scripts to probe raw GPU FMA/trig rounding differences and hardware-specific `MAX_TRANSFORM_FEEDBACK_*` limits.
   - Combining `prism::webgl2::WebGL2ShaderPrecision` (`engine/src_overlay/prism/webgl2/prism_webgl2_shader_precision.{h,cc}`) and `prism::math` (`engine/src_overlay/prism/math/prism_math_float_precision.{h,cc}`), Wave 4 builds on `0102`/`0116`/`0134` (Chromium) and `0096`/`0111`/`0129` (Gecko) to anchor `MAX_TRANSFORM_FEEDBACK_INTERLEAVED_COMPONENTS`, `MAX_TRANSFORM_FEEDBACK_SEPARATE_ATTRIBS`, and `MAX_TRANSFORM_FEEDBACK_SEPARATE_COMPONENTS` to the profile's `GpuProfile` and apply deterministic ULP-bounded float canonicalization on `getBufferSubData()` readbacks from transform-feedback targets.
2. **WebGPU Timestamp Coarsening (`0382` Chromium / `0377` Gecko)**:
   - WebGPU `timestamp-query` (`GPUCommandEncoder.writeTimestamp()`, `GPURenderPassTimestampWrites`, `GPUComputePassTimestampWrites`) exposes nanosecond-scale GPU execution timings that distinguish GPU architectures, thermal throttling, and shader-compiler micro-architectures.
   - Combining `prism::webgpu_wgsl` (`engine/src_overlay/prism/webgpu_wgsl/prism_webgpu_wgsl_limits.{h,cc}`: `GpuFeatureName::kTimestampQuery`, `PrivacyPolicy`) with `prism::timing::MonotonicTimingClamper` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`), Wave 4 extends `0063`/`0181` (Chromium) and `0058`/`0176` (Gecko) to gate `timestamp-query` exposure per profile policy and quantize resolved `GPUQuerySet` 64-bit timestamp integers to monotonic profile-anchored time buckets before buffer mapping.
3. **Canvas `ImageData` Alpha Premultiplication Coherence (`0383` Chromium / `0378` Gecko)**:
   - Skia and Cairo/Skia-Gecko differ in how straight (unpremultiplied) RGBA pixels passed to `putImageData()` are converted to premultiplied backing stores and unpremultiplied again during `getImageData()`—especially for low-alpha pixels (`alpha in [1, 254]`), where integer rounding diverges across CPU SIMD backends (SSE2/AVX2/NEON) and GPU drivers.
   - Backed by `prism::canvas::CanvasFarbler` (`engine/src_overlay/prism/canvas/prism_canvas_farbler.{h,cc}`: `FarbleConfig`, `MutablePixelBufferView`, `FarbleStats::max_alpha_delta`, `VerifyVisualDelta()`), Wave 4 extends `0009`/`0093`/`0227` (Chromium) and `0007`/`0087`/`0222` (Gecko) to enforce canonical integer alpha-premultiplication rounding tables and guarantee `max_alpha_delta == 0` across main-thread `CanvasRenderingContext2D` and worker `OffscreenCanvas` `ImageData` round-trips.
4. **WebRTC RTP Header Extension Ordering (`0384` Chromium / `0379` Gecko)**:
   - `RTCRtpSender.getCapabilities()`, `RTCRtpReceiver.getCapabilities()`, and generated SDP offers expose `a=extmap` RTP header extension lists whose ordering and extension URIs vary by OS build, media backend, and hardware codec availability.
   - Backed by `prism::webrtc_codec` (`engine/src_overlay/prism/webrtc_codec/prism_webrtc_codec_caps.{h,cc}`: `RtpHeaderExtensionCapability`, `RtpCapabilities`, `TargetOs`, `GpuVendor`) and `prism::webrtc_sdp` (`engine/src_overlay/prism/webrtc/prism_webrtc_sdp.{h,cc}`), Wave 4 extends `0176` (Chromium) and `0171` (Gecko) to enforce a deterministic, OS-and-codec-anchored canonical ordering of `header_extensions` across both JS capability introspection and emitted SDP `a=extmap` lines.
5. **CSS Font Metrics Ascent/Descent Anchoring (`0385` Chromium / `0380` Gecko)**:
   - Even when the same bundled font family is selected, platform font engines (DirectWrite, CoreText, FreeType/HarfBuzz) compute differing typographic ascent, descent, and line-gap values (`OS/2` vs. `hhea` table precedence), causing measurable vertical divergence in CSS line-box heights, `getBoundingClientRect().height`, and `TextMetrics.fontBoundingBoxAscent` / `fontBoundingBoxDescent`.
   - Backed by `prism::fonts` (`engine/src_overlay/prism/fonts/prism_fonts_metrics.{h,cc}`: `TextMetrics::font_bounding_box_ascent`, `font_bounding_box_descent`, `actual_bounding_box_ascent`, `actual_bounding_box_descent`, `NormalizeTextMetrics()`) and `prism::privacy` (`engine/src_overlay/prism/rects/prism_client_rects.{h,cc}`), Wave 4 extends `0013`/`0086`/`0178`/`0361` (Chromium) and `0009`/`0080`/`0173`/`0356` (Gecko) to anchor CSS inline-box ascent/descent metrics to the profile's target OS metric table (`kWindows11`, `kMacOS15Sequoia`, `kUbuntuLinux`, `kAndroid15`), maintaining bit-consistent vertical layout geometry across host OSes.

---

## 4. Complete 35 C++20 Overlay Module Map (`engine/src_overlay/prism/`)

All 35 modules compile cleanly under `-std=c++20 -Wall -Wextra -Wpedantic -Werror` into `engine/ffi/libprism_engine.so` and are shared identically by Chromium M159 and Gecko 159 patches (`*` denotes primary Wave 4 architectural touchpoints):

| Domain | Count | Overlay Modules (`engine/src_overlay/prism/<dir>/<file>.cc`) |
| :--- | :---: | :--- |
| **Core Loader & Identity** | 4 | `profile_loader/prism_profile_loader`*, `ua/prism_ua_metadata`, `intl/prism_intl_collator_locale`, `timezone/prism_timezone_icu` |
| **Graphics, Canvas & GPU** | 5 | `canvas/prism_canvas_farbler`*, `webgl/prism_webgl_limits`*, `webgl2/prism_webgl2_shader_precision`*, `webgpu/prism_webgpu_adapter`*, `webgpu_wgsl/prism_webgpu_wgsl_limits`* |
| **Fonts, Layout & Display** | 4 | `fonts/prism_fonts_metrics`*, `rects/prism_client_rects`*, `screen/prism_screen_viewport`*, `keyboard_css/prism_keyboard_css_color` |
| **Timing, Math & Biometrics** | 4 | `timing/prism_performance_timing`*, `math/prism_math_float_precision`*, `cursor_biometrics/prism_cursor_biometrics`, `wasm_simd/prism_wasm_simd_threads` |
| **Network, TLS & WebRTC** | 4 | `tls/prism_tls_ja4_profile`*, `socks5_media_caps/prism_socks5_rfc1929_media_caps`*, `webrtc/prism_webrtc_sdp`*, `webrtc_codec/prism_webrtc_codec_caps`* |
| **Audio, Media & Speech** | 5 | `audio/prism_audio_farbler`, `media/prism_media_devices`, `webcodecs/prism_webcodecs_hardware`, `speech/prism_speech_voices_synth`, `plugins/prism_pdf_plugin_mime` |
| **Storage, Vault & Hardware Gates** | 9 | `storage/prism_storage_quota`*, `autofill_vault/prism_autofill_isolation`, `clipboard/prism_clipboard_notifications`, `geolocation/prism_geolocation_coords`, `sensors/prism_sensor_permission_api`*, `secondary/prism_battery_gamepad_speech`, `peripheral/prism_usb_hid_bluetooth`*, `hardware_bus/prism_nfc_serial_midi_guard`*, `webauthn_fido2/prism_webauthn_fido2_guard` |

---

## 5. Dual-Engine `765`-Patch Series Blueprint (`385` Chromium M159 + `380` Gecko 159)

| Series Segment | Chromium M159 (`engine/chromium_patches/`) | Gecko 159 (`engine/gecko_patches/`) | Architectural Coverage |
| :--- | :--- | :--- | :--- |
| **Core & Cross-Layer Foundation** | `0001`–`0100` (100) | `0001`–`0100` (100) | Profile loader, process propagation, JA4/HTTP2/QUIC, Canvas/WebGL/WebGPU/Audio determinism, fonts, screen, WebRTC, isolated-world CDP/BiDi |
| **Extended DOM, Media & Storage** | `0101`–`0260` (160) | `0101`–`0255` (155) | WebGL2/WebGPU limits, Intl/Locale parity, CSS media queries (`prefers-*`, gamut, pointer), Client Hints, Worker/ServiceWorker cross-realm coherence |
| **FPI, Hardware Bus & Tor/Wayfern Base** | `0261`–`0325` (65) | `0256`–`0320` (65) | Network/storage FPI partitioning, WebUSB/HID/Bluetooth/Serial/MIDI/NFC/XR gates, bundled OS font registry (`0321`/`0316`), portable key derivation (`0322`/`0317`), letterboxing (`0323`/`0318`), shader cache warmup (`0324`/`0319`), telemetry guard (`0325`/`0320`) |
| **Team 1 Wave 1 Expansion (`+30`)** | `0326`–`0340` (+15) | `0321`–`0335` (+15) | HSTS/TLS ticket/Alt-Svc FPI, RFP CSS media & screen orientation, cross-OS font fallback, WebGL/WebGPU/OffscreenCanvas, WebRTC mDNS, RAF/pointer coarsening, IndexedDB/connection/portable cookie DB key |
| **Team 1 Wave 2 Expansion (`+30`)** | `0341`–`0355` (+15) | `0336`–`0350` (+15) | DNS/HTTP/OCSP/ServiceWorker FPI, NEL suppression, WebGL2 shader precision coherence, WebAudio FFT floor, SVG subpixel quantization, Speech/Gamepad/PDF/Intl/Clipboard/WebAuthn/Keyboard hygiene |
| **Team 1 Wave 3 Expansion (`+30`)** | `0356`–`0370` (+15) | `0351`–`0365` (+15) | SSL client-cert, CORS preflight, `BroadcastChannel`, `SharedWorker`, HTTP auth, WebLocks FPI; `hardwareConcurrency`, `deviceMemory`, `ResourceTiming`, `Geolocation` coarsening; `measureText`, WebGL extensions, `AudioContext` `baseLatency`, bundled-only `FontFaceSet.check` |
| **Verified Wave 3 Baseline** | **`370` patches** | **`365` patches** | **`735` verified clean-room patches (`series.txt` + `series`)** |
| **Team 1 Wave 4 Expansion (`+30`)** | `0371`–`0385` (+15) | `0366`–`0380` (+15) | **FPI Partitioning** (`0371`–`0376` / `0366`–`0371`): preconnect, HTTP/2 coalescing/pool, `103 Early Hints`, `SpeculationRules`, `NavigationPreload`, `sendBeacon`; **Surface & Peripheral Guards** (`0377`–`0380` / `0372`–`0375`): `ScreenDetails`, `IdleDetection`, `LocalFontAccess`, unified peripheral bus; **Wayfern-Inspired Native Patterns** (`0381`–`0385` / `0376`–`0380`): WebGL2 transform feedback, WebGPU timestamp coarsening, canvas `ImageData` alpha premul coherence, WebRTC RTP header order, CSS font metrics ascent/descent anchoring |
| **Team 1 Wave 4 Target Total** | **`385` patches** | **`380` patches** | **`765` unified clean-room dual-engine patches** |

### Wave 4 Slot Allocation Detail (`+15` Chromium M159 / `+15` Gecko 159)

| Wave 4 Slot | Chromium M159 Patch Target | Gecko 159 Patch Target | Subsystem & Invariant |
| :---: | :--- | :--- | :--- |
| **1** | `0371` (`net/socket/client_socket_pool_manager.cc`) | `0366` (`netwerk/protocol/http/nsHttpConnectionMgr.cpp`) | Preconnect socket-warmup FPI + `(profile_id, proxy_chain_id)` partitioning |
| **2** | `0372` (`net/spdy/spdy_session_pool.cc`) | `0367` (`netwerk/protocol/http/Http2Session.cpp`) | HTTP/2 session-pool & connection-coalescing FPI partitioning |
| **3** | `0373` (`content/browser/loader/early_hints_manager.cc`) | `0368` (`netwerk/protocol/http/EarlyHintPreloader.cpp`) | `103 Early Hints` preload cache FPI keying & cross-site redirect flush |
| **4** | `0374` (`content/browser/preloading/prefetch/` & `prerender/`) | `0369` (`uriloader/prefetch/nsPrefetchService.cpp`) | `SpeculationRules` prefetch/prerender FPI & credentialed-partition guard |
| **5** | `0375` (`content/browser/service_worker/service_worker_main_resource_loader.cc`) | `0370` (`dom/serviceworkers/NavigationPreloadManager.cpp`) | ServiceWorker `NavigationPreload` FPI storage-key & proxy-chain isolation |
| **6** | `0376` (`content/browser/loader/keep_alive_url_loader_service.cc`) | `0371` (`dom/base/Navigator.cpp` & `netwerk/protocol/http/nsHttpChannel.cpp`) | `navigator.sendBeacon()` keepalive FPI & top-level-site credential pinning |
| **7** | `0377` (`third_party/blink/renderer/modules/screen_enumeration/`) | `0372` (`dom/base/nsScreen.cpp` & `widget/nsScreenManager.cpp`) | `ScreenDetails` single-anchored virtual display guard (`ScreenViewportMetrics`) |
| **8** | `0378` (`third_party/blink/renderer/modules/idle/idle_detector.cc`) | `0373` (`dom/idle/IdleService.cpp`) | `IdleDetection` profile-scoped permission & host lock-state isolation guard |
| **9** | `0379` (`third_party/blink/renderer/modules/font_access/font_access.cc`) | `0374` (`gfx/thebes/gfxPlatformFontList.cpp`) | `LocalFontAccess` (`queryLocalFonts`) bundled OS catalog & SFNT sanitization guard |
| **10** | `0380` (`content/browser/usb/`, `hid/`, `bluetooth/`, `serial/`) | `0375` (`dom/midi/`, `dom/webauthn/`, `dom/base/Navigator.cpp`) | Unified peripheral bus guard (`PeripheralGateController`, `HardwareBusIsolationGuard`) |
| **11** | `0381` (`third_party/blink/renderer/modules/webgl/webgl2_rendering_context_base.cc`) | `0376` (`dom/canvas/ClientWebGLContext.cpp`) | WebGL2 transform feedback varying limits & deterministic float readback coherence |
| **12** | `0382` (`third_party/blink/renderer/modules/webgpu/gpu_query_set.cc`) | `0377` (`dom/webgpu/QuerySet.cpp` & `gfx/wgpu_bindings/`) | WebGPU `timestamp-query` gating & `MonotonicTimingClamper` timestamp coarsening |
| **13** | `0383` (`third_party/blink/renderer/modules/canvas/canvas2d/base_rendering_context_2d.cc`) | `0378` (`dom/canvas/CanvasRenderingContext2D.cpp`) | Canvas `ImageData` alpha premultiplication round-trip coherence (`max_alpha_delta == 0`) |
| **14** | `0384` (`third_party/blink/renderer/modules/peerconnection/rtc_rtp_sender.cc`) | `0379` (`dom/media/webrtc/jsapi/PeerConnectionImpl.cpp`) | WebRTC `RtpHeaderExtensionCapability` & SDP `a=extmap` canonical ordering |
| **15** | `0385` (`third_party/blink/renderer/platform/fonts/simple_font_data.cc`) | `0380` (`gfx/thebes/gfxFont.cpp` & `layout/generic/nsLineLayout.cpp`) | CSS font metrics ascent/descent anchoring (`OS/2` vs. `hhea` cross-OS parity) |

---

## 6. Clean-Room Compliance & Verification Gates

Every overlay module, patch file, and technical document in Prism Browser must satisfy all six repository CI gates with zero exceptions:

1. **License Purity**: `MIT OR Apache-2.0` SPDX headers across all source and documentation files; zero copyleft dependencies or upstream source copying.
2. **Native-Only Enforcement**: Zero JavaScript preload injection, zero spoofing browser extensions, and zero proprietary DRM build flags (`engine/build/args/*.gn`, `engine/build/mozconfig.*`).
3. **Automated Verification**:
   ```bash
   make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
   ```
   All 35 C++20 overlay modules must compile `-Werror` clean, `tools/verify_patch_series.py` must validate all Chromium M159 (`385`) and Gecko 159 (`380`) series entries once Wave 4 patches land, and `tools/audit_repo_qa.py` must report `0` compliance violations.
