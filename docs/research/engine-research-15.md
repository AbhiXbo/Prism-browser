<!--
Copyright (c) 2026 Prism Browser Contributors.
SPDX-License-Identifier: MIT OR Apache-2.0
-->

# Prism Browser — Wave 15 Deep Research & Clean-Room Architecture (`1,095/1,095` Dual-Engine Milestone)

> **License:** Dual-licensed under `MIT OR Apache-2.0` (100% clean-room permissive open source; zero copyleft code, zero proprietary DRM blobs, zero JavaScript fingerprint injection, zero Python in shipped runtime binaries).  
> **Milestone Target:** **`1,095/1,095` Dual-Engine Clean-Room Patch Series** (`550` Chromium M159 `0001`–`0550` + `545` Gecko 159 `0001`–`0545`) and **`26`-Symbol Native C-ABI (`engine/ffi/libprism_engine.so`)**.  
> **Scope:** Concise clean-room technical specification advancing Prism Browser from the verified Wave 14 `1,065/1,065` baseline (`v0.1.0-alpha.67`) by `+15` patches per engine (`+30` total) across five high-entropy native surfaces: (1) **DNS SVCB/ECH Retry FPI Partitioning**, (2) **HTTP/3 GREASE Settings Coherence**, (3) **CSS Anchor Positioning & Fullscreen Letterboxing**, (4) **WebAudio HRTF Determinism**, and (5) **WebRTC Encoded Transform Coarsening**, paired with the additive **`26`-symbol C-ABI** design for `libprism_engine.so`.

---

## 1. Milestone Baseline & Wave 15 Delta

Prism Browser enforces a locked two-layer native architecture: a shared 35-module ISO C++20 overlay (`engine/src_overlay/prism/`) linked directly into both **Chromium M159** and **Gecko 159** and exported via `engine/ffi/libprism_engine.so`, paired with the native C++20 control-plane daemon (`daemon/prismd`) and Flutter Desktop / Android Kotlin / iOS Swift clients. Every patch consumes the immutable `PrismRuntimeProfile` loaded at process startup (`--prism-profile=<path>` / `PRISM_PROFILE_PATH` via `engine/src_overlay/prism/profile_loader/prism_profile_loader.{h,cc}`) and anchored to real-device physical captures (`corpus/anchors/`, `44` physical device anchor profiles).

| Architecture Dimension | Verified Wave 14 Baseline (`v0.1.0-alpha.67`) | Wave 15 Target | Authoritative Path |
| :--- | :--- | :--- | :--- |
| **Chromium M159 Patch Series** | `535` patches (`0001`–`0535`) | **`550` patches (`0001`–`0550`, `+15`)** | `engine/chromium_patches/` |
| **Gecko 159 Patch Series** | `530` patches (`0001`–`0530`) | **`545` patches (`0001`–`0545`, `+15`)** | `engine/gecko_patches/` |
| **Combined Dual-Engine Patches** | `1,065` clean-room patches | **`1,095` clean-room patches (`+30`)** | `engine/prism_patcher.py` |
| **Shared ISO C++20 Overlay** | `35` modules (`70` `.h`/`.cc` + `BUILD.gn`) | **`35` modules** (Wave 15 helper extensions) | `engine/src_overlay/prism/` |
| **Exported C-ABI (`libprism_engine.so`)** | `24` symbols (`prism_cabi.{h,cc}`) | **`26` symbols (`+2` additive exports)** | `engine/ffi/prism_cabi.{h,cc}` |
| **Compiler & Warning Gate** | `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared` | Identical strict `-Werror` gate | `engine/ffi/Makefile` |

The permanent 5-patch numbering offset between Chromium (`0001`–`0550`) and Gecko (`0001`–`0545`) originates in the early `0101`–`0260` / `0101`–`0255` Blink/Mojo IPC plumbing range; all subsequent waves advance in strict `+15` / `+15` functional lockstep.

---

## 2. Dual-Engine `1,095/1,095` Patch Series Blueprint (`0536`–`0550` Chromium / `0531`–`0545` Gecko)

