<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
<!-- Copyright (c) 2026 Prism Browser Contributors. -->

# Prism Browser — Team 1 Engine Wave 2 Deep Research & Clean-Room Architectural Mapping

> **License:** `MIT OR Apache-2.0` (100% Clean-Room Native C++20 Technical Reference)
> **Scope:** Team 1 Wave 2 architectural mapping from Tor Browser (DNS/HTTP/OCSP/ServiceWorker First-Party Isolation, NEL suppression, RFP Intl/PDF/Keyboard/Gamepad hygiene) and Wayfern-inspired native patterns (WebGL2 shader precision backend coherence, deterministic WebAudio FFT floor, SVG subpixel quantization) to Prism Browser's **35 C++20 overlay modules** (`engine/src_overlay/prism/`, compiled into `engine/ffi/libprism_engine.so`) and **`705`-patch dual-engine series** (`355` Chromium M159 + `350` Gecko 159; expanding the verified `v0.1.0-alpha.55` Wave 1 `675`-patch baseline of `340` Chromium M159 + `335` Gecko 159 by `+15` per engine).
> **Invariants:** Zero JavaScript fingerprint injection, zero proprietary DRM, zero copyleft code, zero stock-browser faking. All invariants are enforced natively in C++20 via `--prism-profile=<path/to/prism_profile.json>` and anchored to verified real-device captures (`corpus/anchors/`, `215` physical captures).

---

## 1. Upstream & Pattern-to-Prism Wave 2 Architectural Mapping

| Source / Pattern | Core Mechanism | Prism C++20 Overlay Modules (`engine/src_overlay/prism/`) | Chromium M159 Patches | Gecko 159 Patches |
| :--- | :--- | :--- | :--- | :--- |
| **Tor Browser — DNS / HTTP / OCSP / ServiceWorker FPI** | Strict `profile_id` + top-level-site (`NetworkAnonymizationKey` / `OriginAttributes`) partitioning across DNS/DoH/HTTPS/SVCB/ECH caches, HTTP connection pools & disk cache, OCSP stapling/responders, and ServiceWorker registrations | `profile_loader`, `tls`, `storage`, `socks5_media_caps` | `0037`, `0090`, `0094`, `0180`, `0265`, `0268`, `0273`, `0277`, `0326`–`0327`, `0330`, `0341`–`0344` (Wave 2) | `0031`, `0084`, `0088`, `0120`, `0175`, `0255`, `0260`, `0263`, `0268`, `0272`, `0321`–`0322`, `0325`, `0336`–`0339` (Wave 2) |
| **Tor Browser — NEL Suppression** | Hard suppression of `NEL`, `Report-To`, and `Reporting-Endpoints` header ingestion, policy persistence, and out-of-band network error beacon delivery | `tls`, `storage`, `profile_loader` | `0270`, `0325`, `0345` (Wave 2) | `0265`, `0320`, `0340` (Wave 2) |
| **Tor Browser — RFP Intl / PDF / Keyboard / Gamepad Hygiene** | Real-device coherent `Intl.*` resolved options (`12` canonical locales), `navigator.pdfViewerEnabled` / `plugins` / `mimeTypes` (`5` standard PDF plugins, `2` MIME types), `navigator.keyboard` layout maps, and `4`-slot empty/anchored `navigator.getGamepads()` hygiene | `intl`, `timezone`, `plugins`, `keyboard_css`, `secondary`, `ua` | `0021`, `0023`, `0028`, `0061`, `0069`, `0088`, `0091`, `0098`, `0149`, `0151`–`0152`, `0165`, `0193`, `0221`, `0223`, `0233`–`0238`, `0295`, `0346`–`0349` (Wave 2) | `0010`, `0027`, `0054`, `0063`, `0082`, `0085`, `0092`, `0144`, `0146`–`0147`, `0160`, `0188`, `0216`, `0228`–`0233`, `0290`, `0341`–`0344` (Wave 2) |
| **Wayfern-Inspired — WebGL2 Shader Precision Backend Coherence** | Cross-backend (`D3D11`, `Metal`, `RADV/Vulkan`, `Adreno`) coherence across `getShaderPrecisionFormat()`, `CapabilityLimits`, and ANGLE/driver precision promotion so reported shader precision matches physical GPU anchor behavior | `webgl`, `webgl2`, `webgpu`, `webgpu_wgsl` | `0031`, `0035`, `0071`, `0087`, `0092`, `0142`, `0148`, `0158`, `0162`, `0166`, `0226`, `0324`, `0332`, `0350`–`0351` (Wave 2) | `0026`, `0029`, `0065`, `0081`, `0086`, `0137`, `0143`, `0153`, `0157`, `0161`, `0221`, `0319`, `0327`, `0345`–`0346` (Wave 2) |
| **Wayfern-Inspired — Deterministic WebAudio FFT Floor** | Profile-and-origin-seeded deterministic `AnalyserNode` FFT noise floor, subnormal/denormal flushing, and bounded `getFloatFrequencyData()` / `getByteFrequencyData()` clamping (`1e-6f` float epsilon, `0.0625` byte rate) | `audio`, `timing`, `math` | `0012`, `0036`, `0059`, `0072`, `0103`, `0137`, `0169`, `0184`, `0229`, `0293`, `0352`–`0353` (Wave 2) | `0004`, `0030`, `0052`, `0066`, `0097`, `0132`, `0164`, `0179`, `0224`, `0288`, `0347`–`0348` (Wave 2) |
| **Wayfern-Inspired — SVG Subpixel Quantization** | Deterministic seeded subpixel quantization (`<= 0.005 px` envelope) across SVG `getBBox()`, `getComputedTextLength()`, `getSubStringLength()`, and `SVGGeometryElement` path metrics coherent with `DOMRect` and bundled OS font metrics | `rects`, `fonts`, `screen`, `canvas` | `0024`, `0080`, `0127`, `0298`, `0354`–`0355` (Wave 2) | `0016`, `0074`, `0122`, `0293`, `0349`–`0350` (Wave 2) |

