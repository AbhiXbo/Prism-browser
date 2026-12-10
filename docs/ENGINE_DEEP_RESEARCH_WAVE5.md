<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
<!-- Copyright (c) 2026 Prism Browser Contributors. -->

# Prism Browser — Team 1 Engine Wave 5 Deep Research & Clean-Room Architectural Mapping

> **License:** `MIT OR Apache-2.0` (100% Clean-Room Native C++20 Technical Reference)
> **Scope:** Team 1 Wave 5 architectural mapping across Tor Browser–inspired networking and header First-Party Isolation / Resist Fingerprinting (`WebSocket`, Server-Sent Events `EventSource`, `Accept-Language`, `Referer`, and `Client-Hints` `Accept-CH`/`Sec-CH-UA-*`), RFP hardware/session surface guards (`Battery`, `Vibration`, `WakeLock`, `EyeDropper`, and `window.history.length`), Wayfern-inspired rendering and encoding determinism (`WebGL` color-space, `WebGPU` preferred canvas-format, and Canvas `PNG`-filter determinism), and C++20 overlay expansions (`prism::ua` and `prism::canvas`). Maps to Prism Browser's **35 C++20 overlay modules** (`engine/src_overlay/prism/`, compiled into `engine/ffi/libprism_engine.so`) and the **`795`-patch dual-engine series** (**`400` Chromium M159 milestone** + **`395` Gecko 159**; expanding the verified Wave 4 `765`-patch baseline of `385` Chromium M159 + `380` Gecko 159 by `+15` per engine).
> **Invariants:** Zero JavaScript fingerprint injection, zero proprietary DRM, zero copyleft code, zero stock-browser faking. All invariants are enforced natively in C++20 via `--prism-profile=<path/to/prism_profile.json>` and anchored to verified real-device captures (`corpus/anchors/`, `44` physical device anchor profiles).

---

## 1. Upstream & Pattern-to-Prism Wave 5 Architectural Mapping