Wave 15 introduces zero duplicate surfaces against the verified `1,065` patches, extending prior DNS SVCB/HTTPS RR & ECH isolation (`0403`/`0398`, `0416`/`0411`), HTTP/3 GREASE frame & QPACK isolation (`0432`/`0427`, `0526`/`0521`), Tor letterboxing (`0485`/`0480`, `0495`/`0490`, `0500`/`0495`, `0508`/`0503`, `0520`/`0515`, `0534`/`0529`, `0535`/`0530`), WebAudio DSP determinism (`0473`/`0468`, `0486`/`0481`, `0516`/`0511`, `0532`/`0527`), and WebRTC RTP/SCTP guards (`0379`/`0374`, `0424`/`0419`, `0517`/`0512`).

| Domain | Chromium M159 Slot & Slug (`engine/chromium_patches/`) | Gecko 159 Slot & Slug (`engine/gecko_patches/`) | Target Upstream C++ Files (Chromium / Gecko) | Backing Overlay Modules |
| :--- | :--- | :--- | :--- | :--- |
| **DNS SVCB/ECH: Retry Cache FPI** | `0536-net-dns-svcb-ech-retry-config-fpi-partition.patch` | `0531-netwerk-dns-svcb-ech-retry-config-fpi-partition.patch` | `net/dns/host_cache.cc` & `net/socket/ssl_client_socket_impl.cc` / `netwerk/dns/nsHostResolver.cpp` & `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `storage`, `profile_loader` |
| **DNS SVCB/ECH: Fallback & Hints** | `0537-net-dns-svcb-alpn-ip-hint-retry-fpi-guard.patch` | `0532-netwerk-dns-svcb-alpn-ip-hint-retry-fpi-guard.patch` | `net/dns/host_resolver_manager_job.cc` / `netwerk/dns/TRRQuery.cpp` | `tls`, `socks5_media_caps`, `profile_loader` |
| **DNS SVCB/ECH: Retry Timing** | `0538-net-ech-grease-retry-handshake-timing-coarsen.patch` | `0533-security-ech-grease-retry-handshake-timing-coarsen.patch` | `net/socket/ssl_client_socket_impl.cc` / `security/manager/ssl/nsNSSIOLayer.cpp` | `tls`, `timing`, `profile_loader` |
| **HTTP/3 GREASE: Settings IDs** | `0539-net-http3-grease-settings-id-value-coherence.patch` | `0534-netwerk-http3-grease-settings-id-value-coherence.patch` | `net/third_party/quiche/src/quiche/quic/core/http/quic_spdy_session.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **HTTP/3 GREASE: Stream Cadence** | `0540-net-http3-grease-uni-stream-frame-cadence-anchor.patch` | `0535-netwerk-http3-grease-uni-stream-frame-cadence-anchor.patch` | `net/quic/quic_chromium_client_session.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **HTTP/3 GREASE: Extension Order** | `0541-net-http3-settings-extension-order-anchor.patch` | `0536-netwerk-http3-settings-extension-order-anchor.patch` | `net/quic/quic_session_pool.cc` / `netwerk/protocol/http/Http3Session.cpp` | `tls`, `profile_loader` |
| **CSS Anchor: `anchor()` Letterbox** | `0542-blink-css-anchor-positioning-letterbox-clamp.patch` | `0537-layout-css-anchor-positioning-letterbox-clamp.patch` | `third_party/blink/renderer/core/layout/anchor_evaluator_impl.cc` / `layout/generic/AnchorPositioningUtils.cpp` | `screen`, `rects`, `keyboard_css` |
| **Fullscreen: Viewport Letterbox** | `0543-blink-fullscreen-viewport-letterbox-grid-clamp.patch` | `0538-dom-fullscreen-viewport-letterbox-grid-clamp.patch` | `third_party/blink/renderer/core/fullscreen/fullscreen.cc` / `dom/base/Document.cpp` | `screen`, `rects`, `profile_loader` |
| **Fullscreen: Transition Timing** | `0544-blink-fullscreen-change-event-timing-coarsen.patch` | `0539-dom-fullscreen-change-event-timing-coarsen.patch` | `third_party/blink/renderer/core/fullscreen/fullscreen.cc` / `dom/base/Document.cpp` | `timing`, `screen`, `profile_loader` |
| **WebAudio HRTF: Azimuth/Elev** | `0545-blink-webaudio-hrtf-panner-interpolation-deterministic.patch` | `0540-dom-webaudio-hrtf-panner-interpolation-deterministic.patch` | `third_party/blink/renderer/platform/audio/hrtf_panner.cc` / `dom/media/webaudio/blink/HRTFPanner.cpp` | `audio`, `math`, `profile_loader` |
| **WebAudio HRTF: FFT & FTZ** | `0546-blink-webaudio-hrtf-kernel-fft-ftz-deterministic.patch` | `0541-dom-webaudio-hrtf-kernel-fft-ftz-deterministic.patch` | `third_party/blink/renderer/platform/audio/hrtf_kernel.cc` / `dom/media/webaudio/blink/HRTFKernel.cpp` | `audio`, `math`, `wasm_simd` |
| **WebAudio HRTF: Distance Model** | `0547-blink-webaudio-panner-distance-listener-fpu-clamp.patch` | `0542-dom-webaudio-panner-distance-listener-fpu-clamp.patch` | `third_party/blink/renderer/modules/webaudio/panner_node.cc` / `dom/media/webaudio/PannerNode.cpp` | `audio`, `math`, `profile_loader` |
| **WebRTC Transform: Timestamp** | `0548-blink-webrtc-encoded-transform-timestamp-coarsen.patch` | `0543-dom-webrtc-encoded-transform-timestamp-coarsen.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_encoded_video_frame.cc` & `rtc_encoded_audio_frame.cc` / `dom/media/webrtc/jsapi/RTCEncodedVideoFrame.cpp` & `RTCEncodedAudioFrame.cpp` | `webrtc_codec`, `timing`, `profile_loader` |
| **WebRTC Transform: Metadata** | `0549-blink-webrtc-encoded-frame-metadata-sanitize.patch` | `0544-dom-webrtc-encoded-frame-metadata-sanitize.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_encoded_video_frame_delegate.cc` / `dom/media/webrtc/jsapi/RTCEncodedFrameBase.cpp` | `webrtc`, `webrtc_codec`, `profile_loader` |
| **WebRTC Transform: Pacing** | `0550-blink-webrtc-script-transformer-pacing-coarsen.patch` | `0545-dom-webrtc-script-transformer-pacing-coarsen.patch` | `third_party/blink/renderer/modules/peerconnection/rtc_rtp_script_transformer.cc` / `dom/media/webrtc/jsapi/RTCRtpScriptTransformer.cpp` | `webrtc_codec`, `timing`, `profile_loader` |

---

## 3. DNS SVCB/ECH Retry FPI Partitioning

### Threat Model
Waves 1–14 partitioned baseline DNS SVCB/HTTPS RR lookups (`0403`/`0398`), initial ECH config caches (`0416`/`0411`), and TLS 1.3 session tickets (`0527`/`0522`). However, the **ECH rejection-and-retry path** (RFC 9460 SVCB/HTTPS RR + TLS 1.3 Encrypted Client Hello `retry_configs`) creates a stealth cross-site supercookie and network-topology oracle:
1. **Cross-Site `retry_configs` Tracking Oracle:** When a client presents a stale or mismatched ECHConfig to a public-name CDN front-end, the server rejects ECH in `EncryptedExtensions` and returns a fresh `ECHConfigList` (`retry_configs`) containing an opaque `config_id` (`uint8_t`) and public key. If the engine caches `retry_configs` keyed only by `(hostname, port)` without First-Party Isolation (FPI), a tracker on Top-Level Site A can serve a unique `retry_configs` payload that the browser silently replays when connecting to the same CDN from Top-Level Site B—correlating visits even with cookies and TLS tickets cleared.
2. **SVCB `alpn` / `ipv4hint` / `ipv6hint` Retry Fallback Divergence:** Falling back across SVCB priority records (`SvcPriority`) or caching `ipv4hint`/`ipv6hint` records across partitions leaks prior DNS state and can bypass proxy DNS resolution when hints are used directly without re-checking proxy policy.
3. **ECH Retry Handshake Timing Oracle:** Uncoarsened round-trip deltas between the initial ECH rejection and the automatic retry handshake distinguish cached-retry hits from cold DNS-over-HTTPS (DoH) SVCB refreshes.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`), building directly on `ValidateTlsSessionPartitionKey()`, `ComputeFpiTlsPartitionHash()`, and `IsEchConfigCachePartitionValid()`:
1. **FPI-Keyed ECH `retry_configs` Store (`0536` / `0531`):** Bind every cached ECH `retry_configs` list strictly to the composite FPI key:
   $$\text{EchRetryKey} = H\!\Big(\text{kEchRetry} \;\|\; \text{profile\_id} \;\|\; \text{PartitionKey} \;\|\; \text{public\_name} \;\|\; \text{inner\_sni}\Big)$$
   where $\text{PartitionKey}$ is Chromium's `net::NetworkAnonymizationKey` `(top_level_site, frame_site, is_cross_site)` or Gecko's `OriginAttributes` `(firstPartyDomain, partitionKey, userContextId)`. `retry_configs` are memory-only (never persisted to disk), strictly bounded to `1` retry attempt per handshake (preventing infinite retry tracking loops), capped at `300 s` TTL, and flushed immediately on site-data clear or `daemon/prismd` proxy rotation.