---

## 2. Tor Browser Wave 2 Clean-Room Adaptations

Building on Wave 1's RFP, letterboxing, core FPI, and `FontVisibility::Base` foundation, Wave 2 closes the remaining cross-origin side channels and peripheral RFP surfaces natively in C++20 while maintaining real-device anchor fidelity (`corpus/anchors/`, `215` physical captures):

1. **DNS / HTTP / OCSP / ServiceWorker First-Party Isolation (FPI)**:
   - **DNS & ECH/SVCB Partitioning**: Extends Chromium `0037`/`0094`/`0265`/`0273` and Gecko `0031`/`0088`/`0255`/`0260`/`0268` with Wave 2 patches (`0341` Chromium / `0336` Gecko) so every host-resolver cache entry, DoH lookup, `HTTPS`/`SVCB` record, and ECH config key incorporates `(profile_id, top_frame_site, proxy_chain_id)`. Cross-site timing probes cannot detect prior DNS resolution from another first party or profile.
   - **HTTP Cache, Auth & Connection Pool Isolation**: Wave 2 patches (`0342` Chromium / `0337` Gecko) extend HTTP/1.1, HTTP/2, and HTTP/3 socket pools (`0326`–`0327`, `0330` Chromium; `0321`–`0322`, `0325` Gecko) to partition HTTP disk cache keys, `ETag`/`If-Modified-Since` revalidation state, and proxy-scoped connection reuse strictly by top-level site and `profile_id`.
   - **OCSP Stapling & Responder Isolation**: Building on `0268` (Chromium) and `0263` (Gecko), Wave 2 (`0343` Chromium / `0338` Gecko) isolates OCSP response caches and AIA/OCSP responder fetches per first-party site and profile, preventing cross-site certificate-validation timing correlation and ensuring OCSP traffic obeys profile proxy routing (`prism::socks5_media_caps`).
   - **ServiceWorker Registration & Cache Scope Isolation**: Building on `0090`/`0180`/`0277` (Chromium) and `0084`/`0120`/`0175`/`0272` (Gecko), Wave 2 (`0344` Chromium / `0339` Gecko) binds ServiceWorker registrations, `CacheStorage` buckets, navigation preload handles, and `Clients.matchAll()` visibility strictly to the composite `(profile_id, top_level_site, origin)` storage key, verified alongside `prismd`'s `GET /api/v1/privacy/rfp-isolation-status` and `GET /api/v1/privacy/cookie-isolation-audit` endpoints.

