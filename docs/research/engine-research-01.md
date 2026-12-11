<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
<!-- Copyright (c) 2026 Prism Browser Contributors. -->

# Prism Browser — Team 1 Engine Wave Deep Research & Clean-Room Architectural Mapping

> **License:** `MIT OR Apache-2.0` (100% Clean-Room Native C++20 Technical Reference)
> **Scope:** Team 1 Engine Wave architectural mapping from Tor Browser, Chromium M159, Gecko 159, and Wayfern-inspired native patterns to Prism Browser's **35 C++20 overlay modules** (`engine/src_overlay/prism/`, compiled into `libprism_engine.so`) and **`675`-patch dual-engine series** (`340` Chromium M159 + `335` Gecko 159; expanding the verified `v0.1.0-alpha.54` `645`-patch baseline of `325` Chromium + `320` Gecko by `+15` per engine).
> **Invariants:** Zero JavaScript fingerprint injection, zero proprietary DRM, zero copyleft code, zero stock-browser faking. All invariants are enforced natively in C++20 via `--prism-profile=<path/to/prism_profile.json>`.

---

## 1. Upstream & Pattern-to-Prism Architectural Mapping

| Source / Pattern | Core Mechanism | Prism C++20 Overlay Modules (`engine/src_overlay/prism/`) | Chromium M159 Patches | Gecko 159 Patches |
| :--- | :--- | :--- | :--- | :--- |
| **Tor Browser — RFP** | Real-device coherent surface normalization (locale, timezone, math, media, timing, client rects) replacing uniform synthetic fallbacks | `profile_loader`, `ua`, `intl`, `timezone`, `math`, `timing`, `rects`, `keyboard_css` | `0001`, `0016`, `0023`–`0024`, `0027`–`0028`, `0069`, `0233`–`0255`, `0325` | `0001`, `0010`, `0016`, `0021`, `0027`, `0069`, `0228`–`0250`, `0320` |
| **Tor Browser — Letterboxing** | Deterministic `200x100` logical viewport and subframe commit rounding clamped to active profile screen envelope & DPR | `screen`, `rects` | `0014`, `0038`, `0074`, `0136`, `0211`, `0225`, `0323` | `0010`, `0032`, `0067`, `0131`, `0206`, `0218`, `0318` |
| **Tor Browser — First-Party Isolation (FPI)** | Strict per-profile & top-level-site partitioning of storage, caches, workers, TLS tickets, HSTS, OCSP, ECH, and DNS | `storage`, `tls`, `autofill_vault`, `clipboard` | `0026`, `0044`, `0068`, `0083`, `0095`, `0175`, `0265`–`0285` | `0020`, `0038`, `0060`, `0077`, `0089`, `0170`, `0260`–`0280` |
| **Tor Browser — Font Visibility** | `FontVisibility::Base` ceiling and strict target-OS font allowlist preventing host-installed font enumeration | `fonts`, `speech` | `0013`, `0047`, `0054`, `0075`, `0167`, `0178`, `0213`, `0300`, `0321` | `0004`, `0009`, `0040`, `0046`, `0162`, `0173`, `0208`, `0295`, `0316` |
| **Wayfern-Inspired — Bundled OS Font Registry** | Cross-OS bundled font packs (`windows`, `macos`, `linux`, `android`) with profile-scoped `FontCache` and lookup table isolation | `fonts`, `profile_loader` | `0013`, `0054`, `0300`, `0321`, `0326`–`0328` (Wave 1) | `0009`, `0046`, `0295`, `0316`, `0321`–`0323` (Wave 1) |
| **Wayfern-Inspired — Portable Key Derivation** | Profile-scoped deterministic key derivation decoupled from host OS keyrings (DPAPI, Keychain, Secret Service) for cross-host portability | `profile_loader`, `autofill_vault`, `webauthn_fido2` | `0068`, `0110`, `0130`, `0274`, `0322`, `0329`–`0330` (Wave 1) | `0060`, `0105`, `0125`, `0269`, `0317`, `0324`–`0325` (Wave 1) |
| **Wayfern-Inspired — Deterministic WebGL / WebGPU / OffscreenCanvas** | Domain-separated seeded readbacks (`putImageData` fidelity preserved), isolated ANGLE/shader caches, and worker-to-main-thread parity | `canvas`, `webgl`, `webgl2`, `webgpu`, `webgpu_wgsl` | `0009`–`0011`, `0031`–`0032`, `0035`, `0039`, `0045`, `0077`, `0226`–`0228`, `0296`–`0299`, `0324`, `0331`–`0335` (Wave 1) | `0003`, `0007`–`0008`, `0024`, `0026`, `0029`, `0036`, `0039`, `0071`, `0221`–`0223`, `0291`–`0294`, `0319`, `0326`–`0330` (Wave 1) |
| **Wayfern-Inspired — Coarsened RAF & Pointer Timing** | Monotonic clock quantization (`100us` floor + bounded seeded jitter), coarsened `requestAnimationFrame` cadence, and Fitts-law pointer kinematics | `timing`, `cursor_biometrics`, `sensors` | `0027`, `0067`, `0103`, `0126`, `0137`, `0144`, `0153`, `0181`, `0183`, `0336`–`0340` (Wave 1) | `0021`, `0028`, `0058`–`0059`, `0097`, `0121`, `0132`, `0139`, `0148`, `0176`, `0178`, `0227`, `0331`–`0335` (Wave 1) |

