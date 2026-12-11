<!-- SPDX-License-Identifier: MIT OR Apache-2.0 -->
<!-- Copyright (c) 2026 Prism Browser Contributors. -->

# Prism Browser — Team 1 Engine Wave 6 Deep Research & Clean-Room Architectural Mapping

> **License:** `MIT OR Apache-2.0` (100% Clean-Room Native C++20 Technical Reference)
> **Milestone:** **800+ Dual-Engine Patch Milestone (`825` total: `415` Chromium M159 + `410` Gecko 159 — both engines past 400 patches!)**
> **Scope:** Team 1 Wave 6 architectural mapping across Tor Browser–inspired storage/network First-Party Isolation (`CacheStorage`, DNS `HTTPS`/`SVCB` service bindings, Fetch `keepalive` / persistent keep-alive pools, and PAC proxy resolution), Wayfern-inspired rendering, palette, and hardware-enumeration determinism (WebGL unmasked renderer, `ImageBitmap`, CSS Color 4 system colors, `MediaDevices.enumerateDevices()`, and WebGPU `GPUAdapterInfo`), Resist Fingerprinting timing and permission guards (`Intl.*` ECMA-402 coherence, `PerformanceNavigationTiming`, `Notifications`, and `IntersectionObserver`), and C++20 overlay expansions (`prism::intl` and `prism::media_devices`). Maps to Prism Browser's **35 C++20 overlay modules** (`engine/src_overlay/prism/`, compiled into `engine/ffi/libprism_engine.so`) and expands the verified Wave 5 `795`-patch baseline (`400` Chromium M159 + `395` Gecko 159) by `+15` patches per engine (`+30` total).
> **Invariants:** Zero JavaScript fingerprint injection, zero proprietary DRM, zero copyleft code, zero stock-browser faking. All invariants are enforced natively in C++20 via `--prism-profile=<path/to/prism_profile.json>` and anchored to verified real-device captures (`corpus/anchors/`, `44` physical device anchor profiles).

---

## 1. Upstream & Pattern-to-Prism Wave 6 Architectural Mapping