2. **Network Error Logging (NEL) & Reporting Suppression**:
   - NEL (`NEL`, `Report-To`, `Reporting-Endpoints` HTTP response headers) creates a persistent, out-of-band supercookie and cross-session network telemetry channel that survives standard cookie clears and leaks proxy/transport failures.
   - Extending Chromium `0270` (`net-nel-reporting-profile-isolation-guard`) and Gecko `0265` (`netwerk-reporting-nel-profile-isolation-guard`), Wave 2 (`0345` Chromium / `0340` Gecko) drops `NEL` and `Report-To` header registration at the HTTP transaction boundary, disables persistent NEL policy storage in the network state store, and suppresses background reporting upload queues without altering visible DOM/fetch semantics.

3. **RFP Intl / PDF / Keyboard / Gamepad Hygiene**:
   - **Intl Coherence**: `prism::intl` (`engine/src_overlay/prism/intl/prism_intl_collator_locale.{h,cc}`) defines `kSupportedLocaleCount = 12` canonical locale profiles (`en-US`, `en-GB`, `de-DE`, `fr-FR`, `es-ES`, `ja-JP`, `ko-KR`, `zh-CN`, `hi-IN`, `pt-BR`, `it-IT`, `en-AU`) carrying synchronized `NumberFormatMetadata`, `DateTimeFormatMetadata`, and `CollatorMetadata`. Wave 2 (`0346` Chromium / `0341` Gecko) enforces cross-realm (`Window`, `DedicatedWorker`, `SharedWorker`, `ServiceWorker`) parity across `Intl.DateTimeFormat`, `Intl.NumberFormat`, `Intl.Collator`, `Intl.PluralRules`, `Intl.RelativeTimeFormat`, `Intl.ListFormat`, `Intl.Segmenter`, and `Intl.DisplayNames` resolved options so ICU host defaults never bleed through.
   - **PDF Viewer & MIME Hygiene**: `prism::plugins` (`engine/src_overlay/prism/plugins/prism_pdf_plugin_mime.{h,cc}`) enforces the canonical HTML standard PDF surface (`kStandardPdfPluginCount = 5` built-in names, `kStandardPdfMimeTypeCount = 2` MIME types `application/pdf` and `text/pdf`, `kPdfFilename = "internal-pdf-viewer"`). Wave 2 (`0347` Chromium / `0342` Gecko) unifies `navigator.pdfViewerEnabled`, `navigator.plugins`, `navigator.mimeTypes`, and inline PDF `<embed>`/`<object>` capability probing with the profile's OS and form factor (`Desktop` vs. `Mobile`/`Tablet`).
   - **Keyboard Layout Map Hygiene**: `prism::keyboard_css` (`engine/src_overlay/prism/keyboard_css/prism_keyboard_css_color.{h,cc}`) models OS-anchored `KeyboardLayout` (`kQwerty`, `kAzerty`, `kQwertz`, `kJis`) alongside CSS media/system-color state. Wave 2 (`0348` Chromium / `0343` Gecko) binds `navigator.keyboard.getLayoutMap()` and `KeyboardEvent.code`/`key` dead-key tables to the active profile locale and target OS rather than the host OS keyboard driver.
   - **Gamepad Enumeration Hygiene**: `prism::fingerprint` (`engine/src_overlay/prism/secondary/prism_battery_gamepad_speech.{h,cc}`) enforces `kGamepadSlotCount = 4` and `GamepadSpoofPolicy::kEmptyFourSlots` by default. Wave 2 (`0349` Chromium / `0344` Gecko) gates `navigator.getGamepads()`, `gamepadconnected`/`gamepaddisconnected` events, and HID-backed controller IDs behind profile policy so attached host peripherals cannot act as a hardware fingerprint.

