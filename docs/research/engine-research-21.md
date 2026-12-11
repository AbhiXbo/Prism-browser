<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 21 Deep Research & Clean-Room Architecture (`1,275/1,275` Dual-Engine Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary media-protection blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,275/1,275` Dual-Engine Clean-Room Patch Series** (`640` Chromium M159 `0001`–`0640` + `635` Gecko 159 `0001`–`0635`) and **`38`-Symbol Native C-ABI (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the Wave 20 `1,245/1,245` baseline by `+15` patches per engine (`+30` total) across fifteen high-entropy native surfaces: **WebGPU sampler anisotropy limits anchor**, **Canvas `textRendering` `geometricPrecision` bundled font coherence**, **CSS `prefers-reduced-motion` OS anchor**, **`font-synthesis` bundled registry clamp**, **SVG `getScreenCTM` subpixel quantization**, **QUIC `max_datagram_frame_size` anchor**, **TLS 1.3 `psk_key_exchange_modes` anchor**, **Topics API FPI disable/isolation**, **Fenced Frames FPI disable/isolation**, **Private State Tokens FPI disable/isolation**, **WebAudio `PannerNode` HRTF deterministic distance**, **WebRTC Encoded Transform timestamp coarsening**, **Wasm GC allocation timing clamp**, **`Intl.DisplayNames` locale anchor**, and **Long Animation Frames (LoAF) RFP coarsening**, paired with C++20 overlay enhancements (`webgl`, `webrtc`, `timing`) and the additive **`36 → 38` C-ABI expansion** (`prism_timing_coarsen_loaf_ms`, `prism_quic_clamp_datagram_frame_size`).

---

## 1. Milestone Baseline & Wave 21 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Wave 20 Baseline (`1,245/1,245` Milestone) | Wave 21 Target (`1,275/1,275` Milestone) | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `625` patches (`0001`–`0625`) | **`640` patches (`0001`–`0640`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `620` patches (`0001`–`0620`) | **`635` patches (`0001`–`0635`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,245` clean-room patches | **`1,275` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (`webgl`, `webrtc`, `timing` Wave 21 enhancements) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `36` symbols (`prism_cabi.{h,cc}`) | **`38` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0640`) and Gecko (`0001`–`0635`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep, reaching **`1,275/1,275`** verified dual-engine clean-room patches in Wave 21.

---

## 2. Dual-Engine `1,275/1,275` Patch Series Blueprint (`0626`–`0640` Chromium / `0621`–`0635` Gecko)

Wave 21 introduces zero duplicate surfaces against the Wave 20 `1,245` patch series, closing remaining WebGPU `GPUSamplerDescriptor.maxAnisotropy` hardware clamping and WebGL parity, Canvas 2D `ctx.textRendering = "geometricPrecision"` unhinted bundled-font shaping, CSS `prefers-reduced-motion` live OS accessibility propagation, CSS `font-synthesis` (`weight`/`style`/`small-caps`) bundled-registry clamping, SVG `SVGGraphicsElement.getScreenCTM()` subpixel matrix quantization, QUIC `max_datagram_frame_size` (`0x20`) RFC 9221 transport parameter anchoring, TLS 1.3 `psk_key_exchange_modes` (`0x002d`) ClientHello wire normalization, Topics API / Fenced Frames / Private State Tokens FPI disablement and partition isolation, WebAudio `PannerNode` HRTF deterministic distance-attenuation curves, WebRTC Encoded Transform (`RTCEncodedVideoFrame`/`RTCEncodedAudioFrame`) metadata timestamp coarsening, WebAssembly GC (`struct.new`/`array.new`) allocation-timing clamping, ICU `Intl.DisplayNames` Worker/subframe locale anchoring, and Long Animation Frames (`PerformanceLongAnimationFrameTiming` / LoAF) RFP coarsening gaps beyond prior WebGL sampler anisotropy (`0057`/`0051`, `0096`/`0090`, `0482`/`0477`), Canvas `textRendering` hinting (`0507`/`0502`), CSS `prefers-reduced-motion` (`0129`/`0124`, `0145`/`0140`, `0240`/`0235`, `0423`/`0418`), synthetic font styles (`0555`/`0550`), WebTransport datagram MTU (`0531`/`0526`), Topics API suppression (`0433`/`0428`), `PannerNode` HRTF kernels (`0546`/`0541`), WebRTC Encoded Transform timing (`0547`/`0542`), and `Intl.DisplayNames` (`0238`/`0233`, `0548`/`0543`).

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **WebGPU: Sampler Anisotropy Limits** | `0626-blink-webgpu-sampler-anisotropy-limits-anchor.patch` | `0621-dom-webgpu-sampler-anisotropy-limits-anchor.patch` | `third_party/blink/renderer/modules/webgpu/gpu_sampler.cc` / `dom/webgpu/Sampler.cpp` | `webgl`, `webgpu`, `profile_loader` |
| **Canvas: `textRendering` `geometricPrecision`** | `0627-blink-canvas-text-rendering-geometric-precision-coherence.patch` | `0622-dom-canvas-text-rendering-geometric-precision-coherence.patch` | `third_party/blink/renderer/modules/canvas/canvas2d/canvas_rendering_context_2d_state.cc` / `dom/canvas/CanvasRenderingContext2D.cpp` | `canvas`, `fonts`, `profile_loader` |
| **CSS: `prefers-reduced-motion` Anchor** | `0628-blink-css-prefers-reduced-motion-os-anchor.patch` | `0623-layout-css-prefers-reduced-motion-os-anchor.patch` | `third_party/blink/renderer/core/css/media_values.cc` / `layout/style/nsMediaFeatures.cpp` | `keyboard_css`, `profile_loader` |
| **Fonts: `font-synthesis` Registry Clamp** | `0629-blink-font-synthesis-bundled-registry-clamp.patch` | `0624-gfx-font-synthesis-bundled-registry-clamp.patch` | `third_party/blink/renderer/platform/fonts/font_description.cc` / `gfx/thebes/gfxFontGroup.cpp` | `fonts`, `canvas`, `profile_loader` |
| **SVG: `getScreenCTM` Subpixel Quantize** | `0630-blink-svg-getscreenctm-subpixel-quantize.patch` | `0625-dom-svg-getscreenctm-subpixel-quantize.patch` | `third_party/blink/renderer/core/svg/svg_graphics_element.cc` / `dom/svg/SVGGraphicsElement.cpp` | `rects`, `math`, `screen`, `profile_loader` |
| **QUIC: `max_datagram_frame_size` Anchor** | `0631-net-quic-max-datagram-frame-size-anchor.patch` | `0626-netwerk-quic-max-datagram-frame-size-anchor.patch` | `net/third_party/quiche/src/quiche/quic/core/quic_config.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **TLS 1.3: `psk_key_exchange_modes`** | `0632-net-tls13-psk-key-exchange-modes-anchor.patch` | `0627-security-tls13-psk-key-exchange-modes-anchor.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `profile_loader` |
| **Topics API: FPI Disable/Isolation** | `0633-blink-topics-api-fpi-disable-isolation.patch` | `0628-dom-topics-api-fpi-disable-isolation.patch` | `third_party/blink/renderer/modules/browsing_topics/browsing_topics_document_supplement.cc` / `dom/base/Document.cpp` | `storage`, `tls`, `profile_loader` |
| **Fenced Frames: FPI Disable/Isolation** | `0634-blink-fenced-frames-fpi-disable-isolation.patch` | `0629-dom-fenced-frames-fpi-disable-isolation.patch` | `third_party/blink/renderer/core/html/fenced_frame/html_fenced_frame_element.cc` / `dom/html/nsGenericHTMLElement.cpp` | `storage`, `tls`, `profile_loader` |
| **Private State Tokens: FPI Isolation** | `0635-net-private-state-tokens-fpi-disable-isolation.patch` | `0630-netwerk-private-state-tokens-fpi-disable-isolation.patch` | `services/network/trust_tokens/trust_token_request_helper_factory.cc` / `netwerk/protocol/http/nsHttpChannel.cpp` | `storage`, `tls`, `profile_loader` |
| **WebAudio: `PannerNode` HRTF Distance** | `0636-blink-webaudio-panner-hrtf-deterministic-distance.patch` | `0631-dom-webaudio-panner-hrtf-deterministic-distance.patch` | `third_party/blink/renderer/modules/webaudio/panner_handler.cc` / `dom/media/webaudio/PannerNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC: Encoded Transform Timestamp** | `0637-blink-webrtc-encoded-transform-timestamp-coarsen.patch` | `0632-dom-webrtc-encoded-transform-timestamp-coarsen.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_encoded_video_frame_delegate.cc` / `dom/media/webrtc/RTCRtpScriptTransform.cpp` | `webrtc`, `timing`, `profile_loader` |
| **Wasm: GC Allocation Timing Clamp** | `0638-v8-wasm-gc-allocation-timing-clamp.patch` | `0633-js-wasm-gc-allocation-timing-clamp.patch` | `v8/src/wasm/wasm-objects.cc` / `js/src/wasm/WasmGcObject.cpp` | `wasm_simd`, `timing`, `profile_loader` |
| **Intl: `DisplayNames` Locale Anchor** | `0639-v8-intl-display-names-locale-anchor.patch` | `0634-js-intl-display-names-locale-anchor.patch` | `v8/src/objects/js-display-names.cc` / `js/src/builtin/intl/DisplayNames.cpp` | `intl`, `timezone`, `profile_loader` |
| **Timing: LoAF RFP Coarsening** | `0640-blink-loaf-long-animation-frames-rfp-coarsen.patch` | `0635-dom-loaf-long-animation-frames-rfp-coarsen.patch` | `third_party/blink/renderer/core/frame/animation_frame_timing_monitor.cc` / `dom/performance/PerformanceObserver.cpp` | `timing`, `profile_loader` |

---

## 3. Alignment with Tor Browser RFP / Letterboxing / FPI / Font Visibility & Wayfern Clean-Room Architecture

Wave 21 is architected strictly from clean-room specifications (`MIT OR Apache-2.0`, zero external copyleft reuse) to unify **Tor Browser's privacy-by-construction pillars** with **Wayfern-inspired deterministic native isolation** inside the shared C++20 overlay:

| Reference Architecture Pillar | Wave 21 Native Enforcement Mechanism | Backing Overlay Modules | Wave 21 Patches (Chromium / Gecko) |
| :--- | :--- | :--- | :--- |
| **Tor Browser — Resist Fingerprinting (RFP)** | Anchors CSS `prefers-reduced-motion` to canonical `no-preference`, normalizes QUIC `max_datagram_frame_size` via `prism_quic_clamp_datagram_frame_size`, clamps WebAssembly GC allocation-sweep timestamps onto deterministic RFP ticks, locks `Intl.DisplayNames` to the profile locale, and coarsens Long Animation Frames (LoAF) durations onto `50 ms` / `16.67 ms` RFP steps via `prism_timing_coarsen_loaf_ms`. | `keyboard_css`, `tls`, `wasm_simd`, `intl`, `timing` | `0628`, `0631`, `0638`–`0640` / `0623`, `0626`, `0633`–`0635` |
| **Tor Browser — Letterboxing (`200×100`) Coherence** | Quantizes SVG `SVGGraphicsElement.getScreenCTM()` affine matrix translation (`e`, `f`) and scale/skew (`a`, `b`, `c`, `d`) components onto deterministic `0.25 CSS px` / `1e-4` grids via `prism::math` and `prism::screen`, preventing viewport-to-screen coordinate transforms from leaking fractional host DPR, display zoom, or window-chrome offsets outside Tor `200×100` letterboxed bounds. | `rects`, `math`, `screen` | `0630` / `0625` |
| **Tor Browser — First-Party Isolation (FPI)** | Disables or strictly triple-key FPI partitions `(profile_id, top_level_site, frame_origin)` across Topics API (`document.browsingTopics()`, `Sec-Browsing-Topics` / `Observe-Browsing-Topics`), Fenced Frames (`<fencedframe>`, `FencedFrameConfig`, shared-storage urns), and Private State Tokens (`Sec-Private-State-Token` issuance/redemption caches and issuer key commitments), eliminating cross-site cohort and token correlation. | `storage`, `tls` | `0633`–`0635` / `0628`–`0630` |
| **Tor Browser — Font Visibility & Wayfern Bundled OS Font Registry** | Pins Canvas 2D `ctx.textRendering = "geometricPrecision"` shaping and CSS `font-synthesis` (`weight`, `style`, `small-caps`) fallback synthesis strictly to the bundled OS font registry (`prism::fonts`), rejecting host-installed oblique/bold faces and neutralizing Skia/FreeType, CoreText, and DirectWrite synthetic-bolding metric divergence. | `fonts`, `canvas` | `0627`, `0629` / `0622`, `0624` |
| **Wayfern Clean-Room — Deterministic GPU / Audio / WebRTC / Wire Coherence** | Anchors WebGPU `GPUSamplerDescriptor.maxAnisotropy` in lockstep with `prism::webgl::ClampSamplerMaxAnisotropy`, locks TLS 1.3 `psk_key_exchange_modes` (`0x002d`) to canonical `psk_dhe_ke` (`0x01`), enforces deterministic `PannerNode` HRTF distance-attenuation models (`linear`/`inverse`/`exponential`), and coarsens WebRTC Encoded Transform metadata timestamps via `prism::webrtc_sdp`. | `webgl`, `webgpu`, `tls`, `audio`, `webrtc` | `0626`, `0632`, `0636`–`0637` / `0621`, `0627`, `0631`–`0632` |

---

## 4. Graphics, Typography, CSS & SVG Determinism (`0626`–`0630` / `0621`–`0625`)

### Threat Model
1. **WebGPU Sampler Anisotropy Limits & WebGL Parity Probing (`0626` / `0621`):** While WebGL2 `MAX_TEXTURE_MAX_ANISOTROPY_EXT` is anchored (`0057`/`0051`, `0482`/`0477`), `GPUDevice.createSampler({ maxAnisotropy: N })` passes anisotropy levels directly to Dawn (D3D12/Vulkan/Metal) or wgpu. Drivers silently clamp `maxAnisotropy` differently (`16` on desktop discrete GPUs, `8` or `4` on integrated/mobile GPUs, or `1` when mipmap filtering is `nearest`), allowing rendered texel-gradient readbacks to expose GPU tier mismatches against the anchored WebGL profile.
2. **Canvas `textRendering = "geometricPrecision"` Unhinted Shaping Oracle (`0627` / `0622`):** Beyond baseline `ctx.textRendering` hinting (`0507`/`0502`), setting `ctx.textRendering = "geometricPrecision"` disables pixel-grid hinting and exposes raw subpixel glyph outline metrics (`measureText()` fractional advances, `actualBoundingBoxLeft`/`Right`, and kerning pairs). If the canvas falls back to a host-installed font rather than the bundled OS font registry, fractional outline deltas immediately identify the host OS build and font rasterizer.
3. **CSS `prefers-reduced-motion` Live-OS Accessibility Propagation (`0628` / `0623`):** Even with initial media-query and Client-Hints guards (`0129`/`0124`, `0240`/`0235`, `0423`/`0418`), dynamic OS accessibility toggles (Windows "Show animations", macOS "Reduce motion", Linux GTK `gtk-enable-animations`) fire live `MediaQueryList.onchange` events and propagate into nested shadow trees and cross-origin iframes, exposing live host accessibility state.
4. **CSS `font-synthesis` Bundled Registry & Synthetic Bold/Oblique Divergence (`0629` / `0624`):** Toggling `font-synthesis: weight style small-caps` vs. `font-synthesis: none` reveals whether the host OS possesses true bold/italic/small-caps faces for a family or triggers engine-specific synthetic emboldening (DirectWrite algorithmic widening vs. FreeType `FT_GlyphSlot_Embolden` vs. CoreText affine shear), creating measurable bounding-box deltas.
5. **SVG `getScreenCTM()` Subpixel Viewport-to-Screen Matrix Leakage (`0630` / `0625`):** `SVGGraphicsElement.getScreenCTM()` returns a `DOMMatrix` mapping local SVG user units into viewport/screen coordinates. Under fractional display scaling (`1.25x`, `1.5x`, `2.625x`), CSS transforms, or non-integer browser chrome offsets, the `a`, `b`, `c`, `d`, `e`, `f` matrix entries leak unquantized host DPR and subpixel scroll/letterbox residuals.

### Clean-Room C++20 Architecture
Extending `prism::webgl` (`engine/src_overlay/prism/webgl/prism_webgl_limits.{h,cc}`), `prism::webgpu`, `prism::canvas`, `prism::fonts`, `prism::keyboard_css`, `prism::rects`, and `prism::math`:
1. **WebGPU Sampler Anisotropy Limits Anchor (`0626` / `0621`):** Enhance `prism::webgl` alongside `ClampSamplerMaxAnisotropy()` with `ClampWebGpuSamplerAnisotropy(requested_anisotropy, gpu_preset)` and `VerifyWebGpuWebGlAnisotropyParity(webgpu_max, webgl_max)` clamping `GPUSamplerDescriptor::maxAnisotropy` into `[1, 16]` (pinned to the anchored GPU preset ceiling, `16` desktop / `8` mobile) inside `GPUSampler::Create` and `dom::webgpu::Sampler` so WebGPU and WebGL2 anisotropy ceilings remain bit-identical.
2. **Canvas `textRendering` `geometricPrecision` Bundled Coherence (`0627` / `0622`):** Force `CanvasRenderingContext2DState::SetTextRendering("geometricPrecision")` and `CanvasRenderingContext2D` text layout to resolve glyphs exclusively from the bundled OS font registry (`prism::fonts`), quantizing `TextMetrics` fractional advances onto deterministic `0.125 CSS px` steps when `geometricPrecision` disables hinting.
3. **CSS `prefers-reduced-motion` OS Anchor (`0628` / `0623`):** Pin `MediaValues::PrefersReducedMotion()` and `nsMediaFeatures` reduced-motion evaluation strictly to the profile-anchored canonical value (`no-preference` under RFP) across top-level documents, shadow roots, and subframes, suppressing live OS accessibility `onchange` broadcasts.
4. **`font-synthesis` Bundled Registry Clamp (`0629` / `0624`):** Clamp `FontDescription::GetFontSynthesisWeight/Style/SmallCaps` and `gfxFontGroup` synthetic-face selection against the bundled `prism::fonts` face table, applying canonical cross-engine synthetic embolden/oblique advance factors only when the bundled registry lacks an explicit face and never consulting host-installed weights.
5. **SVG `getScreenCTM` Subpixel Quantization (`0630` / `0625`):** Quantize `SVGGraphicsElement::getScreenCTM()` affine components (`e`, `f` translation onto `0.25 CSS px` steps; `a`, `b`, `c`, `d` linear terms onto `1e-4` precision) via `prism::math::QuantizeSubpixelCoord()`, maintaining strict coherence with Tor `200×100` letterboxed viewports.

---

## 5. QUIC / TLS 1.3 Wire Coherence & FPI Topics API / Fenced Frames / Private State Tokens Isolation (`0631`–`0635` / `0626`–`0630`)

### Threat Model
1. **QUIC `max_datagram_frame_size` Transport Parameter Fingerprinting (RFC 9221 §3, `0631` / `0626`):** The QUIC `max_datagram_frame_size` (`0x20`) transport parameter advertises RFC 9221 `DATAGRAM` frame support for HTTP/3 and WebTransport. Authentic Chromium QUICHE advertises `65536` bytes (`0x10000`) when datagrams are enabled, whereas Gecko Neqo advertises `65536` (or `0` when disabled); non-standard values (e.g., `1200`, `1452`, `65535`, or host-MTU-derived sizes) immediately distinguish modified stacks at HTTP/3 edge gateways.
2. **TLS 1.3 `psk_key_exchange_modes` Extension Fingerprinting (RFC 8446 §4.2.9, `0632` / `0627`):** The ClientHello `psk_key_exchange_modes` (`0x002d`) extension advertises supported PSK resumption key-exchange modes (`0x00` = `psk_ke`, `0x01` = `psk_dhe_ke`). Both authentic Chromium M159 (BoringSSL) and Gecko 159 (NSS) advertise strictly `[0x01]` (`psk_dhe_ke` only, enforcing forward secrecy). Advertising `psk_ke` (`0x00`), omitting `0x002d` on TLS 1.3 handshakes, or duplicating mode bytes flags non-authentic TLS stacks.
3. **Topics API Cross-Site Cohort Linkage (`0633` / `0628`):** Even with baseline Topics API suppression (`0433`/`0428`), `document.browsingTopics()`, `<iframe browsingtopics>`, `fetch(..., { browsingTopics: true })`, and `Sec-Browsing-Topics` / `Observe-Browsing-Topics` HTTP headers can leak coarse interest cohorts across unrelated first-party origins if any residual epoch-calculation database or header handler remains active.
4. **Fenced Frames Cross-Site Embedding & Storage Leakage (`0634` / `0629`):** `<fencedframe>` elements, `FencedFrameConfig` opaque URN navigation, `navigator.canLoadAdAuctionFencedFrame()`, and Shared Storage worklets introduce cross-site bidding/selection state and distinct frame-sizing/event-reporting channels that bypass standard iframe FPI boundaries.
5. **Private State Tokens (Trust Tokens) Cross-Site Redemption Tracking (`0635` / `0630`):** Private State Tokens (`document.hasPrivateToken()`, `document.hasRedemptionRecord()`, `Sec-Private-State-Token`, `Sec-Private-State-Token-Crypto-Version`, and `Sec-Redemption-Record`) persist cryptographically blind-signed issuer tokens across top-level sites, creating a cross-site pseudonymous state channel incompatible with Tor-aligned FPI.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`) and `prism::storage_quota`:
1. **QUIC `max_datagram_frame_size` Anchor (`0631` / `0626`):** Add `ClampQuicMaxDatagramFrameSize(raw_size)` in `prism::tls` (exported via C-ABI symbol `#38`, `prism_quic_clamp_datagram_frame_size`) clamping QUIC `max_datagram_frame_size` (`0x20`) inside QUICHE (`QuicConfig`) and Neqo (`Http3Session`) to canonical `0` (disabled) or `[1200, 65536]` with `65536` (`64 KiB`) as the anchored browser ceiling, preventing host-MTU leakage.
2. **TLS 1.3 `psk_key_exchange_modes` Anchor (`0632` / `0627`):** Add `ValidateTlsPskKeyExchangeModes(modes_csv)` in `prism::tls` leveraging the existing `kExtPskKeyExchangeModes` (`0x002d`) constant and `TlsClientHelloProfile::psk_key_exchange_modes` field to enforce strictly `[0x01]` (`psk_dhe_ke`) on every TLS 1.3 ClientHello in BoringSSL (`SSLClientSocketImpl`) and NSS (`nsNSSIOLayer`), rejecting `psk_ke` (`0x00`) and duplicate/unknown bytes.
3. **Triple-Key FPI Disable/Isolation for Topics API, Fenced Frames, and Private State Tokens (`0633`–`0635` / `0628`–`0630`):** Disable cross-site cohort/token issuance and bind any retained API surface or local state strictly to:
   $$\text{FpiPartitionKey} = \text{ComputePartitionedStorageKeyHash}(\text{profile\_id},\; \text{top\_level\_site},\; \text{frame\_origin})$$
   stripping `Sec-Browsing-Topics`, `Observe-Browsing-Topics`, `Sec-Private-State-Token`, and `Sec-Redemption-Record` headers and returning empty/rejected results for cross-site Topics, Fenced Frame URN, and Private State Token queries.

| Wire / Partition Parameter | Chromium M159 Anchor | Gecko 159 Anchor | Coherence Guard |
| :--- | :---: | :---: | :--- |
| **QUIC `max_datagram_frame_size` (`0x20`)** | `65536` (`64 KiB` canonical QUICHE) | `65536` (`64 KiB` canonical Neqo) | Clamped by `prism_quic_clamp_datagram_frame_size` |
| **TLS 1.3 `psk_key_exchange_modes` (`0x002d`)** | `0x01` (`psk_dhe_ke` only) | `0x01` (`psk_dhe_ke` only) | Validated by `ValidateTlsPskKeyExchangeModes` |
| **Topics API & Fenced Frames Scope** | Disabled / triple-key FPI isolated | Disabled / triple-key FPI isolated | Zero cross-site cohort or URN state leaks |
| **Private State Tokens Store & Headers** | Disabled / triple-key FPI isolated | Disabled / triple-key FPI isolated | Strips issuance/redemption headers & tokens |

---

## 6. Audio, WebRTC, WebAssembly, ICU & Long Animation Frames Hardening (`0636`–`0640` / `0631`–`0635`)

### Threat Model
1. **WebAudio `PannerNode` HRTF Distance Attenuation Drift (`0636` / `0631`):** Even with deterministic HRTF impulse-response kernels (`0546`/`0541`), `PannerNode` distance-gain calculations (`distanceModel` = `"linear"`, `"inverse"`, `"exponential"` with `refDistance`, `maxDistance`, `rolloffFactor`, and directional cone inner/outer gain) execute platform-specific `powf`/`sqrtf` and SIMD gain-ramp paths (AVX2 FMA vs. NEON vs. scalar), producing distinct `OfflineAudioContext` float32 signatures at non-trivial source/listener coordinates.
2. **WebRTC Encoded Transform Metadata Timestamp Oracle (`0637` / `0632`):** Beyond initial Encoded Transform frame-timestamp clamping (`0547`/`0542`), `RTCEncodedVideoFrame.getMetadata()` and `RTCEncodedAudioFrame.getMetadata()` expose `captureTime`, `receiveTime`, `rtpTimestamp`, and `senderCaptureTimeOffset` with microsecond or 90 kHz clock-tick granularity. Correlating these metadata clocks against `performance.now()` leaks hardware encoder pipeline latency, NTP clock drift, and capture-driver scheduling cadence.
3. **WebAssembly GC (`struct.new`/`array.new`) Allocation Timing Side Channel (`0638` / `0633`):** WebAssembly GC objects (`struct.new`, `array.new_default`, `ref.cast`) allocate inside V8's Oilpan/Young-Generation nursery or SpiderMonkey's GC nursery. Tight allocation bursts triggering minor GC sweeps reveal L1/L2 cache line sizes, nursery sizing heuristics tied to host RAM, and microarchitectural write-barrier latency.
4. **`Intl.DisplayNames` Worker & Fallback Locale Leakage (`0639` / `0634`):** Even with prior `Intl.DisplayNames` locale checks (`0238`/`0233`, `0548`/`0543`), constructing `new Intl.DisplayNames(undefined, { type: "region" | "language" | "script" | "currency" | "calendar" | "dateTimeField", fallback: "code" | "none" })` inside SharedWorkers, ServiceWorkers, or detached iframes can resolve host OS locale overrides or non-bundled ICU display-name tables.
5. **Long Animation Frames (LoAF) API High-Resolution Main-Thread Profiling (`0640` / `0635`):** `PerformanceLongAnimationFrameTiming` (`PerformanceObserver({ type: "long-animation-frame" })`) reports `renderStart`, `styleAndLayoutStart`, `firstUIEventTimestamp`, `blockingDuration`, `duration`, and per-script `PerformanceScriptTiming` entries (`executionStart`, `forcedStyleAndLayoutDuration`). Uncoarsened sub-millisecond timestamps and `forcedStyleAndLayoutDuration` values create a high-precision CPU single-thread and layout-engine profiler.

### Clean-Room C++20 Architecture
Extending `prism::webrtc_sdp` (`engine/src_overlay/prism/webrtc/prism_webrtc_sdp.{h,cc}`), `prism::timing` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`), `prism::audio`, `prism::math`, `prism::wasm_simd`, and `prism::intl`:
1. **WebAudio `PannerNode` HRTF Deterministic Distance (`0636` / `0631`):** Route `PannerHandler::ProcessSampleAccurateValues` and `PannerNode` distance-attenuation gain (`linear`, `inverse`, `exponential`) and cone-attenuation factors through `prism::math` canonical `double`-promoted evaluation rounded to `1e-6` float32 steps with denormals flushed to `+0.0`, eliminating AVX2/NEON/FMA distance-gain divergence.
2. **WebRTC Encoded Transform Timestamp Coarsening (`0637` / `0632`):** Enhance `prism::webrtc_sdp` alongside `CoarsenEncodedFrameTimestampUs(raw_us)` with `CoarsenEncodedTransformMetadataMs(raw_ms)` (snapping `captureTime`, `receiveTime`, and `senderCaptureTimeOffset` onto deterministic `1.0 ms` RFP steps and zeroing sub-millisecond capture-clock offsets) inside `RTCEncodedVideoFrameDelegate` / `RTCRtpScriptTransform`.
3. **Wasm GC Allocation Timing Clamp (`0638` / `0633`):** Route `wasm-objects.cc` / `WasmGcObject.cpp` GC-sweep boundary observations and `performance.now()` reads immediately following Wasm GC allocation bursts through `prism::timing::ClampWasmGcAllocTimingMs()` (`0.1 ms` RFP quantum with monotonic progression), masking nursery-size and cache-hierarchy timing signatures.
4. **`Intl.DisplayNames` Locale Anchor (`0639` / `0634`):** Pin `JSDisplayNames::New()` and `js::intl::DisplayNames` locale resolution (`type`, `style`, `languageDisplay`, `fallback`) exclusively to `PrismRuntimeProfile::locale` and bundled `icudtl.dat` across main-thread, iframe, Dedicated/SharedWorker, and ServiceWorker contexts.
5. **Long Animation Frames (LoAF) RFP Coarsening (`0640` / `0635`):** Add `CoarsenLongAnimationFrameMs(raw_ms)` in `prism::timing` (exported via C-ABI symbol `#37`, `prism_timing_coarsen_loaf_ms`) rounding `PerformanceLongAnimationFrameTiming` timestamps (`startTime`, `renderStart`, `styleAndLayoutStart`, `duration`, `blockingDuration`) onto deterministic `16.67 ms` (`60 Hz` compositor) / `50.0 ms` RFP buckets (clamped to `[0.0, 60000.0] ms`) inside `AnimationFrameTimingMonitor` / `PerformanceObserver`.

---

## 7. C++20 Overlay Enhancements & `38`-Symbol C-ABI Design (`libprism_engine.so`)

### Wave 21 C++20 Overlay Enhancements (`engine/src_overlay/prism/`)
1. **`webgl` (`prism_webgl_limits.{h,cc}`):** Builds on `WebGlLimits`, `GpuPreset`, `VerifyWebGlCoherence()`, and `ClampSamplerMaxAnisotropy()` to add `ClampWebGpuSamplerAnisotropy(requested_anisotropy, preset)` and `VerifyWebGpuWebGlAnisotropyParity(webgpu_max, webgl_max)` guaranteeing bit-identical anisotropy ceilings (`[1, 16]` desktop / `[1, 8]` mobile) across WebGL2 and WebGPU samplers.
2. **`webrtc` (`prism_webrtc_sdp.{h,cc}`):** Builds on `WebRtcSdpConfig`, `RewriteSdp()`, and `CoarsenEncodedFrameTimestampUs()` to add `CoarsenEncodedTransformMetadataMs(raw_ms)` and `SanitizeEncodedTransformCaptureOffsetMs(raw_offset_ms)` clamping `RTCEncodedVideoFrame`/`RTCEncodedAudioFrame` metadata timestamps onto `1.0 ms` RFP steps and stripping host capture-clock offsets.
3. **`timing` (`prism_performance_timing.{h,cc}`):** Builds on `MonotonicTimingClamper`, `CoarsenIntersectionObserverTimeMs()`, and `ClampEventTimingDurationMs()` to add `CoarsenLongAnimationFrameMs(raw_ms)` (backing C-ABI `#37`, `prism_timing_coarsen_loaf_ms`) and `ClampWasmGcAllocTimingMs(raw_ms)` enforcing deterministic `16.67 ms` / `50.0 ms` LoAF coarsening and `0.1 ms` Wasm GC allocation-timing clamping.
4. **C-ABI Backing Helpers (`tls`):** Extends `prism::tls` (`prism_tls_ja4_profile.{h,cc}`) with `ClampQuicMaxDatagramFrameSize(raw_size)` (backing C-ABI `#38`, `prism_quic_clamp_datagram_frame_size`) and `ValidateTlsPskKeyExchangeModes(modes_csv)` enforcing canonical RFC 9221 datagram frame ceilings (`0` or `[1200, 65536]`) and RFC 8446 `psk_dhe_ke` (`0x01`) wire compliance.

### Complete `38`-Symbol Export Table (`engine/ffi/libprism_engine.so`)

`engine/ffi/libprism_engine.so` exposes a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). Every symbol is `noexcept`-guarded across the C boundary and returns standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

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
| 35 | `prism_timing_clamp_event_duration_ms(raw_duration_ms, out_clamped_ms)` | Wave 20 Baseline | `prism_performance_timing` — clamps and rounds `PerformanceEventTiming.duration` onto deterministic `8.0 ms` RFP steps (`[0.0, 10000.0] ms` bounds) |
| 36 | `prism_tls_validate_sigalgs_order(sigalgs_csv)` | Wave 20 Baseline | `prism_tls_ja4_profile` — validates canonical TLS 1.3 ClientHello `signature_algorithms` (`0x000d`) wire order for Chromium M159 BoringSSL and Gecko 159 NSS with zero duplicates |
| **37** | **`prism_timing_coarsen_loaf_ms(raw_loaf_ms, out_coarsened_ms)`** | **Wave 21 Additive** | **`prism_performance_timing` — coarsens Long Animation Frames (LoAF) timestamps and durations onto deterministic `16.67 ms` (`60 Hz`) RFP compositor ticks (`[0.0, 60000.0] ms` bounds)** |
| **38** | **`prism_quic_clamp_datagram_frame_size(raw_size, out_clamped_size)`** | **Wave 21 Additive** | **`prism_tls_ja4_profile` — clamps QUIC RFC 9221 `max_datagram_frame_size` (`0x20`) to canonical `0` (disabled) or `[1200, 65536]` byte ceiling (`65536` anchored browser default)** |