| Source / Pattern | Core Mechanism | Prism C++20 Overlay Modules (`engine/src_overlay/prism/`) | Chromium M159 Patches | Gecko 159 Patches |
| :--- | :--- | :--- | :--- | :--- |
| **Tor Browser — WebSocket FPI & Upgrade Coherence** | Composite `(profile_id, NetworkAnonymizationKey / OriginAttributes, proxy_chain_id)` keying for `ws://`/`wss://` handshakes, upgrade socket pools, and canonical upgrade header ordering | `profile_loader`, `tls`, `socks5_media_caps` | `0053`, `0371`–`0372`, `0386` (Wave 5) | `0045`, `0366`, `0368`, `0381` (Wave 5) |
| **Tor Browser — SSE (`EventSource`) FPI Isolation** | Strict partition-key isolation for `EventSource` persistent streams, `Last-Event-ID` reconnect state, and cross-site credentialed SSE connection reuse | `profile_loader`, `tls`, `storage` | `0342`, `0372`, `0387` (Wave 5) | `0337`, `0368`, `0382` (Wave 5) |
| **Tor Browser — `Accept-Language` FPI/RFP Coherence** | Profile-anchored `Accept-Language` q-value serialization (`LocaleProfile`, `AcceptLanguageEntry`) synchronized identically across HTTP navigation, subresources, workers, and `navigator.languages` | `intl`, `profile_loader` | `0048`, `0091`, `0159`, `0388` (Wave 5) | `0041`, `0085`, `0154`, `0251`, `0383` (Wave 5) |
| **Tor Browser — `Referer` FPI/RFP Trimming** | Cross-site `strict-origin-when-cross-origin` / FPI-bounded `Referer` path-and-query stripping across navigations, redirects, beacons, and subresource fetches without leaking cross-partition paths | `profile_loader`, `tls`, `storage` | `0099`, `0376`, `0389` (Wave 5) | `0093`, `0380`, `0384` (Wave 5) |
| **Tor Browser — Client-Hints FPI/RFP Partitioning** | Double-keyed `(profile_id, top_level_site, origin)` `Accept-CH` / `Critical-CH` persistence cache and RFP high-entropy `Sec-CH-UA-*` / `Sec-CH-Prefers-*` gating anchored to `UserAgentMetadata` | `ua`, `screen`, `keyboard_css` | `0043`, `0073`, `0089`, `0114`, `0119`, `0124`, `0256`–`0260`, `0390` (Wave 5) | `0109`, `0114`, `0119`, `0167`, `0385` (Wave 5) |
| **Tor Browser — Battery Status RFP Guard** | Profile-anchored `BatterySpoofer` (`BatteryStatus`, `DeviceFormFactor`) enforcing deterministic desktop-charging or quantized mobile-discharge curves with zero host ACPI/SMBus leakage | `secondary`, `profile_loader` | `0021`, `0164`, `0304`, `0391` (Wave 5) | `0159`, `0299`, `0386` (Wave 5) |
| **Tor Browser — Vibration API RFP Guard** | Form-factor-aware `navigator.vibrate()` RFP suppression on desktop profiles and bounded user-activation gating on mobile profiles (`PrismSensorPermissionApi`) | `sensors`, `secondary` | `0021`, `0392` (Wave 5) | `0205`, `0387` (Wave 5) |
| **Tor Browser — Screen WakeLock RFP Guard** | Profile-scoped `WakeLockSentinel` permission and visibility-state isolation preventing cross-origin power-state probing and host sleep-timer inference | `sensors`, `profile_loader` | `0118`, `0195`, `0310`, `0393` (Wave 5) | `0113`, `0190`, `0204`, `0305`, `0388` (Wave 5) |
| **Tor Browser — EyeDropper RFP Guard** | Strict user-gesture, top-level-frame, and profile-isolated gating for `EyeDropper.open()` preventing cross-origin screen-pixel exfiltration and host color-picker enumeration | `sensors`, `screen`, `clipboard` | `0128`, `0212`, `0314`, `0394` (Wave 5) | `0309`, `0389` (Wave 5) |
| **Tor Browser — `History.length` RFP Guard** | Per-top-level-site / FPI-scoped clamping of `window.history.length` so cross-site navigations cannot infer prior browsing session depth or tab reuse history | `storage`, `profile_loader` | `0105`, `0395` (Wave 5) | `0099`, `0390` (Wave 5) |
| **Wayfern-Inspired — WebGL Color-Space Determinism** | Profile-anchored `drawingBufferColorSpace` / `unpackColorSpace` (`srgb`, `display-p3`) transfer matrices and canonical color-conversion rounding across `texImage2D` and `readPixels` | `webgl`, `webgl2`, `math` | `0010`, `0071`, `0093`, `0396` (Wave 5) | `0003`, `0087`, `0391` (Wave 5) |
| **Wayfern-Inspired — WebGPU Canvas-Format Determinism** | OS-and-backend-anchored `GPU.getPreferredCanvasFormat()` (`bgra8unorm` vs. `rgba8unorm`) and swap-chain alpha/view-format coherence aligned with `GPUAdapterInfo` | `webgpu`, `webgpu_wgsl` | `0011`, `0058`, `0131`, `0333`, `0397` (Wave 5) | `0008`, `0056`, `0126`, `0328`, `0392` (Wave 5) |
| **Wayfern-Inspired — Canvas PNG-Filter Determinism** | Deterministic PNG scanline filter selection (`None`/`Sub`/`Up`/`Average`/`Paeth`), fixed zlib compression parameters, and stripped host `iCCP`/`sRGB`/`gAMA` metadata chunks in `toDataURL()` / `toBlob()` | `canvas`, `math` | `0009`, `0077`, `0140`, `0378`, `0398` (Wave 5) | `0007`, `0071`, `0135`, `0373`, `0393` (Wave 5) |
| **C++20 Overlay Expansion — `prism::ua`** | Extended `prism::ua` with partitioned `Accept-CH` hint filtering, RFC 8941 structured-header validation, and cross-realm `Sec-CH-UA-*` / `NavigatorUADataSnapshot` parity verification | `ua`, `intl`, `profile_loader` | `0043`, `0066`, `0172`, `0399` (Wave 5) | `0061`, `0083`, `0167`, `0394` (Wave 5) |
| **C++20 Overlay Expansion — `prism::canvas`** | Extended `prism::canvas::CanvasFarbler` with color-space transfer canonicalization, PNG encoder filter-mode determinism, and main-thread/`OffscreenCanvas`/Worker digest parity | `canvas`, `webgl`, `math` | `0009`, `0032`, `0335`, `0378`, `0400` (Wave 5 Milestone) | `0007`, `0024`, `0330`, `0373`, `0395` (Wave 5) |

---

## 2. Tor Browser Wave 5 Clean-Room Networking & Header FPI/RFP Adaptations

Building on Wave 1 (HSTS/TLS ticket/Alt-Svc FPI), Wave 2 (DNS/HTTP/OCSP/ServiceWorker FPI, NEL suppression), Wave 3 (SSL client-cert, CORS preflight, `BroadcastChannel`, `SharedWorker`, HTTP auth, WebLocks FPI), and Wave 4 (preconnect, HTTP/2 coalescing, `103 Early Hints`, `SpeculationRules`, `NavigationPreload`, `sendBeacon` FPI), Wave 5 closes persistent streaming transport channels and HTTP request-header side channels natively in C++20:

### 2.1 Streaming Transports & Request-Header FPI/RFP (`0386`–`0390` Chromium / `0381`–`0385` Gecko)