---

## 3. Wayfern-Inspired Wave 2 Clean-Room Native Patterns

All three Wave 2 Wayfern-inspired native patterns are authored from scratch in ISO C++20 (`MIT OR Apache-2.0`) with zero external copyleft dependencies and full dual-engine parity:

1. **WebGL2 Shader Precision Backend Coherence**:
   - `prism::webgl2::WebGL2ShaderPrecision` (`engine/src_overlay/prism/webgl2/prism_webgl2_shader_precision.{h,cc}`) encapsulates verified physical GPU profiles (`GpuProfile::kNvidiaD3D11Windows`, `kAppleMetalMacOS`, `kAmdRadvLinux`, `kQualcommAdrenoAndroid`), returning coherent `ShaderPrecisionFormat` (`range_min`, `range_max`, `precision`) for all six GLSL precision enums (`LOW_FLOAT`..`HIGH_INT`) across vertex and fragment shaders, paired with `CapabilityLimits` (`MAX_DRAW_BUFFERS`, `MAX_COLOR_ATTACHMENTS`, `MAX_SAMPLES`, `MAX_3D_TEXTURE_SIZE`, `MAX_ARRAY_TEXTURE_LAYERS`, `MAX_TEXTURE_MAX_ANISOTROPY_EXT`) and `ValidateCoherence()`.
   - Wave 2 (`0350`–`0351` Chromium / `0345`–`0346` Gecko) synchronizes `getShaderPrecisionFormat()`, `getInternalformatParameter()`, and ANGLE/ShaderTranslator backend lowering flags (D3D11/HLSL, Metal/MSL, Vulkan/SPIR-V) so shader math precision, `OES_texture_float`/`EXT_color_buffer_float` extension sets, and precision-probe render outputs remain mutually consistent with the profile's `GpuProfile` anchor even when running on a different host GPU.

2. **Deterministic WebAudio FFT Floor**:
   - `prism::audio::AudioFarbler` (`engine/src_overlay/prism/audio/prism_audio_farbler.{h,cc}`) combines `Fnv1a64` and `SplitMix64` keyed by `FarbleContext` (`profile_seed`, `origin`, `sample_rate`, `channel_index`) and `FarbleDomain` (`kChannelData`, `kFloatFrequencyData`, `kByteFrequencyData`), with bounded `kDefaultMaxEpsilon = 1e-6f` and `kDefaultBytePerturbationRate = 0.0625` under `prism::seed_domain::kWebAudio`.
   - Host DSP/SIMD backends (SSE/AVX vs. NEON, Apple vDSP vs. PFFFT/KissFFT) diverge in subnormal float handling and `-Infinity`/quiet-bin rounding during `OfflineAudioContext` and `AnalyserNode` FFT passes. Wave 2 (`0352`–`0353` Chromium / `0347`–`0348` Gecko) flushes subnormal/denormal FFT outputs to a deterministic canonical noise floor (`minDecibels` / `maxDecibels` clamped) before applying `AudioFarbler::FarbleFloatFrequencyData()` and `AudioFarbler::FarbleByteFrequencyData()`, guaranteeing identical cross-host FFT fingerprints for the same `(profile_seed, origin)` without distorting audible playback.