---

## 2. Tor Browser Clean-Room Adaptations

Prism Browser adopts Tor Browser's defensive isolation principles natively in C++20 while replacing uniform synthetic defaults with **real-device hardware anchor coherence** (`corpus/anchors/`, 202 verified physical captures):

1. **Resist Fingerprinting (RFP) -> Selective Real-Device Coherence**: Rather than forcing all users onto a single synthetic profile that trips enterprise anomaly detectors, Gecko `0069` (`dom-rfp-selective-real-device-profile-override`) and Chromium `0001`/`0016`/`0233`–`0255` bind every RFP surface (`Intl`, `Date`, `Math`, `Navigator`, CSS Media Queries, Client Hints) to the active `prism::PrismRuntimeProfile` loaded once via `PrismProfileLoader::GetActive()`.
2. **Letterboxing -> Subframe & Visual-Properties Commit Coherence**: Chromium `0323` (`content/browser/renderer_host/render_widget_host_impl.cc`, `third_party/blink/renderer/core/frame/web_frame_widget_impl.cc`) and Gecko `0318` quantize committed logical viewport and subframe sizes to deterministic `200x100` steps clamped to `profile->screen_width` x `profile->screen_height`, keeping compositor pixel sizes coherent with `profile->dpr`.
3. **First-Party Isolation (FPI) -> Profile + Partition Storage & Network Boundaries**: Across Chromium `0265`–`0285` and Gecko `0260`–`0280`, network state (TLS session tickets, OCSP stapling, HSTS preload, CT/SCT, DNS HTTPS/SVCB/ECH, QUIC 0-RTT, `Alt-Svc`, NEL) and storage state (IndexedDB, Cache API, OPFS, ServiceWorker, SharedWorker, BroadcastChannel, Web Locks, localStorage) are strictly partitioned by `profile_id` and top-level storage key, paired with telemetry/UKM suppression (`0325` / `0320`).
4. **Font Visibility -> OS-Anchored `FontVisibility::Base` Enforcement**: Gecko `0316` (`gfx/thebes/gfxPlatformFontList.cpp`, `gfx/thebes/gfxFontUtils.cpp`) clamps `maxVisibility` to `FontVisibility::Base` and filters `GetFontList()` via `prism::fonts::IsFontAllowed(TargetOS, family, false)`. Chromium `0321` (`font_unique_name_lookup_service.cc`, `font_cache.cc`) scopes `FontCache` and unique-name lookup tables by `profile_id|anchor_id|os_family` and blocks host-local unique-face fallbacks.

---

## 3. Wayfern-Inspired Clean-Room Native Patterns

All four Wayfern-inspired architectural patterns are implemented from scratch in ISO C++20 (`MIT OR Apache-2.0`) with zero external copyleft or third-party code reuse:

1. **Bundled OS Font Registry**:
   - `prism::fonts` (`engine/src_overlay/prism/fonts/prism_fonts_metrics.{h,cc}`) maintains canonical OS font catalogs (`TargetOS::kWindows11`, `kMacOS15Sequoia`, `kUbuntuLinux`, `kAndroid15`) and bounded subpixel metric normalization (`kDefaultMaxPerturbationPx = 0.02`).
   - Paired with `daemon/src/bundled_font_registry.{h,cc}` (`GET /api/v1/fonts/registry-status`) and engine patches `0321` (Chromium) / `0316` (Gecko), host-installed fonts never leak into cross-OS profiles.
2. **Portable Cross-Host Key Derivation**:
   - Decouples browser cookie/credential encryption from non-portable host OS keyrings so profiles remain movable across Windows, macOS, and Linux hosts.
   - Chromium `0322` (`os_crypt_posix.cc`, `os_crypt_async.cc`) and Gecko `0317` (`OSKeyStore.cpp`, `SecretDecoderRing.cpp`) derive deterministic per-profile key material using `PrismProfileLoader::DeriveSubsystemSeed()` with dedicated domain constants (`0x505249534D4B4559ULL` / `0x505249534D4B4446ULL`), mirrored by `daemon/src/portable_key_status.{h,cc}` (`prism-pk-v1`, `HKDF-SHA256+PBKDF2`, `AES-256-GCM`).
3. **Deterministic WebGL / WebGPU / OffscreenCanvas**:
   - Domain-separated seeds (`prism::seed_domain::kCanvas2D`, `kWebGL`, `kWebAudio`, `kClientRects`) guarantee identical deterministic perturbation across Main Window, `iframe`, and `OffscreenCanvas` workers (`0032`, `0077`, `0228`, `0299` Chromium; `0024`, `0071`, `0223`, `0294` Gecko) while preserving unmodified `putImageData` write-then-readback pixels (`0009` / `0007`).
   - Chromium `0324` (`gpu/command_buffer/service/program_cache.cc`, `canvas_rendering_context_2d.cc`) and Gecko `0319` key translated ANGLE/GPU shader caches and first-draw canvas warmup paths by `profile_id|webgl_vendor|webgl_renderer|shader_seed` to prevent cross-profile GPU cache timing leaks.
4. **Coarsened RAF & Pointer Timing**:
   - `prism::timing::MonotonicTimingClamper` (`prism_performance_timing.{h,cc}`) enforces a strict monotonic floor with `0.1 ms` (`100 us`) performance quantization, `0.025 ms` bounded seeded jitter, and `128 / 48000 s` audio quantum alignment across `performance.now()`, WebGPU timestamp queries, WebGL2 sync fences, and `PerformanceObserver`.
   - `prism::cursor_biometrics::CursorTrajectoryGenerator` (`prism_cursor_biometrics.{h,cc}`) pairs PCG64 (`SessionRng`) with Fitts-law minimum-jerk cubic Bezier trajectories (`120 Hz` base cadence, `6%` sample jitter, `10.5 Hz` physiological tremor) so coarsened `requestAnimationFrame` and pointer event timestamps remain mutually coherent without synthetic aliasing.

---

## 4. Complete 35 C++20 Overlay Module Map (`engine/src_overlay/prism/`)

All 35 modules compile cleanly under `-std=c++20 -Wall -Wextra -Wpedantic -Werror` into `engine/ffi/libprism_engine.so` and are shared identically by Chromium M159 and Gecko 159 patches:

| Domain | Count | Overlay Modules (`engine/src_overlay/prism/<dir>/<file>.cc`) |
| :--- | :---: | :--- |
| **Core Loader & Identity** | 4 | `profile_loader/prism_profile_loader`, `ua/prism_ua_metadata`, `intl/prism_intl_collator_locale`, `timezone/prism_timezone_icu` |
| **Graphics, Canvas & GPU** | 5 | `canvas/prism_canvas_farbler`, `webgl/prism_webgl_limits`, `webgl2/prism_webgl2_shader_precision`, `webgpu/prism_webgpu_adapter`, `webgpu_wgsl/prism_webgpu_wgsl_limits` |
| **Fonts, Layout & Display** | 4 | `fonts/prism_fonts_metrics`, `rects/prism_client_rects`, `screen/prism_screen_viewport`, `keyboard_css/prism_keyboard_css_color` |
| **Timing, Math & Biometrics** | 4 | `timing/prism_performance_timing`, `math/prism_math_float_precision`, `cursor_biometrics/prism_cursor_biometrics`, `wasm_simd/prism_wasm_simd_threads` |
| **Network, TLS & WebRTC** | 4 | `tls/prism_tls_ja4_profile`, `socks5_media_caps/prism_socks5_rfc1929_media_caps`, `webrtc/prism_webrtc_sdp`, `webrtc_codec/prism_webrtc_codec_caps` |
| **Audio, Media & Speech** | 5 | `audio/prism_audio_farbler`, `media/prism_media_devices`, `webcodecs/prism_webcodecs_hardware`, `speech/prism_speech_voices_synth`, `plugins/prism_pdf_plugin_mime` |
| **Storage, Vault & Hardware Gates** | 9 | `storage/prism_storage_quota`, `autofill_vault/prism_autofill_isolation`, `clipboard/prism_clipboard_notifications`, `geolocation/prism_geolocation_coords`, `sensors/prism_sensor_permission_api`, `secondary/prism_battery_gamepad_speech`, `peripheral/prism_usb_hid_bluetooth`, `hardware_bus/prism_nfc_serial_midi_guard`, `webauthn_fido2/prism_webauthn_fido2_guard` |

---

## 5. Dual-Engine `675`-Patch Series Blueprint (`340` Chromium M159 + `335` Gecko 159)

| Series Segment | Chromium M159 (`engine/chromium_patches/`) | Gecko 159 (`engine/gecko_patches/`) | Architectural Coverage |
| :--- | :--- | :--- | :--- |
| **Core & Cross-Layer Foundation** | `0001`–`0100` (100) | `0001`–`0100` (100) | Profile loader, process propagation, JA4/HTTP2/QUIC, Canvas/WebGL/WebGPU/Audio determinism, fonts, screen, WebRTC, isolated-world CDP/BiDi |
| **Extended DOM, Media & Storage** | `0101`–`0260` (160) | `0101`–`0255` (155) | WebGL2/WebGPU limits, Intl/Locale parity, CSS media queries (`prefers-*`, gamut, pointer), Client Hints, Worker/ServiceWorker cross-realm coherence |
| **FPI, Hardware Bus & Tor/Wayfern Base** | `0261`–`0325` (65) | `0256`–`0320` (65) | Network/storage FPI partitioning, WebUSB/HID/Bluetooth/Serial/MIDI/NFC/XR gates, bundled OS font registry (`0321`/`0316`), portable key derivation (`0322`/`0317`), letterboxing (`0323`/`0318`), shader cache warmup (`0324`/`0319`), telemetry guard (`0325`/`0320`) |
| **Verified Baseline (`v0.1.0-alpha.54`)** | **`325` patches** | **`320` patches** | **`645` verified clean-room patches (`series.txt` + `series`)** |
| **Team 1 Engine Wave Expansion (`+30`)** | `0326`–`0340` (+15) | `0321`–`0335` (+15) | **Bundled Font Pack Integrity** (`0326`–`0328` / `0321`–`0323`): OS font fallback & glyph metric table pinning; **Portable Key Envelope** (`0329`–`0330` / `0324`–`0325`): HKDF/salt domain separation for profile cookies & token stores; **WebGL/WebGPU/OffscreenCanvas Pipeline** (`0331`–`0335` / `0326`–`0330`): deterministic WGSL/SPIR-V/ANGLE pipeline cache & OffscreenCanvas transfer parity; **Coarsened RAF & Pointer Timing** (`0336`–`0340` / `0331`–`0335`): `requestAnimationFrame` cadence quantization, coalesced/predicted pointer timestamp clamping, and event-loop microtask timing guards |
| **Team 1 Wave Target Total** | **`340` patches** | **`335` patches** | **`675` unified clean-room dual-engine patches** |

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