2. **SVCB Hint & Fallback Isolation (`0537` / `0532`):** Key `HostCache` / `TRRQuery` SVCB fallback records by `PartitionKey`, suppress direct `ipv4hint`/`ipv6hint` socket dialing whenever a SOCKS5/HTTP proxy is active (preserving remote proxy DNS resolution), and filter SVCB `alpn` upgrades strictly through `prism::tls::IsAlpsProtocolAllowed()` (`h3`, `h2`, `http/1.1`).
3. **Retry & GREASE Timing Coarsening (`0538` / `0533`):** Quantize ECH retry completion and DNS SVCB refresh timestamps exposed via `PerformanceResourceTiming` onto `prism::timing::MonotonicTimingClamper` buckets (`kTorRfpMinGranularityMs = 0.1 ms` floor), eliminating sub-millisecond separation of ECH GREASE vs. ECH retry handshakes.

---

## 4. HTTP/3 GREASE Settings Coherence

### Threat Model
Wave 10 (`0432`/`0427`) anchored HTTP/3 GREASE frame types and Wave 14 (`0526`/`0521`) isolated QPACK dynamic tables. Yet HTTP/3 wire-level **`SETTINGS` frame fingerprinting** (RFC 9114 §7.2.4 / §7.2.8) remains a primary passive classifier for anti-bot edge proxies (Cloudflare, Akamai, Fastly):
1. **Non-Canonical GREASE Setting Identifiers & Values:** RFC 9114 reserves identifiers of the form $0x1f \cdot N + 0x21$ (for non-negative integer $N$) for GREASE `SETTINGS` parameters, unidirectional stream types, and frame types. Real Chromium M159 (`quiche`) and Gecko 159 (`neqo-http3`) emit a single random RFC 9114 GREASE setting with a bounded varint value per HTTP/3 control stream. Hardcoded GREASE IDs, missing GREASE settings, or out-of-range values immediately flag custom or patched clients.
2. **HTTP/3 `SETTINGS` Ordering & Extension Drift:** Divergence in emitted `SETTINGS` parameter sets—specifically `SETTINGS_QPACK_MAX_TABLE_CAPACITY (0x01)`, `SETTINGS_MAX_FIELD_SECTION_SIZE (0x06)`, `SETTINGS_QPACK_BLOCKED_STREAMS (0x07)`, `SETTINGS_ENABLE_CONNECT_PROTOCOL (0x08)`, and `SETTINGS_H3_DATAGRAM (0x33)`—or inconsistent unidirectional GREASE stream emission exposes engine/profile mismatches against the TLS JA4 ClientHello and `User-Agent`.