3. **SVG Subpixel Quantization**:
   - `prism::privacy` (`engine/src_overlay/prism/rects/prism_client_rects.{h,cc}`) provides `DomRect`, `FarbleKey` (`profile_seed`, `origin`, `dom_path_hash`), `kDefaultMaxClientRectDeltaPx = 0.005`, `FarbleBoundingClientRect()`, `FarbleClientRects()`, and `VerifyDomRectInvariants()` under `prism::seed_domain::kClientRects`.
   - Fingerprinting scripts increasingly bypass HTML `Element.getBoundingClientRect()` by measuring `<svg><text>` glyphs and `<path>` geometry via `SVGGraphicsElement.getBBox()`, `SVGTextContentElement.getComputedTextLength()`, `getSubStringLength()`, `getExtentOfChar()`, and `SVGGeometryElement.getTotalLength()`. Wave 2 (`0354`–`0355` Chromium / `0349`–`0350` Gecko) routes SVG text and geometry layout readbacks through deterministic seeded subpixel quantization aligned with `prism::fonts` (`kDefaultMaxPerturbationPx = 0.02`) and `prism::privacy::DomRect` invariants (`right == left + width`, `bottom == top + height`, zero-sized preservation), closing the SVG layout side channel across both Blink and Gecko.

---

## 4. Complete 35 C++20 Overlay Module Map (`engine/src_overlay/prism/`)

All 35 modules compile cleanly under `-std=c++20 -Wall -Wextra -Wpedantic -Werror` into `engine/ffi/libprism_engine.so` and are shared identically by Chromium M159 and Gecko 159 patches (`*` denotes primary Wave 2 architectural touchpoints):

| Domain | Count | Overlay Modules (`engine/src_overlay/prism/<dir>/<file>.cc`) |
| :--- | :---: | :--- |
| **Core Loader & Identity** | 4 | `profile_loader/prism_profile_loader`*, `ua/prism_ua_metadata`*, `intl/prism_intl_collator_locale`*, `timezone/prism_timezone_icu`* |
| **Graphics, Canvas & GPU** | 5 | `canvas/prism_canvas_farbler`*, `webgl/prism_webgl_limits`*, `webgl2/prism_webgl2_shader_precision`*, `webgpu/prism_webgpu_adapter`, `webgpu_wgsl/prism_webgpu_wgsl_limits` |
| **Fonts, Layout & Display** | 4 | `fonts/prism_fonts_metrics`*, `rects/prism_client_rects`*, `screen/prism_screen_viewport`, `keyboard_css/prism_keyboard_css_color`* |
| **Timing, Math & Biometrics** | 4 | `timing/prism_performance_timing`*, `math/prism_math_float_precision`*, `cursor_biometrics/prism_cursor_biometrics`, `wasm_simd/prism_wasm_simd_threads` |
| **Network, TLS & WebRTC** | 4 | `tls/prism_tls_ja4_profile`*, `socks5_media_caps/prism_socks5_rfc1929_media_caps`*, `webrtc/prism_webrtc_sdp`, `webrtc_codec/prism_webrtc_codec_caps` |
| **Audio, Media & Speech** | 5 | `audio/prism_audio_farbler`*, `media/prism_media_devices`, `webcodecs/prism_webcodecs_hardware`, `speech/prism_speech_voices_synth`, `plugins/prism_pdf_plugin_mime`* |
| **Storage, Vault & Hardware Gates** | 9 | `storage/prism_storage_quota`*, `autofill_vault/prism_autofill_isolation`, `clipboard/prism_clipboard_notifications`, `geolocation/prism_geolocation_coords`, `sensors/prism_sensor_permission_api`, `secondary/prism_battery_gamepad_speech`*, `peripheral/prism_usb_hid_bluetooth`, `hardware_bus/prism_nfc_serial_midi_guard`, `webauthn_fido2/prism_webauthn_fido2_guard` |

---

## 5. Dual-Engine `705`-Patch Series Blueprint (`355` Chromium M159 + `350` Gecko 159)