1. **WebSocket FPI & Handshake Coherence (`0386` Chromium / `0381` Gecko)**:
   - Persistent `ws://`/`wss://` connections bypass standard HTTP cache lookups but still share underlying DNS, TLS session tickets, proxy tunnels, and HTTP/2 extended-CONNECT (`RFC 8441`) sessions if not keyed by top-level site. Additionally, `Sec-WebSocket-Extensions` and upgrade header ordering can expose host OS or proxy-stack differences.
   - Extending `0053`/`0371`–`0372` (Chromium) and `0045`/`0366`/`0368` (Gecko), Wave 5 keys `net::WebSocketChannel` / `WebSocketBasicHandshakeStream` (Chromium) and `net::WebSocketChannel` / `Http2WebSocketStream` (Gecko) strictly by `(profile_id, NetworkAnonymizationKey / OriginAttributes, proxy_chain_id)` and enforces canonical RFC 6455 upgrade header ordering synchronized with `prism::tls::TlsHttp2Profile`.
2. **Server-Sent Events (`EventSource` / SSE) FPI Isolation (`0387` Chromium / `0382` Gecko)**:
   - `EventSource` holds long-lived `text/event-stream` HTTP/1.1 or HTTP/2 streams and automatically replays `Last-Event-ID` across transient disconnects. If an SSE connection shares an unpartitioned connection pool or credential scope across first-party contexts, `Last-Event-ID` and connection-limit contention act as a cross-site tracking vector.
   - Wave 5 isolates `EventSource` stream pools (`blink::EventSource` / `net::URLRequest` in Chromium; `mozilla::dom::EventSource` / `nsHttpChannel` in Gecko) by `(profile_id, top_level_site, frame_origin, proxy_chain_id)` and prevents `Last-Event-ID` state or credentialed reconnects from bridging FPI boundaries.
3. **`Accept-Language` FPI/RFP Coherence (`0388` Chromium / `0383` Gecko)**:
   - Host OS locale settings, secondary keyboard layouts, and regional subtags frequently leak through the HTTP `Accept-Language` header or diverge from `navigator.language`, `navigator.languages`, and `Intl.*.resolvedOptions().locale` across subframes and workers.
   - Backed by `prism::intl` (`engine/src_overlay/prism/intl/prism_intl_collator_locale.{h,cc}`: `LocaleProfile`, `AcceptLanguageEntry`, `ParityResult`, `ParityError`), Wave 5 extends `0048`/`0091`/`0159` (Chromium) and `0041`/`0085`/`0154`/`0251` (Gecko) to serialize canonical q-weighted `Accept-Language` headers exclusively from the active profile anchor, enforcing zero drift between HTTP headers, main-thread JS, and dedicated/shared/service workers.
4. **`Referer` FPI/RFP Trimming (`0389` Chromium / `0384` Gecko)**:
   - Unconstrained `Referer` headers leak full document paths, query parameters, and cross-site navigation chains across origins—undermining First-Party Isolation even when cookies and caches are partitioned.
   - Extending `0099`/`0376` (Chromium) and `0093`/`0380` (Gecko), Wave 5 enforces an FPI-aware `Referer` policy ceiling (`strict-origin-when-cross-origin` with optional cross-site origin-only/empty downgrade under strict profile tiers) in `net::URLRequestJob::ComputeReferrerForPolicy()` (Chromium) and `mozilla::dom::ReferrerInfo` (Gecko), covering redirects, subresources, `EventSource`, and `sendBeacon`.
5. **Client-Hints (`Accept-CH` / `Critical-CH` / `Sec-CH-UA-*`) FPI/RFP Partitioning (`0390` Chromium / `0385` Gecko)**:
   - Origins can opt into high-entropy Client Hints via `Accept-CH` and `Critical-CH` response headers; if the browser persists `Accept-CH` opt-in state in a global per-origin store, a third-party tracker can use Client-Hints presence as a cross-site supercookie (HSTS-style bit-flagging).
   - Backed by `prism::ua` (`engine/src_overlay/prism/ua/prism_ua_metadata.{h,cc}`: `UserAgentMetadata`, `HttpClientHintHeaders`, `VerifyHttpJsParity()`), Wave 5 partitions `ClientHintsControllerDelegate` persistence (Chromium) and Gecko `Accept-CH` hint caches by `(profile_id, top_level_site, origin)`, blocks unpartitioned third-party `Critical-CH` restart loops, and guarantees every emitted `Sec-CH-UA-*` header matches `navigator.userAgentData` verbatim.

---

## 3. Tor Browser Wave 5 RFP Surface & Session Guards

Wave 5 hardens five remaining Web APIs that expose host hardware power state, haptic capabilities, screen-pixel contents, or cross-site navigation depth (`0391`–`0395` Chromium / `0386`–`0390` Gecko):