### Clean-Room C++20 Architecture
Extending `prism::tls` (`engine/src_overlay/prism/tls/prism_tls_ja4_profile.{h,cc}`), complementing existing `IsGreaseValue()` (RFC 8701) with an RFC 9114 62-bit varint GREASE validator:
1. **RFC 9114 GREASE Identifier & Value Coherence (`0539` / `0534`):** Add `IsHttp3GreaseIdentifier(uint64_t id)` verifying `(id >= 0x21) && ((id - 0x21) % 0x1f == 0)` within the QUIC 62-bit varint ceiling ($< 2^{62}$). Derive each HTTP/3 connection's GREASE setting ID and value per-session from `(profile_seed, connection_nonce)` using `SplitMix64` so every new QUIC session emits a fresh, spec-compliant GREASE identifier without cross-connection correlation or static ID leakage.
2. **Unidirectional GREASE Stream & Frame Cadence (`0540` / `0535`):** Anchor Chromium `QuicChromiumClientSession` and Gecko `Http3Session` unidirectional GREASE stream emission to authentic engine defaults (one GREASE unidirectional stream opened alongside the control/QPACK streams with a bounded payload `<= 8` bytes), preventing timing or byte-count anomalies on the first QUIC flight.
3. **Coherent HTTP/3 `SETTINGS` Anchor Table (`0541` / `0536`):** Enforce engine-authentic `SETTINGS` frames synchronized with the active `PrismRuntimeProfile`:

| HTTP/3 `SETTINGS` Parameter | Wire ID | Chromium M159 Anchor | Gecko 159 (`neqo`) Anchor |
| :--- | :---: | :---: | :---: |
| `SETTINGS_QPACK_MAX_TABLE_CAPACITY` | `0x01` | `65536` | `65536` (`0` in static-only RFP) |
| `SETTINGS_MAX_FIELD_SECTION_SIZE` | `0x06` | `262144` (`256 KiB`) | `262144` (`256 KiB`) |
| `SETTINGS_QPACK_BLOCKED_STREAMS` | `0x07` | `100` | `100` (`0` in static-only RFP) |
| `SETTINGS_ENABLE_CONNECT_PROTOCOL` | `0x08` | `1` | `1` |
| `SETTINGS_H3_DATAGRAM` | `0x33` | `1` (RFC 9297) | `1` (RFC 9297) |
| **RFC 9114 GREASE Setting** | `0x1f * N + 0x21` | `1` fresh per-session ID/value | `1` fresh per-session ID/value |

---

## 5. CSS Anchor Positioning & Fullscreen Letterboxing

### Threat Model
Waves 11–14 locked Tor `200×100` letterboxing across `window.outerWidth/Height` (`0485`/`0480`), `IntersectionObserver` (`0495`/`0490`), Document Picture-in-Picture (`0500`/`0495`), CSS Container Queries (`0508`/`0503`), Window Controls Overlay (`0520`/`0515`), EditContext (`0534`/`0529`), and VirtualKeyboard (`0535`/`0530`). Two high-precision geometry escape hatches remain:
1. **CSS Anchor Positioning Viewport-Edge Probing (W3C CSS Anchor Positioning Level 1):** Using `position-anchor`, `anchor()`, `anchor-size()`, `position-area`, and `@position-try` fallbacks with `position-try-fallbacks: flip-block, flip-inline`, a script can place an anchored popover near the bottom/right edge of the document and observe which `@position-try` fallback fires (or read `getComputedStyle()` / `getBoundingClientRect()`). If the layout engine evaluates overflow against the unletterboxed physical window or raw viewport scrollbar gutter instead of the quantized letterbox grid, it recovers exact sub-200px horizontal and sub-100px vertical window dimensions.
2. **Fullscreen API Monitor-Resolution Bypass (W3C Fullscreen API):** Calling `element.requestFullscreen()` expands the viewport to the physical display resolution (e.g., `3440×1440`, `2560×1600`, or `1512×982` notch-cropped Retina), instantly bypassing Tor letterboxing and exposing exact host panel geometry, OS menu-bar/notch cutouts, and multi-monitor scaling, while `fullscreenchange` transition timing reveals macOS Space animation vs. Windows DWM vs. Linux Wayland compositor latency.