| Series Segment | Chromium M159 (`engine/chromium_patches/`) | Gecko 159 (`engine/gecko_patches/`) | Architectural Coverage |
| :--- | :--- | :--- | :--- |
| **Core & Cross-Layer Foundation** | `0001`–`0100` (100) | `0001`–`0100` (100) | Profile loader, process propagation, JA4/HTTP2/QUIC, Canvas/WebGL/WebGPU/Audio determinism, fonts, screen, WebRTC, isolated-world CDP/BiDi |
| **Extended DOM, Media & Storage** | `0101`–`0260` (160) | `0101`–`0255` (155) | WebGL2/WebGPU limits, Intl/Locale parity, CSS media queries (`prefers-*`, gamut, pointer), Client Hints, Worker/ServiceWorker cross-realm coherence |
| **FPI, Hardware Bus & Tor/Wayfern Base** | `0261`–`0325` (65) | `0256`–`0320` (65) | Network/storage FPI partitioning, WebUSB/HID/Bluetooth/Serial/MIDI/NFC/XR gates, bundled OS font registry (`0321`/`0316`), portable key derivation (`0322`/`0317`), letterboxing (`0323`/`0318`), shader cache warmup (`0324`/`0319`), telemetry guard (`0325`/`0320`) |
| **Team 1 Wave 1 Expansion (`v0.1.0-alpha.55`, `+30`)** | `0326`–`0340` (+15) | `0321`–`0335` (+15) | HSTS/TLS ticket/Alt-Svc FPI (`0326`–`0327`, `0330` / `0321`–`0322`, `0325`), RFP CSS media & screen orientation (`0328`–`0329` / `0323`–`0324`), cross-OS font fallback (`0331` / `0326`), WebGL/WebGPU/OffscreenCanvas (`0332`–`0333`, `0335` / `0327`–`0328`, `0330`), WebRTC mDNS (`0334` / `0329`), RAF/pointer coarsening & IndexedDB/connection/portable cookie DB key (`0336`–`0340` / `0331`–`0335`) |
| **Verified Wave 1 Baseline (`v0.1.0-alpha.55`)** | **`340` patches** | **`335` patches** | **`675` verified clean-room patches (`series.txt` + `series`)** |
| **Team 1 Wave 2 Expansion (`+30`)** | `0341`–`0355` (+15) | `0336`–`0350` (+15) | **FPI Network & Worker Partitioning** (`0341`–`0344` / `0336`–`0339`): DNS/DoH/ECH cache, HTTP cache/connection pool, OCSP stapling/responder, and ServiceWorker registration FPI; **NEL Suppression** (`0345` / `0340`): `NEL`/`Report-To`/`Reporting-Endpoints` ingestion and upload suppression; **RFP Hygiene** (`0346`–`0349` / `0341`–`0344`): cross-realm `Intl`, PDF plugin/MIME, keyboard layout map, and 4-slot gamepad hygiene; **Wayfern-Inspired Native Determinism** (`0350`–`0355` / `0345`–`0350`): WebGL2 shader precision & backend coherence (`0350`–`0351` / `0345`–`0346`), deterministic WebAudio FFT floor & `AnalyserNode` clamping (`0352`–`0353` / `0347`–`0348`), and SVG text/geometry subpixel quantization (`0354`–`0355` / `0349`–`0350`) |
| **Team 1 Wave 2 Target Total** | **`355` patches** | **`350` patches** | **`705` unified clean-room dual-engine patches** |

### Wave 2 Slot Allocation Detail (`+15` Chromium M159 / `+15` Gecko 159)