| Source / Pattern | Core Mechanism | Prism C++20 Overlay Modules (`engine/src_overlay/prism/`) | Chromium M159 Patches | Gecko 159 Patches |
| :--- | :--- | :--- | :--- | :--- |
| **Tor Browser — `CacheStorage` FPI Isolation** | Strict `(profile_id, StorageKey / OriginAttributes)` bucket isolation for `caches.open()` / `Cache.match()` across main frames, third-party iframes, and ServiceWorkers | `storage`, `profile_loader` | `0090`, `0120`, `0185`, `0282`, `0401` (Wave 6) | `0084`, `0115`, `0180`, `0277`, `0396` (Wave 6) |
| **Tor Browser — DNS `HTTPS`/`SVCB` & ECH FPI** | Double-keyed `(profile_id, NetworkAnonymizationKey / OriginAttributes, proxy_chain_id)` `RFC 9460` `HTTPS`/`SVCB` cache partitioning, ALPN/IP-hint isolation, and proxy-only resolution | `tls`, `socks5_media_caps`, `profile_loader` | `0037`, `0094`, `0265`, `0273`, `0341`, `0402` (Wave 6) | `0031`, `0088`, `0255`, `0260`, `0268`, `0336`, `0397` (Wave 6) |
| **Tor Browser — Fetch `keepalive` & Socket Keep-Alive FPI** | Partition-key isolation for `fetch(..., { keepalive: true })` detached requests, per-partition 64 KiB inflight byte quotas, and HTTP/1.1–HTTP/2 keep-alive connection pools | `tls`, `storage`, `profile_loader` | `0342`, `0371`, `0385`, `0403` (Wave 6) | `0337`, `0366`, `0380`, `0398` (Wave 6) |
| **Tor Browser — PAC (Proxy Auto-Config) FPI** | Profile-scoped PAC script fetch/evaluation isolation, zero host-DNS leakage in `dnsResolve()`/`myIpAddress()`, and FPI-partitioned proxy-resolution caches | `socks5_media_caps`, `tls`, `profile_loader` | `0019`, `0274`, `0404` (Wave 6) | `0005`, `0269`, `0399` (Wave 6) |
| **Wayfern-Inspired — WebGL Unmasked Renderer Coherence** | Profile-anchored `WEBGL_debug_renderer_info` (`UNMASKED_VENDOR_WEBGL` / `UNMASKED_RENDERER_WEBGL`) synchronized across WebGL1, WebGL2, OffscreenCanvas, and Workers | `webgl`, `webgl2` | `0010`, `0071`, `0296`, `0346`, `0362`, `0405` (Wave 6) | `0003`, `0065`, `0291`, `0341`, `0357`, `0400` (Wave 6 — **400 Gecko Milestone**) |
| **Wayfern-Inspired — `ImageBitmap` Determinism** | Canonical color-space conversion, premultiplied-alpha handling, and `CanvasFarbler` digest parity across `createImageBitmap()` and `ImageBitmapRenderingContext` | `canvas`, `math`, `webgl` | `0064`, `0093`, `0378`, `0393`, `0406` (Wave 6) | `0057`, `0087`, `0373`, `0388`, `0401` (Wave 6) |
| **Wayfern-Inspired — CSS System Colors Anchoring** | OS-and-scheme-anchored CSS Color 4 system color keywords (`Canvas`, `Highlight`, `AccentColor`, `ButtonFace`, `Field`) decoupled from host desktop theme/accent settings | `keyboard_css`, `screen` | `0023`, `0239`–`0242`, `0395`, `0407` (Wave 6) | `0104`, `0234`–`0237`, `0390`, `0402` (Wave 6) |
| **Wayfern-Inspired — `MediaDevices` Enumeration Coherence** | Per-origin deterministic `deviceId`/`groupId` hashing, OS-anchored `HardwareSlot` ordering, permission-gated labels, and host hotplug `devicechange` suppression | `media`, `audio`, `webrtc_codec` | `0017`, `0132`, `0173`, `0292`, `0394`, `0408` (Wave 6) | `0013`, `0127`, `0168`, `0198`, `0287`, `0389`, `0403` (Wave 6) |
| **Wayfern-Inspired — WebGPU `GPUAdapterInfo` Coherence** | Real-device-anchored `GPUAdapter.info` (`vendor`, `architecture`, `device`, `description`, `subgroupMinSize`/`subgroupMaxSize`, `isFallbackAdapter`) aligned with WebGL GPU tier | `webgpu`, `webgpu_wgsl`, `webgl` | `0011`, `0058`, `0131`, `0297`, `0333`, `0392`, `0409` (Wave 6) | `0008`, `0056`, `0126`, `0292`, `0328`, `0387`, `0404` (Wave 6) |
| **Tor Browser — `Intl` ECMA-402 RFP Coherence** | Unified profile-locale anchoring across all `Intl.*` constructors (`Collator`, `DateTimeFormat`, `NumberFormat`, `DisplayNames`, `ListFormat`, `PluralRules`, `RelativeTimeFormat`, `Segmenter`) | `intl`, `timezone`, `profile_loader` | `0028`, `0069`, `0091`, `0149`, `0165`, `0233`–`0238`, `0352`, `0410` (Wave 6) | `0010`, `0027`, `0063`, `0085`, `0144`, `0160`, `0228`–`0233`, `0347`, `0405` (Wave 6) |
| **Tor Browser — `PerformanceNavigationTiming` RFP Clamping** | Monotonic tick quantization across DNS/connect/TLS/request/response/DOM navigation milestones with cross-origin redirect timing zeroing | `timing`, `profile_loader` | `0027`, `0144`, `0183`, `0368`, `0411` (Wave 6) | `0021`, `0139`, `0178`, `0363`, `0406` (Wave 6) |
| **Tor Browser — `Notifications` API RFP Isolation** | FPI-partitioned permission store, strict transient user-activation gate, cross-origin iframe denial, and OS-coherent `PlatformNotificationCapabilities` | `clipboard`, `sensors`, `profile_loader` | `0025`, `0287`, `0412` (Wave 6) | `0019`, `0199`, `0282`, `0407` (Wave 6) |
| **Tor Browser — `IntersectionObserver` RFP Guard** | Monotonic timestamp clamping for `IntersectionObserverEntry.time`, subpixel-quantized rects, and cross-origin iframe visibility-timing throttling | `timing`, `rects`, `screen` | `0067`, `0336`, `0413` (Wave 6) | `0059`, `0331`, `0408` (Wave 6) |
| **C++20 Overlay Expansion — `prism::intl`** | Extended `prism::intl` with cross-constructor ECMA-402 `resolvedOptions()` validation, `supportedValuesOf()` canonical allowlists, and Worker/`Accept-Language` parity | `intl`, `timezone`, `ua` | `0028`, `0091`, `0352`, `0388`, `0414` (Wave 6) | `0027`, `0085`, `0347`, `0383`, `0409` (Wave 6) |
| **C++20 Overlay Expansion — `prism::media_devices`** | Extended `prism::media_devices` with `sinkId` audio-output coherence, `getSupportedConstraints()` OS presets, `devicechange` suppression, and `MediaStreamTrack` parity | `media`, `audio`, `webcodecs` | `0017`, `0132`, `0173`, `0394`, `0415` (Wave 6) | `0013`, `0127`, `0168`, `0389`, `0410` (Wave 6) |

---

## 2. Tor Browser Wave 6 Clean-Room Storage & Network FPI Adaptations

Building on Wave 1 (HSTS/TLS ticket/Alt-Svc FPI), Wave 2 (DNS/HTTP/OCSP/ServiceWorker FPI, NEL suppression), Wave 3 (SSL client-cert, CORS preflight, `BroadcastChannel`, `SharedWorker`, HTTP auth, WebLocks FPI), Wave 4 (preconnect, HTTP/2 coalescing, `103 Early Hints`, `SpeculationRules`, `NavigationPreload`, `sendBeacon` FPI), and Wave 5 (WebSocket, SSE `EventSource`, `Accept-Language`, `Referer`, Client-Hints FPI), Wave 6 closes four remaining cache, DNS service-binding, detached-fetch, and proxy-resolution side channels natively in C++20 (`0401`–`0404` Chromium / `0396`–`0399` Gecko):