### Clean-Room C++20 Architecture
Extending `prism::screen` (`engine/src_overlay/prism/screen/prism_screen_viewport.{h,cc}`), `prism::privacy` (`engine/src_overlay/prism/rects/prism_client_rects.{h,cc}`), and `prism::timing`:
1. **CSS Anchor Positioning Letterbox Clamp (`0542` / `0537`):** Route `AnchorEvaluatorImpl` (Chromium) and `AnchorPositioningUtils` (Gecko) containing-block and `@position-try` overflow bounds strictly through `prism::screen::QuantizeLetterboxViewport(raw_w, raw_h, &lb_w, &lb_h)` (`200 px` width × `100 px` height step grid). Anchor-positioned `inset` evaluations and `anchor-size()` results are verified against `prism::privacy::VerifyContainerQueryRectCoherence()` and receive the same deterministic `FarbleBoundingClientRect()` subpixel perturbation (`<= 0.005 px`) when queried from DOM APIs.
2. **Fullscreen Viewport Letterbox Grid Clamp (`0543` / `0538`):** When a document enters fullscreen via `Element.requestFullscreen()`, clamp the reported CSS layout viewport, `VisualViewport`, `screen.width/height`, and `@media (display-mode: fullscreen)` bounding box to the quantized letterbox dimensions centered inside the physical surface (with neutral black pillarbox/letterbox margins rendered outside the content viewport), matching the active `ScreenViewportMetrics` preset (`DisplayPresetId`) without leaking raw monitor cutouts or ultrawide host panels.
3. **Fullscreen Transition Timing Coarsening (`0544` / `0539`):** Quantize `fullscreenchange` and `fullscreenerror` event dispatch and promise settlement onto canonical `16.67 ms` (`kTorRfpDefaultGranularityMs`) frame boundaries via `prism::timing::AlignSubframeCommitTimestamp()`, masking OS compositor animation latency differences.

---

## 6. WebAudio HRTF Determinism

### Threat Model
Waves 10–14 locked `BiquadFilterNode` (`0473`/`0468`), `DynamicsCompressorNode` (`0486`/`0481`), `ConvolverNode` (`0516`/`0511`), and `WaveShaperNode` (`0532`/`0527`). The **`PannerNode` with `panningModel = "HRTF"`** (W3C Web Audio API §1.23) remains one of the highest-entropy audio fingerprinting primitives in modern browsers:
1. **Cross-Architecture SIMD & FMA Divergence:** HRTF spatialization convolves mono/stereo input against KEMAR Head-Related Impulse Response (HRIR) elevation/azimuth kernels using 512-sample FFT overlap-add (`HRTFPanner` / `HRTFKernel`). Hardware-specific FFT backends (x86 AVX2/FMA3 vs. ARM64 NEON vs. Apple vDSP/Accelerate) produce distinct ULP-level mantissa differences in `OfflineAudioContext.startRendering()` output—reliably separating CPU microarchitectures and OS DSP frameworks.
2. **Subnormal (Denormal) Floating-Point & Azimuth Interpolation Drift:** Near-zero tail samples in HRIR convolution and trigonometric azimuth/elevation cross-fading (`std::sin`/`std::cos`/`std::atan2`) exhibit platform-dependent libm rounding and subnormal flush-to-zero (FTZ) behavior, producing a unique hash per `(OS, CPU, libm)` tuple.

### Clean-Room C++20 Architecture
Extending `prism::audio` (`engine/src_overlay/prism/audio/prism_audio_farbler.{h,cc}`), building directly on `Fnv1a64`, `SplitMix64`, `AudioFarbler`, and `VerifyWaveShaperOversampleCoherence()`:
1. **Deterministic HRTF Azimuth/Elevation Interpolation (`0545` / `0540`):** Quantize `PannerNode` azimuth (`15°` KEMAR grid interpolation weights) and elevation coefficients to a canonical 24-bit fixed-precision mantissa grid prior to kernel cross-fade, eliminating `libm` trigonometric ULP divergence across glibc, musl, macOS libSystem, and Windows UCRT.
2. **Canonical FFT Overlap-Add & Subnormal FTZ Enforcement (`0546` / `0541`):** Disable FMA contraction (`#pragma STDC FP_CONTRACT OFF`) in the HRTF convolution path, flush subnormal float values ($|x| < 10^{-15}$) strictly to `+0.0f` before and after FFT accumulation, and apply `AudioFarbler::FarbleChannelData()` with a domain-separated HRTF seed derived from `(profile_seed, origin, sample_rate)` at `kDefaultMaxEpsilon = 1e-6f`.
3. **Distance-Model & `AudioListener` FPU Clamping (`0547` / `0542`):** Normalize `linear`, `inverse`, and `exponential` distance-attenuation gain factors and `AudioListener` forward/up cross-product normalization onto IEEE-754 non-FMA canonical rounding, ensuring bit-repeatable output within a profile across runs and coherent separation across profiles.