1. **Battery Status API RFP Guard (`0391` Chromium / `0386` Gecko)**:
   - `navigator.getBattery()` exposes `charging`, `chargingTime`, `dischargingTime`, and high-resolution `level` readings that act as a short-term cross-origin hardware identifier across tabs.
   - Backed by `prism::fingerprint::BatterySpoofer` (`engine/src_overlay/prism/secondary/prism_battery_gamepad_speech.{h,cc}`: `BatteryStatus`, `DeviceFormFactor`, `ProfileConfig`), Wave 5 extends `0021`/`0164`/`0304` (Chromium) and `0159`/`0299` (Gecko) to emit deterministic desktop AC-charging state (`charging = true`, `level = 1.0`, `chargingTime = 0`, `dischargingTime = Infinity`) on desktop anchors and monotonically quantized, profile-seeded discharge buckets on mobile anchors—completely decoupled from host OS power-supply syscalls.
2. **Vibration API RFP Guard (`0392` Chromium / `0387` Gecko)**:
   - `navigator.vibrate()` return values, timing behavior, and feature availability distinguish mobile handsets from desktop systems and can be abused for cross-frame timing probes.
   - Backed by `prism::sensors::PrismSensorPermissionApi` and `prism::fingerprint::DeviceFormFactor`, Wave 5 enforces form-factor-coherent `navigator.vibrate()` behavior: deterministic no-op suppression on desktop profiles and strict transient user-activation + top-level-frame gating on mobile profiles, blocking background iframe vibration calls.
3. **Screen WakeLock RFP Guard (`0393` Chromium / `0388` Gecko)**:
   - `navigator.wakeLock.request('screen')` interacts with OS power-management daemons and emits `release` events synchronized with host display-sleep or tab-occlusion transitions, enabling side-channel correlation of user presence across sites.
   - Backed by `prism::sensors::PrismSensorPermissionApi` (`PermissionName`, `PermissionState`, `PrivacyPolicyTier`), Wave 5 extends `0118`/`0195`/`0310` (Chromium) and `0113`/`0190`/`0204`/`0305` (Gecko) to enforce profile-scoped permission isolation, reject cross-origin/non-active-document lock requests, and decouple sentinel release timing from host OS idle/screensaver interrupts.
4. **EyeDropper API RFP Guard (`0394` Chromium / `0389` Gecko)**:
   - `new EyeDropper().open()` invokes an OS-level screen-color sampling loop that can probe pixels outside the browser viewport (revealing desktop wallpaper, window-manager chrome, or host display ICC color transforms) and exposes API presence differences across desktop OSes.
   - Extending `0128`/`0212`/`0314` (Chromium) and `0309` (Gecko), Wave 5 enforces strict transient user-activation, top-level-browsing-context-only gating, profile-scoped policy denial under hardened privacy tiers, and sRGB-clamped color sampling so host wide-gamut display ICC profiles cannot leak through returned `sRGBHex` values.
5. **`window.history.length` RFP Guard (`0395` Chromium / `0390` Gecko)**:
   - `window.history.length` leaks the total number of prior session-history entries in a tab, allowing a newly visited site to detect whether the user arrived directly, followed a redirect chain, or navigated from a multi-page session on another first-party site.
   - Extending `0105` (Chromium) and `0099` (Gecko) in `prism::storage_quota` / `profile_loader`, Wave 5 clamps `window.history.length` at FPI top-level-site boundaries (resetting the observable depth floor for cross-site navigations to a bounded per-site count), preventing cross-site session-depth correlation while preserving same-site SPA `pushState()`/`replaceState()` navigation integrity.

---

## 4. Wayfern-Inspired Wave 5 Rendering & Encoding Determinism

All three Wave 5 Wayfern-inspired rendering and encoding patterns are implemented from scratch in ISO C++20 (`MIT OR Apache-2.0`) with full Chromium M159 and Gecko 159 parity (`0396`–`0398` Chromium / `0391`–`0393` Gecko):

1. **WebGL Color-Space Determinism (`0396` Chromium / `0391` Gecko)**:
   - `WebGLRenderingContext` / `WebGL2RenderingContext` expose `drawingBufferColorSpace` and `unpackColorSpace` (`"srgb"` vs. `"display-p3"`). Host GPU drivers, ANGLE backends (D3D11, Metal, Vulkan, OpenGL), and OS color-management pipelines apply subtly different sRGB-to-P3 3x3 chromaticity matrices and gamma transfer rounding during `texImage2D()` unpacking and `readPixels()` readback.
   - Combining `prism::webgl` (`engine/src_overlay/prism/webgl/prism_webgl_limits.{h,cc}`: `TargetOs`, `GpuPreset`, `GraphicsBackend`, `WebGlLimits`), `prism::webgl2`, and `prism::math`, Wave 5 extends `0010`/`0071`/`0093` (Chromium) and `0003`/`0087` (Gecko) to anchor supported WebGL color spaces to the profile's display gamut (`srgb` vs. `display-p3`) and apply deterministic canonical transfer-function rounding across texture uploads and framebuffer readbacks.