| Wave 2 Slot | Chromium M159 Patch Target | Gecko 159 Patch Target | Subsystem & Invariant |
| :---: | :--- | :--- | :--- |
| **1** | `0341` (`net/dns/`) | `0336` (`netwerk/dns/`) | DNS / DoH / HTTPS / SVCB / ECH cache first-party + `profile_id` isolation |
| **2** | `0342` (`net/http/`) | `0337` (`netwerk/protocol/http/`) | HTTP disk cache, revalidation (`ETag`), and connection pool FPI keying |
| **3** | `0343` (`net/cert/`) | `0338` (`security/manager/ssl/`) | OCSP stapling cache and responder fetch FPI + proxy-routing enforcement |
| **4** | `0344` (`content/browser/service_worker/`) | `0339` (`dom/serviceworkers/`) | ServiceWorker registration, `CacheStorage`, and `Clients` FPI scope boundary |
| **5** | `0345` (`net/network_error_logging/`) | `0340` (`netwerk/protocol/http/` & `dom/reporting/`) | Hard suppression of `NEL`, `Report-To`, and `Reporting-Endpoints` persistence and beacons |
| **6** | `0346` (`third_party/blink/renderer/core/` & `v8/src/objects/intl-*`) | `0341` (`js/src/builtin/intl/`) | Cross-realm `Intl.*` resolved options parity pinned to `prism::intl::LocaleProfile` |
| **7** | `0347` (`third_party/blink/renderer/modules/plugins/`) | `0342` (`dom/base/Navigator.cpp`) | `navigator.pdfViewerEnabled`, `plugins`, and `mimeTypes` canonical 5-plugin / 2-MIME hygiene |
| **8** | `0348` (`third_party/blink/renderer/modules/keyboard/`) | `0343` (`dom/events/KeyboardEvent.cpp`) | `navigator.keyboard.getLayoutMap()` and dead-key table OS/locale coherence |
| **9** | `0349` (`third_party/blink/renderer/modules/gamepad/`) | `0344` (`dom/gamepad/GamepadManager.cpp`) | 4-slot `navigator.getGamepads()` and connect-event hardware isolation gate |
| **10** | `0350` (`third_party/blink/renderer/modules/webgl/`) | `0345` (`dom/canvas/ClientWebGLContext.cpp`) | WebGL2 `getShaderPrecisionFormat()` and `CapabilityLimits` GPU-anchor coherence |
| **11** | `0351` (`gpu/command_buffer/service/` & `third_party/angle/`) | `0346` (`gfx/gl/` & `dom/canvas/WebGLContext.cpp`) | ANGLE/D3D11/Metal/Vulkan shader precision lowering and extension-set backend parity |
| **12** | `0352` (`third_party/blink/renderer/modules/webaudio/realtime_analyser.cc`) | `0347` (`dom/media/webaudio/AnalyserNode.cpp`) | Deterministic WebAudio FFT denormal flush and canonical `minDecibels` noise floor |
| **13** | `0353` (`third_party/blink/renderer/modules/webaudio/audio_buffer.cc`) | `0348` (`dom/media/webaudio/AudioBuffer.cpp`) | Seeded `AudioFarbler` float/byte FFT & `OfflineAudioContext` cross-host parity |
| **14** | `0354` (`third_party/blink/renderer/core/svg/svg_text_content_element.cc`) | `0349` (`dom/svg/SVGTextContentElement.cpp`) | SVG `getComputedTextLength()`, `getSubStringLength()`, and `getExtentOfChar()` subpixel quantization |
| **15** | `0355` (`third_party/blink/renderer/core/svg/svg_graphics_element.cc`) | `0350` (`dom/svg/SVGGraphicsElement.cpp`) | SVG `getBBox()` and `SVGGeometryElement` path bounds quantized to `prism::privacy::DomRect` invariants |

---

## 6. Clean-Room Compliance & Verification Gates

Every overlay module, patch file, and technical document in Prism Browser must satisfy all six repository CI gates with zero exceptions:

1. **License Purity**: `MIT OR Apache-2.0` SPDX headers across all source and documentation files; zero copyleft dependencies or upstream source copying.
2. **Native-Only Enforcement**: Zero JavaScript preload injection, zero spoofing browser extensions, and zero proprietary DRM build flags (`engine/build/args/*.gn`, `engine/build/mozconfig.*`).
3. **Automated Verification**:
   ```bash
   make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
   ```
   All 35 C++20 overlay modules must compile `-Werror` clean, `tools/verify_patch_series.py` must validate all Chromium M159 and Gecko 159 series entries, and `tools/audit_repo_qa.py` must report `0` compliance violations.