---

## 7. WebRTC Encoded Transform Coarsening

### Threat Model
Waves 9–13 locked WebRTC RTP header-extension ordering (`0379`/`0374`), ICE ufrag/pwd entropy (`0424`/`0419`), and SCTP DataChannel limits (`0517`/`0512`). The **WebRTC Encoded Transform API** (`RTCRtpScriptTransform` / `RTCRtpSender.createEncodedStreams()` / `RTCEncodedVideoFrame` / `RTCEncodedAudioFrame`) exposes raw encoded media frames directly to a `Worker` before SRTP encryption and after SRTP decryption:
1. **Hardware Encoder & Capture Clock-Skew Oracle:** `RTCEncodedVideoFrameMetadata` and `RTCEncodedAudioFrameMetadata` expose high-resolution `rtpTimestamp`, `captureTime`, `receiveTime`, and `senderCaptureTimeOffset`. Comparing consecutive frame deltas against `performance.now()` reveals host hardware encoder pipeline latency (NVENC vs. VideoToolbox vs. VA-API vs. software libvpx/OpenH264) and crystal oscillator clock skew (parts-per-million drift uniquely identifying physical silicon).
2. **Metadata & Packetization Fingerprinting:** Unsanitized `synchronizationSource` (SSRC), `contributingSources` (CSRC), `payloadType` ordering, and microsecond `RTCRtpScriptTransformer` readable/writable stream callback pacing leak internal codec packetizer heuristics and OS thread-scheduling jitter.

### Clean-Room C++20 Architecture
Extending `prism::webrtc_codec` (`engine/src_overlay/prism/webrtc_codec/prism_webrtc_codec_caps.{h,cc}`) and `prism::timing` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`):
1. **Encoded Frame Timestamp Coarsening (`0548` / `0543`):** Coarsen `RTCEncodedVideoFrame` and `RTCEncodedAudioFrame` `timestamp` / `captureTime` / `receiveTime` fields through `prism::timing::MonotonicTimingClamper` onto the profile-anchored monotonic quantum (`kTorRfpMinGranularityMs = 0.1 ms` floor; `1.0 ms` bucket for video frame `captureTime`), neutralizing sub-millisecond oscillator clock-skew and hardware-encoder timing telemetry while preserving RTP lip-sync.
2. **Encoded Frame Metadata Sanitization (`0549` / `0544`):** Clamp `senderCaptureTimeOffset` to `0.0` (or `1.0 ms` quantized buckets when explicitly negotiated), ensure `payloadType` mappings match the sanitized `prism::webrtc_codec::SanitizeCapabilities()` codec list, and verify that `RTCEncodedVideoFrameMetadata` never exposes unmasked host hardware encoder profiles outside the active `(TargetOs, GpuVendor)` anchor.
3. **Script Transformer Pacing Coarsening (`0550` / `0545`):** Align `RTCRtpScriptTransformer` readable-stream enqueue timestamps and worker scheduling metrics onto `prism::timing::CoarsenSubframeCommitMs()` boundaries, preventing fine-grained packetization jitter profiling inside `Worker` contexts.

---

## 8. 26-Symbol C-ABI Design (`libprism_engine.so`)

`engine/ffi/libprism_engine.so` exposes a strictly `extern "C"` ABI (`engine/ffi/prism_cabi.{h,cc}`) consumed by `daemon/prismd`, Dart `dart:ffi` (`app/lib/core/ffi/prism_engine_ffi.dart`), Kotlin JNI (Android), and Swift C-interop (iOS). All functions are `noexcept`-guarded across the C boundary and return standardized `PrismCabiError` codes (`PRISM_OK = 0`, `PRISM_ERR_INVALID_ARG = -1`, `PRISM_ERR_BUFFER_TOO_SMALL = -2`, `PRISM_ERR_INTERNAL = -3`) or boolean verdicts (`1` = valid/coherent, `0` = rejected/incoherent, `< 0` = error).

### Complete 26-Symbol Export Table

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
| **25** | **`prism_tls_verify_ech_retry_h3_grease(profile_id, top_level_site, h3_grease_id)`** | **Wave 15 Additive** | **`prism_tls_ja4_profile` — validates DNS SVCB/ECH retry FPI partition key & RFC 9114 HTTP/3 GREASE setting ID (`0x1f * N + 0x21`)** |
| **26** | **`prism_audio_webrtc_verify_hrtf_transform(sample_rate, raw_frame_ts_ms, out_coarsened_ts_ms)`** | **Wave 15 Additive** | **`prism_audio_farbler` & `prism_performance_timing` — verifies canonical HRTF sample-rate tier (`44100`/`48000` Hz) & coarsens WebRTC encoded-transform frame timestamp** |

### Wave 15 Additive C-ABI Signatures (`engine/ffi/prism_cabi.h`)

```c
/* Symbol #25: Validates DNS SVCB/ECH retry_configs FPI partition key coherence and
 * verifies that h3_grease_setting_id conforms to RFC 9114 §7.2.8 (0x1f * N + 0x21, < 2^62).
 * Returns 1 if coherent, 0 if invalid GREASE ID or partition policy violation,
 * PRISM_ERR_INVALID_ARG (-1) on NULL/empty string inputs. */