1. **`CacheStorage` (`caches.open` / `Cache.match`) FPI Isolation (`0401` Chromium / `0396` Gecko)**:
   - Even when the HTTP disk cache is double-keyed, an unpartitioned or improperly migrated `CacheStorage` backend allows third-party embeds and ServiceWorkers to stash opaque responses or timing-probe cached entries across distinct top-level sites, creating a persistent cross-site supercookie.
   - Extending `0090`/`0120`/`0185`/`0282` (Chromium) and `0084`/`0115`/`0180`/`0277` (Gecko) alongside `prism::storage_quota`, Wave 6 enforces strict `(profile_id, StorageKey / OriginAttributes)` keying in `content::CacheStorageManager` (Chromium) and `mozilla::dom::cache::Manager` (Gecko), isolating quota accounting, cache-name enumeration (`caches.keys()`), and `Cache.matchAll()` lookups across FPI boundaries.
2. **DNS `HTTPS`/`SVCB` (`RFC 9460`) & ECH Service-Binding FPI (`0402` Chromium / `0397` Gecko)**:
   - Modern browsers query DNS `HTTPS` (Type 65) and `SVCB` (Type 64) records to discover HTTP/3 ALPN parameters, `ipv4hint`/`ipv6hint` addresses, and Encrypted Client Hello (`ech`) configs. If `HTTPS`/`SVCB` records are cached solely by hostname, a tracker can detect prior visits via HTTP/3 upgrade latency or `ech` retry-config timing, or leak host DNS lookups around the profile's SOCKS5/HTTP proxy.
   - Extending `0037`/`0094`/`0265`/`0273`/`0341` (Chromium) and `0031`/`0088`/`0255`/`0260`/`0268`/`0336` (Gecko) alongside `prism::tls` and `prism::socks5_media_caps`, Wave 6 partitions `net::HostResolverManager` (Chromium) and `nsHostResolver` (Gecko) `HTTPS`/`SVCB` cache entries strictly by `(profile_id, NetworkAnonymizationKey / OriginAttributes, proxy_chain_id)` and blocks direct host-OS `SVCB` resolution whenever remote proxy DNS is active.
3. **Fetch `keepalive` & Persistent Socket Keep-Alive FPI (`0403` Chromium / `0398` Gecko)**:
   - `fetch(url, { keepalive: true })` outlives document unload and shares a global 64 KiB inflight byte budget across tabs if not partitioned—enabling cross-site bandwidth-budget probing—while pooled HTTP/1.1–HTTP/2 keep-alive sockets can carry connection-reuse timing across first-party contexts.
   - Extending `0342`/`0371`/`0385` (Chromium) and `0337`/`0366`/`0380` (Gecko), Wave 6 scopes `KeepAliveURLLoader` / `KeepAliveStatisticsRecorder` (Chromium) and `nsHttpConnectionMgr` keep-alive pools (Gecko) by `(profile_id, top_level_site, frame_origin, proxy_chain_id)`, isolating inflight `keepalive` byte quotas per top-level site and preventing detached unload fetches from reusing sockets belonging to another FPI partition.
4. **PAC (Proxy Auto-Config) Script & Proxy Resolution FPI (`0404` Chromium / `0399` Gecko)**:
   - WPAD/PAC auto-configuration scripts execute JavaScript helpers (`dnsResolve()`, `dnsResolveEx()`, `myIpAddress()`, `isInNet()`) that can silently trigger unproxied host-OS DNS queries, expose local LAN interface IP addresses, or cache per-URL proxy routing decisions globally across profiles.
   - Extending `0019`/`0274` (Chromium) and `0005`/`0269` (Gecko) alongside `prism::socks5_media_caps`, Wave 6 isolates `ConfiguredProxyResolutionService` / `ProxyResolverV8` (Chromium) and `nsProtocolProxyService` / `ProxyAutoConfig` (Gecko) per `profile_id`, disables WPAD host-network autodiscovery by default, routes PAC fetches strictly within profile network isolation, and neutralizes host-LAN leakage from `myIpAddress()` / unproxied `dnsResolve()`.

---

## 3. Wayfern-Inspired Wave 6 Rendering, Palette & Hardware-Enumeration Determinism

All five Wave 6 Wayfern-inspired rendering, CSS system palette, and hardware-enumeration mechanisms are implemented from scratch in ISO C++20 (`MIT OR Apache-2.0`) with full Chromium M159 and Gecko 159 parity (`0405`–`0409` Chromium / `0400`–`0404` Gecko; Gecko `0400` marks the **400 Gecko 159 milestone**, bringing both engines past 400 patches):

1. **WebGL Unmasked Vendor/Renderer Coherence (`0405` Chromium / `0400` Gecko — 400 Gecko Milestone)**:
   - `WEBGL_debug_renderer_info` exposes `UNMASKED_VENDOR_WEBGL` (`0x9245`) and `UNMASKED_RENDERER_WEBGL` (`0x9246`), which fingerprinting suites cross-check against `GL_MAX_TEXTURE_SIZE`, `getShaderPrecisionFormat()`, supported compressed texture extensions, ANGLE backend tokens (`Direct3D11`, `Metal`, `Vulkan`, `OpenGL`), and `navigator.userAgent` OS strings.
   - Backed by `prism::webgl` (`engine/src_overlay/prism/webgl/prism_webgl_limits.{h,cc}`: `TargetOs`, `GpuPreset`, `GraphicsBackend`, `WebGlLimits`, `WebGlProfile`, `CoherenceResult`), Wave 6 extends `0010`/`0071`/`0296`/`0346`/`0362` (Chromium) and `0003`/`0065`/`0291`/`0341`/`0357` (Gecko) to guarantee exact, real-device-anchored vendor/renderer strings across WebGL1, WebGL2, `OffscreenCanvas`, and Dedicated/Shared Workers with zero ANGLE/host-driver mismatch.
