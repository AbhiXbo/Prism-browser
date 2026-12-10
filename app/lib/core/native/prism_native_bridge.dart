// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.88 — Platform MethodChannel Bridge, Capability Detection & FFI Wrappers
// Zero third-party packages; uses Flutter SDK MethodChannel for Android/iOS bridges,
// direct dart:ffi via PrismEngineFfi when available, and deterministic safe fallbacks.

import 'dart:async';
import 'package:flutter/foundation.dart';
import 'package:flutter/services.dart';

import 'prism_engine_ffi.dart';

/// Immutable capability descriptor for the active Flutter target platform.
@immutable
final class PrismPlatformCapabilities {
  const PrismPlatformCapabilities({
    required this.platformName,
    required this.supportsAndroidVpnBridge,
    required this.supportsAndroidWebViewIsolation,
    required this.supportsIosNetworkBridge,
    required this.supportsDesktopFallback,
    required this.supportsRamfsMount,
    required this.supportsWindowsDpapiScrub,
  });

  final String platformName;
  final bool supportsAndroidVpnBridge;
  final bool supportsAndroidWebViewIsolation;
  final bool supportsIosNetworkBridge;
  final bool supportsDesktopFallback;
  final bool supportsRamfsMount;
  final bool supportsWindowsDpapiScrub;

  /// Detects native bridge capabilities for the current runtime target or [platformOverride].
  factory PrismPlatformCapabilities.detect({TargetPlatform? platformOverride}) {
    if (kIsWeb) {
      return const PrismPlatformCapabilities(
        platformName: 'web',
        supportsAndroidVpnBridge: false,
        supportsAndroidWebViewIsolation: false,
        supportsIosNetworkBridge: false,
        supportsDesktopFallback: true,
        supportsRamfsMount: false,
        supportsWindowsDpapiScrub: false,
      );
    }
    final TargetPlatform target = platformOverride ?? defaultTargetPlatform;
    return switch (target) {
      TargetPlatform.android => const PrismPlatformCapabilities(
          platformName: 'android',
          supportsAndroidVpnBridge: true,
          supportsAndroidWebViewIsolation: true,
          supportsIosNetworkBridge: false,
          supportsDesktopFallback: false,
          supportsRamfsMount: false,
          supportsWindowsDpapiScrub: false,
        ),
      TargetPlatform.iOS => const PrismPlatformCapabilities(
          platformName: 'ios',
          supportsAndroidVpnBridge: false,
          supportsAndroidWebViewIsolation: false,
          supportsIosNetworkBridge: true,
          supportsDesktopFallback: false,
          supportsRamfsMount: false,
          supportsWindowsDpapiScrub: false,
        ),
      TargetPlatform.windows => const PrismPlatformCapabilities(
          platformName: 'windows',
          supportsAndroidVpnBridge: false,
          supportsAndroidWebViewIsolation: false,
          supportsIosNetworkBridge: false,
          supportsDesktopFallback: true,
          supportsRamfsMount: true,
          supportsWindowsDpapiScrub: true,
        ),
      TargetPlatform.macOS => const PrismPlatformCapabilities(
          platformName: 'macos',
          supportsAndroidVpnBridge: false,
          supportsAndroidWebViewIsolation: false,
          supportsIosNetworkBridge: false,
          supportsDesktopFallback: true,
          supportsRamfsMount: true,
          supportsWindowsDpapiScrub: false,
        ),
      TargetPlatform.linux => const PrismPlatformCapabilities(
          platformName: 'linux',
          supportsAndroidVpnBridge: false,
          supportsAndroidWebViewIsolation: false,
          supportsIosNetworkBridge: false,
          supportsDesktopFallback: true,
          supportsRamfsMount: true,
          supportsWindowsDpapiScrub: false,
        ),
      TargetPlatform.fuchsia => const PrismPlatformCapabilities(
          platformName: 'fuchsia',
          supportsAndroidVpnBridge: false,
          supportsAndroidWebViewIsolation: false,
          supportsIosNetworkBridge: false,
          supportsDesktopFallback: true,
          supportsRamfsMount: false,
          supportsWindowsDpapiScrub: false,
        ),
    };
  }

  /// Serializes capability flags for diagnostics and telemetry inspection.
  Map<String, Object> toMap() => <String, Object>{
        'platformName': platformName,
        'supportsAndroidVpnBridge': supportsAndroidVpnBridge,
        'supportsAndroidWebViewIsolation': supportsAndroidWebViewIsolation,
        'supportsIosNetworkBridge': supportsIosNetworkBridge,
        'supportsDesktopFallback': supportsDesktopFallback,
        'supportsRamfsMount': supportsRamfsMount,
        'supportsWindowsDpapiScrub': supportsWindowsDpapiScrub,
      };
}

/// Typed Dart MethodChannel (`org.prismbrowser.studio/native`) and native C-ABI
/// FFI wrapper for Android `PrismVpnBridge`, iOS `PrismNetworkBridge`,
/// `libprism_engine` (`PrismEngineFfi`), and deterministic safe fallbacks.
class PrismNativeBridge {
  PrismNativeBridge({
    MethodChannel? channel,
    TargetPlatform? platformOverride,
    PrismEngineFfi? engineFfi,
    String? engineLibraryPath,
  })  : _channel = channel ?? const MethodChannel(channelName),
        capabilities = PrismPlatformCapabilities.detect(platformOverride: platformOverride),
        _engineFfi = engineFfi,
        _engineLibraryPath = engineLibraryPath,
        _engineLookupAttempted = engineFfi != null;