### Wave 21 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #37: Coarsens a raw Long Animation Frames (LoAF) timestamp or
 * duration (in ms) onto deterministic 16.67 ms (60 Hz compositor) RFP steps
 * within [0.0, 60000.0] ms, writing the coarsened value into
 * *out_coarsened_ms.
 * Returns PRISM_OK (0) on success,
 * PRISM_ERR_INVALID_ARG (-1) if out_coarsened_ms is NULL, or if raw_loaf_ms
 * is NaN, Inf, or < 0.0. */
PRISM_CABI_EXPORT int32_t prism_timing_coarsen_loaf_ms(
    double raw_loaf_ms,
    double* out_coarsened_ms);

/* Symbol #38: Clamps a QUIC RFC 9221 max_datagram_frame_size (0x20) transport
 * parameter (in bytes) to canonical 0 (disabled) or [1200, 65536] bytes
 * (65536 canonical Chromium QUICHE / Gecko Neqo ceiling), writing the clamped
 * value into *out_clamped_size.
 * Returns PRISM_OK (0) on success,
 * PRISM_ERR_INVALID_ARG (-1) if out_clamped_size is NULL. */
PRISM_CABI_EXPORT int32_t prism_quic_clamp_datagram_frame_size(
    uint32_t raw_size,
    uint32_t* out_clamped_size);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive:** Symbols `#1`–`#36` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#37`–`#38` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`38` `prism_*` exports).

---

## 8. Clean-Room Compliance & Verification Gates

Every Wave 21 patch (`0626`–`0640` Chromium, `0621`–`0635` Gecko), overlay enhancement (`webgl`, `webrtc`, `timing`, `tls`), and C-ABI symbol addition (`#37`–`#38`) must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,275/1,275`** patches (`640` Chromium `0001`–`0640` + `635` Gecko `0001`–`0635`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/proprietary-blob/JS-injection patterns.
2. **Native C++20 & `38`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies `38` exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/NaN C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