2. **`createImageBitmap` & `ImageBitmapRenderingContext` Determinism (`0406` Chromium / `0401` Gecko)**:
   - `createImageBitmap()` decodes images, blobs, `<canvas>`, and `ImageData` asynchronously off the main thread using platform decoders (`SkCodec`, `libjpeg-turbo`, `libpng`, `ImageDecoder`) whose SIMD color-space transforms, premultiplied-alpha rounding, and `resizeQuality` resampling kernels differ across host CPUs and GPUs—bypassing 2D canvas readback guards when rendered through `ImageBitmapRenderingContext.transferFromImageBitmap()`.
   - Backed by `prism::canvas::CanvasFarbler` (`engine/src_overlay/prism/canvas/prism_canvas_farbler.{h,cc}`: `CanvasSurface`, `FarbleKey`, `BufferDigest`, `VerifyVisualDelta()`) and `prism::math`, Wave 6 extends `0064`/`0093`/`0378`/`0393` (Chromium) and `0057`/`0087`/`0373`/`0388` (Gecko) to apply canonical color-space/premultiplication normalization and deterministic `(profile_seed, origin)` farbling across `ImageBitmap` creation and transfer paths.
3. **CSS System Colors & Forced-Colors Palette Anchoring (`0407` Chromium / `0402` Gecko)**:
   - Reading `getComputedStyle(el).color` or `backgroundColor` for CSS Color 4 system color keywords (`Canvas`, `CanvasText`, `Highlight`, `HighlightText`, `AccentColor`, `AccentColorText`, `ButtonFace`, `ButtonText`, `Field`, `FieldText`, `LinkText`, `VisitedText`, `GrayText`, `Mark`) exposes the host OS, custom Windows/macOS accent colors, Linux GTK/Qt themes, and high-contrast accessibility settings.
   - Backed by `prism::keyboard_css::KeyboardCssColorSynthesizer` (`engine/src_overlay/prism/keyboard_css/prism_keyboard_css_color.{h,cc}`: `TargetOS`, `ColorScheme`, `CssSystemColorKeyword`, `RgbaColor`, `CssSystemPalette`), Wave 6 extends `0023`/`0239`–`0242`/`0395` (Chromium) and `0104`/`0234`–`0237`/`0390` (Gecko) to return deterministic OS-and-scheme-anchored `RgbaColor` values for every CSS system color keyword, synchronized with `prefers-color-scheme`, `prefers-contrast`, and `forced-colors`.
4. **`MediaDevices.enumerateDevices()` & `devicechange` Profile Coherence (`0408` Chromium / `0403` Gecko)**:
   - `navigator.mediaDevices.enumerateDevices()` leaks host microphone/webcam/speaker counts, hardware grouping (`groupId`), virtual audio drivers, and live USB/Bluetooth plug-unplug timing via `ondevicechange` events.
   - Backed by `prism::media_devices::MediaDevicesSynthesizer` (`engine/src_overlay/prism/media/prism_media_devices.{h,cc}`: `TargetOS`, `DeviceKind`, `PermissionState`, `HardwareSlot`, `MediaDeviceInfo`, `GenerateDeviceId()`, `GenerateGroupId()`), Wave 6 extends `0017`/`0132`/`0173`/`0292`/`0394` (Chromium) and `0013`/`0127`/`0168`/`0198`/`0287`/`0389` (Gecko) to emit OS-preset `HardwareSlot` topologies with per-origin FNV-1a/SplitMix64 IDs, strict `PermissionState::IsLabelAllowed()` label redaction prior to `getUserMedia()`, and suppression of host physical hotplug `devicechange` broadcasts.
5. **WebGPU `GPUAdapter.info` (`GPUAdapterInfo`) & Fallback Coherence (`0409` Chromium / `0404` Gecko)**:
   - `adapter.info` (`GPUAdapterInfo`) exposes `vendor`, `architecture`, `device`, `description`, `subgroupMinSize`, `subgroupMaxSize`, and `isFallbackAdapter`. Any discrepancy between `GPUAdapterInfo`, `GPUSupportedLimits`, `getPreferredCanvasFormat()`, and WebGL's `UNMASKED_RENDERER_WEBGL` immediately signals synthetic spoofing.
   - Backed by `prism::webgpu` (`engine/src_overlay/prism/webgpu/prism_webgpu_adapter.{h,cc}`: `OperatingSystem`, `GraphicsBackend`, `GpuPreset`, `GPUAdapterInfo`, `GPUSupportedLimits`, `WebGpuProfile`, `ParityResult`), Wave 6 extends `0011`/`0058`/`0131`/`0297`/`0333`/`0392` (Chromium) and `0008`/`0056`/`0126`/`0292`/`0328`/`0387` (Gecko) to enforce 1-to-1 cross-API parity between WebGPU `GPUAdapterInfo` and WebGL renderer metadata across main frames and workers.

---

## 4. Tor Browser Wave 6 RFP Locale, Timing & Permission Guards

Wave 6 hardens four high-entropy Resist Fingerprinting surfaces spanning ECMA-402 internationalization, navigation timing, notification permissions, and layout-observer timestamps (`0410`–`0413` Chromium / `0405`–`0408` Gecko):