  static const String bridgeVersion = '0.1.0-alpha.88';
  static const String channelName = 'org.prismbrowser.studio/native';
  static final PrismNativeBridge instance = PrismNativeBridge();

  static const double _svgPathQuantizeScale = 20.0;
  static const int _tlsMinRecordSizeLimitBytes = 64;
  static const int _tlsMaxRecordSizeLimitBytes = 16385;
  static const int _uint32Max = 0xFFFFFFFF;
  static const double _webrtcIceRttBucketMs = 5.0;
  static const Set<String> _validCertCompressionAlgs = <String>{
    'brotli',
    'zlib',
    'zstd',
  };
  static const double _webAudioMinFftBinDb = -100.0;
  static const double _webAudioMaxFftBinDb = 0.0;
  static const double _canvasTextMetricsQuantizeScale = 20.0;
  static const double _canvasTextMetricsMaxPx = 16384.0;
  static const int _http3MaxQpackTableCapBytes = 65536;
  static const int _storageQuotaBucketMb = 256;
  static const List<int> _webGpuWorkgroupStorageBucketsBytes = <int>[
    16384,
    32768,
    49152,
    65536,
  ];
  static const List<int> _uaHardwareConcurrencyTiers = <int>[2, 4, 8, 16];
  static const int _webGpuStorageAlignmentTier64 = 64;
  static const int _webGpuStorageAlignmentTier128 = 128;
  static const int _webGpuStorageAlignmentTier256 = 256;
  static const int _fontsMinColrPaletteEntries = 16;
  static const int _fontsMaxColrPaletteEntries = 256;
  static const int _fontsColrPaletteEntryBucket = 16;
  static const int _webGl2MaxColorAttachmentsTier4 = 4;
  static const int _webGl2MaxColorAttachmentsTier8 = 8;
  static const int _quicMinAckDelayExponent = 3;
  static const int _quicMaxAckDelayExponent = 8;
  static const int _webGpuMaxBindGroupsPlusVertexBuffersTier24 = 24;
  static const int _webGpuMaxBindGroupsPlusVertexBuffersTier32 = 32;
  static const double _webrtcIcePairJitterBucketMs = 2.0;
  static const double _webrtcIcePairJitterMaxMs = 10000.0;
  static const int _webGpuSamplerAnisotropyTier1 = 1;
  static const int _webGpuSamplerAnisotropyTier2 = 2;
  static const int _webGpuSamplerAnisotropyTier4 = 4;
  static const int _tlsMinKeyUpdateRecords = 65536;
  static const int _tlsMaxKeyUpdateRecords = 16777216;
  static const double _canvasMaxShadowBlurRadiusPx = 64.0;
  static const double _timingElementRenderTimeBucketMs = 4.0;
  static const double _timingElementRenderTimeMaxMs = 86400000.0;
  static const int _webGpuMinVertexBufferArrayStride = 4;
  static const int _webGpuMinVertexBufferArrayStrideTierMax = 256;
  static const int _webGpuMaxVertexBufferArrayStrideTierMax = 2048;
  static const int _quicPathChallengePaddingTier1 = 1200;
  static const int _quicPathChallengePaddingTier2 = 1280;
  static const int _quicPathChallengePaddingTier3 = 1350;
  static const int _quicPathChallengePaddingTier4 = 1440;
  static const int _webGl2MinUniformBlockSizeBytes = 16384;
  static const int _webGl2MaxUniformBlockSizeBytes = 65536;
  static const int _wasmMinMultiMemoryCount = 1;
  static const int _wasmMaxMultiMemoryCount = 4;

  final MethodChannel _channel;
  final PrismPlatformCapabilities capabilities;
  final String? _engineLibraryPath;
  PrismEngineFfi? _engineFfi;
  bool _engineLookupAttempted;

  /// Returns `true` when the native `libprism_engine` FFI library is loaded and
  /// bound for direct C-ABI calls.
  bool get hasNativeEngineFfi => _resolveEngineFfi() != null;

  PrismEngineFfi? _resolveEngineFfi() {
    if (_engineLookupAttempted) return _engineFfi;
    _engineLookupAttempted = true;
    if (kIsWeb) return null;
    try {
      _engineFfi = PrismEngineFfi.tryOpen(libraryPath: _engineLibraryPath);
    } on Object {
      _engineFfi = null;
    }
    return _engineFfi;
  }

  /// Requests Android VPN consent via `PrismVpnBridge`, or returns a desktop fallback map.
  Future<Map<String, dynamic>> prepareVpn() async {
    if (!capabilities.supportsAndroidVpnBridge) {
      return <String, dynamic>{
        'granted': true,
        'fallback': true,
        'platform': capabilities.platformName,
        'bridgeVersion': bridgeVersion,
      };
    }
    return _invokeMap('prepareVpn');
  }

  /// Starts a per-profile Android VPN tunnel bound to [proxyHost]:[proxyPort].
  Future<Map<String, dynamic>> startProfileVpn({
    required String profileId,
    required String proxyHost,
    required int proxyPort,
  }) async {
    if (!capabilities.supportsAndroidVpnBridge) {
      return <String, dynamic>{
        'started': true,
        'fallback': true,
        'profileId': profileId,
        'proxyHost': proxyHost,
        'proxyPort': proxyPort,
      };
    }
    return _invokeMap('startProfileVpn', <String, Object?>{
      'profileId': profileId,
      'proxyHost': proxyHost,
      'proxyPort': proxyPort,
    });
  }