PRISM_CABI_EXPORT int32_t prism_tls_verify_ech_retry_h3_grease(
    const char* profile_id,
    const char* top_level_site,
    uint64_t h3_grease_setting_id);

/* Symbol #26: Validates canonical WebAudio HRTF determinism sample-rate tier (44100 or 48000 Hz)
 * and coarsens a raw WebRTC encoded-transform frame timestamp (ms) onto the RFP monotonic grid
 * (0.1 ms floor) written into *out_coarsened_ts_ms.
 * Returns 1 if coherent and clamped, 0 if unsupported sample rate,
 * PRISM_ERR_INVALID_ARG (-1) if out_coarsened_ts_ms is NULL or raw_frame_ts_ms is NaN/negative. */
PRISM_CABI_EXPORT int32_t prism_audio_webrtc_verify_hrtf_transform(
    int32_t sample_rate,
    double raw_frame_ts_ms,
    double* out_coarsened_ts_ms);
```

### ABI Stability & FFI Binding Contract
- **Strictly Additive:** Symbols `#1`–`#24` remain binary-compatible with zero signature, struct-layout, or `PrismCabiError` enum changes.
- **Exception & Thread Safety:** Every symbol wraps C++20 calls in `try { ... } catch (...) { return PRISM_ERR_INTERNAL; }` and operates exclusively on stack-local values or immutable `constexpr` tables with zero mutable global state.
- **Client Synchronization:** Adding `#25`–`#26` requires synchronized `DynamicLibrary.lookupFunction` bindings in `app/lib/core/ffi/prism_engine_ffi.dart`, JNI/Swift wrappers, and updated `nm -D engine/ffi/libprism_engine.so` symbol-count assertions (`26` `prism_*` exports).

---

## 9. Clean-Room Compliance & Verification Gates

Every Wave 15 patch (`0536`–`0550` Chromium, `0531`–`0545` Gecko), overlay helper, and C-ABI symbol addition must satisfy all repository verification gates with zero warnings and zero regressions:

```bash
make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
```

1. **Patch Series Integrity (`verify_patch_series`):** Confirms contiguous, non-duplicate numbering across all **`1,095/1,095`** patches (`550` Chromium `0001`–`0550` + `545` Gecko `0001`–`0545`), `MIT OR Apache-2.0` SPDX headers, and zero copyleft/DRM/JS-injection patterns.
2. **Native C++20 & `26`-Symbol C-ABI Gate (`make engine` + `make -C engine/tests test`):** Rebuilds `engine/ffi/libprism_engine.so` under `-std=c++20 -Wall -Wextra -Wpedantic -Werror -O2 -fPIC -shared`, verifies `26` exported `prism_*` symbols, and passes multi-threaded stress, latency, and adversarial null/overflow/NaN C-ABI tests.
3. **Real-Device Corpus & Clean-Room Audit (`make check`):** Validates real-device physical capture coherence (`corpus/anchors/`), rejects all synthetic contradictions, refreshes the CycloneDX 1.5 SBOM (`docs/SBOM_V010.json`), and enforces zero `app/web/` or Python-runtime contamination.