1. **`Intl` ECMA-402 Full-Surface RFP Coherence (`0410` Chromium / `0405` Gecko)**:
   - Host ICU versions, OS regional overrides (custom 12h/24h hour cycles, non-default calendars, decimal/grouping separators), and `Intl.supportedValuesOf()` lists leak host locale configuration even when `navigator.language` is anchored.
   - Backed by `prism::intl` (`engine/src_overlay/prism/intl/prism_intl_collator_locale.{h,cc}`: `SupportedLocale`, `LocaleProfile`, `NumberFormatMetadata`, `DateTimeFormatMetadata`, `CollatorMetadata`, `VerifyLocaleHeaderParity()`) and `prism::timezone`, Wave 6 extends `0028`/`0069`/`0091`/`0149`/`0165`/`0233`–`0238`/`0352` (Chromium) and `0010`/`0027`/`0063`/`0085`/`0144`/`0160`/`0228`–`0233`/`0347` (Gecko) to bind every ECMA-402 constructor (`Collator`, `DateTimeFormat`, `NumberFormat`, `DisplayNames`, `ListFormat`, `PluralRules`, `RelativeTimeFormat`, `Segmenter`) and `resolvedOptions()` output strictly to the active `LocaleProfile`.
2. **`PerformanceNavigationTiming` RFP Coarsening & Monotonicity (`0411` Chromium / `0406` Gecko)**:
   - `performance.getEntriesByType("navigation")[0]` exposes sub-millisecond `domainLookupStart`/`End`, `connectStart`/`secureConnectionStart`/`connectEnd`, `requestStart`/`responseStart`/`responseEnd`, and `domInteractive`/`loadEventEnd` timestamps that fingerprint host CPU speed, local proxy RTT, and cached DNS/TLS hits.
   - Backed by `prism::timing` (`engine/src_overlay/prism/timing/prism_performance_timing.{h,cc}`: `PrismPerformanceTiming`, `MonotonicTimingClamper`, `TimingConfig`, `ProfileSeed`), Wave 6 extends `0027`/`0144`/`0183`/`0368` (Chromium) and `0021`/`0139`/`0178`/`0363` (Gecko) to clamp all `PerformanceNavigationTiming` milestones onto monotonic profile-seeded quantization buckets while preserving strict specification ordering (`startTime <= redirectStart <= ... <= loadEventEnd`) and zeroing cross-origin redirect timings.
3. **Notifications API (`Notification.permission` & `requestPermission`) RFP Isolation (`0412` Chromium / `0407` Gecko)**:
   - `Notification.permission` (`"default"`, `"granted"`, `"denied"`), `Notification.maxActions`, and host OS Do-Not-Disturb / silent-dismissal latencies can be queried without user interaction to track permission state across sites or distinguish desktop vs. mobile notification daemons.
   - Backed by `prism::clipboard::PrismClipboardNotificationsController` (`engine/src_overlay/prism/clipboard/prism_clipboard_notifications.{h,cc}`: `PlatformClass`, `NotificationPolicy`, `NotificationPromptPolicy`, `PlatformNotificationCapabilities`, `UserActivationState`), Wave 6 extends `0025`/`0287` (Chromium) and `0019`/`0199`/`0282` (Gecko) to partition notification permission storage by `(profile_id, top_level_site, origin)`, require transient user activation in top-level browsing contexts for `requestPermission()`, deny third-party iframe prompts, and anchor `maxActions`/capability fields to the profile's `PlatformClass`.
4. **`IntersectionObserver` Timing & Geometry RFP Guard (`0413` Chromium / `0408` Gecko)**:
   - `IntersectionObserverEntry.time` exposes high-resolution compositor frame timestamps while `boundingClientRect`, `intersectionRect`, and `rootBounds` expose unquantized subpixel layout geometry that can bypass `Element.getBoundingClientRect()` guards or infer host refresh-rate/window-occlusion state across cross-origin iframes.
   - Backed by `prism::timing::MonotonicTimingClamper` and `prism::rects`, Wave 6 extends `0067`/`0336` (Chromium) and `0059`/`0331` (Gecko) to quantize `IntersectionObserverEntry.time` identically to `performance.now()` / `requestAnimationFrame()`, apply profile-consistent subpixel quantization to observed geometry rects, and throttle cross-origin iframe intersection delivery cadence.

---

## 5. C++20 Overlay Expansions (`prism::intl` & `prism::media_devices`)

Wave 6 expands two core C++20 overlay modules inside `engine/src_overlay/prism/` (compiled into `engine/ffi/libprism_engine.so` with `-std=c++20 -Wall -Wextra -Wpedantic -Werror`) to centralize shared logic for Chromium M159 (`0414`–`0415`) and Gecko 159 (`0409`–`0410`):

### 5.1 `prism::intl` Expansion (`engine/src_overlay/prism/intl/prism_intl_collator_locale.{h,cc}`)

Building on the existing `SupportedLocale` (12 anchor locales), `NumberFormatMetadata`, `DateTimeFormatMetadata`, `CollatorMetadata`, `LocaleProfile`, `AcceptLanguageEntry`, `ParityError`, `ParityResult`, `CanonicalizeBcp47Tag()`, `ExtractBaseLanguage()`, `ParseSupportedLocale()`, `FormatChromiumAcceptLanguage()`, `SynthesizeLocaleProfile()`, `ParseAcceptLanguageHeader()`, and `VerifyLocaleHeaderParity()` APIs:

- **Cross-Constructor ECMA-402 `resolvedOptions()` Parity Validator**: Verifies that `Intl.DateTimeFormat`, `Intl.NumberFormat`, `Intl.Collator`, `Intl.DisplayNames`, `Intl.ListFormat`, `Intl.PluralRules`, `Intl.RelativeTimeFormat`, and `Intl.Segmenter` emit mutually coherent `locale`, `calendar`, `numberingSystem`, `hourCycle`, and `collation` values anchored to `LocaleProfile` with zero host-ICU override leakage.
- **Canonical `Intl.supportedValuesOf()` & BCP-47 Subtag Normalization**: Supplies deterministic, profile-OS-coherent allowlists for `calendar`, `collation`, `currency`, `numberingSystem`, `timeZone`, and `unit` queries alongside strict BCP-47 grandfathered/script-subtag canonicalization (`CanonicalizeBcp47Tag()`).
- **HTTP-to-Worker Locale Synchronization**: Couples `VerifyLocaleHeaderParity()` with `prism::ua` and `prism::timezone` so HTTP `Accept-Language`, `navigator.language`, `navigator.languages`, `Intl.*.resolvedOptions()`, and dedicated/shared/service worker realms never drift.

### 5.2 `prism::media_devices` Expansion (`engine/src_overlay/prism/media/prism_media_devices.{h,cc}`)

Building on the existing `TargetOS`, `DeviceKind`, `PermissionState`, `HardwareSlot`, `MediaDeviceInfo`, `ProfileConfig`, `NormalizeOrigin()`, `GenerateDeviceId()`, `GenerateGroupId()`, `GetPresetCount()`, `GetPresetSlots()`, `SerializeDevicesToJson()`, and `MediaDevicesSynthesizer` APIs:

- **Audio Output `sinkId` & `HTMLMediaElement.setSinkId()` Coherence**: Extends `MediaDevicesSynthesizer` to validate `audiooutput` `sinkId` targets strictly against the active `(profile_seed, origin)` `GenerateDeviceId()` set, rejecting unenumerated host device IDs and synchronizing `AudioContext.sinkId` with `prism::audio`.
- **OS-Anchored `getSupportedConstraints()` & Track Settings Alignment**: Adds deterministic `MediaTrackSupportedConstraints` and `MediaTrackSettings` (`deviceId`, `groupId`, `sampleRate`, `channelCount`, `width`, `height`, `frameRate`) descriptors keyed to `TargetOS` and `hardware_variant` so `enumerateDevices()`, `getSupportedConstraints()`, and WebRTC SDP capabilities (`prism::webrtc_codec`) remain 100% consistent.
- **Hotplug `devicechange` Suppression Policy**: Encapsulates deterministic event-suppression rules preventing physical host USB/Bluetooth/HDMI audio-video plug/unplug events from triggering cross-origin `devicechange` notifications while preserving explicit permission-grant state transitions.

---

## 6. Complete 35 C++20 Overlay Module Map (`engine/src_overlay/prism/`)

All 35 modules compile cleanly under `-std=c++20 -Wall -Wextra -Wpedantic -Werror` into `engine/ffi/libprism_engine.so` and are shared identically by Chromium M159 and Gecko 159 patches (`*` denotes primary Wave 6 architectural touchpoints):

| Domain | Count | Overlay Modules (`engine/src_overlay/prism/<dir>/<file>.cc`) |
| :--- | :---: | :--- |
| **Core Loader & Identity** | 4 | `profile_loader/prism_profile_loader`*, `ua/prism_ua_metadata`*, `intl/prism_intl_collator_locale`*, `timezone/prism_timezone_icu`* |
| **Graphics, Canvas & GPU** | 5 | `canvas/prism_canvas_farbler`*, `webgl/prism_webgl_limits`*, `webgl2/prism_webgl2_shader_precision`*, `webgpu/prism_webgpu_adapter`*, `webgpu_wgsl/prism_webgpu_wgsl_limits`* |
| **Fonts, Layout & Display** | 4 | `fonts/prism_fonts_metrics`, `rects/prism_client_rects`*, `screen/prism_screen_viewport`*, `keyboard_css/prism_keyboard_css_color`* |
| **Timing, Math & Biometrics** | 4 | `timing/prism_performance_timing`*, `math/prism_math_float_precision`*, `cursor_biometrics/prism_cursor_biometrics`, `wasm_simd/prism_wasm_simd_threads` |
| **Network, TLS & WebRTC** | 4 | `tls/prism_tls_ja4_profile`*, `socks5_media_caps/prism_socks5_rfc1929_media_caps`*, `webrtc/prism_webrtc_sdp`, `webrtc_codec/prism_webrtc_codec_caps`* |
| **Audio, Media & Speech** | 5 | `audio/prism_audio_farbler`*, `media/prism_media_devices`*, `webcodecs/prism_webcodecs_hardware`*, `speech/prism_speech_voices_synth`, `plugins/prism_pdf_plugin_mime` |
| **Storage, Vault & Hardware Gates** | 9 | `storage/prism_storage_quota`*, `autofill_vault/prism_autofill_isolation`, `clipboard/prism_clipboard_notifications`*, `geolocation/prism_geolocation_coords`, `sensors/prism_sensor_permission_api`*, `secondary/prism_battery_gamepad_speech`, `peripheral/prism_usb_hid_bluetooth`, `hardware_bus/prism_nfc_serial_midi_guard`, `webauthn_fido2/prism_webauthn_fido2_guard` |

---

## 7. Dual-Engine `825`-Patch Series Blueprint (`415` Chromium M159 + `410` Gecko 159 — Both Engines Past 400!)