  /// Stops the active per-profile Android VPN tunnel.
  Future<Map<String, dynamic>> stopProfileVpn() async {
    if (!capabilities.supportsAndroidVpnBridge) {
      return const <String, dynamic>{'stopped': true, 'fallback': true};
    }
    return _invokeMap('stopProfileVpn');
  }

  /// Configures per-profile Android WebView storage isolation.
  Future<Map<String, dynamic>> configureWebViewIsolation({
    required String profileId,
    bool ephemeral = false,
  }) async {
    if (!capabilities.supportsAndroidWebViewIsolation) {
      return <String, dynamic>{
        'profileId': profileId,
        'ephemeral': ephemeral,
        'fallback': true,
      };
    }
    return _invokeMap('configureWebViewIsolation', <String, Object?>{
      'profileId': profileId,
      'ephemeral': ephemeral,
    });
  }

  /// Clears stored Android WebView data for [profileId].
  Future<Map<String, dynamic>> clearProfileWebViewData(String profileId) async {
    if (!capabilities.supportsAndroidWebViewIsolation) {
      return <String, dynamic>{
        'profileId': profileId,
        'cleared': true,
        'fallback': true,
      };
    }
    return _invokeMap('clearProfileWebViewData', <String, Object?>{'profileId': profileId});
  }

  /// Configures an isolated iOS profile data container via `PrismNetworkBridge`.
  Future<Map<String, dynamic>> configureProfileContainer({
    required String profileId,
    bool ephemeral = true,
  }) async {
    if (!capabilities.supportsIosNetworkBridge) {
      return <String, dynamic>{
        'profileId': profileId,
        'ephemeral': ephemeral,
        'fallback': true,
      };
    }
    return _invokeMap('configureProfileContainer', <String, Object?>{
      'profileId': profileId,
      'ephemeral': ephemeral,
    });
  }

  /// Applies per-profile iOS proxy settings via `PrismNetworkBridge`.
  Future<Map<String, dynamic>> configureProxySettings({
    required String profileId,
    required String proxyHost,
    required int proxyPort,
    String scheme = 'socks5',
  }) async {
    if (!capabilities.supportsIosNetworkBridge) {
      return <String, dynamic>{
        'profileId': profileId,
        'configured': true,
        'scheme': scheme,
        'host': proxyHost,
        'port': proxyPort,
        'fallback': true,
      };
    }
    return _invokeMap('configureProxySettings', <String, Object?>{
      'profileId': profileId,
      'proxyHost': proxyHost,
      'proxyPort': proxyPort,
      'scheme': scheme,
    });
  }

  /// Quantizes a raw SVG path length in pixels ([rawPx]) to the deterministic
  /// 0.05 px grid via `prism_svg_quantize_path_length_px`, falling back to the
  /// equivalent pure-Dart quantization when `libprism_engine` is unavailable.
  ///
  /// Returns `null` when [rawPx] is non-finite or negative.
  double? quantizeSvgPathLengthPx(double rawPx) {
    if (!rawPx.isFinite || rawPx < 0.0) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final double? nativeResult = ffi.quantizeSvgPathLengthPxValue(rawPx);
        if (nativeResult != null && nativeResult.isFinite) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    final double scaled = rawPx * _svgPathQuantizeScale;
    if (!scaled.isFinite) {
      return rawPx == 0.0 ? 0.0 : rawPx;
    }
    final double quantized = scaled.roundToDouble() / _svgPathQuantizeScale;
    if (!quantized.isFinite) {
      return rawPx == 0.0 ? 0.0 : rawPx;
    }
    return quantized == 0.0 ? 0.0 : quantized;
  }