2. **WebGPU Preferred Canvas-Format Determinism (`0397` Chromium / `0392` Gecko)**:
   - `navigator.gpu.getPreferredCanvasFormat()` returns `"bgra8unorm"` on Windows/macOS/Linux-Vulkan desktops and `"rgba8unorm"` on many Android/GLES-backed mobile devices. A mismatch between `getPreferredCanvasFormat()`, `GPUCanvasContext.configure()` format validation, and the profile's `GPUAdapterInfo` / `OperatingSystem` immediately exposes cross-OS emulation.
   - Backed by `prism::webgpu` (`engine/src_overlay/prism/webgpu/prism_webgpu_adapter.{h,cc}`: `OperatingSystem`, `GraphicsBackend`, `GpuPreset`, `GPUAdapterInfo`, `GPUSupportedLimits`), Wave 5 extends `0011`/`0058`/`0131`/`0333` (Chromium) and `0008`/`0056`/`0126`/`0328` (Gecko) to anchor `getPreferredCanvasFormat()`, supported swap-chain `viewFormats`, and `alphaMode` (`opaque`/`premultiplied`) strictly to the active real-device anchor's OS and graphics backend.
3. **Canvas PNG-Filter & Encoder Determinism (`0398` Chromium / `0393` Gecko)**:
   - Even when two browsers render bit-identical RGBA pixel buffers, `HTMLCanvasElement.toDataURL("image/png")`, `HTMLCanvasElement.toBlob()`, and `OffscreenCanvas.convertToBlob()` can produce divergent PNG byte streams due to platform-specific `libpng` / Skia `SkPngEncoder` filter heuristics (SIMD-dependent `Paeth`/`Average` selection), varying zlib compression levels/window bits, or host ICC color-profile chunk injection (`iCCP`, `cHRM`, `gAMA`).
   - Backed by `prism::canvas::CanvasFarbler` (`engine/src_overlay/prism/canvas/prism_canvas_farbler.{h,cc}`) and `prism::math`, Wave 5 extends `0009`/`0077`/`0140`/`0378` (Chromium) and `0007`/`0071`/`0135`/`0373` (Gecko) to lock PNG scanline filter strategy, zlib compression parameters, and deterministic `sRGB` chunk emission—ensuring bit-identical PNG output digests for a given `(profile_seed, origin)` across host CPU architectures (x86_64 AVX2 vs. ARM64 NEON) and OS builds.

---

## 5. C++20 Overlay Expansions (`prism::ua` & `prism::canvas`)

Wave 5 expands two core C++20 overlay modules inside `engine/src_overlay/prism/` (compiled into `engine/ffi/libprism_engine.so` with `-std=c++20 -Wall -Wextra -Wpedantic -Werror`) to centralize logic shared by both Chromium M159 (`0399`–`0400`) and Gecko 159 (`0394`–`0395`):

### 5.1 `prism::ua` Expansion (`engine/src_overlay/prism/ua/prism_ua_metadata.{h,cc}`)

Building on the existing `PrismProfileConfig`, `UserAgentMetadata`, `HttpClientHintHeaders`, `NavigatorUADataSnapshot`, `GenerateGreaseBrandVersion()`, `GenerateBrandVersionList()`, `BuildUserAgentMetadata()`, `BuildHttpClientHintHeaders()`, `BuildNavigatorUADataSnapshot()`, and `VerifyHttpJsParity()` APIs:

- **Partitioned `Accept-CH` / `Critical-CH` Policy Filter**: Evaluates incoming `Accept-CH` hint tokens against the active `(profile_id, top_level_site, origin)` partition and privacy tier, returning the exact subset of permitted `HttpClientHintHeaders` (`sec_ch_ua`, `sec_ch_ua_mobile`, `sec_ch_ua_platform`, `sec_ch_ua_full_version_list`, `sec_ch_ua_platform_version`, `sec_ch_ua_arch`, `sec_ch_ua_bitness`, `sec_ch_ua_model`, `sec_ch_ua_wow64`, `sec_ch_ua_form_factors`) without leaking unrequested high-entropy fields.
- **RFC 8941 Structured-Header & GREASE Milestone Coherence**: Extends `SerializeStructuredString()`, `SerializeStructuredBoolean()`, `SerializeBrandVersionList()`, and `SerializeStringList()` to validate M159 GREASE brand-slot permutation invariants and ensure deterministic cross-realm parity across main documents, `<iframe>` subframes, dedicated/shared workers, and ServiceWorkers (`VerifyHttpJsParity()`).
- **Accept-Language & Navigator Locale Handshake**: Cross-validates `UserAgentMetadata` platform/form-factor tokens against `prism::intl::LocaleProfile` so HTTP navigation headers (`User-Agent`, `Sec-CH-UA-*`, `Accept-Language`) never contradict one another.