| Series Segment | Chromium M159 (`engine/chromium_patches/`) | Gecko 159 (`engine/gecko_patches/`) | Architectural Coverage |
| :--- | :--- | :--- | :--- |
| **Core & Cross-Layer Foundation** | `0001`–`0100` (100) | `0001`–`0100` (100) | Profile loader, process propagation, JA4/HTTP2/QUIC, Canvas/WebGL/WebGPU/Audio determinism, fonts, screen, WebRTC, isolated-world CDP/BiDi |
| **Extended DOM, Media & Storage** | `0101`–`0260` (160) | `0101`–`0255` (155) | WebGL2/WebGPU limits, Intl/Locale parity, CSS media queries (`prefers-*`, gamut, pointer), Client Hints, Worker/ServiceWorker cross-realm coherence |
| **FPI, Hardware Bus & Tor/Wayfern Base** | `0261`–`0325` (65) | `0256`–`0320` (65) | Network/storage FPI partitioning, WebUSB/HID/Bluetooth/Serial/MIDI/NFC/XR gates, bundled OS font registry (`0321`/`0316`), portable key derivation (`0322`/`0317`), letterboxing (`0323`/`0318`), shader cache warmup (`0324`/`0319`), telemetry guard (`0325`/`0320`) |
| **Team 1 Wave 1 Expansion (`+30`)** | `0326`–`0340` (+15) | `0321`–`0335` (+15) | HSTS/TLS ticket/Alt-Svc FPI, RFP CSS media & screen orientation, cross-OS font fallback, WebGL/WebGPU/OffscreenCanvas, WebRTC mDNS, RAF/pointer coarsening, IndexedDB/connection/portable cookie DB key |
| **Team 1 Wave 2 Expansion (`+30`)** | `0341`–`0355` (+15) | `0336`–`0350` (+15) | DNS/HTTP/OCSP/ServiceWorker FPI, NEL suppression, WebGL2 shader precision coherence, WebAudio FFT floor, SVG subpixel quantization, Speech/Gamepad/PDF/Intl/Clipboard/WebAuthn/Keyboard hygiene |
| **Team 1 Wave 3 Expansion (`+30`)** | `0356`–`0370` (+15) | `0351`–`0365` (+15) | SSL client-cert, CORS preflight, `BroadcastChannel`, `SharedWorker`, HTTP auth, WebLocks FPI; `hardwareConcurrency`, `deviceMemory`, `ResourceTiming`, `Geolocation` coarsening; `measureText`, WebGL extensions, `AudioContext` `baseLatency`, bundled-only `FontFaceSet.check` |
| **Team 1 Wave 4 Expansion (`+30`)** | `0371`–`0385` (+15) | `0366`–`0380` (+15) | Preconnect, HTTP/2 coalescing/pool, `103 Early Hints`, `SpeculationRules`, `NavigationPreload`, `sendBeacon` FPI; `ScreenDetails`, `IdleDetection`, `LocalFontAccess`, unified peripheral bus; WebGL2 transform feedback, WebGPU timestamp coarsening, canvas `ImageData` alpha premul coherence, WebRTC RTP header order, CSS font metrics ascent/descent anchoring |
| **Team 1 Wave 5 Expansion (`+30`)** | `0386`–`0400` (+15) | `0381`–`0395` (+15) | WebSocket, SSE (`EventSource`), `Accept-Language`, `Referer`, Client-Hints GREASE FPI/RFP; WebGL `drawingBufferColorSpace`, WebGPU preferred canvas format, Canvas PNG-filter determinism, `sinkId` audio isolation, CSS `prefers-color-scheme` RFP; Battery, Vibration, WakeLock, EyeDropper, `window.history.length` RFP guards |
| **Verified Wave 5 Baseline** | **`400` patches** | **`395` patches** | **`795` verified clean-room patches (`series.txt` + `series`)** |
| **Team 1 Wave 6 Expansion (`+30`)** | `0401`–`0415` (+15) | `0396`–`0410` (+15) | **Storage & Network FPI** (`0401`–`0404` / `0396`–`0399`): `CacheStorage`, DNS `HTTPS`/`SVCB`, Fetch `keepalive` / socket pools, PAC proxy resolution; **Rendering, Palette & Hardware Determinism** (`0405`–`0409` / `0400`–`0404`, **Gecko crosses 400 at `0400`**): WebGL unmasked renderer, `ImageBitmap`, CSS system colors, `MediaDevices`, WebGPU `GPUAdapterInfo`; **RFP Guards & C++20 Overlay Expansions** (`0410`–`0415` / `0405`–`0410`): `Intl` ECMA-402, `PerformanceNavigationTiming`, `Notifications`, `IntersectionObserver`, `prism::intl` overlay expansion, `prism::media_devices` overlay expansion |
| **Team 1 Wave 6 Milestone Total** | **`415` patches (>400)** | **`410` patches (>400)** | **`825` unified clean-room dual-engine patches (800+ Milestone!)** |

### Wave 6 Slot Allocation Detail (`+15` Chromium M159 / `+15` Gecko 159)