  /// Clamps a TLS 1.3 RFC 8449 `record_size_limit` extension value ([rawBytes])
  /// to `[64, 16385]` bytes via `prism_tls_clamp_record_size_limit`, falling
  /// back to the equivalent pure-Dart clamp when `libprism_engine` is
  /// unavailable.
  ///
  /// Returns `null` when [rawBytes] is outside the unsigned 32-bit range.
  int? clampTlsRecordSizeLimit(int rawBytes) {
    if (rawBytes < 0 || rawBytes > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult = ffi.clampTlsRecordSizeLimitValue(rawBytes);
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    if (rawBytes < _tlsMinRecordSizeLimitBytes) {
      return _tlsMinRecordSizeLimitBytes;
    }
    if (rawBytes > _tlsMaxRecordSizeLimitBytes) {
      return _tlsMaxRecordSizeLimitBytes;
    }
    return rawBytes;
  }

  /// Coarsens a raw WebRTC ICE candidate-pair RTT ([rawMs]) to 5.0 ms buckets
  /// via `prism_webrtc_coarsen_ice_rtt_ms`, falling back to the equivalent
  /// pure-Dart coarsening when `libprism_engine` is unavailable.
  ///
  /// Returns `null` when [rawMs] is non-finite or negative.
  double? coarsenWebRtcIceRttMs(double rawMs) {
    if (!rawMs.isFinite || rawMs < 0.0) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final double? nativeResult = ffi.coarsenWebRtcIceRttMsValue(rawMs);
        if (nativeResult != null && nativeResult.isFinite) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    if (rawMs <= 0.0) {
      return 0.0;
    }
    final double coarsened =
        (rawMs / _webrtcIceRttBucketMs).roundToDouble() * _webrtcIceRttBucketMs;
    if (!coarsened.isFinite) {
      return rawMs;
    }
    return coarsened == 0.0 ? 0.0 : coarsened;
  }

  /// Validates a TLS 1.3 RFC 8879 `compress_certificate` algorithm CSV list
  /// (`brotli`, `zlib`, `zstd`, non-empty and duplicate-free) via
  /// `prism_tls_validate_cert_compression_algs`, falling back to the equivalent
  /// pure-Dart validator when `libprism_engine` is unavailable.
  ///
  /// Returns `false` for empty strings, embedded NUL bytes, unknown tokens, or
  /// duplicate entries.
  bool validateTlsCertCompressionAlgs(String algsCsv) {
    if (algsCsv.isEmpty || algsCsv.contains('\u0000')) {
      return false;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        return ffi.validateTlsCertCompressionAlgsCsv(algsCsv);
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    final Set<String> seen = <String>{};
    for (final String rawToken in algsCsv.split(',')) {
      final String token = _trimAsciiSpaceAndTab(rawToken).toLowerCase();
      if (token.isEmpty || !_validCertCompressionAlgs.contains(token)) {
        return false;
      }
      if (!seen.add(token)) {
        return false;
      }
    }
    return seen.isNotEmpty;
  }

  /// Clamps a raw WebAudio FFT bin decibel value ([rawDb]) via
  /// `prism_webaudio_clamp_fft_bin_db`, falling back to the equivalent
  /// pure-Dart clamp to `[-100.0, 0.0]` dB when `libprism_engine` is
  /// unavailable.
  ///
  /// Returns `null` when [rawDb] is non-finite.
  double? clampWebAudioFftBinDb(double rawDb) {
    if (!rawDb.isFinite) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final double? nativeResult = ffi.clampWebAudioFftBinDbValue(rawDb);
        if (nativeResult != null && nativeResult.isFinite) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    if (rawDb < _webAudioMinFftBinDb) {
      return _webAudioMinFftBinDb;
    }
    if (rawDb > _webAudioMaxFftBinDb) {
      return _webAudioMaxFftBinDb;
    }
    return rawDb == 0.0 ? 0.0 : rawDb;
  }

  /// Validates a QUIC transport parameter CSV list ([paramsCsv]) via
  /// `prism_quic_validate_transport_params_order`, falling back to a
  /// deterministic pure-Dart strictly-ascending unique parameter ID check when
  /// `libprism_engine` is unavailable.
  ///
  /// Returns `false` for empty strings, embedded NUL bytes, malformed tokens,
  /// duplicates, or out-of-order entries.
  bool validateQuicTransportParamsOrder(String paramsCsv) {
    if (paramsCsv.isEmpty || paramsCsv.contains('\u0000')) {
      return false;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        return ffi.validateQuicTransportParamsOrderCsv(paramsCsv);
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    int? previousId;
    int count = 0;
    for (final String rawToken in paramsCsv.split(',')) {
      final String token = _trimAsciiSpaceAndTab(rawToken).toLowerCase();
      if (token.isEmpty) {
        return false;
      }
      final int? id = token.startsWith('0x')
          ? int.tryParse(token.substring(2), radix: 16)
          : int.tryParse(token);
      if (id == null || id < 0) {
        return false;
      }
      if (previousId != null && id <= previousId) {
        return false;
      }
      previousId = id;
      count++;
    }
    return count > 0;
  }

  /// Clamps and quantizes a raw Canvas 2D TextMetrics pixel value ([rawPx])
  /// via `prism_canvas_clamp_text_metrics_px`, falling back to deterministic
  /// pure-Dart 0.05 px quantization clamped to `[-16384.0, 16384.0]` px when
  /// `libprism_engine` is unavailable.
  ///
  /// Returns `null` when [rawPx] is non-finite.
  double? clampCanvasTextMetricsPx(double rawPx) {
    if (!rawPx.isFinite) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final double? nativeResult = ffi.clampCanvasTextMetricsPxValue(rawPx);
        if (nativeResult != null && nativeResult.isFinite) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    final double bounded = rawPx < -_canvasTextMetricsMaxPx
        ? -_canvasTextMetricsMaxPx
        : (rawPx > _canvasTextMetricsMaxPx ? _canvasTextMetricsMaxPx : rawPx);
    final double quantized =
        (bounded * _canvasTextMetricsQuantizeScale).roundToDouble() /
            _canvasTextMetricsQuantizeScale;
    if (!quantized.isFinite) {
      return bounded == 0.0 ? 0.0 : bounded;
    }
    return quantized == 0.0 ? 0.0 : quantized;
  }

  /// Validates and clamps an HTTP/3 QPACK dynamic table capacity ([rawCap])
  /// via `prism_http3_validate_qpack_table_cap`, falling back to deterministic
  /// pure-Dart clamping to `[0, 65536]` bytes when `libprism_engine` is
  /// unavailable.
  ///
  /// Returns `null` when [rawCap] is outside the unsigned 32-bit range.
  int? validateHttp3QpackTableCap(int rawCap) {
    if (rawCap < 0 || rawCap > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult = ffi.validateHttp3QpackTableCapValue(rawCap);
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    if (rawCap > _http3MaxQpackTableCapBytes) {
      return _http3MaxQpackTableCapBytes;
    }
    return rawCap;
  }

  /// Clamps a WebGL2 uniform vector limit ([rawLimit]) against [tierMax]
  /// via `prism_webgl2_clamp_uniform_vectors`, falling back to deterministic
  /// pure-Dart clamping to `[0, tierMax]` when `libprism_engine` is
  /// unavailable.
  ///
  /// Returns `null` when [rawLimit] is outside the unsigned 32-bit range or
  /// [tierMax] is non-positive / outside the unsigned 32-bit range.
  int? clampWebGl2UniformVectors(int rawLimit, int tierMax) {
    if (rawLimit < 0 ||
        rawLimit > _uint32Max ||
        tierMax <= 0 ||
        tierMax > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult =
            ffi.clampWebGl2UniformVectorsValue(rawLimit, tierMax);
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    if (rawLimit > tierMax) {
      return tierMax;
    }
    return rawLimit;
  }

  /// Quantizes a raw storage quota in megabytes ([rawMb]) via
  /// `prism_storage_quantize_quota_mb`, falling back to deterministic
  /// pure-Dart 256 MB bucket quantization when `libprism_engine` is
  /// unavailable.
  ///
  /// Returns `null` when [rawMb] is outside the unsigned 32-bit range.
  int? quantizeStorageQuotaMb(int rawMb) {
    if (rawMb < 0 || rawMb > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult = ffi.quantizeStorageQuotaMbValue(rawMb);
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    if (rawMb == 0) {
      return 0;
    }
    final int bucketed = (rawMb ~/ _storageQuotaBucketMb) * _storageQuotaBucketMb;
    return bucketed < _storageQuotaBucketMb ? _storageQuotaBucketMb : bucketed;
  }

  /// Clamps WebGPU workgroup storage bytes ([rawBytes]) against [tierMaxBytes]
  /// via `prism_webgpu_clamp_workgroup_storage_bytes`, falling back to
  /// deterministic pure-Dart bucket clamping (`{16384, 32768, 49152, 65536}`)
  /// matching the C++20 implementation when `libprism_engine` is unavailable.
  ///
  /// Returns `null` when [rawBytes] or [tierMaxBytes] is outside the unsigned
  /// 32-bit range.
  int? clampWebGpuWorkgroupStorageBytes(int rawBytes, int tierMaxBytes) {
    if (rawBytes < 0 ||
        rawBytes > _uint32Max ||
        tierMaxBytes < 0 ||
        tierMaxBytes > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult =
            ffi.clampWebGpuWorkgroupStorageBytesValue(rawBytes, tierMaxBytes);
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    final int effectiveBytes =
        rawBytes < tierMaxBytes ? rawBytes : tierMaxBytes;
    int selected = _webGpuWorkgroupStorageBucketsBytes.first;
    for (final int bucket in _webGpuWorkgroupStorageBucketsBytes) {
      if (effectiveBytes >= bucket) {
        selected = bucket;
      } else {
        break;
      }
    }
    return selected;
  }

  /// Clamps a raw hardware concurrency core count ([rawCores]) via
  /// `prism_ua_clamp_hardware_concurrency`, falling back to deterministic
  /// pure-Dart tier clamping (`{2, 4, 8, 16}`) matching
  /// `prism::ua::ClampHardwareConcurrencyTier` when `libprism_engine` is
  /// unavailable.
  ///
  /// Returns `null` when [rawCores] is outside the unsigned 32-bit range.
  int? clampUaHardwareConcurrency(int rawCores) {
    if (rawCores < 0 || rawCores > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult = ffi.clampUaHardwareConcurrencyValue(rawCores);
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    int selected = _uaHardwareConcurrencyTiers.first;
    for (final int tier in _uaHardwareConcurrencyTiers) {
      if (rawCores >= tier) {
        selected = tier;
      } else {
        break;
      }
    }
    return selected;
  }

  /// Clamps a WebGPU storage buffer offset alignment ([rawAlignment]) against
  /// [tierMinAlignment] via `prism_webgpu_clamp_storage_buffer_alignment`,
  /// falling back to deterministic pure-Dart tier clamping (`{64, 128, 256}`)
  /// matching `prism::webgpu::ClampStorageBufferOffsetAlignment` when
  /// `libprism_engine` is unavailable.
  ///
  /// Returns `null` when [rawAlignment] or [tierMinAlignment] is outside the
  /// unsigned 32-bit range.
  int? clampWebGpuStorageBufferAlignment(
    int rawAlignment,
    int tierMinAlignment,
  ) {
    if (rawAlignment < 0 ||
        rawAlignment > _uint32Max ||
        tierMinAlignment < 0 ||
        tierMinAlignment > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult = ffi.clampWebGpuStorageBufferAlignmentValue(
          rawAlignment,
          tierMinAlignment,
        );
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    int clampToTier(int value) {
      if (value <= _webGpuStorageAlignmentTier64) {
        return _webGpuStorageAlignmentTier64;
      }
      if (value <= _webGpuStorageAlignmentTier128) {
        return _webGpuStorageAlignmentTier128;
      }
      return _webGpuStorageAlignmentTier256;
    }
    final int rawTier = clampToTier(rawAlignment);
    final int minTier = clampToTier(tierMinAlignment);
    return rawTier >= minTier ? rawTier : minTier;
  }

  /// Clamps a raw COLR font palette entry count ([rawEntries]) via
  /// `prism_fonts_clamp_colr_palette_entries`, falling back to deterministic
  /// pure-Dart 16-entry bucket clamping in `[16, 256]` matching
  /// `prism::fonts::ClampColrPaletteEntries` when `libprism_engine` is
  /// unavailable.
  ///
  /// Returns `null` when [rawEntries] is outside the unsigned 32-bit range.
  int? clampFontsColrPaletteEntries(int rawEntries) {
    if (rawEntries < 0 || rawEntries > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult =
            ffi.clampFontsColrPaletteEntriesValue(rawEntries);
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    if (rawEntries <= _fontsMinColrPaletteEntries) {
      return _fontsMinColrPaletteEntries;
    }
    if (rawEntries >= _fontsMaxColrPaletteEntries) {
      return _fontsMaxColrPaletteEntries;
    }
    return (rawEntries ~/ _fontsColrPaletteEntryBucket) *
        _fontsColrPaletteEntryBucket;
  }

  /// Clamps a raw WebGL2 `MAX_COLOR_ATTACHMENTS` value ([rawAttachments]) via
  /// `prism_webgl2_clamp_max_color_attachments`, falling back to deterministic
  /// pure-Dart tier clamping (`{4, 8}`) matching
  /// `prism::webgl2::ClampMaxColorAttachments` when `libprism_engine` is
  /// unavailable.
  ///
  /// Returns `null` when [rawAttachments] is outside the unsigned 32-bit range.
  int? clampWebGl2MaxColorAttachments(int rawAttachments) {
    if (rawAttachments < 0 || rawAttachments > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult =
            ffi.clampWebGl2MaxColorAttachmentsValue(rawAttachments);
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    return rawAttachments <= _webGl2MaxColorAttachmentsTier4
        ? _webGl2MaxColorAttachmentsTier4
        : _webGl2MaxColorAttachmentsTier8;
  }

  /// Clamps a raw QUIC `ack_delay_exponent` transport parameter
  /// ([rawExponent]) via `prism_quic_clamp_ack_delay_exponent`, falling back
  /// to deterministic pure-Dart clamping in `[3, 8]` matching
  /// `prism::tls::ClampQuicAckDelayExponent` when `libprism_engine` is
  /// unavailable.
  ///
  /// Returns `null` when [rawExponent] is outside the unsigned 32-bit range.
  int? clampQuicAckDelayExponent(int rawExponent) {
    if (rawExponent < 0 || rawExponent > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult =
            ffi.clampQuicAckDelayExponentValue(rawExponent);
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    if (rawExponent < _quicMinAckDelayExponent) {
      return _quicMinAckDelayExponent;
    }
    if (rawExponent > _quicMaxAckDelayExponent) {
      return _quicMaxAckDelayExponent;
    }
    return rawExponent;
  }

  /// Clamps a WebGPU `maxBindGroupsPlusVertexBuffers` limit ([rawLimit])
  /// against [tierMax] via
  /// `prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers`, falling back to
  /// deterministic pure-Dart tier clamping (`{24, 32}`) matching
  /// `prism::webgpu::ClampMaxBindGroupsPlusVertexBuffers` when
  /// `libprism_engine` is unavailable.
  ///
  /// Returns `null` when [rawLimit] or [tierMax] is outside the unsigned
  /// 32-bit range.
  int? clampWebGpuMaxBindGroupsPlusVertexBuffers(
    int rawLimit,
    int tierMax,
  ) {
    if (rawLimit < 0 ||
        rawLimit > _uint32Max ||
        tierMax < 0 ||
        tierMax > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult =
            ffi.clampWebGpuMaxBindGroupsPlusVertexBuffersValue(
          rawLimit,
          tierMax,
        );
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    int clampToTier(int value) =>
        value >= _webGpuMaxBindGroupsPlusVertexBuffersTier32
            ? _webGpuMaxBindGroupsPlusVertexBuffersTier32
            : _webGpuMaxBindGroupsPlusVertexBuffersTier24;
    final int rawTier = clampToTier(rawLimit);
    final int maxTier = clampToTier(tierMax);
    return rawTier <= maxTier ? rawTier : maxTier;
  }

  /// Coarsens a raw WebRTC ICE candidate-pair jitter value ([rawMs]) via
  /// `prism_webrtc_coarsen_ice_pair_jitter_ms`, falling back to deterministic
  /// pure-Dart 2.0 ms floor quantization clamped to `[0.0, 10000.0]` ms
  /// matching `prism::webrtc::CoarsenIcePairJitterMs` when `libprism_engine`
  /// is unavailable.
  ///
  /// Non-finite or non-positive inputs return `0.0`.
  double? coarsenWebRtcIcePairJitterMs(double rawMs) {
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final double? nativeResult =
            ffi.coarsenWebRtcIcePairJitterMsValue(rawMs);
        if (nativeResult != null && nativeResult.isFinite) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    if (!rawMs.isFinite || rawMs <= 0.0) {
      return 0.0;
    }
    final double clamped =
        rawMs < _webrtcIcePairJitterMaxMs ? rawMs : _webrtcIcePairJitterMaxMs;
    final double quantized =
        (clamped / _webrtcIcePairJitterBucketMs).floorToDouble() *
            _webrtcIcePairJitterBucketMs;
    return quantized == 0.0 ? 0.0 : quantized;
  }

  /// Clamps a WebGPU sampler `maxAnisotropy` value ([rawAnisotropy]) against
  /// [tierMax] via `prism_webgpu_clamp_sampler_max_anisotropy`, falling back
  /// to deterministic pure-Dart tier clamping (`{1, 2, 4}`) matching
  /// `prism::webgpu::ClampSamplerMaxAnisotropy` when `libprism_engine` is
  /// unavailable.
  ///
  /// Returns `null` when [rawAnisotropy] or [tierMax] is outside the unsigned
  /// 32-bit range.
  int? clampWebGpuSamplerMaxAnisotropy(int rawAnisotropy, int tierMax) {
    if (rawAnisotropy < 0 ||
        rawAnisotropy > _uint32Max ||
        tierMax < 0 ||
        tierMax > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult = ffi.clampWebGpuSamplerMaxAnisotropyValue(
          rawAnisotropy,
          tierMax,
        );
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    int canonicalize(int value) {
      if (value <= 1) return _webGpuSamplerAnisotropyTier1;
      if (value <= 3) return _webGpuSamplerAnisotropyTier2;
      return _webGpuSamplerAnisotropyTier4;
    }
    final int rawTier = canonicalize(rawAnisotropy);
    final int maxTier = canonicalize(tierMax);
    return rawTier <= maxTier ? rawTier : maxTier;
  }

  /// Clamps a TLS 1.3 KeyUpdate record cadence ([rawRecords]) via
  /// `prism_tls_clamp_key_update_record_cadence`, falling back to
  /// deterministic pure-Dart power-of-two floor clamping in
  /// `[65536, 16777216]` matching `prism::tls::ClampKeyUpdateRecordCadence`
  /// when `libprism_engine` is unavailable.
  ///
  /// Returns `null` when [rawRecords] is negative.
  int? clampTlsKeyUpdateRecordCadence(int rawRecords) {
    if (rawRecords < 0) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult =
            ffi.clampTlsKeyUpdateRecordCadenceValue(rawRecords);
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    if (rawRecords <= _tlsMinKeyUpdateRecords) {
      return _tlsMinKeyUpdateRecords;
    }
    if (rawRecords >= _tlsMaxKeyUpdateRecords) {
      return _tlsMaxKeyUpdateRecords;
    }
    int bucket = _tlsMinKeyUpdateRecords;
    while ((bucket << 1) <= rawRecords) {
      bucket <<= 1;
    }
    return bucket;
  }

  /// Clamps and quantizes a Canvas 2D shadow blur radius ([rawRadiusPx]) via
  /// `prism_canvas_clamp_shadow_blur_radius_px`, falling back to
  /// deterministic pure-Dart 0.5 px floor quantization clamped to
  /// `[0.0, 64.0]` px matching `prism::canvas::ClampShadowBlurRadiusPx` when
  /// `libprism_engine` is unavailable.
  ///
  /// Non-finite or non-positive inputs return `0.0`.
  double? clampCanvasShadowBlurRadiusPx(double rawRadiusPx) {
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final double? nativeResult =
            ffi.clampCanvasShadowBlurRadiusPxValue(rawRadiusPx);
        if (nativeResult != null && nativeResult.isFinite) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    if (!rawRadiusPx.isFinite || rawRadiusPx <= 0.0) {
      return 0.0;
    }
    final double clamped = rawRadiusPx < _canvasMaxShadowBlurRadiusPx
        ? rawRadiusPx
        : _canvasMaxShadowBlurRadiusPx;
    final double quantized = (clamped * 2.0).floorToDouble() * 0.5;
    return quantized == 0.0 ? 0.0 : quantized;
  }

  /// Coarsens a raw Element Timing renderTime value ([rawMs]) via
  /// `prism_timing_coarsen_element_render_time_ms`, falling back to
  /// deterministic pure-Dart 4.0 ms floor quantization clamped to
  /// `[0.0, 86400000.0]` ms matching
  /// `prism::timing::CoarsenElementRenderTimeMs` when `libprism_engine` is
  /// unavailable.
  ///
  /// Non-finite or non-positive inputs return `0.0`.
  double? coarsenTimingElementRenderTimeMs(double rawMs) {
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final double? nativeResult =
            ffi.coarsenTimingElementRenderTimeMsValue(rawMs);
        if (nativeResult != null && nativeResult.isFinite) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    if (!rawMs.isFinite || rawMs <= 0.0) {
      return 0.0;
    }
    final double clamped = rawMs < _timingElementRenderTimeMaxMs
        ? rawMs
        : _timingElementRenderTimeMaxMs;
    final double coarsened =
        (clamped / _timingElementRenderTimeBucketMs).floorToDouble() *
            _timingElementRenderTimeBucketMs;
    return (!coarsened.isFinite || coarsened <= 0.0) ? 0.0 : coarsened;
  }

  /// Clamps a WebGPU vertex buffer `arrayStride` value ([rawStride]) against
  /// [tierMax] via `prism_webgpu_clamp_vertex_buffer_array_stride`, falling
  /// back to deterministic pure-Dart 4-byte aligned clamping in `[4, tierMax]`
  /// (with `tierMax` clamped to `[256, 2048]`, or `2048` when `0`) matching
  /// `prism::webgpu::ClampVertexBufferArrayStride` when `libprism_engine` is
  /// unavailable.
  ///
  /// Returns `null` when [rawStride] or [tierMax] is outside the unsigned
  /// 32-bit range.
  int? clampWebGpuVertexBufferArrayStride(int rawStride, int tierMax) {
    if (rawStride < 0 ||
        rawStride > _uint32Max ||
        tierMax < 0 ||
        tierMax > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult = ffi.clampWebGpuVertexBufferArrayStrideValue(
          rawStride,
          tierMax,
        );
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    final int clampedTierMax = tierMax == 0
        ? _webGpuMaxVertexBufferArrayStrideTierMax
        : (tierMax < _webGpuMinVertexBufferArrayStrideTierMax
            ? _webGpuMinVertexBufferArrayStrideTierMax
            : (tierMax > _webGpuMaxVertexBufferArrayStrideTierMax
                ? _webGpuMaxVertexBufferArrayStrideTierMax
                : tierMax));
    final int sanitizedTierMax = clampedTierMax & ~3;
    final int clampedStride = rawStride < _webGpuMinVertexBufferArrayStride
        ? _webGpuMinVertexBufferArrayStride
        : (rawStride > sanitizedTierMax ? sanitizedTierMax : rawStride);
    return clampedStride & ~3;
  }

  /// Buckets a QUIC PATH_CHALLENGE padding length ([rawBytes]) via
  /// `prism_quic_bucket_path_challenge_padding_bytes`, falling back to
  /// deterministic pure-Dart tier bucketing (`{1200, 1280, 1350, 1440}`)
  /// matching `prism::tls::BucketQuicPathChallengePaddingBytes` when
  /// `libprism_engine` is unavailable.
  ///
  /// Returns `null` when [rawBytes] is outside the unsigned 32-bit range.
  int? bucketQuicPathChallengePaddingBytes(int rawBytes) {
    if (rawBytes < 0 || rawBytes > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult =
            ffi.bucketQuicPathChallengePaddingBytesValue(rawBytes);
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    if (rawBytes <= _quicPathChallengePaddingTier1) {
      return _quicPathChallengePaddingTier1;
    }
    if (rawBytes <= _quicPathChallengePaddingTier2) {
      return _quicPathChallengePaddingTier2;
    }
    if (rawBytes <= _quicPathChallengePaddingTier3) {
      return _quicPathChallengePaddingTier3;
    }
    return _quicPathChallengePaddingTier4;
  }

  /// Clamps a WebGL2 `MAX_UNIFORM_BLOCK_SIZE` value ([rawBytes]) against
  /// [tierMax] via `prism_webgl2_clamp_max_uniform_block_size_bytes`, falling
  /// back to deterministic pure-Dart 16-byte aligned clamping in
  /// `[16384, tierMax]` (with `tierMax` clamped to `[16384, 65536]`, or
  /// `65536` when `0`) matching `prism::webgl2::ClampMaxUniformBlockSizeBytes`
  /// when `libprism_engine` is unavailable.
  ///
  /// Returns `null` when [rawBytes] or [tierMax] is outside the unsigned
  /// 32-bit range.
  int? clampWebGl2MaxUniformBlockSizeBytes(int rawBytes, int tierMax) {
    if (rawBytes < 0 ||
        rawBytes > _uint32Max ||
        tierMax < 0 ||
        tierMax > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult = ffi.clampWebGl2MaxUniformBlockSizeBytesValue(
          rawBytes,
          tierMax,
        );
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    final int clampedTierMax = tierMax == 0
        ? _webGl2MaxUniformBlockSizeBytes
        : (tierMax < _webGl2MinUniformBlockSizeBytes
            ? _webGl2MinUniformBlockSizeBytes
            : (tierMax > _webGl2MaxUniformBlockSizeBytes
                ? _webGl2MaxUniformBlockSizeBytes
                : tierMax));
    final int sanitizedTierMax = clampedTierMax & ~15;
    final int clampedBytes = rawBytes < _webGl2MinUniformBlockSizeBytes
        ? _webGl2MinUniformBlockSizeBytes
        : (rawBytes > sanitizedTierMax ? sanitizedTierMax : rawBytes);
    return clampedBytes & ~15;
  }

  /// Clamps a WebAssembly multi-memory count ([rawCount]) via
  /// `prism_wasm_clamp_multi_memory_count`, falling back to deterministic
  /// pure-Dart clamping in `[1, 4]` matching
  /// `prism::wasm_simd::ClampMultiMemoryCount` when `libprism_engine` is
  /// unavailable.
  ///
  /// Returns `null` when [rawCount] is outside the unsigned 32-bit range.
  int? clampWasmMultiMemoryCount(int rawCount) {
    if (rawCount < 0 || rawCount > _uint32Max) {
      return null;
    }
    final PrismEngineFfi? ffi = _resolveEngineFfi();
    if (ffi != null) {
      try {
        final int? nativeResult =
            ffi.clampWasmMultiMemoryCountValue(rawCount);
        if (nativeResult != null) {
          return nativeResult;
        }
      } on Object {
        // Fall through to deterministic Dart fallback below.
      }
    }
    if (rawCount < _wasmMinMultiMemoryCount) {
      return _wasmMinMultiMemoryCount;
    }
    if (rawCount > _wasmMaxMultiMemoryCount) {
      return _wasmMaxMultiMemoryCount;
    }
    return rawCount;
  }

  static String _trimAsciiSpaceAndTab(String input) {
    int start = 0;
    int end = input.length;
    while (start < end && (input.codeUnitAt(start) == 0x20 || input.codeUnitAt(start) == 0x09)) {
      start++;
    }
    while (end > start && (input.codeUnitAt(end - 1) == 0x20 || input.codeUnitAt(end - 1) == 0x09)) {
      end--;
    }
    return input.substring(start, end);
  }

  Future<Map<String, dynamic>> _invokeMap(String method, [Map<String, Object?>? args]) async {
    try {
      final dynamic raw = await _channel.invokeMethod<dynamic>(method, args);
      if (raw is Map) {
        return raw.map((dynamic k, dynamic v) => MapEntry<String, dynamic>(k.toString(), v));
      }
      return <String, dynamic>{'ok': true, 'raw': raw};
    } on MissingPluginException {
      return <String, dynamic>{'ok': true, 'fallback': true, 'method': method};
    } on PlatformException catch (e) {
      return <String, dynamic>{
        'ok': false,
        'fallback': false,
        'method': method,
        'code': e.code,
        'message': e.message,
      };
    }
  }
}