### 5.2 `prism::canvas` Expansion (`engine/src_overlay/prism/canvas/prism_canvas_farbler.{h,cc}`)

Building on the existing `CanvasFarbler`, `CanvasSurface` (`kMainThreadCanvas`, `kOffscreenCanvas`, `kWebWorker`), `FarbleConfig`, `FarbleKey`, `PixelBufferView`, `MutablePixelBufferView`, `BufferDigest`, `FarbleStats`, `VisualDeltaReport`, `CrossOriginReport`, `DeriveKey()`, `FarbleInPlace()`, `ComputeBufferDigest()`, `VerifyVisualDelta()`, and `VerifyCrossOriginUnlinkability()` APIs:

- **Color-Space-Aware Pixel Pipeline**: Adds canonical sRGB / Display-P3 transfer-curve quantization prior to `FarbleInPlace()`, preserving `VisualDeltaReport::max_alpha_delta == 0` and bounded RGB delta across both `CanvasRenderingContext2D` and WebGL/OffscreenCanvas readback paths.
- **Deterministic PNG Scanline Filter & Encoder Profile**: Defines canonical PNG filter-selection rules and encoder configuration descriptors consumed by Chromium `SkPngEncoder` (`0398`/`0400`) and Gecko `nsPNGEncoder` (`0393`/`0395`), eliminating SIMD/zlib encoder variance across x86_64 and ARM64 hosts.
- **Cross-Realm Digest Verification**: Guarantees identical `BufferDigest` (`hi`/`lo` 128-bit FNV-1a/SplitMix64 digest) across `kMainThreadCanvas`, `kOffscreenCanvas`, and `kWebWorker` for the same `(profile_seed, origin)` while verifying `CrossOriginReport::unlinkable == true` across distinct first-party origins.

---

## 6. Complete 35 C++20 Overlay Module Map (`engine/src_overlay/prism/`)

All 35 modules compile cleanly under `-std=c++20 -Wall -Wextra -Wpedantic -Werror` into `engine/ffi/libprism_engine.so` and are shared identically by Chromium M159 and Gecko 159 patches (`*` denotes primary Wave 5 architectural touchpoints):

| Domain | Count | Overlay Modules (`engine/src_overlay/prism/<dir>/<file>.cc`) |
| :--- | :---: | :--- |
| **Core Loader & Identity** | 4 | `profile_loader/prism_profile_loader`*, `ua/prism_ua_metadata`*, `intl/prism_intl_collator_locale`*, `timezone/prism_timezone_icu` |
| **Graphics, Canvas & GPU** | 5 | `canvas/prism_canvas_farbler`*, `webgl/prism_webgl_limits`*, `webgl2/prism_webgl2_shader_precision`*, `webgpu/prism_webgpu_adapter`*, `webgpu_wgsl/prism_webgpu_wgsl_limits`* |
| **Fonts, Layout & Display** | 4 | `fonts/prism_fonts_metrics`, `rects/prism_client_rects`, `screen/prism_screen_viewport`*, `keyboard_css/prism_keyboard_css_color`* |
| **Timing, Math & Biometrics** | 4 | `timing/prism_performance_timing`, `math/prism_math_float_precision`*, `cursor_biometrics/prism_cursor_biometrics`, `wasm_simd/prism_wasm_simd_threads` |
| **Network, TLS & WebRTC** | 4 | `tls/prism_tls_ja4_profile`*, `socks5_media_caps/prism_socks5_rfc1929_media_caps`*, `webrtc/prism_webrtc_sdp`, `webrtc_codec/prism_webrtc_codec_caps` |
| **Audio, Media & Speech** | 5 | `audio/prism_audio_farbler`, `media/prism_media_devices`, `webcodecs/prism_webcodecs_hardware`, `speech/prism_speech_voices_synth`, `plugins/prism_pdf_plugin_mime` |
| **Storage, Vault & Hardware Gates** | 9 | `storage/prism_storage_quota`*, `autofill_vault/prism_autofill_isolation`, `clipboard/prism_clipboard_notifications`*, `geolocation/prism_geolocation_coords`, `sensors/prism_sensor_permission_api`*, `secondary/prism_battery_gamepad_speech`*, `peripheral/prism_usb_hid_bluetooth`, `hardware_bus/prism_nfc_serial_midi_guard`, `webauthn_fido2/prism_webauthn_fido2_guard` |

---

## 7. Dual-Engine `795`-Patch Series Blueprint (`400` Chromium M159 Milestone + `395` Gecko 159)