| Wave 6 Slot | Chromium M159 Patch Target | Gecko 159 Patch Target | Subsystem & Invariant |
| :---: | :--- | :--- | :--- |
| **1** | `0401` (`content/browser/cache_storage/cache_storage_manager.cc`) | `0396` (`dom/cache/Manager.cpp`) | `CacheStorage` (`caches.open` / `Cache.match`) `(profile_id, StorageKey / OriginAttributes)` FPI isolation |
| **2** | `0402` (`net/dns/host_resolver_manager.cc`) | `0397` (`netwerk/dns/nsHostResolver.cpp`) | DNS `HTTPS`/`SVCB` (`RFC 9460`) & ECH service-binding double-key FPI & proxy-only resolution |
| **3** | `0403` (`content/browser/loader/keep_alive_url_loader.cc` & `services/network/keepalive_statistics_recorder.cc`) | `0398` (`netwerk/protocol/http/nsHttpConnectionMgr.cpp`) | Fetch `keepalive` inflight quota & HTTP/1.1–HTTP/2 keep-alive socket-pool FPI isolation |
| **4** | `0404` (`net/proxy_resolution/configured_proxy_resolution_service.cc`) | `0399` (`netwerk/base/nsProtocolProxyService.cpp`) | PAC (Proxy Auto-Config) script isolation, WPAD suppression & zero host-DNS/LAN leakage |
| **5** | `0405` (`third_party/blink/renderer/modules/webgl/webgl_debug_renderer_info.cc`) | `0400` (`dom/canvas/ClientWebGLContext.cpp`) | WebGL `UNMASKED_VENDOR_WEBGL` / `UNMASKED_RENDERER_WEBGL` anchor coherence (**400 Gecko 159 Milestone**) |
| **6** | `0406` (`third_party/blink/renderer/core/imagebitmap/image_bitmap.cc`) | `0401` (`dom/canvas/ImageBitmap.cpp`) | `createImageBitmap()` & `ImageBitmapRenderingContext` color-space/premul/farble determinism |
| **7** | `0407` (`third_party/blink/renderer/core/layout/layout_theme.cc`) | `0402` (`widget/nsXPLookAndFeel.cpp`) | CSS Color 4 system color keywords (`Canvas`, `Highlight`, `AccentColor`, etc.) OS-scheme anchoring |
| **8** | `0408` (`third_party/blink/renderer/modules/mediastream/media_devices.cc`) | `0403` (`dom/media/MediaDevices.cpp`) | `MediaDevices.enumerateDevices()` per-origin IDs, OS slot order & hotplug `devicechange` suppression |
| **9** | `0409` (`third_party/blink/renderer/modules/webgpu/gpu_adapter_info.cc`) | `0404` (`dom/webgpu/Adapter.cpp`) | WebGPU `GPUAdapter.info` (`GPUAdapterInfo`) real-device anchoring & WebGL GPU-tier parity |
| **10** | `0410` (`v8/src/objects/intl-objects.cc` & `third_party/blink/renderer/core/frame/navigator_language.cc`) | `0405` (`js/src/builtin/intl/CommonFunctions.cpp`) | `Intl.*` ECMA-402 full-surface RFP locale, calendar, numbering-system & `supportedValuesOf()` coherence |
| **11** | `0411` (`third_party/blink/renderer/core/timing/performance_navigation_timing.cc`) | `0406` (`dom/performance/PerformanceNavigationTiming.cpp`) | `PerformanceNavigationTiming` monotonic tick coarsening & cross-origin redirect timing zeroing |
| **12** | `0412` (`third_party/blink/renderer/modules/notifications/notification.cc`) | `0407` (`dom/notification/Notification.cpp`) | Notifications API FPI permission store, transient user-activation gate & OS capability coherence |
| **13** | `0413` (`third_party/blink/renderer/core/intersection_observer/intersection_observer_entry.cc`) | `0408` (`dom/base/IntersectionObserver.cpp`) | `IntersectionObserver` monotonic timestamp clamping, subpixel rect quantization & iframe throttling |
| **14** | `0414` (`third_party/blink/renderer/core/frame/navigator_language.cc` & `v8/src/objects/intl-objects.cc`) | `0409` (`js/src/builtin/intl/IntlObject.cpp`) | `prism::intl` C++20 overlay integration (cross-constructor ECMA-402 & Worker/`Accept-Language` parity) |
| **15** | `0415` (`third_party/blink/renderer/modules/mediastream/media_devices.cc`) | `0410` (`dom/media/MediaDevices.cpp`) | `prism::media_devices` C++20 overlay integration (`sinkId`, `getSupportedConstraints()` & track parity; **825 Dual-Engine Milestone**) |

---

## 8. Clean-Room Compliance & Verification Gates

Every overlay module, patch file, and technical document in Prism Browser must satisfy all six repository CI gates with zero exceptions:

1. **License Purity**: `MIT OR Apache-2.0` SPDX headers across all source and documentation files; zero copyleft dependencies or upstream source copying.
2. **Native-Only Enforcement**: Zero JavaScript preload injection, zero spoofing browser extensions, and zero proprietary DRM build flags (`engine/build/args/*.gn`, `engine/build/mozconfig.*`).
3. **Automated Verification**:
   ```bash
   make engine && make test-daemon && make test-cpp && make -C engine/tests test && make sbom && make check
   ```
   All 35 C++20 overlay modules (including the Wave 6 `prism::intl` and `prism::media_devices` expansions) must compile `-Werror` clean, `tools/verify_patch_series.py` must validate all Chromium M159 (`415`) and Gecko 159 (`410`) series entries once Wave 6 patches land (`825` total — both engines past 400 patches), and `tools/audit_repo_qa.py` must report `0` compliance violations.