| Series Segment | Chromium M159 (`engine/chromium_patches/`) | Gecko 159 (`engine/gecko_patches/`) | Architectural Coverage |
| :--- | :--- | :--- | :--- |
| **Core & Cross-Layer Foundation** | `0001`–`0100` (100) | `0001`–`0100` (100) | Profile loader, process propagation, JA4/HTTP2/QUIC, Canvas/WebGL/WebGPU/Audio determinism, fonts, screen, WebRTC, isolated-world CDP/BiDi |
| **Extended DOM, Media & Storage** | `0101`–`0260` (160) | `0101`–`0255` (155) | WebGL2/WebGPU limits, Intl/Locale parity, CSS media queries (`prefers-*`, gamut, pointer), Client Hints, Worker/ServiceWorker cross-realm coherence |
| **FPI, Hardware Bus & Tor/Wayfern Base** | `0261`–`0325` (65) | `0256`–`0320` (65) | Network/storage FPI partitioning, WebUSB/HID/Bluetooth/Serial/MIDI/NFC/XR gates, bundled OS font registry (`0321`/`0316`), portable key derivation (`0322`/`0317`), letterboxing (`0323`/`0318`), shader cache warmup (`0324`/`0319`), telemetry guard (`0325`/`0320`) |
| **Team 1 Wave 1 Expansion (`+30`)** | `0326`–`0340` (+15) | `0321`–`0335` (+15) | HSTS/TLS ticket/Alt-Svc FPI, RFP CSS media & screen orientation, cross-OS font fallback, WebGL/WebGPU/OffscreenCanvas, WebRTC mDNS, RAF/pointer coarsening, IndexedDB/connection/portable cookie DB key |
| **Team 1 Wave 2 Expansion (`+30`)** | `0341`–`0355` (+15) | `0336`–`0350` (+15) | DNS/HTTP/OCSP/ServiceWorker FPI, NEL suppression, WebGL2 shader precision coherence, WebAudio FFT floor, SVG subpixel quantization, Speech/Gamepad/PDF/Intl/Clipboard/WebAuthn/Keyboard hygiene |
| **Team 1 Wave 3 Expansion (`+30`)** | `0356`–`0370` (+15) | `0351`–`0365` (+15) | SSL client-cert, CORS preflight, `BroadcastChannel`, `SharedWorker`, HTTP auth, WebLocks FPI; `hardwareConcurrency`, `deviceMemory`, `ResourceTiming`, `Geolocation` coarsening; `measureText`, WebGL extensions, `AudioContext` `baseLatency`, bundled-only `FontFaceSet.check` |
| **Team 1 Wave 4 Expansion (`+30`)** | `0371`–`0385` (+15) | `0366`–`0380` (+15) | Preconnect, HTTP/2 coalescing/pool, `103 Early Hints`, `SpeculationRules`, `NavigationPreload`, `sendBeacon` FPI; `ScreenDetails`, `IdleDetection`, `LocalFontAccess`, unified peripheral bus; WebGL2 transform feedback, WebGPU timestamp coarsening, canvas `ImageData` alpha premul coherence, WebRTC RTP header order, CSS font metrics ascent/descent anchoring |
| **Verified Wave 4 Baseline** | **`385` patches** | **`380` patches** | **`765` verified clean-room patches (`series.txt` + `series`)** |
| **Team 1 Wave 5 Expansion (`+30`)** | `0386`–`0400` (+15) | `0381`–`0395` (+15) | **Network & Header FPI/RFP** (`0386`–`0390` / `0381`–`0385`): WebSocket, SSE (`EventSource`), `Accept-Language`, `Referer`, Client-Hints (`Accept-CH`/`Sec-CH-UA-*`); **RFP Surface & Session Guards** (`0391`–`0395` / `0386`–`0390`): Battery, Vibration, WakeLock, EyeDropper, `window.history.length`; **Rendering Determinism & C++20 Overlay Expansions** (`0396`–`0400` / `0391`–`0395`): WebGL color-space, WebGPU canvas-format, PNG-filter determinism, `prism::ua` overlay expansion, `prism::canvas` overlay expansion |
| **Team 1 Wave 5 Target Total** | **`400` patches (Milestone)** | **`395` patches** | **`795` unified clean-room dual-engine patches** |

### Wave 5 Slot Allocation Detail (`+15` Chromium M159 / `+15` Gecko 159)

| Wave 5 Slot | Chromium M159 Patch Target | Gecko 159 Patch Target | Subsystem & Invariant |
| :---: | :--- | :--- | :--- |
| **1** | `0386` (`net/websockets/websocket_channel.cc`) | `0381` (`netwerk/protocol/websocket/WebSocketChannel.cpp`) | WebSocket upgrade socket-pool FPI & canonical RFC 6455 header ordering |
| **2** | `0387` (`third_party/blink/renderer/modules/eventsource/event_source.cc`) | `0382` (`dom/base/EventSource.cpp`) | Server-Sent Events (`EventSource` / SSE) FPI & `Last-Event-ID` partition isolation |
| **3** | `0388` (`net/http/http_util.cc` & `content/browser/loader/`) | `0383` (`netwerk/protocol/http/nsHttpHandler.cpp`) | `Accept-Language` q-value RFP canonicalization & `navigator.languages` parity |
| **4** | `0389` (`net/url_request/url_request_job.cc`) | `0384` (`dom/security/ReferrerInfo.cpp`) | `Referer` cross-site FPI/RFP path-and-query trimming across navigations & beacons |
| **5** | `0390` (`content/browser/client_hints/client_hints.cc`) | `0385` (`netwerk/protocol/http/nsHttpChannel.cpp`) | Client-Hints (`Accept-CH` / `Critical-CH`) double-key FPI cache & `Sec-CH-UA-*` RFP gating |
| **6** | `0391` (`third_party/blink/renderer/modules/battery/battery_manager.cc`) | `0386` (`dom/battery/BatteryManager.cpp`) | Battery Status API RFP guard (`BatterySpoofer` desktop AC / mobile quantized curves) |
| **7** | `0392` (`third_party/blink/renderer/modules/vibration/vibration_controller.cc`) | `0387` (`dom/base/Navigator.cpp`) | Vibration API RFP guard (desktop no-op suppression & mobile user-activation gate) |
| **8** | `0393` (`third_party/blink/renderer/modules/wake_lock/wake_lock_sentinel.cc`) | `0388` (`dom/wakelock/WakeLockSentinel.cpp`) | Screen WakeLock RFP guard (profile-scoped permission & host sleep-state decoupling) |
| **9** | `0394` (`third_party/blink/renderer/modules/eyedropper/eye_dropper.cc`) | `0389` (`dom/base/Navigator.cpp` & `widget/nsColorPicker.cpp`) | EyeDropper RFP guard (top-level user-gesture gate & sRGB-clamped sampling) |
| **10** | `0395` (`third_party/blink/renderer/core/frame/history.cc`) | `0390` (`docshell/shistory/nsSHistory.cpp`) | `window.history.length` RFP guard (FPI top-level-site session-depth clamping) |
| **11** | `0396` (`third_party/blink/renderer/modules/webgl/webgl_rendering_context_base.cc`) | `0391` (`dom/canvas/ClientWebGLContext.cpp`) | WebGL `drawingBufferColorSpace` / `unpackColorSpace` transfer-matrix determinism |
| **12** | `0397` (`third_party/blink/renderer/modules/webgpu/gpu.cc`) | `0392` (`dom/webgpu/Instance.cpp` & `dom/webgpu/CanvasContext.cpp`) | WebGPU `getPreferredCanvasFormat()` & swap-chain format OS/backend determinism |
| **13** | `0398` (`third_party/blink/renderer/platform/image-encoders/image_encoder.cc`) | `0393` (`image/encoders/png/nsPNGEncoder.cpp`) | Canvas PNG-filter strategy, zlib parameters & metadata chunk determinism |
| **14** | `0399` (`third_party/blink/common/user_agent/user_agent_metadata.cc`) | `0394` (`netwerk/protocol/http/nsHttpHandler.cpp` & `dom/base/Navigator.cpp`) | `prism::ua` C++20 overlay integration (partitioned `Accept-CH` & `Sec-CH-UA-*` parity) |
| **15** | `0400` (`third_party/blink/renderer/modules/canvas/canvas2d/base_rendering_context_2d.cc`) | `0395` (`dom/canvas/CanvasRenderingContext2D.cpp` & `dom/canvas/OffscreenCanvas.cpp`) | `prism::canvas` C++20 overlay integration (color-space / PNG-filter / Worker parity; **400 Chromium M159 Milestone**) |

---

## 8. Clean-Room Compliance & Verification Gates

Every overlay module, patch file, and technical document in Prism Browser must satisfy all six repository CI gates with zero exceptions:

1. **License Purity**: `MIT OR Apache-2.0` SPDX headers across all source and documentation files; zero copyleft dependencies or upstream source copying.
2. **Native-Only Enforcement**: Zero JavaScript preload injection, zero spoofing browser extensions, and zero proprietary DRM build flags (`engine/build/args/*.gn`, `engine/build/mozconfig.*`).
3. **Automated Verification**:
   ```bash
   make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
   ```
   All 35 C++20 overlay modules (including the Wave 5 `prism::ua` and `prism::canvas` expansions) must compile `-Werror` clean, `tools/verify_patch_series.py` must validate all Chromium M159 (`400` milestone) and Gecko 159 (`395`) series entries once Wave 5 patches land, and `tools/audit_repo_qa.py` must report `0` compliance violations.
