// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.90 — Direct dart:ffi Bridge to libprism_engine (.so/.dylib/.dll)
// Zero third-party packages; binds directly to all 64 exported C-ABI symbols in engine/ffi/prism_cabi.h (35 C++20 overlay modules).

import 'dart:convert';
import 'dart:ffi';
import 'dart:io' show File, FileSystemException, Platform;
import 'dart:typed_data';

typedef _MallocNative = Pointer<Uint8> Function(Size size);
typedef _MallocDart = Pointer<Uint8> Function(int size);

typedef _FreeNative = Void Function(Pointer<Uint8> ptr);
typedef _FreeDart = void Function(Pointer<Uint8> ptr);

typedef _PrismVersionNative = Pointer<Utf8Char> Function();
typedef _PrismVersionDart = Pointer<Utf8Char> Function();

typedef _PrismModuleCountNative = Int32 Function();
typedef _PrismModuleCountDart = int Function();

typedef _PrismBiometricsGenerateTrajectoryNative = Int32 Function(
  Uint64 seed,
  Double x0,
  Double y0,
  Double x1,
  Double y1,
  Double targetW,
  Pointer<Utf8Char> outJsonBuf,
  Size bufLen,
);
typedef _PrismBiometricsGenerateTrajectoryDart = int Function(
  int seed,
  double x0,
  double y0,
  double x1,
  double y1,
  double targetW,
  Pointer<Utf8Char> outJsonBuf,
  int bufLen,
);

typedef _PrismHardwareBusBlockedNative = Int32 Function(Pointer<Utf8Char> surfaceId);
typedef _PrismHardwareBusBlockedDart = int Function(Pointer<Utf8Char> surfaceId);

typedef _PrismAutofillScopeNative = Int32 Function(
  Pointer<Utf8Char> profileA,
  Pointer<Utf8Char> originA,
  Pointer<Utf8Char> profileB,
  Pointer<Utf8Char> originB,
);
typedef _PrismAutofillScopeDart = int Function(
  Pointer<Utf8Char> profileA,
  Pointer<Utf8Char> originA,
  Pointer<Utf8Char> profileB,
  Pointer<Utf8Char> originB,
);

typedef _PrismWebAuthnIsolationNative = Int32 Function(
  Pointer<Utf8Char> profileId,
  Pointer<Utf8Char> rpId,
  Pointer<Utf8Char> attackerProfileId,
);
typedef _PrismWebAuthnIsolationDart = int Function(
  Pointer<Utf8Char> profileId,
  Pointer<Utf8Char> rpId,
  Pointer<Utf8Char> attackerProfileId,
);

typedef _PrismCanvasVerifyDeterminismNative = Int32 Function(
  Uint64 seed,
  Int32 width,
  Int32 height,
);
typedef _PrismCanvasVerifyDeterminismDart = int Function(
  int seed,
  int width,
  int height,
);

typedef _PrismTlsValidateJa4ProfileNative = Int32 Function(
  Pointer<Utf8Char> osFamily,
);
typedef _PrismTlsValidateJa4ProfileDart = int Function(
  Pointer<Utf8Char> osFamily,
);

typedef _PrismAudioVerifyDeterminismNative = Int32 Function(
  Uint64 seed,
  Int32 sampleRate,
);
typedef _PrismAudioVerifyDeterminismDart = int Function(
  int seed,
  int sampleRate,
);

typedef _PrismFontsVerifyOsAllowlistNative = Int32 Function(
  Pointer<Utf8Char> osFamily,
  Pointer<Utf8Char> fontName,
);
typedef _PrismFontsVerifyOsAllowlistDart = int Function(
  Pointer<Utf8Char> osFamily,
  Pointer<Utf8Char> fontName,
);

typedef _PrismRectsVerifyDeterminismNative = Int32 Function(
  Uint64 seed,
  Double width,
  Double height,
);
typedef _PrismRectsVerifyDeterminismDart = int Function(
  int seed,
  double width,
  double height,
);

typedef _PrismWebRtcCheckPolicyNative = Int32 Function(
  Pointer<Utf8Char> policyName,
);
typedef _PrismWebRtcCheckPolicyDart = int Function(
  Pointer<Utf8Char> policyName,
);

typedef _PrismTimezoneValidateIanaNative = Int32 Function(
  Pointer<Utf8Char> ianaId,
);
typedef _PrismTimezoneValidateIanaDart = int Function(
  Pointer<Utf8Char> ianaId,
);

typedef _PrismScreenValidateGeometryNative = Int32 Function(
  Int32 width,
  Int32 height,
  Double devicePixelRatio,
);
typedef _PrismScreenValidateGeometryDart = int Function(
  int width,
  int height,
  double devicePixelRatio,
);

typedef _PrismWebGlValidatePairNative = Int32 Function(
  Pointer<Utf8Char> osFamily,
  Pointer<Utf8Char> renderer,
);
typedef _PrismWebGlValidatePairDart = int Function(
  Pointer<Utf8Char> osFamily,
  Pointer<Utf8Char> renderer,
);

typedef _PrismUaValidateCoherenceNative = Int32 Function(
  Pointer<Utf8Char> osFamily,
  Pointer<Utf8Char> userAgent,
);
typedef _PrismUaValidateCoherenceDart = int Function(
  Pointer<Utf8Char> osFamily,
  Pointer<Utf8Char> userAgent,
);

typedef _PrismStorageValidateQuotaTierNative = Int32 Function(
  Int32 deviceMemoryGb,
  Uint64 quotaBytes,
);
typedef _PrismStorageValidateQuotaTierDart = int Function(
  int deviceMemoryGb,
  int quotaBytes,
);

typedef _PrismTimingClampMicrosecondsNative = Int32 Function(
  Double rawMs,
  Pointer<Double> outClampedMs,
);
typedef _PrismTimingClampMicrosecondsDart = int Function(
  double rawMs,
  Pointer<Double> outClampedMs,
);

typedef _PrismWebGpuValidateShaderTierNative = Int32 Function(
  Pointer<Utf8Char> gpuVendor,
  Int32 subgroupSize,
);
typedef _PrismWebGpuValidateShaderTierDart = int Function(
  Pointer<Utf8Char> gpuVendor,
  int subgroupSize,
);

typedef _PrismIntlValidateLocaleCoherenceNative = Int32 Function(
  Pointer<Utf8Char> localeTag,
  Pointer<Utf8Char> timezoneIana,
);
typedef _PrismIntlValidateLocaleCoherenceDart = int Function(
  Pointer<Utf8Char> localeTag,
  Pointer<Utf8Char> timezoneIana,
);

typedef _PrismScreenQuantizeLetterboxNative = Int32 Function(
  Int32 rawWidth,
  Int32 rawHeight,
  Pointer<Int32> outWidth,
  Pointer<Int32> outHeight,
);
typedef _PrismScreenQuantizeLetterboxDart = int Function(
  int rawWidth,
  int rawHeight,
  Pointer<Int32> outWidth,
  Pointer<Int32> outHeight,
);

typedef _PrismWebRtcValidateSctpProfileNative = Int32 Function(
  Int32 maxMessageSize,
  Int32 maxChannels,
);
typedef _PrismWebRtcValidateSctpProfileDart = int Function(
  int maxMessageSize,
  int maxChannels,
);

typedef _PrismTlsVerifyTicketPartitionNative = Int32 Function(
  Pointer<Utf8Char> profileA,
  Pointer<Utf8Char> topSiteA,
  Pointer<Utf8Char> profileB,
  Pointer<Utf8Char> topSiteB,
);
typedef _PrismTlsVerifyTicketPartitionDart = int Function(
  Pointer<Utf8Char> profileA,
  Pointer<Utf8Char> topSiteA,
  Pointer<Utf8Char> profileB,
  Pointer<Utf8Char> topSiteB,
);

typedef _PrismWebTransportClampMtuNative = Int32 Function(
  Int32 rawMtu,
  Pointer<Int32> outClampedMtu,
);
typedef _PrismWebTransportClampMtuDart = int Function(
  int rawMtu,
  Pointer<Int32> outClampedMtu,
);

typedef _PrismStorageVerifyBroadcastScopeNative = Int32 Function(
  Pointer<Utf8Char> profileA,
  Pointer<Utf8Char> topSiteA,
  Pointer<Utf8Char> profileB,
  Pointer<Utf8Char> topSiteB,
);
typedef _PrismStorageVerifyBroadcastScopeDart = int Function(
  Pointer<Utf8Char> profileA,
  Pointer<Utf8Char> topSiteA,
  Pointer<Utf8Char> profileB,
  Pointer<Utf8Char> topSiteB,
);

typedef _PrismCanvasValidateColorSpaceNative = Int32 Function(
  Pointer<Utf8Char> osFamily,
  Pointer<Utf8Char> colorSpace,
);
typedef _PrismCanvasValidateColorSpaceDart = int Function(
  Pointer<Utf8Char> osFamily,
  Pointer<Utf8Char> colorSpace,
);

typedef _PrismPointerLockCoarsenDeltaNative = Int32 Function(
  Double rawDx,
  Double rawDy,
  Pointer<Double> outDx,
  Pointer<Double> outDy,
);
typedef _PrismPointerLockCoarsenDeltaDart = int Function(
  double rawDx,
  double rawDy,
  Pointer<Double> outDx,
  Pointer<Double> outDy,
);

typedef _PrismTlsValidateAlpnOrderNative = Int32 Function(
  Pointer<Utf8Char> alpnCsv,
);
typedef _PrismTlsValidateAlpnOrderDart = int Function(
  Pointer<Utf8Char> alpnCsv,
);

typedef _PrismWasmClampMaxMemoryPagesNative = Int32 Function(
  Int32 requestedPages,
  Int32 deviceMemoryGb,
  Pointer<Int32> outClampedPages,
);
typedef _PrismWasmClampMaxMemoryPagesDart = int Function(
  int requestedPages,
  int deviceMemoryGb,
  Pointer<Int32> outClampedPages,
);

typedef _PrismFontsVerifyBundledVisibilityNative = Int32 Function(
  Pointer<Utf8Char> osFamily,
  Pointer<Utf8Char> fontFamily,
);
typedef _PrismFontsVerifyBundledVisibilityDart = int Function(
  Pointer<Utf8Char> osFamily,
  Pointer<Utf8Char> fontFamily,
);

typedef _PrismTimingCoarsenIntersectionMsNative = Int32 Function(
  Double rawMs,
  Pointer<Double> outMs,
);
typedef _PrismTimingCoarsenIntersectionMsDart = int Function(
  double rawMs,
  Pointer<Double> outMs,
);

typedef _PrismHttp2ValidateSettingsOrderNative = Int32 Function(
  Pointer<Utf8Char> settingsCsv,
);
typedef _PrismHttp2ValidateSettingsOrderDart = int Function(
  Pointer<Utf8Char> settingsCsv,
);

typedef _PrismScreenQuantizeResizeBoxNative = Int32 Function(
  Double rawPx,
  Pointer<Double> outPx,
);
typedef _PrismScreenQuantizeResizeBoxDart = int Function(
  double rawPx,
  Pointer<Double> outPx,
);

typedef _PrismTlsValidateKeyShareGroupsNative = Int32 Function(
  Pointer<Utf8Char> groupsCsv,
);
typedef _PrismTlsValidateKeyShareGroupsDart = int Function(
  Pointer<Utf8Char> groupsCsv,
);

typedef _PrismTimingClampEventDurationMsNative = Int32 Function(
  Double rawMs,
  Pointer<Double> outMs,
);
typedef _PrismTimingClampEventDurationMsDart = int Function(
  double rawMs,
  Pointer<Double> outMs,
);

typedef _PrismTlsValidateSigalgsOrderNative = Int32 Function(
  Pointer<Utf8Char> sigalgsCsv,
);
typedef _PrismTlsValidateSigalgsOrderDart = int Function(
  Pointer<Utf8Char> sigalgsCsv,
);

typedef _PrismTimingCoarsenLoafMsNative = Int32 Function(
  Double rawMs,
  Pointer<Double> outMs,
);
typedef _PrismTimingCoarsenLoafMsDart = int Function(
  double rawMs,
  Pointer<Double> outMs,
);

typedef _PrismQuicClampDatagramFrameSizeNative = Int32 Function(
  Int32 rawBytes,
  Pointer<Int32> outClampedBytes,
);
typedef _PrismQuicClampDatagramFrameSizeDart = int Function(
  int rawBytes,
  Pointer<Int32> outClampedBytes,
);

typedef _PrismSvgQuantizePathLengthPxNative = Int32 Function(
  Double rawPx,
  Pointer<Double> outPx,
);
typedef _PrismSvgQuantizePathLengthPxDart = int Function(
  double rawPx,
  Pointer<Double> outPx,
);

typedef _PrismTlsClampRecordSizeLimitNative = Int32 Function(
  Uint32 rawBytes,
  Pointer<Uint32> outBytes,
);
typedef _PrismTlsClampRecordSizeLimitDart = int Function(
  int rawBytes,
  Pointer<Uint32> outBytes,
);

typedef _PrismWebRtcCoarsenIceRttMsNative = Int32 Function(
  Double rawMs,
  Pointer<Double> outMs,
);
typedef _PrismWebRtcCoarsenIceRttMsDart = int Function(
  double rawMs,
  Pointer<Double> outMs,
);

typedef _PrismTlsValidateCertCompressionAlgsNative = Int32 Function(
  Pointer<Utf8Char> algsCsv,
);
typedef _PrismTlsValidateCertCompressionAlgsDart = int Function(
  Pointer<Utf8Char> algsCsv,
);

typedef _PrismWebAudioClampFftBinDbNative = Int32 Function(
  Float rawDb,
  Pointer<Float> outDb,
);
typedef _PrismWebAudioClampFftBinDbDart = int Function(
  double rawDb,
  Pointer<Float> outDb,
);

typedef _PrismQuicValidateTransportParamsOrderNative = Int32 Function(
  Pointer<Utf8Char> paramsCsv,
);
typedef _PrismQuicValidateTransportParamsOrderDart = int Function(
  Pointer<Utf8Char> paramsCsv,
);

typedef _PrismCanvasClampTextMetricsPxNative = Int32 Function(
  Double rawPx,
  Pointer<Double> outPx,
);
typedef _PrismCanvasClampTextMetricsPxDart = int Function(
  double rawPx,
  Pointer<Double> outPx,
);

typedef _PrismHttp3ValidateQpackTableCapNative = Int32 Function(
  Uint32 rawCap,
  Pointer<Uint32> outCap,
);
typedef _PrismHttp3ValidateQpackTableCapDart = int Function(
  int rawCap,
  Pointer<Uint32> outCap,
);

typedef _PrismWebGl2ClampUniformVectorsNative = Int32 Function(
  Uint32 rawLimit,
  Uint32 tierMax,
  Pointer<Uint32> outLimit,
);
typedef _PrismWebGl2ClampUniformVectorsDart = int Function(
  int rawLimit,
  int tierMax,
  Pointer<Uint32> outLimit,
);

typedef _PrismStorageQuantizeQuotaMbNative = Int32 Function(
  Uint32 rawMb,
  Pointer<Uint32> outMb,
);
typedef _PrismStorageQuantizeQuotaMbDart = int Function(
  int rawMb,
  Pointer<Uint32> outMb,
);

typedef _PrismWebGpuClampWorkgroupStorageBytesNative = Int32 Function(
  Uint32 rawBytes,
  Uint32 tierMaxBytes,
  Pointer<Uint32> outBytes,
);
typedef _PrismWebGpuClampWorkgroupStorageBytesDart = int Function(
  int rawBytes,
  int tierMaxBytes,
  Pointer<Uint32> outBytes,
);

typedef _PrismUaClampHardwareConcurrencyNative = Int32 Function(
  Uint32 rawCores,
  Pointer<Uint32> outCores,
);
typedef _PrismUaClampHardwareConcurrencyDart = int Function(
  int rawCores,
  Pointer<Uint32> outCores,
);

typedef _PrismWebGpuClampStorageBufferAlignmentNative = Int32 Function(
  Uint32 rawAlignment,
  Uint32 tierMinAlignment,
  Pointer<Uint32> outAlignment,
);
typedef _PrismWebGpuClampStorageBufferAlignmentDart = int Function(
  int rawAlignment,
  int tierMinAlignment,
  Pointer<Uint32> outAlignment,
);

typedef _PrismFontsClampColrPaletteEntriesNative = Int32 Function(
  Uint32 rawEntries,
  Pointer<Uint32> outEntries,
);
typedef _PrismFontsClampColrPaletteEntriesDart = int Function(
  int rawEntries,
  Pointer<Uint32> outEntries,
);

typedef _PrismWebGl2ClampMaxColorAttachmentsNative = Int32 Function(
  Uint32 rawAttachments,
  Pointer<Uint32> outAttachments,
);
typedef _PrismWebGl2ClampMaxColorAttachmentsDart = int Function(
  int rawAttachments,
  Pointer<Uint32> outAttachments,
);

typedef _PrismQuicClampAckDelayExponentNative = Int32 Function(
  Uint32 rawExponent,
  Pointer<Uint32> outExponent,
);
typedef _PrismQuicClampAckDelayExponentDart = int Function(
  int rawExponent,
  Pointer<Uint32> outExponent,
);

typedef _PrismWebGpuClampMaxBindGroupsPlusVertexBuffersNative = Int32 Function(
  Uint32 rawLimit,
  Uint32 tierMax,
  Pointer<Uint32> outLimit,
);
typedef _PrismWebGpuClampMaxBindGroupsPlusVertexBuffersDart = int Function(
  int rawLimit,
  int tierMax,
  Pointer<Uint32> outLimit,
);

typedef _PrismWebRtcCoarsenIcePairJitterMsNative = Int32 Function(
  Double rawMs,
  Pointer<Double> outMs,
);
typedef _PrismWebRtcCoarsenIcePairJitterMsDart = int Function(
  double rawMs,
  Pointer<Double> outMs,
);

typedef _PrismWebGpuClampSamplerMaxAnisotropyNative = Int32 Function(
  Uint32 rawAnisotropy,
  Uint32 tierMax,
  Pointer<Uint32> outAnisotropy,
);
typedef _PrismWebGpuClampSamplerMaxAnisotropyDart = int Function(
  int rawAnisotropy,
  int tierMax,
  Pointer<Uint32> outAnisotropy,
);

typedef _PrismTlsClampKeyUpdateRecordCadenceNative = Int32 Function(
  Uint64 rawRecords,
  Pointer<Uint64> outRecords,
);
typedef _PrismTlsClampKeyUpdateRecordCadenceDart = int Function(
  int rawRecords,
  Pointer<Uint64> outRecords,
);

typedef _PrismCanvasClampShadowBlurRadiusPxNative = Int32 Function(
  Double rawRadiusPx,
  Pointer<Double> outRadiusPx,
);
typedef _PrismCanvasClampShadowBlurRadiusPxDart = int Function(
  double rawRadiusPx,
  Pointer<Double> outRadiusPx,
);

typedef _PrismTimingCoarsenElementRenderTimeMsNative = Int32 Function(
  Double rawMs,
  Pointer<Double> outMs,
);
typedef _PrismTimingCoarsenElementRenderTimeMsDart = int Function(
  double rawMs,
  Pointer<Double> outMs,
);

typedef _PrismWebGpuClampVertexBufferArrayStrideNative = Int32 Function(
  Uint32 rawStride,
  Uint32 tierMax,
  Pointer<Uint32> outStride,
);
typedef _PrismWebGpuClampVertexBufferArrayStrideDart = int Function(
  int rawStride,
  int tierMax,
  Pointer<Uint32> outStride,
);

typedef _PrismQuicBucketPathChallengePaddingBytesNative = Int32 Function(
  Uint32 rawBytes,
  Pointer<Uint32> outBytes,
);
typedef _PrismQuicBucketPathChallengePaddingBytesDart = int Function(
  int rawBytes,
  Pointer<Uint32> outBytes,
);

typedef _PrismWebGl2ClampMaxUniformBlockSizeBytesNative = Int32 Function(
  Uint32 rawBytes,
  Uint32 tierMax,
  Pointer<Uint32> outBytes,
);
typedef _PrismWebGl2ClampMaxUniformBlockSizeBytesDart = int Function(
  int rawBytes,
  int tierMax,
  Pointer<Uint32> outBytes,
);

typedef _PrismWasmClampMultiMemoryCountNative = Int32 Function(
  Uint32 rawCount,
  Pointer<Uint32> outCount,
);
typedef _PrismWasmClampMultiMemoryCountDart = int Function(
  int rawCount,
  Pointer<Uint32> outCount,
);

/// Opaque C char marker avoiding package:ffi dependency.
final class Utf8Char extends Opaque {}

/// Pure `dart:ffi` native heap allocator backed by platform libc/CRT `malloc`/`free`.
///
/// Guarantees deterministic native memory cleanup via `try`/`finally` scopes and
/// guards against null pointers and embedded NUL bytes in C strings.
class _NativeMemoryAllocator {
  _NativeMemoryAllocator._(this._malloc, this._free);

  final _MallocDart _malloc;
  final _FreeDart _free;

  static _NativeMemoryAllocator? _cached;
  static bool _attempted = false;

  static _NativeMemoryAllocator? instance() {
    if (_attempted) return _cached;
    _attempted = true;
    _cached = _tryOpen();
    return _cached;
  }

  static _NativeMemoryAllocator? _tryOpen() {
    final List<DynamicLibrary Function()> loaders = <DynamicLibrary Function()>[
      if (Platform.isWindows) ...<DynamicLibrary Function()>[
        () => DynamicLibrary.open('ucrtbase.dll'),
        () => DynamicLibrary.open('msvcrt.dll'),
      ] else ...<DynamicLibrary Function()>[
        () => DynamicLibrary.process(),
        if (Platform.isLinux) () => DynamicLibrary.open('libc.so.6'),
      ],
    ];

    for (final DynamicLibrary Function() load in loaders) {
      try {
        final DynamicLibrary crt = load();
        final _MallocDart mallocFn =
            crt.lookupFunction<_MallocNative, _MallocDart>('malloc');
        final _FreeDart freeFn =
            crt.lookupFunction<_FreeNative, _FreeDart>('free');
        return _NativeMemoryAllocator._(mallocFn, freeFn);
      } on ArgumentError {
        continue;
      } on UnsupportedError {
        return null;
      }
    }
    return null;
  }

  Pointer<Uint8> allocateBytes(int byteCount) {
    if (byteCount <= 0) {
      throw RangeError.value(byteCount, 'byteCount', 'Must be positive');
    }
    final Pointer<Uint8> ptr = _malloc(byteCount);
    if (ptr == nullptr) {
      throw StateError('Native malloc($byteCount) returned nullptr');
    }
    return ptr;
  }

  void freeBytes(Pointer<Uint8> ptr) {
    if (ptr != nullptr) {
      _free(ptr);
    }
  }

  Pointer<Utf8Char> allocateUtf8(String value) {
    if (value.contains('\u0000')) {
      throw ArgumentError.value(value, 'value', 'C string cannot contain NUL bytes');
    }
    final List<int> bytes = utf8.encode(value);
    final Pointer<Uint8> ptr = allocateBytes(bytes.length + 1);
    final Uint8List view = ptr.asTypedList(bytes.length + 1);
    view.setAll(0, bytes);
    view[bytes.length] = 0;
    return ptr.cast<Utf8Char>();
  }

  void freeUtf8(Pointer<Utf8Char> ptr) {
    if (ptr != nullptr) {
      _free(ptr.cast<Uint8>());
    }
  }

  T withNativeBuffer<T>(int byteCount, T Function(Pointer<Uint8> buf) action) {
    final Pointer<Uint8> buf = allocateBytes(byteCount);
    try {
      return action(buf);
    } finally {
      freeBytes(buf);
    }
  }

  T withCString<T>(String value, T Function(Pointer<Utf8Char> ptr) action) {
    final Pointer<Utf8Char> ptr = allocateUtf8(value);
    try {
      return action(ptr);
    } finally {
      freeUtf8(ptr);
    }
  }

  T withCStrings<T>(
    List<String> values,
    T Function(List<Pointer<Utf8Char>> ptrs) action,
  ) {
    final List<Pointer<Utf8Char>> allocated = <Pointer<Utf8Char>>[];
    try {
      for (final String value in values) {
        allocated.add(allocateUtf8(value));
      }
      return action(allocated);
    } finally {
      for (int i = allocated.length - 1; i >= 0; i--) {
        freeUtf8(allocated[i]);
      }
    }
  }
}

/// Native C++20 Engine FFI wrapper for Flutter Desktop & Mobile (Android/iOS/Windows/Linux/macOS)
/// with `v0.1.0-alpha.90` parity across all 64 exported C-ABI symbols (35 C++20 overlay modules).
class PrismEngineFfi {
  PrismEngineFfi._(this._lib)
      : _versionFn = _lib.lookupFunction<_PrismVersionNative, _PrismVersionDart>(
          'prism_engine_version',
        ),
        _moduleCountFn = _lib.lookupFunction<_PrismModuleCountNative, _PrismModuleCountDart>(
          'prism_engine_module_count',
        ),
        _biometricsGenerateTrajectoryFn = _lib.lookupFunction<
            _PrismBiometricsGenerateTrajectoryNative,
            _PrismBiometricsGenerateTrajectoryDart>(
          'prism_biometrics_generate_trajectory',
        ),
        _hardwareBusBlockedFn =
            _lib.lookupFunction<_PrismHardwareBusBlockedNative, _PrismHardwareBusBlockedDart>(
          'prism_hardware_bus_is_blocked',
        ),
        _autofillScopeFn =
            _lib.lookupFunction<_PrismAutofillScopeNative, _PrismAutofillScopeDart>(
          'prism_autofill_check_scope',
        ),
        _webAuthnIsolationFn =
            _lib.lookupFunction<_PrismWebAuthnIsolationNative, _PrismWebAuthnIsolationDart>(
          'prism_webauthn_test_isolation',
        ),
        _canvasVerifyDeterminismFn = _lib.lookupFunction<_PrismCanvasVerifyDeterminismNative,
            _PrismCanvasVerifyDeterminismDart>(
          'prism_canvas_verify_determinism',
        ),
        _tlsValidateJa4ProfileFn = _lib.lookupFunction<_PrismTlsValidateJa4ProfileNative,
            _PrismTlsValidateJa4ProfileDart>(
          'prism_tls_validate_ja4_profile',
        ),
        _audioVerifyDeterminismFn = _lib.lookupFunction<_PrismAudioVerifyDeterminismNative,
            _PrismAudioVerifyDeterminismDart>(
          'prism_audio_verify_determinism',
        ),
        _fontsVerifyOsAllowlistFn = _lib.lookupFunction<_PrismFontsVerifyOsAllowlistNative,
            _PrismFontsVerifyOsAllowlistDart>(
          'prism_fonts_verify_os_allowlist',
        ),
        _rectsVerifyDeterminismFn = _lib.lookupFunction<_PrismRectsVerifyDeterminismNative,
            _PrismRectsVerifyDeterminismDart>(
          'prism_rects_verify_determinism',
        ),
        _webRtcCheckPolicyFn = _lib.lookupFunction<_PrismWebRtcCheckPolicyNative,
            _PrismWebRtcCheckPolicyDart>(
          'prism_webrtc_check_policy',
        ),
        _timezoneValidateIanaFn = _lib.lookupFunction<_PrismTimezoneValidateIanaNative,
            _PrismTimezoneValidateIanaDart>(
          'prism_timezone_validate_iana',
        ),
        _screenValidateGeometryFn = _lib.lookupFunction<_PrismScreenValidateGeometryNative,
            _PrismScreenValidateGeometryDart>(
          'prism_screen_validate_geometry',
        ),
        _webGlValidatePairFn = _lib.lookupFunction<_PrismWebGlValidatePairNative,
            _PrismWebGlValidatePairDart>(
          'prism_webgl_validate_pair',
        ),
        _uaValidateCoherenceFn = _lib.lookupFunction<_PrismUaValidateCoherenceNative,
            _PrismUaValidateCoherenceDart>(
          'prism_ua_validate_coherence',
        ),
        _storageValidateQuotaTierFn = _lib.lookupFunction<
            _PrismStorageValidateQuotaTierNative,
            _PrismStorageValidateQuotaTierDart>(
          'prism_storage_validate_quota_tier',
        ),
        _timingClampMicrosecondsFn = _lib.lookupFunction<
            _PrismTimingClampMicrosecondsNative,
            _PrismTimingClampMicrosecondsDart>(
          'prism_timing_clamp_microseconds',
        ),
        _webGpuValidateShaderTierFn = _lib.lookupFunction<
            _PrismWebGpuValidateShaderTierNative,
            _PrismWebGpuValidateShaderTierDart>(
          'prism_webgpu_validate_shader_tier',
        ),
        _intlValidateLocaleCoherenceFn = _lib.lookupFunction<
            _PrismIntlValidateLocaleCoherenceNative,
            _PrismIntlValidateLocaleCoherenceDart>(
          'prism_intl_validate_locale_coherence',
        ),
        _screenQuantizeLetterboxFn = _lib.lookupFunction<
            _PrismScreenQuantizeLetterboxNative,
            _PrismScreenQuantizeLetterboxDart>(
          'prism_screen_quantize_letterbox',
        ),
        _webRtcValidateSctpProfileFn = _lib.lookupFunction<
            _PrismWebRtcValidateSctpProfileNative,
            _PrismWebRtcValidateSctpProfileDart>(
          'prism_webrtc_validate_sctp_profile',
        ),
        _tlsVerifyTicketPartitionFn = _lib.lookupFunction<
            _PrismTlsVerifyTicketPartitionNative,
            _PrismTlsVerifyTicketPartitionDart>(
          'prism_tls_verify_ticket_partition',
        ),
        _webTransportClampMtuFn = _lib.lookupFunction<
            _PrismWebTransportClampMtuNative,
            _PrismWebTransportClampMtuDart>(
          'prism_webtransport_clamp_mtu',
        ),
        _storageVerifyBroadcastScopeFn = _lib.lookupFunction<
            _PrismStorageVerifyBroadcastScopeNative,
            _PrismStorageVerifyBroadcastScopeDart>(
          'prism_storage_verify_broadcast_scope',
        ),
        _canvasValidateColorSpaceFn = _lib.lookupFunction<
            _PrismCanvasValidateColorSpaceNative,
            _PrismCanvasValidateColorSpaceDart>(
          'prism_canvas_validate_color_space',
        ),
        _pointerLockCoarsenDeltaFn = _lib.lookupFunction<
            _PrismPointerLockCoarsenDeltaNative,
            _PrismPointerLockCoarsenDeltaDart>(
          'prism_pointer_lock_coarsen_delta',
        ),
        _tlsValidateAlpnOrderFn = _lib.lookupFunction<
            _PrismTlsValidateAlpnOrderNative,
            _PrismTlsValidateAlpnOrderDart>(
          'prism_tls_validate_alpn_order',
        ),
        _wasmClampMaxMemoryPagesFn = _lib.lookupFunction<
            _PrismWasmClampMaxMemoryPagesNative,
            _PrismWasmClampMaxMemoryPagesDart>(
          'prism_wasm_clamp_max_memory_pages',
        ),
        _fontsVerifyBundledVisibilityFn = _lib.lookupFunction<
            _PrismFontsVerifyBundledVisibilityNative,
            _PrismFontsVerifyBundledVisibilityDart>(
          'prism_fonts_verify_bundled_visibility',
        ),
        _timingCoarsenIntersectionMsFn = _lib.lookupFunction<
            _PrismTimingCoarsenIntersectionMsNative,
            _PrismTimingCoarsenIntersectionMsDart>(
          'prism_timing_coarsen_intersection_ms',
        ),
        _http2ValidateSettingsOrderFn = _lib.lookupFunction<
            _PrismHttp2ValidateSettingsOrderNative,
            _PrismHttp2ValidateSettingsOrderDart>(
          'prism_http2_validate_settings_order',
        ),
        _screenQuantizeResizeBoxFn = _lib.lookupFunction<
            _PrismScreenQuantizeResizeBoxNative,
            _PrismScreenQuantizeResizeBoxDart>(
          'prism_screen_quantize_resize_box',
        ),
        _tlsValidateKeyShareGroupsFn = _lib.lookupFunction<
            _PrismTlsValidateKeyShareGroupsNative,
            _PrismTlsValidateKeyShareGroupsDart>(
          'prism_tls_validate_key_share_groups',
        ),
        _timingClampEventDurationMsFn = _lib.lookupFunction<
            _PrismTimingClampEventDurationMsNative,
            _PrismTimingClampEventDurationMsDart>(
          'prism_timing_clamp_event_duration_ms',
        ),
        _tlsValidateSigalgsOrderFn = _lib.lookupFunction<
            _PrismTlsValidateSigalgsOrderNative,
            _PrismTlsValidateSigalgsOrderDart>(
          'prism_tls_validate_sigalgs_order',
        ),
        _timingCoarsenLoafMsFn = _lib.lookupFunction<
            _PrismTimingCoarsenLoafMsNative,
            _PrismTimingCoarsenLoafMsDart>(
          'prism_timing_coarsen_loaf_ms',
        ),
        _quicClampDatagramFrameSizeFn = _lib.lookupFunction<
            _PrismQuicClampDatagramFrameSizeNative,
            _PrismQuicClampDatagramFrameSizeDart>(
          'prism_quic_clamp_datagram_frame_size',
        ),
        _svgQuantizePathLengthPxFn = _lib.lookupFunction<
            _PrismSvgQuantizePathLengthPxNative,
            _PrismSvgQuantizePathLengthPxDart>(
          'prism_svg_quantize_path_length_px',
        ),
        _tlsClampRecordSizeLimitFn = _lib.lookupFunction<
            _PrismTlsClampRecordSizeLimitNative,
            _PrismTlsClampRecordSizeLimitDart>(
          'prism_tls_clamp_record_size_limit',
        ),
        _webRtcCoarsenIceRttMsFn = _lib.lookupFunction<
            _PrismWebRtcCoarsenIceRttMsNative,
            _PrismWebRtcCoarsenIceRttMsDart>(
          'prism_webrtc_coarsen_ice_rtt_ms',
        ),
        _tlsValidateCertCompressionAlgsFn = _lib.lookupFunction<
            _PrismTlsValidateCertCompressionAlgsNative,
            _PrismTlsValidateCertCompressionAlgsDart>(
          'prism_tls_validate_cert_compression_algs',
        ),
        _webAudioClampFftBinDbFn = _lib.lookupFunction<
            _PrismWebAudioClampFftBinDbNative,
            _PrismWebAudioClampFftBinDbDart>(
          'prism_webaudio_clamp_fft_bin_db',
        ),
        _quicValidateTransportParamsOrderFn = _lib.lookupFunction<
            _PrismQuicValidateTransportParamsOrderNative,
            _PrismQuicValidateTransportParamsOrderDart>(
          'prism_quic_validate_transport_params_order',
        ),
        _canvasClampTextMetricsPxFn = _lib.lookupFunction<
            _PrismCanvasClampTextMetricsPxNative,
            _PrismCanvasClampTextMetricsPxDart>(
          'prism_canvas_clamp_text_metrics_px',
        ),
        _http3ValidateQpackTableCapFn = _lib.lookupFunction<
            _PrismHttp3ValidateQpackTableCapNative,
            _PrismHttp3ValidateQpackTableCapDart>(
          'prism_http3_validate_qpack_table_cap',
        ),
        _webGl2ClampUniformVectorsFn = _lib.lookupFunction<
            _PrismWebGl2ClampUniformVectorsNative,
            _PrismWebGl2ClampUniformVectorsDart>(
          'prism_webgl2_clamp_uniform_vectors',
        ),
        _storageQuantizeQuotaMbFn = _lib.lookupFunction<
            _PrismStorageQuantizeQuotaMbNative,
            _PrismStorageQuantizeQuotaMbDart>(
          'prism_storage_quantize_quota_mb',
        ),
        _webGpuClampWorkgroupStorageBytesFn = _lib.lookupFunction<
            _PrismWebGpuClampWorkgroupStorageBytesNative,
            _PrismWebGpuClampWorkgroupStorageBytesDart>(
          'prism_webgpu_clamp_workgroup_storage_bytes',
        ),
        _uaClampHardwareConcurrencyFn = _lib.lookupFunction<
            _PrismUaClampHardwareConcurrencyNative,
            _PrismUaClampHardwareConcurrencyDart>(
          'prism_ua_clamp_hardware_concurrency',
        ),
        _webGpuClampStorageBufferAlignmentFn = _lib.lookupFunction<
            _PrismWebGpuClampStorageBufferAlignmentNative,
            _PrismWebGpuClampStorageBufferAlignmentDart>(
          'prism_webgpu_clamp_storage_buffer_alignment',
        ),
        _fontsClampColrPaletteEntriesFn = _lib.lookupFunction<
            _PrismFontsClampColrPaletteEntriesNative,
            _PrismFontsClampColrPaletteEntriesDart>(
          'prism_fonts_clamp_colr_palette_entries',
        ),
        _webGl2ClampMaxColorAttachmentsFn = _lib.lookupFunction<
            _PrismWebGl2ClampMaxColorAttachmentsNative,
            _PrismWebGl2ClampMaxColorAttachmentsDart>(
          'prism_webgl2_clamp_max_color_attachments',
        ),
        _quicClampAckDelayExponentFn = _lib.lookupFunction<
            _PrismQuicClampAckDelayExponentNative,
            _PrismQuicClampAckDelayExponentDart>(
          'prism_quic_clamp_ack_delay_exponent',
        ),
        _webGpuClampMaxBindGroupsPlusVertexBuffersFn = _lib.lookupFunction<
            _PrismWebGpuClampMaxBindGroupsPlusVertexBuffersNative,
            _PrismWebGpuClampMaxBindGroupsPlusVertexBuffersDart>(
          'prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers',
        ),
        _webRtcCoarsenIcePairJitterMsFn = _lib.lookupFunction<
            _PrismWebRtcCoarsenIcePairJitterMsNative,
            _PrismWebRtcCoarsenIcePairJitterMsDart>(
          'prism_webrtc_coarsen_ice_pair_jitter_ms',
        ),
        _webGpuClampSamplerMaxAnisotropyFn = _lib.lookupFunction<
            _PrismWebGpuClampSamplerMaxAnisotropyNative,
            _PrismWebGpuClampSamplerMaxAnisotropyDart>(
          'prism_webgpu_clamp_sampler_max_anisotropy',
        ),
        _tlsClampKeyUpdateRecordCadenceFn = _lib.lookupFunction<
            _PrismTlsClampKeyUpdateRecordCadenceNative,
            _PrismTlsClampKeyUpdateRecordCadenceDart>(
          'prism_tls_clamp_key_update_record_cadence',
        ),
        _canvasClampShadowBlurRadiusPxFn = _lib.lookupFunction<
            _PrismCanvasClampShadowBlurRadiusPxNative,
            _PrismCanvasClampShadowBlurRadiusPxDart>(
          'prism_canvas_clamp_shadow_blur_radius_px',
        ),
        _timingCoarsenElementRenderTimeMsFn = _lib.lookupFunction<
            _PrismTimingCoarsenElementRenderTimeMsNative,
            _PrismTimingCoarsenElementRenderTimeMsDart>(
          'prism_timing_coarsen_element_render_time_ms',
        ),
        _webGpuClampVertexBufferArrayStrideFn = _lib.lookupFunction<
            _PrismWebGpuClampVertexBufferArrayStrideNative,
            _PrismWebGpuClampVertexBufferArrayStrideDart>(
          'prism_webgpu_clamp_vertex_buffer_array_stride',
        ),
        _quicBucketPathChallengePaddingBytesFn = _lib.lookupFunction<
            _PrismQuicBucketPathChallengePaddingBytesNative,
            _PrismQuicBucketPathChallengePaddingBytesDart>(
          'prism_quic_bucket_path_challenge_padding_bytes',
        ),
        _webGl2ClampMaxUniformBlockSizeBytesFn = _lib.lookupFunction<
            _PrismWebGl2ClampMaxUniformBlockSizeBytesNative,
            _PrismWebGl2ClampMaxUniformBlockSizeBytesDart>(
          'prism_webgl2_clamp_max_uniform_block_size_bytes',
        ),
        _wasmClampMultiMemoryCountFn = _lib.lookupFunction<
            _PrismWasmClampMultiMemoryCountNative,
            _PrismWasmClampMultiMemoryCountDart>(
          'prism_wasm_clamp_multi_memory_count',
        );

  /// C-ABI error codes matching `enum PrismCabiError` in `engine/ffi/prism_cabi.h`.
  static const int prismOk = 0;
  static const int prismErrInvalidArg = -1;
  static const int prismErrBufferTooSmall = -2;
  static const int prismErrInternal = -3;

  /// Complete ordered list of all 64 exported C-ABI symbols in `engine/ffi/prism_cabi.h`.
  static const List<String> exportedSymbols = <String>[
    'prism_engine_version',
    'prism_engine_module_count',
    'prism_biometrics_generate_trajectory',
    'prism_autofill_check_scope',
    'prism_webauthn_test_isolation',
    'prism_hardware_bus_is_blocked',
    'prism_canvas_verify_determinism',
    'prism_tls_validate_ja4_profile',
    'prism_audio_verify_determinism',
    'prism_fonts_verify_os_allowlist',
    'prism_rects_verify_determinism',
    'prism_webrtc_check_policy',
    'prism_timezone_validate_iana',
    'prism_screen_validate_geometry',
    'prism_webgl_validate_pair',
    'prism_ua_validate_coherence',
    'prism_storage_validate_quota_tier',
    'prism_timing_clamp_microseconds',
    'prism_webgpu_validate_shader_tier',
    'prism_intl_validate_locale_coherence',
    'prism_screen_quantize_letterbox',
    'prism_webrtc_validate_sctp_profile',
    'prism_tls_verify_ticket_partition',
    'prism_webtransport_clamp_mtu',
    'prism_storage_verify_broadcast_scope',
    'prism_canvas_validate_color_space',
    'prism_pointer_lock_coarsen_delta',
    'prism_tls_validate_alpn_order',
    'prism_wasm_clamp_max_memory_pages',
    'prism_fonts_verify_bundled_visibility',
    'prism_timing_coarsen_intersection_ms',
    'prism_http2_validate_settings_order',
    'prism_screen_quantize_resize_box',
    'prism_tls_validate_key_share_groups',
    'prism_timing_clamp_event_duration_ms',
    'prism_tls_validate_sigalgs_order',
    'prism_timing_coarsen_loaf_ms',
    'prism_quic_clamp_datagram_frame_size',
    'prism_svg_quantize_path_length_px',
    'prism_tls_clamp_record_size_limit',
    'prism_webrtc_coarsen_ice_rtt_ms',
    'prism_tls_validate_cert_compression_algs',
    'prism_webaudio_clamp_fft_bin_db',
    'prism_quic_validate_transport_params_order',
    'prism_canvas_clamp_text_metrics_px',
    'prism_http3_validate_qpack_table_cap',
    'prism_webgl2_clamp_uniform_vectors',
    'prism_storage_quantize_quota_mb',
    'prism_webgpu_clamp_workgroup_storage_bytes',
    'prism_ua_clamp_hardware_concurrency',
    'prism_webgpu_clamp_storage_buffer_alignment',
    'prism_fonts_clamp_colr_palette_entries',
    'prism_webgl2_clamp_max_color_attachments',
    'prism_quic_clamp_ack_delay_exponent',
    'prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers',
    'prism_webrtc_coarsen_ice_pair_jitter_ms',
    'prism_webgpu_clamp_sampler_max_anisotropy',
    'prism_tls_clamp_key_update_record_cadence',
    'prism_canvas_clamp_shadow_blur_radius_px',
    'prism_timing_coarsen_element_render_time_ms',
    'prism_webgpu_clamp_vertex_buffer_array_stride',
    'prism_quic_bucket_path_challenge_padding_bytes',
    'prism_webgl2_clamp_max_uniform_block_size_bytes',
    'prism_wasm_clamp_multi_memory_count',
  ];

  /// Expected number of C-ABI symbols bound by this bridge.
  static const int expectedSymbolCount = 64;

  static const int _maxVersionBytes = 128;
  static const int _maxCabiStringBytes = 4096;
  static const int _maxCanvasDimension = 4096;
  static const int _maxTrajectoryBytes = 1024 * 1024;

  final DynamicLibrary _lib;
  final _PrismVersionDart _versionFn;
  final _PrismModuleCountDart _moduleCountFn;
  final _PrismBiometricsGenerateTrajectoryDart _biometricsGenerateTrajectoryFn;
  final _PrismHardwareBusBlockedDart _hardwareBusBlockedFn;
  final _PrismAutofillScopeDart _autofillScopeFn;
  final _PrismWebAuthnIsolationDart _webAuthnIsolationFn;
  final _PrismCanvasVerifyDeterminismDart _canvasVerifyDeterminismFn;
  final _PrismTlsValidateJa4ProfileDart _tlsValidateJa4ProfileFn;
  final _PrismAudioVerifyDeterminismDart _audioVerifyDeterminismFn;
  final _PrismFontsVerifyOsAllowlistDart _fontsVerifyOsAllowlistFn;
  final _PrismRectsVerifyDeterminismDart _rectsVerifyDeterminismFn;
  final _PrismWebRtcCheckPolicyDart _webRtcCheckPolicyFn;
  final _PrismTimezoneValidateIanaDart _timezoneValidateIanaFn;
  final _PrismScreenValidateGeometryDart _screenValidateGeometryFn;
  final _PrismWebGlValidatePairDart _webGlValidatePairFn;
  final _PrismUaValidateCoherenceDart _uaValidateCoherenceFn;
  final _PrismStorageValidateQuotaTierDart _storageValidateQuotaTierFn;
  final _PrismTimingClampMicrosecondsDart _timingClampMicrosecondsFn;
  final _PrismWebGpuValidateShaderTierDart _webGpuValidateShaderTierFn;
  final _PrismIntlValidateLocaleCoherenceDart _intlValidateLocaleCoherenceFn;
  final _PrismScreenQuantizeLetterboxDart _screenQuantizeLetterboxFn;
  final _PrismWebRtcValidateSctpProfileDart _webRtcValidateSctpProfileFn;
  final _PrismTlsVerifyTicketPartitionDart _tlsVerifyTicketPartitionFn;
  final _PrismWebTransportClampMtuDart _webTransportClampMtuFn;
  final _PrismStorageVerifyBroadcastScopeDart _storageVerifyBroadcastScopeFn;
  final _PrismCanvasValidateColorSpaceDart _canvasValidateColorSpaceFn;
  final _PrismPointerLockCoarsenDeltaDart _pointerLockCoarsenDeltaFn;
  final _PrismTlsValidateAlpnOrderDart _tlsValidateAlpnOrderFn;
  final _PrismWasmClampMaxMemoryPagesDart _wasmClampMaxMemoryPagesFn;
  final _PrismFontsVerifyBundledVisibilityDart _fontsVerifyBundledVisibilityFn;
  final _PrismTimingCoarsenIntersectionMsDart _timingCoarsenIntersectionMsFn;
  final _PrismHttp2ValidateSettingsOrderDart _http2ValidateSettingsOrderFn;
  final _PrismScreenQuantizeResizeBoxDart _screenQuantizeResizeBoxFn;
  final _PrismTlsValidateKeyShareGroupsDart _tlsValidateKeyShareGroupsFn;
  final _PrismTimingClampEventDurationMsDart _timingClampEventDurationMsFn;
  final _PrismTlsValidateSigalgsOrderDart _tlsValidateSigalgsOrderFn;
  final _PrismTimingCoarsenLoafMsDart _timingCoarsenLoafMsFn;
  final _PrismQuicClampDatagramFrameSizeDart _quicClampDatagramFrameSizeFn;
  final _PrismSvgQuantizePathLengthPxDart _svgQuantizePathLengthPxFn;
  final _PrismTlsClampRecordSizeLimitDart _tlsClampRecordSizeLimitFn;
  final _PrismWebRtcCoarsenIceRttMsDart _webRtcCoarsenIceRttMsFn;
  final _PrismTlsValidateCertCompressionAlgsDart _tlsValidateCertCompressionAlgsFn;
  final _PrismWebAudioClampFftBinDbDart _webAudioClampFftBinDbFn;
  final _PrismQuicValidateTransportParamsOrderDart _quicValidateTransportParamsOrderFn;
  final _PrismCanvasClampTextMetricsPxDart _canvasClampTextMetricsPxFn;
  final _PrismHttp3ValidateQpackTableCapDart _http3ValidateQpackTableCapFn;
  final _PrismWebGl2ClampUniformVectorsDart _webGl2ClampUniformVectorsFn;
  final _PrismStorageQuantizeQuotaMbDart _storageQuantizeQuotaMbFn;
  final _PrismWebGpuClampWorkgroupStorageBytesDart _webGpuClampWorkgroupStorageBytesFn;
  final _PrismUaClampHardwareConcurrencyDart _uaClampHardwareConcurrencyFn;
  final _PrismWebGpuClampStorageBufferAlignmentDart
      _webGpuClampStorageBufferAlignmentFn;
  final _PrismFontsClampColrPaletteEntriesDart _fontsClampColrPaletteEntriesFn;
  final _PrismWebGl2ClampMaxColorAttachmentsDart
      _webGl2ClampMaxColorAttachmentsFn;
  final _PrismQuicClampAckDelayExponentDart _quicClampAckDelayExponentFn;
  final _PrismWebGpuClampMaxBindGroupsPlusVertexBuffersDart
      _webGpuClampMaxBindGroupsPlusVertexBuffersFn;
  final _PrismWebRtcCoarsenIcePairJitterMsDart _webRtcCoarsenIcePairJitterMsFn;
  final _PrismWebGpuClampSamplerMaxAnisotropyDart
      _webGpuClampSamplerMaxAnisotropyFn;
  final _PrismTlsClampKeyUpdateRecordCadenceDart
      _tlsClampKeyUpdateRecordCadenceFn;
  final _PrismCanvasClampShadowBlurRadiusPxDart _canvasClampShadowBlurRadiusPxFn;
  final _PrismTimingCoarsenElementRenderTimeMsDart
      _timingCoarsenElementRenderTimeMsFn;
  final _PrismWebGpuClampVertexBufferArrayStrideDart
      _webGpuClampVertexBufferArrayStrideFn;
  final _PrismQuicBucketPathChallengePaddingBytesDart
      _quicBucketPathChallengePaddingBytesFn;
  final _PrismWebGl2ClampMaxUniformBlockSizeBytesDart
      _webGl2ClampMaxUniformBlockSizeBytesFn;
  final _PrismWasmClampMultiMemoryCountDart _wasmClampMultiMemoryCountFn;

  /// Loads `libprism_engine` from an explicit path or ordered platform candidates.
  ///
  /// When [libraryPath] is non-empty, opens that exact path (rejecting embedded
  /// NUL bytes). When [libraryPath] is `null` or blank, tries
  /// [candidateLibraryPaths] in order across Linux/macOS/Windows/Android/iOS
  /// before throwing an [ArgumentError].
  factory PrismEngineFfi.open({String? libraryPath}) {
    final String trimmed = libraryPath?.trim() ?? '';
    if (trimmed.isNotEmpty) {
      if (trimmed.contains('\u0000')) {
        throw ArgumentError.value(
          libraryPath,
          'libraryPath',
          'Library path cannot contain NUL bytes',
        );
      }
      return PrismEngineFfi._(DynamicLibrary.open(trimmed));
    }

    final List<String> candidates = candidateLibraryPaths();
    ArgumentError? lastError;
    for (final String candidate in candidates) {
      try {
        return PrismEngineFfi._(DynamicLibrary.open(candidate));
      } on ArgumentError catch (e) {
        lastError = e;
      }
    }
    throw lastError ??
        ArgumentError('Failed to open native library ${defaultLibraryName()}');
  }

  /// Attempts to load `libprism_engine` with a clean `null` fallback when the
  /// shared library is not present on disk or cannot be opened on this host.
  static PrismEngineFfi? tryOpen({String? libraryPath}) {
    final List<String> candidates = candidateLibraryPaths(libraryPath: libraryPath);
    for (final String candidate in candidates) {
      try {
        return PrismEngineFfi.open(libraryPath: candidate);
      } on ArgumentError {
        continue;
      } on UnsupportedError {
        return null;
      }
    }
    return null;
  }

  /// Returns `true` when `libprism_engine` can be opened and all 64 exported C-ABI symbols bind.
  static bool isLibraryAvailable({String? libraryPath}) =>
      tryOpen(libraryPath: libraryPath) != null;

  /// Returns the platform-specific shared library filename for the current host:
  /// Windows `prism_engine.dll`, macOS/iOS `libprism_engine.dylib`,
  /// Linux/Android `libprism_engine.so`.
  static String defaultLibraryName() {
    if (Platform.isWindows) return 'prism_engine.dll';
    if (Platform.isMacOS || Platform.isIOS) return 'libprism_engine.dylib';
    if (Platform.isAndroid || Platform.isLinux) return 'libprism_engine.so';
    return 'libprism_engine.so';
  }

  /// Returns the canonical shared library filename for an explicit
  /// [operatingSystem] identifier (`windows`, `macos`, `ios`, `linux`, `android`).
  static String libraryNameForPlatform(String operatingSystem) {
    switch (operatingSystem.trim().toLowerCase()) {
      case 'windows':
        return 'prism_engine.dll';
      case 'macos':
      case 'ios':
        return 'libprism_engine.dylib';
      case 'linux':
      case 'android':
      default:
        return 'libprism_engine.so';
    }
  }

  /// Resolves ordered, deduplicated candidate library paths for [tryOpen] and [open].
  ///
  /// When [libraryPath] is non-empty, only that explicit path is returned
  /// (or an empty list if it contains NUL bytes or a path separator pointing to
  /// a non-existent file). Otherwise checks `PRISM_ENGINE_LIB`, the platform
  /// default library name (required for Android APK native libs and system
  /// loader search paths), executable-adjacent bundle paths (Linux `lib/`,
  /// macOS `../Frameworks/`, Windows executable directory), and local workspace
  /// build outputs.
  static List<String> candidateLibraryPaths({String? libraryPath}) {
    final String trimmed = libraryPath?.trim() ?? '';
    if (trimmed.isNotEmpty) {
      if (trimmed.contains('\u0000')) {
        return const <String>[];
      }
      if (_hasPathSeparator(trimmed) && !_fileExistsSync(trimmed)) {
        return const <String>[];
      }
      return <String>[trimmed];
    }

    final String defaultName = defaultLibraryName();
    final List<String> candidates = <String>[];
    void addUnique(String path) {
      if (path.isNotEmpty &&
          !path.contains('\u0000') &&
          !candidates.contains(path)) {
        candidates.add(path);
      }
    }

    try {
      final String? envPath = Platform.environment['PRISM_ENGINE_LIB'];
      if (envPath != null && envPath.trim().isNotEmpty) {
        final String envTrimmed = envPath.trim();
        if (!envTrimmed.contains('\u0000') &&
            (!_hasPathSeparator(envTrimmed) || _fileExistsSync(envTrimmed))) {
          addUnique(envTrimmed);
        }
      }
    } catch (_) {
      // Ignore restricted environment access on sandboxed hosts.
    }

    addUnique(defaultName);

    try {
      final String? exeDir = _parentDirectory(Platform.resolvedExecutable);
      if (exeDir != null && exeDir.isNotEmpty) {
        final List<String> bundleCandidates = <String>[
          _joinPath(exeDir, defaultName),
          if (Platform.isLinux) _joinPath(_joinPath(exeDir, 'lib'), defaultName),
          if (Platform.isMacOS) '$exeDir/../Frameworks/$defaultName',
        ];
        for (final String bundlePath in bundleCandidates) {
          if (_fileExistsSync(bundlePath)) {
            addUnique(bundlePath);
          }
        }
      }
    } catch (_) {
      // Ignore when resolvedExecutable is unavailable.
    }

    final String sep = Platform.pathSeparator;
    final List<String> workspaceCandidates = <String>[
      'engine${sep}ffi$sep$defaultName',
      '..${sep}engine${sep}ffi$sep$defaultName',
      if (Platform.isWindows) ...<String>[
        'engine${sep}ffi${sep}Release$sep$defaultName',
        '..${sep}engine${sep}ffi${sep}Release$sep$defaultName',
      ],
    ];
    for (final String rel in workspaceCandidates) {
      if (_fileExistsSync(rel)) {
        addUnique(rel);
      }
    }

    return candidates;
  }

  /// Human-readable description for a C-ABI `PrismCabiError` status code.
  static String describeError(int code) {
    switch (code) {
      case prismOk:
        return 'PRISM_OK';
      case prismErrInvalidArg:
        return 'PRISM_ERR_INVALID_ARG';
      case prismErrBufferTooSmall:
        return 'PRISM_ERR_BUFFER_TOO_SMALL';
      case prismErrInternal:
        return 'PRISM_ERR_INTERNAL';
      default:
        return code > 0 ? 'PRISM_OK($code)' : 'PRISM_ERR_UNKNOWN($code)';
    }
  }

  static bool _hasPathSeparator(String path) =>
      path.contains('/') || path.contains('\\');

  static bool _fileExistsSync(String path) {
    try {
      return File(path).existsSync();
    } on FileSystemException {
      return false;
    }
  }

  static String? _parentDirectory(String path) {
    final int slash = path.lastIndexOf('/');
    final int backslash = path.lastIndexOf('\\');
    final int sep = slash > backslash ? slash : backslash;
    if (sep <= 0) return null;
    return path.substring(0, sep);
  }

  static String _joinPath(String dir, String child) {
    final String sep = Platform.pathSeparator;
    final String cleanDir =
        (dir.endsWith('/') || dir.endsWith('\\')) ? dir.substring(0, dir.length - 1) : dir;
    return '$cleanDir$sep$child';
  }

  static bool _isValidNonEmptyCString(String value) =>
      value.isNotEmpty &&
      value.length <= _maxCabiStringBytes &&
      !value.contains('\u0000') &&
      utf8.encode(value).length <= _maxCabiStringBytes;

  /// Returns `true` if the opened native library exports [symbolName].
  bool providesSymbol(String symbolName) =>
      symbolName.isNotEmpty &&
      !symbolName.contains('\u0000') &&
      _lib.providesSymbol(symbolName);

  /// Returns any symbols from [exportedSymbols] missing from the loaded library.
  List<String> missingSymbols() => exportedSymbols
      .where((String sym) => !providesSymbol(sym))
      .toList(growable: false);

  /// Returns `true` when all 64 expected C-ABI symbols are present in the loaded library.
  bool verifyAllSymbolsBound() =>
      exportedSymbols.length == expectedSymbolCount && missingSymbols().isEmpty;

  int moduleCount() => _moduleCountFn();

  String version() {
    final Pointer<Utf8Char> rawPtr = _versionFn();
    if (rawPtr == nullptr) return 'unknown';
    final Pointer<Uint8> ptr = rawPtr.cast<Uint8>();
    int len = 0;
    while (ptr[len] != 0 && len < _maxVersionBytes) {
      len++;
    }
    if (len == 0) return 'unknown';
    final Uint8List bytes = ptr.asTypedList(len);
    return utf8.decode(bytes, allowMalformed: true);
  }

  /// Generates a deterministic cursor trajectory JSON payload into [outJsonBuf]
  /// via `prism_biometrics_generate_trajectory`. Pass `nullptr` and `0` to query
  /// the required buffer size in bytes.
  int generateBiometricsTrajectory(
    int seed,
    double x0,
    double y0,
    double x1,
    double y1,
    double targetW,
    Pointer<Utf8Char> outJsonBuf,
    int bufLen,
  ) {
    if (bufLen < 0 ||
        (outJsonBuf == nullptr && bufLen != 0) ||
        !x0.isFinite ||
        !y0.isFinite ||
        !x1.isFinite ||
        !y1.isFinite ||
        !targetW.isFinite ||
        targetW <= 0.0) {
      return prismErrInvalidArg;
    }
    if (outJsonBuf != nullptr && bufLen == 0) {
      return prismErrBufferTooSmall;
    }
    return _biometricsGenerateTrajectoryFn(
      seed,
      x0,
      y0,
      x1,
      y1,
      targetW,
      outJsonBuf,
      bufLen,
    );
  }

  /// Safe Dart wrapper for `prism_biometrics_generate_trajectory` that queries
  /// the required buffer size, allocates native memory, and guarantees cleanup
  /// in a `try`/`finally` block. Returns `null` on invalid arguments or error.
  String? generateBiometricsTrajectoryJson({
    required int seed,
    required double x0,
    required double y0,
    required double x1,
    required double y1,
    required double targetW,
  }) {
    final int needed = generateBiometricsTrajectory(
      seed,
      x0,
      y0,
      x1,
      y1,
      targetW,
      nullptr,
      0,
    );
    if (needed <= 0 || needed > _maxTrajectoryBytes) {
      return null;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    return allocator.withNativeBuffer<String?>(needed, (Pointer<Uint8> buf) {
      final int written = generateBiometricsTrajectory(
        seed,
        x0,
        y0,
        x1,
        y1,
        targetW,
        buf.cast<Utf8Char>(),
        needed,
      );
      if (written < 0 || written >= needed) {
        return null;
      }
      return utf8.decode(buf.asTypedList(written), allowMalformed: true);
    });
  }

  bool isHardwareBusBlocked(Pointer<Utf8Char> surfaceNamePtr) {
    if (surfaceNamePtr == nullptr) return false;
    return _hardwareBusBlockedFn(surfaceNamePtr) == 1;
  }

  /// Safe Dart wrapper for `prism_hardware_bus_is_blocked` with `try`/`finally`
  /// native memory freeing.
  bool isHardwareBusBlockedName(String surfaceId) {
    if (!_isValidNonEmptyCString(surfaceId)) return false;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCString<bool>(surfaceId, isHardwareBusBlocked);
  }

  bool checkAutofillScope(
    Pointer<Utf8Char> profA,
    Pointer<Utf8Char> origA,
    Pointer<Utf8Char> profB,
    Pointer<Utf8Char> origB,
  ) {
    if (profA == nullptr || origA == nullptr || profB == nullptr || origB == nullptr) {
      return false;
    }
    return _autofillScopeFn(profA, origA, profB, origB) == 1;
  }

  /// Safe Dart wrapper for `prism_autofill_check_scope` with `try`/`finally`
  /// native memory freeing across all four C strings.
  bool checkAutofillScopeStrings({
    required String profileA,
    required String originA,
    required String profileB,
    required String originB,
  }) {
    if (!_isValidNonEmptyCString(profileA) ||
        !_isValidNonEmptyCString(originA) ||
        !_isValidNonEmptyCString(profileB) ||
        !_isValidNonEmptyCString(originB)) {
      return false;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCStrings<bool>(
      <String>[profileA, originA, profileB, originB],
      (List<Pointer<Utf8Char>> ptrs) =>
          checkAutofillScope(ptrs[0], ptrs[1], ptrs[2], ptrs[3]),
    );
  }

  bool verifyWebAuthnIsolation(
    Pointer<Utf8Char> ownerProfile,
    Pointer<Utf8Char> rpId,
    Pointer<Utf8Char> attackerProfile,
  ) {
    if (ownerProfile == nullptr || rpId == nullptr || attackerProfile == nullptr) {
      return false;
    }
    return _webAuthnIsolationFn(ownerProfile, rpId, attackerProfile) == 1;
  }

  /// Safe Dart wrapper for `prism_webauthn_test_isolation` with `try`/`finally`
  /// native memory freeing across all three C strings.
  bool verifyWebAuthnIsolationStrings({
    required String profileId,
    required String rpId,
    required String attackerProfileId,
  }) {
    if (!_isValidNonEmptyCString(profileId) ||
        !_isValidNonEmptyCString(rpId) ||
        !_isValidNonEmptyCString(attackerProfileId)) {
      return false;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCStrings<bool>(
      <String>[profileId, rpId, attackerProfileId],
      (List<Pointer<Utf8Char>> ptrs) =>
          verifyWebAuthnIsolation(ptrs[0], ptrs[1], ptrs[2]),
    );
  }

  /// Verifies deterministic RGBA canvas farbling and distinct-seed divergence
  /// via `prism_canvas_verify_determinism(seed, width, height)`.
  bool verifyCanvasDeterminism(int seed, int width, int height) {
    if (width <= 0 ||
        height <= 0 ||
        width > _maxCanvasDimension ||
        height > _maxCanvasDimension) {
      return false;
    }
    return _canvasVerifyDeterminismFn(seed, width, height) == 1;
  }

  /// Validates synthesized TLS JA4 and HTTP/2 Akamai parity for [osFamilyPtr]
  /// (`windows`, `macos`, `linux`, or `android`) via `prism_tls_validate_ja4_profile`.
  bool validateTlsJa4Profile(Pointer<Utf8Char> osFamilyPtr) {
    if (osFamilyPtr == nullptr) return false;
    return _tlsValidateJa4ProfileFn(osFamilyPtr) == 1;
  }

  /// Safe Dart wrapper for `prism_tls_validate_ja4_profile` with `try`/`finally`
  /// native memory freeing.
  bool validateTlsJa4ProfileName(String osFamily) {
    if (!_isValidNonEmptyCString(osFamily)) return false;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCString<bool>(osFamily, validateTlsJa4Profile);
  }

  /// Verifies deterministic WebAudio farbling and distinct-seed divergence
  /// via `prism_audio_verify_determinism(seed, sampleRate)`.
  bool verifyAudioDeterminism(int seed, int sampleRate) {
    if (sampleRate <= 0) return false;
    return _audioVerifyDeterminismFn(seed, sampleRate) == 1;
  }

  /// Verifies whether [fontNamePtr] is permitted by the OS font allowlist for
  /// [osFamilyPtr] (`windows`, `macos`, `linux`, or `android`) via
  /// `prism_fonts_verify_os_allowlist(osFamily, fontName)`.
  bool verifyFontsOsAllowlist(
    Pointer<Utf8Char> osFamilyPtr,
    Pointer<Utf8Char> fontNamePtr,
  ) {
    if (osFamilyPtr == nullptr || fontNamePtr == nullptr) return false;
    return _fontsVerifyOsAllowlistFn(osFamilyPtr, fontNamePtr) == 1;
  }

  /// Safe Dart wrapper for `prism_fonts_verify_os_allowlist` with `try`/`finally`
  /// native memory freeing.
  bool verifyFontsOsAllowlistNames({
    required String osFamily,
    required String fontName,
  }) {
    if (!_isValidNonEmptyCString(osFamily) || !_isValidNonEmptyCString(fontName)) {
      return false;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCStrings<bool>(
      <String>[osFamily, fontName],
      (List<Pointer<Utf8Char>> ptrs) => verifyFontsOsAllowlist(ptrs[0], ptrs[1]),
    );
  }

  /// Verifies deterministic DOM client-rect subpixel farbling and distinct-seed
  /// divergence via `prism_rects_verify_determinism(seed, width, height)`.
  bool verifyRectsDeterminism(int seed, double width, double height) {
    if (!width.isFinite || !height.isFinite || width <= 0.0 || height <= 0.0) {
      return false;
    }
    return _rectsVerifyDeterminismFn(seed, width, height) == 1;
  }

  /// Verifies WebRTC ICE/SDP leak-protection policy enforcement for
  /// [policyNamePtr] via `prism_webrtc_check_policy(policyName)`.
  bool checkWebRtcPolicy(Pointer<Utf8Char> policyNamePtr) {
    if (policyNamePtr == nullptr) return false;
    return _webRtcCheckPolicyFn(policyNamePtr) == 1;
  }

  /// Safe Dart wrapper for `prism_webrtc_check_policy` with `try`/`finally`
  /// native memory freeing.
  bool checkWebRtcPolicyName(String policyName) {
    if (!_isValidNonEmptyCString(policyName)) return false;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCString<bool>(policyName, checkWebRtcPolicy);
  }

  /// Validates whether [ianaIdPtr] is a supported canonical IANA timezone
  /// identifier with ICU/JS offset parity via `prism_timezone_validate_iana`.
  bool validateTimezoneIana(Pointer<Utf8Char> ianaIdPtr) {
    if (ianaIdPtr == nullptr) return false;
    return _timezoneValidateIanaFn(ianaIdPtr) == 1;
  }

  /// Safe Dart wrapper for `prism_timezone_validate_iana` with `try`/`finally`
  /// native memory freeing.
  bool validateTimezoneIanaName(String tzName) {
    if (!_isValidNonEmptyCString(tzName)) return false;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCString<bool>(tzName, validateTimezoneIana);
  }

  /// Validates display screen geometry coherence for ([width], [height],
  /// [devicePixelRatio]) via `prism_screen_validate_geometry`.
  bool validateScreenGeometry(
    int width,
    int height,
    double devicePixelRatio,
  ) {
    if (width <= 0 ||
        height <= 0 ||
        !devicePixelRatio.isFinite ||
        devicePixelRatio <= 0.0) {
      return false;
    }
    return _screenValidateGeometryFn(width, height, devicePixelRatio) == 1;
  }

  /// Validates WebGL OS-family and renderer pair coherence for
  /// ([osFamilyPtr], [rendererPtr]) via `prism_webgl_validate_pair(os_family, renderer)`.
  bool validateWebGlPair(
    Pointer<Utf8Char> osFamilyPtr,
    Pointer<Utf8Char> rendererPtr,
  ) {
    if (osFamilyPtr == nullptr || rendererPtr == nullptr) return false;
    return _webGlValidatePairFn(osFamilyPtr, rendererPtr) == 1;
  }

  /// Safe Dart wrapper for `prism_webgl_validate_pair` with `try`/`finally`
  /// native memory freeing.
  bool validateWebGlPairNames({
    required String osFamily,
    required String renderer,
  }) {
    if (!_isValidNonEmptyCString(osFamily) || !_isValidNonEmptyCString(renderer)) {
      return false;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCStrings<bool>(
      <String>[osFamily, renderer],
      (List<Pointer<Utf8Char>> ptrs) => validateWebGlPair(ptrs[0], ptrs[1]),
    );
  }

  /// Validates User-Agent coherence against [osFamilyPtr] for [userAgentPtr]
  /// via `prism_ua_validate_coherence(os_family, user_agent)`.
  bool validateUaCoherence(
    Pointer<Utf8Char> osFamilyPtr,
    Pointer<Utf8Char> userAgentPtr,
  ) {
    if (osFamilyPtr == nullptr || userAgentPtr == nullptr) return false;
    return _uaValidateCoherenceFn(osFamilyPtr, userAgentPtr) == 1;
  }

  /// Safe Dart wrapper for `prism_ua_validate_coherence` with `try`/`finally`
  /// native memory freeing.
  bool validateUaCoherenceStrings({
    required String osFamily,
    required String userAgent,
  }) {
    if (!_isValidNonEmptyCString(osFamily) || !_isValidNonEmptyCString(userAgent)) {
      return false;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCStrings<bool>(
      <String>[osFamily, userAgent],
      (List<Pointer<Utf8Char>> ptrs) => validateUaCoherence(ptrs[0], ptrs[1]),
    );
  }

  /// Validates whether ([deviceMemoryGb], [quotaBytes]) falls within an
  /// allowable storage quota tier via
  /// `prism_storage_validate_quota_tier(device_memory_gb, quota_bytes)`.
  bool validateStorageQuotaTier(int deviceMemoryGb, int quotaBytes) {
    if (deviceMemoryGb <= 0 || quotaBytes < 0) return false;
    return _storageValidateQuotaTierFn(deviceMemoryGb, quotaBytes) == 1;
  }

  /// Clamps [rawMs] to 100-microsecond (0.1 ms) precision into [outClampedMs]
  /// via `prism_timing_clamp_microseconds(raw_ms, out_clamped_ms)`.
  bool clampTimingMicroseconds(double rawMs, Pointer<Double> outClampedMs) {
    if (outClampedMs == nullptr || !rawMs.isFinite || rawMs < 0.0) return false;
    return _timingClampMicrosecondsFn(rawMs, outClampedMs) == 1;
  }

  /// Safe Dart wrapper for `prism_timing_clamp_microseconds` that allocates
  /// the native `double` out-parameter and guarantees cleanup in a
  /// `try`/`finally` block. Returns `null` on invalid arguments or error.
  double? clampTimingMicrosecondsValue(double rawMs) {
    if (!rawMs.isFinite || rawMs < 0.0) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    return allocator.withNativeBuffer<double?>(sizeOf<Double>(), (Pointer<Uint8> buf) {
      final Pointer<Double> outPtr = buf.cast<Double>()..value = 0.0;
      if (!clampTimingMicroseconds(rawMs, outPtr)) {
        return null;
      }
      final double clamped = outPtr.value;
      return clamped.isFinite ? clamped : null;
    });
  }

  /// Validates WebGPU shader subgroup size and F32 determinism tier coherence
  /// for ([gpuVendorPtr], [subgroupSize]) via
  /// `prism_webgpu_validate_shader_tier(gpu_vendor, subgroup_size)`.
  bool validateWebGpuShaderTier(
    Pointer<Utf8Char> gpuVendorPtr,
    int subgroupSize,
  ) {
    if (gpuVendorPtr == nullptr || subgroupSize <= 0) return false;
    return _webGpuValidateShaderTierFn(gpuVendorPtr, subgroupSize) == 1;
  }

  /// Safe Dart wrapper for `prism_webgpu_validate_shader_tier` with
  /// `try`/`finally` native memory freeing.
  bool validateWebGpuShaderTierName({
    required String gpuVendor,
    required int subgroupSize,
  }) {
    if (!_isValidNonEmptyCString(gpuVendor) || subgroupSize <= 0) return false;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCString<bool>(
      gpuVendor,
      (Pointer<Utf8Char> vendorPtr) =>
          validateWebGpuShaderTier(vendorPtr, subgroupSize),
    );
  }

  /// Validates Intl locale and IANA timezone coherence for
  /// ([localeTagPtr], [timezoneIanaPtr]) via
  /// `prism_intl_validate_locale_coherence(locale_tag, timezone_iana)`.
  bool validateIntlLocaleCoherence(
    Pointer<Utf8Char> localeTagPtr,
    Pointer<Utf8Char> timezoneIanaPtr,
  ) {
    if (localeTagPtr == nullptr || timezoneIanaPtr == nullptr) return false;
    return _intlValidateLocaleCoherenceFn(localeTagPtr, timezoneIanaPtr) == 1;
  }

  /// Safe Dart wrapper for `prism_intl_validate_locale_coherence` with
  /// `try`/`finally` native memory freeing.
  bool validateIntlLocaleCoherenceStrings({
    required String localeTag,
    required String timezoneIana,
  }) {
    if (!_isValidNonEmptyCString(localeTag) ||
        !_isValidNonEmptyCString(timezoneIana)) {
      return false;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCStrings<bool>(
      <String>[localeTag, timezoneIana],
      (List<Pointer<Utf8Char>> ptrs) =>
          validateIntlLocaleCoherence(ptrs[0], ptrs[1]),
    );
  }

  /// Quantizes ([rawWidth], [rawHeight]) onto the 200x100 letterboxing grid
  /// into ([outWidth], [outHeight]) via
  /// `prism_screen_quantize_letterbox(raw_width, raw_height, out_width, out_height)`.
  bool quantizeScreenLetterbox(
    int rawWidth,
    int rawHeight,
    Pointer<Int32> outWidth,
    Pointer<Int32> outHeight,
  ) {
    if (outWidth == nullptr ||
        outHeight == nullptr ||
        rawWidth <= 0 ||
        rawHeight <= 0) {
      return false;
    }
    return _screenQuantizeLetterboxFn(
          rawWidth,
          rawHeight,
          outWidth,
          outHeight,
        ) ==
        1;
  }

  /// Safe Dart wrapper for `prism_screen_quantize_letterbox` that allocates
  /// native zero-initialized `int32_t` out-parameters via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  ({int width, int height})? quantizeScreenLetterboxDimensions(
    int rawWidth,
    int rawHeight,
  ) {
    if (rawWidth <= 0 || rawHeight <= 0) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> widthBuf = allocator.allocateBytes(sizeOf<Int32>());
    Pointer<Uint8> heightBuf = nullptr;
    try {
      heightBuf = allocator.allocateBytes(sizeOf<Int32>());
      final Pointer<Int32> outWidthPtr = widthBuf.cast<Int32>()..value = 0;
      final Pointer<Int32> outHeightPtr = heightBuf.cast<Int32>()..value = 0;
      if (!quantizeScreenLetterbox(
        rawWidth,
        rawHeight,
        outWidthPtr,
        outHeightPtr,
      )) {
        return null;
      }
      return (width: outWidthPtr.value, height: outHeightPtr.value);
    } finally {
      allocator.freeBytes(heightBuf);
      allocator.freeBytes(widthBuf);
    }
  }

  /// Validates WebRTC SCTP data-channel profile coherence for
  /// ([maxMessageSize], [maxChannels]) via
  /// `prism_webrtc_validate_sctp_profile(max_message_size, max_channels)`.
  bool validateWebRtcSctpProfile(int maxMessageSize, int maxChannels) {
    if (maxMessageSize <= 0 || maxChannels <= 0) return false;
    return _webRtcValidateSctpProfileFn(maxMessageSize, maxChannels) == 1;
  }

  /// Verifies TLS 1.3 session-ticket partition isolation between
  /// ([profileAPtr], [topSiteAPtr]) and ([profileBPtr], [topSiteBPtr]) via
  /// `prism_tls_verify_ticket_partition(profile_a, top_site_a, profile_b, top_site_b)`.
  bool verifyTlsTicketPartition(
    Pointer<Utf8Char> profileAPtr,
    Pointer<Utf8Char> topSiteAPtr,
    Pointer<Utf8Char> profileBPtr,
    Pointer<Utf8Char> topSiteBPtr,
  ) {
    if (profileAPtr == nullptr ||
        topSiteAPtr == nullptr ||
        profileBPtr == nullptr ||
        topSiteBPtr == nullptr) {
      return false;
    }
    return _tlsVerifyTicketPartitionFn(
          profileAPtr,
          topSiteAPtr,
          profileBPtr,
          topSiteBPtr,
        ) ==
        1;
  }

  /// Safe Dart wrapper for `prism_tls_verify_ticket_partition` with
  /// `try`/`finally` native UTF-8 memory freeing across all four C strings.
  bool verifyTlsTicketPartitionStrings({
    required String profileA,
    required String topSiteA,
    required String profileB,
    required String topSiteB,
  }) {
    if (!_isValidNonEmptyCString(profileA) ||
        !_isValidNonEmptyCString(topSiteA) ||
        !_isValidNonEmptyCString(profileB) ||
        !_isValidNonEmptyCString(topSiteB)) {
      return false;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCStrings<bool>(
      <String>[profileA, topSiteA, profileB, topSiteB],
      (List<Pointer<Utf8Char>> ptrs) =>
          verifyTlsTicketPartition(ptrs[0], ptrs[1], ptrs[2], ptrs[3]),
    );
  }

  /// Clamps [rawMtu] to QUIC/WebTransport MTU bounds (1200..1452 bytes) into
  /// [outClampedMtu] via `prism_webtransport_clamp_mtu(raw_mtu, out_clamped_mtu)`.
  bool clampWebTransportMtu(int rawMtu, Pointer<Int32> outClampedMtu) {
    if (outClampedMtu == nullptr || rawMtu <= 0) return false;
    return _webTransportClampMtuFn(rawMtu, outClampedMtu) == 1;
  }

  /// Safe Dart wrapper for `prism_webtransport_clamp_mtu` that allocates a
  /// native zero-initialized `int32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampWebTransportMtuValue(int rawMtu) {
    if (rawMtu <= 0) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> mtuBuf = allocator.allocateBytes(sizeOf<Int32>());
    try {
      final Pointer<Int32> outClampedMtuPtr = mtuBuf.cast<Int32>()..value = 0;
      if (!clampWebTransportMtu(rawMtu, outClampedMtuPtr)) {
        return null;
      }
      return outClampedMtuPtr.value;
    } finally {
      allocator.freeBytes(mtuBuf);
    }
  }

  /// Verifies BroadcastChannel first-party-isolation (FPI) scope isolation
  /// between ([profileAPtr], [topSiteAPtr]) and ([profileBPtr], [topSiteBPtr])
  /// via `prism_storage_verify_broadcast_scope(profile_a, top_site_a, profile_b, top_site_b)`.
  bool verifyStorageBroadcastScope(
    Pointer<Utf8Char> profileAPtr,
    Pointer<Utf8Char> topSiteAPtr,
    Pointer<Utf8Char> profileBPtr,
    Pointer<Utf8Char> topSiteBPtr,
  ) {
    if (profileAPtr == nullptr ||
        topSiteAPtr == nullptr ||
        profileBPtr == nullptr ||
        topSiteBPtr == nullptr) {
      return false;
    }
    return _storageVerifyBroadcastScopeFn(
          profileAPtr,
          topSiteAPtr,
          profileBPtr,
          topSiteBPtr,
        ) ==
        1;
  }

  /// Safe Dart wrapper for `prism_storage_verify_broadcast_scope` with
  /// `try`/`finally` native UTF-8 memory freeing across all four C strings.
  bool verifyStorageBroadcastScopeStrings({
    required String profileA,
    required String topSiteA,
    required String profileB,
    required String topSiteB,
  }) {
    if (!_isValidNonEmptyCString(profileA) ||
        !_isValidNonEmptyCString(topSiteA) ||
        !_isValidNonEmptyCString(profileB) ||
        !_isValidNonEmptyCString(topSiteB)) {
      return false;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCStrings<bool>(
      <String>[profileA, topSiteA, profileB, topSiteB],
      (List<Pointer<Utf8Char>> ptrs) =>
          verifyStorageBroadcastScope(ptrs[0], ptrs[1], ptrs[2], ptrs[3]),
    );
  }

  /// Validates Canvas 2D/WebGL color-space coherence for
  /// ([osFamilyPtr], [colorSpacePtr]) via
  /// `prism_canvas_validate_color_space(os_family, color_space)`.
  bool validateCanvasColorSpace(
    Pointer<Utf8Char> osFamilyPtr,
    Pointer<Utf8Char> colorSpacePtr,
  ) {
    if (osFamilyPtr == nullptr || colorSpacePtr == nullptr) return false;
    return _canvasValidateColorSpaceFn(osFamilyPtr, colorSpacePtr) == 1;
  }

  /// Safe Dart wrapper for `prism_canvas_validate_color_space` with
  /// `try`/`finally` native UTF-8 memory freeing.
  bool validateCanvasColorSpaceStrings({
    required String osFamily,
    required String colorSpace,
  }) {
    if (!_isValidNonEmptyCString(osFamily) ||
        !_isValidNonEmptyCString(colorSpace)) {
      return false;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCStrings<bool>(
      <String>[osFamily, colorSpace],
      (List<Pointer<Utf8Char>> ptrs) =>
          validateCanvasColorSpace(ptrs[0], ptrs[1]),
    );
  }

  /// Coarsens raw Pointer Lock mouse movement deltas ([rawDx], [rawDy])
  /// into ([outDx], [outDy]) via
  /// `prism_pointer_lock_coarsen_delta(raw_dx, raw_dy, out_dx, out_dy)`.
  bool coarsenPointerLockDelta(
    double rawDx,
    double rawDy,
    Pointer<Double> outDx,
    Pointer<Double> outDy,
  ) {
    if (outDx == nullptr ||
        outDy == nullptr ||
        !rawDx.isFinite ||
        !rawDy.isFinite) {
      return false;
    }
    return _pointerLockCoarsenDeltaFn(rawDx, rawDy, outDx, outDy) == 1;
  }

  /// Safe Dart wrapper for `prism_pointer_lock_coarsen_delta` that allocates
  /// native zero-initialized `double` out-parameters via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  ({double dx, double dy})? coarsenPointerLockDeltaValues(
    double rawDx,
    double rawDy,
  ) {
    if (!rawDx.isFinite || !rawDy.isFinite) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> dxBuf = allocator.allocateBytes(sizeOf<Double>());
    Pointer<Uint8> dyBuf = nullptr;
    try {
      dyBuf = allocator.allocateBytes(sizeOf<Double>());
      final Pointer<Double> outDxPtr = dxBuf.cast<Double>()..value = 0.0;
      final Pointer<Double> outDyPtr = dyBuf.cast<Double>()..value = 0.0;
      if (!coarsenPointerLockDelta(rawDx, rawDy, outDxPtr, outDyPtr)) {
        return null;
      }
      final double coarsenedDx = outDxPtr.value;
      final double coarsenedDy = outDyPtr.value;
      if (!coarsenedDx.isFinite || !coarsenedDy.isFinite) {
        return null;
      }
      return (dx: coarsenedDx, dy: coarsenedDy);
    } finally {
      allocator.freeBytes(dyBuf);
      allocator.freeBytes(dxBuf);
    }
  }

  /// Validates TLS ALPN protocol negotiation list ordering (`h3`, `h2`,
  /// `http/1.1` in strictly descending order) for [alpnCsvPtr] via
  /// `prism_tls_validate_alpn_order(alpn_csv)`.
  bool validateTlsAlpnOrder(Pointer<Utf8Char> alpnCsvPtr) {
    if (alpnCsvPtr == nullptr) return false;
    return _tlsValidateAlpnOrderFn(alpnCsvPtr) == 1;
  }

  /// Safe Dart wrapper for `prism_tls_validate_alpn_order` with
  /// `try`/`finally` native UTF-8 memory freeing.
  bool validateTlsAlpnOrderCsv(String alpnCsv) {
    if (!_isValidNonEmptyCString(alpnCsv)) return false;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCString<bool>(alpnCsv, validateTlsAlpnOrder);
  }

  /// Clamps requested WebAssembly linear memory page count ([requestedPages])
  /// against the device memory tier ([deviceMemoryGb]) into [outClampedPages]
  /// via `prism_wasm_clamp_max_memory_pages(requested_pages, device_memory_gb, out_clamped_pages)`.
  bool clampWasmMaxMemoryPages(
    int requestedPages,
    int deviceMemoryGb,
    Pointer<Int32> outClampedPages,
  ) {
    if (outClampedPages == nullptr ||
        requestedPages <= 0 ||
        deviceMemoryGb <= 0) {
      return false;
    }
    return _wasmClampMaxMemoryPagesFn(
          requestedPages,
          deviceMemoryGb,
          outClampedPages,
        ) ==
        prismOk;
  }

  /// Safe Dart wrapper for `prism_wasm_clamp_max_memory_pages` that allocates a
  /// native zero-initialized `int32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampWasmMaxMemoryPagesValue(
    int requestedPages,
    int deviceMemoryGb,
  ) {
    if (requestedPages <= 0 || deviceMemoryGb <= 0) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> pagesBuf = allocator.allocateBytes(sizeOf<Int32>());
    try {
      final Pointer<Int32> outClampedPagesPtr = pagesBuf.cast<Int32>()..value = 0;
      if (!clampWasmMaxMemoryPages(
        requestedPages,
        deviceMemoryGb,
        outClampedPagesPtr,
      )) {
        return null;
      }
      return outClampedPagesPtr.value;
    } finally {
      allocator.freeBytes(pagesBuf);
    }
  }

  /// Verifies whether [fontFamilyPtr] is visible in the bundled OS font set for
  /// [osFamilyPtr] via
  /// `prism_fonts_verify_bundled_visibility(os_family, font_family)`.
  bool verifyFontsBundledVisibility(
    Pointer<Utf8Char> osFamilyPtr,
    Pointer<Utf8Char> fontFamilyPtr,
  ) {
    if (osFamilyPtr == nullptr || fontFamilyPtr == nullptr) return false;
    return _fontsVerifyBundledVisibilityFn(osFamilyPtr, fontFamilyPtr) == 1;
  }

  /// Safe Dart wrapper for `prism_fonts_verify_bundled_visibility` with
  /// `try`/`finally` native UTF-8 memory freeing.
  bool verifyFontsBundledVisibilityNames({
    required String osFamily,
    required String fontFamily,
  }) {
    if (!_isValidNonEmptyCString(osFamily) ||
        !_isValidNonEmptyCString(fontFamily)) {
      return false;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCStrings<bool>(
      <String>[osFamily, fontFamily],
      (List<Pointer<Utf8Char>> ptrs) =>
          verifyFontsBundledVisibility(ptrs[0], ptrs[1]),
    );
  }

  /// Coarsens a raw IntersectionObserver timestamp ([rawMs]) into [outMs]
  /// via `prism_timing_coarsen_intersection_ms(raw_ms, out_ms)`.
  bool coarsenTimingIntersectionMs(double rawMs, Pointer<Double> outMs) {
    if (outMs == nullptr || !rawMs.isFinite || rawMs < 0.0) {
      return false;
    }
    return _timingCoarsenIntersectionMsFn(rawMs, outMs) == prismOk;
  }

  /// Safe Dart wrapper for `prism_timing_coarsen_intersection_ms` that allocates
  /// a native zero-initialized `double` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  double? coarsenTimingIntersectionMsValue(double rawMs) {
    if (!rawMs.isFinite || rawMs < 0.0) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> outBuf = allocator.allocateBytes(sizeOf<Double>());
    try {
      final Pointer<Double> outMsPtr = outBuf.cast<Double>()..value = 0.0;
      if (!coarsenTimingIntersectionMs(rawMs, outMsPtr)) {
        return null;
      }
      final double coarsened = outMsPtr.value;
      return coarsened.isFinite ? coarsened : null;
    } finally {
      allocator.freeBytes(outBuf);
    }
  }

  /// Validates HTTP/2 SETTINGS frame parameter ID ordering (strictly ascending
  /// RFC 9113 IDs `1..6`) for [settingsCsvPtr] via
  /// `prism_http2_validate_settings_order(settings_csv)`.
  bool validateHttp2SettingsOrder(Pointer<Utf8Char> settingsCsvPtr) {
    if (settingsCsvPtr == nullptr) return false;
    return _http2ValidateSettingsOrderFn(settingsCsvPtr) == 1;
  }

  /// Safe Dart wrapper for `prism_http2_validate_settings_order` with
  /// `try`/`finally` native UTF-8 memory freeing.
  bool validateHttp2SettingsOrderCsv(String settingsCsv) {
    if (!_isValidNonEmptyCString(settingsCsv)) return false;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCString<bool>(
      settingsCsv,
      validateHttp2SettingsOrder,
    );
  }

  /// Quantizes a raw ResizeObserver box dimension ([rawPx]) into [outPx]
  /// via `prism_screen_quantize_resize_box(raw_px, out_px)`.
  bool quantizeScreenResizeBox(double rawPx, Pointer<Double> outPx) {
    if (outPx == nullptr || !rawPx.isFinite || rawPx < 0.0) {
      return false;
    }
    return _screenQuantizeResizeBoxFn(rawPx, outPx) == prismOk;
  }

  /// Safe Dart wrapper for `prism_screen_quantize_resize_box` that allocates
  /// a native zero-initialized `double` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  double? quantizeScreenResizeBoxValue(double rawPx) {
    if (!rawPx.isFinite || rawPx < 0.0) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> outBuf = allocator.allocateBytes(sizeOf<Double>());
    try {
      final Pointer<Double> outPxPtr = outBuf.cast<Double>()..value = 0.0;
      if (!quantizeScreenResizeBox(rawPx, outPxPtr)) {
        return null;
      }
      final double quantized = outPxPtr.value;
      return quantized.isFinite ? quantized : null;
    } finally {
      allocator.freeBytes(outBuf);
    }
  }

  /// Validates TLS 1.3 ClientHello key_share named group ordering
  /// (`x25519mlkem768,x25519`, `x25519,secp256r1`, `x25519,secp256r1,secp384r1`,
  /// or `x25519`) for [groupsCsvPtr] via
  /// `prism_tls_validate_key_share_groups(groups_csv)`.
  bool validateTlsKeyShareGroups(Pointer<Utf8Char> groupsCsvPtr) {
    if (groupsCsvPtr == nullptr) return false;
    return _tlsValidateKeyShareGroupsFn(groupsCsvPtr) == 1;
  }

  /// Safe Dart wrapper for `prism_tls_validate_key_share_groups` with
  /// `try`/`finally` native UTF-8 memory freeing.
  bool validateTlsKeyShareGroupsCsv(String groupsCsv) {
    if (!_isValidNonEmptyCString(groupsCsv)) return false;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCString<bool>(
      groupsCsv,
      validateTlsKeyShareGroups,
    );
  }

  /// Clamps a raw Event Timing duration ([rawMs]) into [outMs]
  /// via `prism_timing_clamp_event_duration_ms(raw_ms, out_ms)`.
  bool clampTimingEventDurationMs(double rawMs, Pointer<Double> outMs) {
    if (outMs == nullptr || !rawMs.isFinite || rawMs < 0.0) {
      return false;
    }
    return _timingClampEventDurationMsFn(rawMs, outMs) == prismOk;
  }

  /// Safe Dart wrapper for `prism_timing_clamp_event_duration_ms` that allocates
  /// a native zero-initialized `double` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  double? clampTimingEventDurationMsValue(double rawMs) {
    if (!rawMs.isFinite || rawMs < 0.0) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> outBuf = allocator.allocateBytes(sizeOf<Double>());
    try {
      final Pointer<Double> outMsPtr = outBuf.cast<Double>()..value = 0.0;
      if (!clampTimingEventDurationMs(rawMs, outMsPtr)) {
        return null;
      }
      final double clamped = outMsPtr.value;
      return clamped.isFinite ? clamped : null;
    } finally {
      allocator.freeBytes(outBuf);
    }
  }

  /// Validates TLS 1.3 ClientHello `signature_algorithms` ordering
  /// (strictly ascending canonical order) for [sigalgsCsvPtr] via
  /// `prism_tls_validate_sigalgs_order(sigalgs_csv)`.
  bool validateTlsSigalgsOrder(Pointer<Utf8Char> sigalgsCsvPtr) {
    if (sigalgsCsvPtr == nullptr) return false;
    return _tlsValidateSigalgsOrderFn(sigalgsCsvPtr) == 1;
  }

  /// Safe Dart wrapper for `prism_tls_validate_sigalgs_order` with
  /// `try`/`finally` native UTF-8 memory freeing.
  bool validateTlsSigalgsOrderCsv(String sigalgsCsv) {
    if (!_isValidNonEmptyCString(sigalgsCsv)) return false;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCString<bool>(
      sigalgsCsv,
      validateTlsSigalgsOrder,
    );
  }

  /// Coarsens a raw Long Animation Frame (LoAF) duration ([rawMs]) into [outMs]
  /// via `prism_timing_coarsen_loaf_ms(raw_ms, out_ms)`.
  bool coarsenTimingLoafMs(double rawMs, Pointer<Double> outMs) {
    if (outMs == nullptr || !rawMs.isFinite || rawMs < 0.0) {
      return false;
    }
    return _timingCoarsenLoafMsFn(rawMs, outMs) == prismOk;
  }

  /// Safe Dart wrapper for `prism_timing_coarsen_loaf_ms` that allocates
  /// a native zero-initialized `double` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  double? coarsenTimingLoafMsValue(double rawMs) {
    if (!rawMs.isFinite || rawMs < 0.0) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> outBuf = allocator.allocateBytes(sizeOf<Double>());
    try {
      final Pointer<Double> outMsPtr = outBuf.cast<Double>()..value = 0.0;
      if (!coarsenTimingLoafMs(rawMs, outMsPtr)) {
        return null;
      }
      final double coarsened = outMsPtr.value;
      return coarsened.isFinite ? coarsened : null;
    } finally {
      allocator.freeBytes(outBuf);
    }
  }

  /// Clamps a raw QUIC DATAGRAM frame size ([rawBytes]) to the maximum
  /// safe payload bound (1200 bytes) into [outClampedBytes] via
  /// `prism_quic_clamp_datagram_frame_size(raw_bytes, out_clamped_bytes)`.
  bool clampQuicDatagramFrameSize(
    int rawBytes,
    Pointer<Int32> outClampedBytes,
  ) {
    if (outClampedBytes == nullptr || rawBytes < 0) {
      return false;
    }
    return _quicClampDatagramFrameSizeFn(rawBytes, outClampedBytes) == prismOk;
  }

  /// Safe Dart wrapper for `prism_quic_clamp_datagram_frame_size` that allocates
  /// a native zero-initialized `int32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampQuicDatagramFrameSizeValue(int rawBytes) {
    if (rawBytes < 0) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> bytesBuf = allocator.allocateBytes(sizeOf<Int32>());
    try {
      final Pointer<Int32> outClampedBytesPtr = bytesBuf.cast<Int32>()..value = 0;
      if (!clampQuicDatagramFrameSize(rawBytes, outClampedBytesPtr)) {
        return null;
      }
      return outClampedBytesPtr.value;
    } finally {
      allocator.freeBytes(bytesBuf);
    }
  }

  /// Quantizes a raw SVG path length in pixels ([rawPx]) to the deterministic
  /// 0.05 px grid into [outPx] via
  /// `prism_svg_quantize_path_length_px(raw_px, out_px)`.
  bool quantizeSvgPathLengthPx(double rawPx, Pointer<Double> outPx) {
    if (outPx == nullptr || !rawPx.isFinite || rawPx < 0.0) {
      return false;
    }
    return _svgQuantizePathLengthPxFn(rawPx, outPx) == prismOk;
  }

  /// Safe Dart wrapper for `prism_svg_quantize_path_length_px` that allocates
  /// a native zero-initialized `double` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  double? quantizeSvgPathLengthPxValue(double rawPx) {
    if (!rawPx.isFinite || rawPx < 0.0) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> outBuf = allocator.allocateBytes(sizeOf<Double>());
    try {
      final Pointer<Double> outPxPtr = outBuf.cast<Double>()..value = 0.0;
      if (!quantizeSvgPathLengthPx(rawPx, outPxPtr)) {
        return null;
      }
      final double quantized = outPxPtr.value;
      return quantized.isFinite ? quantized : null;
    } finally {
      allocator.freeBytes(outBuf);
    }
  }

  /// Clamps a raw TLS 1.3 RFC 8449 `record_size_limit` extension value
  /// ([rawBytes], unsigned 32-bit) to `[64, 16385]` bytes into [outBytes] via
  /// `prism_tls_clamp_record_size_limit(raw_bytes, out_bytes)`.
  bool clampTlsRecordSizeLimit(int rawBytes, Pointer<Uint32> outBytes) {
    if (outBytes == nullptr || rawBytes < 0 || rawBytes > 0xFFFFFFFF) {
      return false;
    }
    return _tlsClampRecordSizeLimitFn(rawBytes, outBytes) == prismOk;
  }

  /// Safe Dart wrapper for `prism_tls_clamp_record_size_limit` that allocates
  /// a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampTlsRecordSizeLimitValue(int rawBytes) {
    if (rawBytes < 0 || rawBytes > 0xFFFFFFFF) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> bytesBuf = allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outBytesPtr = bytesBuf.cast<Uint32>()..value = 0;
      if (!clampTlsRecordSizeLimit(rawBytes, outBytesPtr)) {
        return null;
      }
      return outBytesPtr.value;
    } finally {
      allocator.freeBytes(bytesBuf);
    }
  }

  /// Coarsens a raw WebRTC ICE candidate-pair RTT ([rawMs]) into [outMs]
  /// (5.0 ms buckets) via
  /// `prism_webrtc_coarsen_ice_rtt_ms(raw_ms, out_ms)`.
  bool coarsenWebRtcIceRttMs(double rawMs, Pointer<Double> outMs) {
    if (outMs == nullptr || !rawMs.isFinite || rawMs < 0.0) {
      return false;
    }
    return _webRtcCoarsenIceRttMsFn(rawMs, outMs) == prismOk;
  }

  /// Safe Dart wrapper for `prism_webrtc_coarsen_ice_rtt_ms` that allocates
  /// a native zero-initialized `double` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  double? coarsenWebRtcIceRttMsValue(double rawMs) {
    if (!rawMs.isFinite || rawMs < 0.0) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> outBuf = allocator.allocateBytes(sizeOf<Double>());
    try {
      final Pointer<Double> outMsPtr = outBuf.cast<Double>()..value = 0.0;
      if (!coarsenWebRtcIceRttMs(rawMs, outMsPtr)) {
        return null;
      }
      final double coarsened = outMsPtr.value;
      return coarsened.isFinite ? coarsened : null;
    } finally {
      allocator.freeBytes(outBuf);
    }
  }

  /// Validates a TLS 1.3 RFC 8879 `compress_certificate` algorithm CSV list
  /// (non-empty unique tokens from `brotli`, `zlib`, `zstd`) for [algsCsvPtr]
  /// via `prism_tls_validate_cert_compression_algs(algs_csv)`.
  bool validateTlsCertCompressionAlgs(Pointer<Utf8Char> algsCsvPtr) {
    if (algsCsvPtr == nullptr) return false;
    return _tlsValidateCertCompressionAlgsFn(algsCsvPtr) == 1;
  }

  /// Safe Dart wrapper for `prism_tls_validate_cert_compression_algs` with
  /// `try`/`finally` native UTF-8 memory freeing.
  bool validateTlsCertCompressionAlgsCsv(String algsCsv) {
    if (!_isValidNonEmptyCString(algsCsv)) return false;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCString<bool>(
      algsCsv,
      validateTlsCertCompressionAlgs,
    );
  }

  /// Clamps a raw WebAudio FFT bin decibel value ([rawDb]) into [outDb] via
  /// `prism_webaudio_clamp_fft_bin_db(raw_db, out_db)`.
  bool clampWebAudioFftBinDb(double rawDb, Pointer<Float> outDb) {
    if (outDb == nullptr || !rawDb.isFinite) {
      return false;
    }
    return _webAudioClampFftBinDbFn(rawDb, outDb) == prismOk;
  }

  /// Safe Dart wrapper for `prism_webaudio_clamp_fft_bin_db` that allocates
  /// a native zero-initialized `float` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  double? clampWebAudioFftBinDbValue(double rawDb) {
    if (!rawDb.isFinite) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> outBuf = allocator.allocateBytes(sizeOf<Float>());
    try {
      final Pointer<Float> outDbPtr = outBuf.cast<Float>()..value = 0.0;
      if (!clampWebAudioFftBinDb(rawDb, outDbPtr)) {
        return null;
      }
      final double clamped = outDbPtr.value;
      return clamped.isFinite ? clamped : null;
    } finally {
      allocator.freeBytes(outBuf);
    }
  }

  /// Validates QUIC transport parameter ordering for [paramsCsvPtr] via
  /// `prism_quic_validate_transport_params_order(params_csv)`.
  bool validateQuicTransportParamsOrder(Pointer<Utf8Char> paramsCsvPtr) {
    if (paramsCsvPtr == nullptr) return false;
    return _quicValidateTransportParamsOrderFn(paramsCsvPtr) == 1;
  }

  /// Safe Dart wrapper for `prism_quic_validate_transport_params_order` with
  /// `try`/`finally` native UTF-8 memory freeing.
  bool validateQuicTransportParamsOrderCsv(String paramsCsv) {
    if (!_isValidNonEmptyCString(paramsCsv)) return false;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return false;
    return allocator.withCString<bool>(
      paramsCsv,
      validateQuicTransportParamsOrder,
    );
  }

  /// Clamps a raw Canvas 2D TextMetrics pixel value ([rawPx]) into [outPx] via
  /// `prism_canvas_clamp_text_metrics_px(raw_px, out_px)`.
  bool clampCanvasTextMetricsPx(double rawPx, Pointer<Double> outPx) {
    if (outPx == nullptr || !rawPx.isFinite) {
      return false;
    }
    return _canvasClampTextMetricsPxFn(rawPx, outPx) == prismOk;
  }

  /// Safe Dart wrapper for `prism_canvas_clamp_text_metrics_px` that allocates
  /// a native zero-initialized `double` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  double? clampCanvasTextMetricsPxValue(double rawPx) {
    if (!rawPx.isFinite) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> outBuf = allocator.allocateBytes(sizeOf<Double>());
    try {
      final Pointer<Double> outPxPtr = outBuf.cast<Double>()..value = 0.0;
      if (!clampCanvasTextMetricsPx(rawPx, outPxPtr)) {
        return null;
      }
      final double clamped = outPxPtr.value;
      return clamped.isFinite ? clamped : null;
    } finally {
      allocator.freeBytes(outBuf);
    }
  }

  /// Validates and clamps an HTTP/3 QPACK dynamic table capacity ([rawCap],
  /// unsigned 32-bit) into [outCap] via
  /// `prism_http3_validate_qpack_table_cap(raw_cap, out_cap)`.
  bool validateHttp3QpackTableCap(int rawCap, Pointer<Uint32> outCap) {
    if (outCap == nullptr || rawCap < 0 || rawCap > 0xFFFFFFFF) {
      return false;
    }
    return _http3ValidateQpackTableCapFn(rawCap, outCap) == prismOk;
  }

  /// Safe Dart wrapper for `prism_http3_validate_qpack_table_cap` that
  /// allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? validateHttp3QpackTableCapValue(int rawCap) {
    if (rawCap < 0 || rawCap > 0xFFFFFFFF) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> capBuf = allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outCapPtr = capBuf.cast<Uint32>()..value = 0;
      if (!validateHttp3QpackTableCap(rawCap, outCapPtr)) {
        return null;
      }
      return outCapPtr.value;
    } finally {
      allocator.freeBytes(capBuf);
    }
  }

  /// Clamps a WebGL2 uniform vector limit ([rawLimit], unsigned 32-bit)
  /// against [tierMax] into [outLimit] via
  /// `prism_webgl2_clamp_uniform_vectors(raw_limit, tier_max, out_limit)`.
  bool clampWebGl2UniformVectors(
    int rawLimit,
    int tierMax,
    Pointer<Uint32> outLimit,
  ) {
    if (outLimit == nullptr ||
        rawLimit < 0 ||
        rawLimit > 0xFFFFFFFF ||
        tierMax <= 0 ||
        tierMax > 0xFFFFFFFF) {
      return false;
    }
    return _webGl2ClampUniformVectorsFn(rawLimit, tierMax, outLimit) == prismOk;
  }

  /// Safe Dart wrapper for `prism_webgl2_clamp_uniform_vectors` that
  /// allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampWebGl2UniformVectorsValue(int rawLimit, int tierMax) {
    if (rawLimit < 0 ||
        rawLimit > 0xFFFFFFFF ||
        tierMax <= 0 ||
        tierMax > 0xFFFFFFFF) {
      return null;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> limitBuf = allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outLimitPtr = limitBuf.cast<Uint32>()..value = 0;
      if (!clampWebGl2UniformVectors(rawLimit, tierMax, outLimitPtr)) {
        return null;
      }
      return outLimitPtr.value;
    } finally {
      allocator.freeBytes(limitBuf);
    }
  }

  /// Quantizes a raw storage quota in megabytes ([rawMb], unsigned 32-bit)
  /// into [outMb] via `prism_storage_quantize_quota_mb(raw_mb, out_mb)`.
  bool quantizeStorageQuotaMb(int rawMb, Pointer<Uint32> outMb) {
    if (outMb == nullptr || rawMb < 0 || rawMb > 0xFFFFFFFF) {
      return false;
    }
    return _storageQuantizeQuotaMbFn(rawMb, outMb) == prismOk;
  }

  /// Safe Dart wrapper for `prism_storage_quantize_quota_mb` that
  /// allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? quantizeStorageQuotaMbValue(int rawMb) {
    if (rawMb < 0 || rawMb > 0xFFFFFFFF) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> mbBuf = allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outMbPtr = mbBuf.cast<Uint32>()..value = 0;
      if (!quantizeStorageQuotaMb(rawMb, outMbPtr)) {
        return null;
      }
      return outMbPtr.value;
    } finally {
      allocator.freeBytes(mbBuf);
    }
  }

  /// Clamps WebGPU workgroup storage bytes ([rawBytes], unsigned 32-bit)
  /// against [tierMaxBytes] into [outBytes] via
  /// `prism_webgpu_clamp_workgroup_storage_bytes(raw_bytes, tier_max_bytes, out_bytes)`.
  bool clampWebGpuWorkgroupStorageBytes(
    int rawBytes,
    int tierMaxBytes,
    Pointer<Uint32> outBytes,
  ) {
    if (outBytes == nullptr ||
        rawBytes < 0 ||
        rawBytes > 0xFFFFFFFF ||
        tierMaxBytes < 0 ||
        tierMaxBytes > 0xFFFFFFFF) {
      return false;
    }
    return _webGpuClampWorkgroupStorageBytesFn(
          rawBytes,
          tierMaxBytes,
          outBytes,
        ) ==
        prismOk;
  }

  /// Safe Dart wrapper for `prism_webgpu_clamp_workgroup_storage_bytes` that
  /// allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampWebGpuWorkgroupStorageBytesValue(int rawBytes, int tierMaxBytes) {
    if (rawBytes < 0 ||
        rawBytes > 0xFFFFFFFF ||
        tierMaxBytes < 0 ||
        tierMaxBytes > 0xFFFFFFFF) {
      return null;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> bytesBuf = allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outBytesPtr = bytesBuf.cast<Uint32>()..value = 0;
      if (!clampWebGpuWorkgroupStorageBytes(
        rawBytes,
        tierMaxBytes,
        outBytesPtr,
      )) {
        return null;
      }
      return outBytesPtr.value;
    } finally {
      allocator.freeBytes(bytesBuf);
    }
  }

  /// Clamps a raw hardware concurrency core count ([rawCores], unsigned 32-bit)
  /// into [outCores] via `prism_ua_clamp_hardware_concurrency(raw_cores, out_cores)`.
  bool clampUaHardwareConcurrency(int rawCores, Pointer<Uint32> outCores) {
    if (outCores == nullptr || rawCores < 0 || rawCores > 0xFFFFFFFF) {
      return false;
    }
    return _uaClampHardwareConcurrencyFn(rawCores, outCores) == prismOk;
  }

  /// Safe Dart wrapper for `prism_ua_clamp_hardware_concurrency` that
  /// allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampUaHardwareConcurrencyValue(int rawCores) {
    if (rawCores < 0 || rawCores > 0xFFFFFFFF) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> coresBuf = allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outCoresPtr = coresBuf.cast<Uint32>()..value = 0;
      if (!clampUaHardwareConcurrency(rawCores, outCoresPtr)) {
        return null;
      }
      return outCoresPtr.value;
    } finally {
      allocator.freeBytes(coresBuf);
    }
  }

  /// Clamps a WebGPU storage buffer offset alignment ([rawAlignment], unsigned
  /// 32-bit) against [tierMinAlignment] into [outAlignment] via
  /// `prism_webgpu_clamp_storage_buffer_alignment(raw_alignment, tier_min_alignment, out_alignment)`.
  bool clampWebGpuStorageBufferAlignment(
    int rawAlignment,
    int tierMinAlignment,
    Pointer<Uint32> outAlignment,
  ) {
    if (outAlignment == nullptr ||
        rawAlignment < 0 ||
        rawAlignment > 0xFFFFFFFF ||
        tierMinAlignment < 0 ||
        tierMinAlignment > 0xFFFFFFFF) {
      return false;
    }
    return _webGpuClampStorageBufferAlignmentFn(
          rawAlignment,
          tierMinAlignment,
          outAlignment,
        ) ==
        prismOk;
  }

  /// Safe Dart wrapper for `prism_webgpu_clamp_storage_buffer_alignment` that
  /// allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampWebGpuStorageBufferAlignmentValue(
    int rawAlignment,
    int tierMinAlignment,
  ) {
    if (rawAlignment < 0 ||
        rawAlignment > 0xFFFFFFFF ||
        tierMinAlignment < 0 ||
        tierMinAlignment > 0xFFFFFFFF) {
      return null;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> alignBuf = allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outAlignPtr = alignBuf.cast<Uint32>()..value = 0;
      if (!clampWebGpuStorageBufferAlignment(
        rawAlignment,
        tierMinAlignment,
        outAlignPtr,
      )) {
        return null;
      }
      return outAlignPtr.value;
    } finally {
      allocator.freeBytes(alignBuf);
    }
  }

  /// Clamps a raw COLR font palette entry count ([rawEntries], unsigned 32-bit)
  /// into [outEntries] via
  /// `prism_fonts_clamp_colr_palette_entries(raw_entries, out_entries)`.
  bool clampFontsColrPaletteEntries(
    int rawEntries,
    Pointer<Uint32> outEntries,
  ) {
    if (outEntries == nullptr || rawEntries < 0 || rawEntries > 0xFFFFFFFF) {
      return false;
    }
    return _fontsClampColrPaletteEntriesFn(rawEntries, outEntries) == prismOk;
  }

  /// Safe Dart wrapper for `prism_fonts_clamp_colr_palette_entries` that
  /// allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampFontsColrPaletteEntriesValue(int rawEntries) {
    if (rawEntries < 0 || rawEntries > 0xFFFFFFFF) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> entriesBuf = allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outEntriesPtr = entriesBuf.cast<Uint32>()..value = 0;
      if (!clampFontsColrPaletteEntries(rawEntries, outEntriesPtr)) {
        return null;
      }
      return outEntriesPtr.value;
    } finally {
      allocator.freeBytes(entriesBuf);
    }
  }

  /// Clamps a raw WebGL2 `MAX_COLOR_ATTACHMENTS` value ([rawAttachments],
  /// unsigned 32-bit) into [outAttachments] via
  /// `prism_webgl2_clamp_max_color_attachments(raw_attachments, out_attachments)`.
  bool clampWebGl2MaxColorAttachments(
    int rawAttachments,
    Pointer<Uint32> outAttachments,
  ) {
    if (outAttachments == nullptr ||
        rawAttachments < 0 ||
        rawAttachments > 0xFFFFFFFF) {
      return false;
    }
    return _webGl2ClampMaxColorAttachmentsFn(rawAttachments, outAttachments) ==
        prismOk;
  }

  /// Safe Dart wrapper for `prism_webgl2_clamp_max_color_attachments` that
  /// allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampWebGl2MaxColorAttachmentsValue(int rawAttachments) {
    if (rawAttachments < 0 || rawAttachments > 0xFFFFFFFF) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> attachmentsBuf =
        allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outAttachmentsPtr = attachmentsBuf.cast<Uint32>()
        ..value = 0;
      if (!clampWebGl2MaxColorAttachments(rawAttachments, outAttachmentsPtr)) {
        return null;
      }
      return outAttachmentsPtr.value;
    } finally {
      allocator.freeBytes(attachmentsBuf);
    }
  }

  /// Clamps a raw QUIC `ack_delay_exponent` transport parameter
  /// ([rawExponent], unsigned 32-bit) into [outExponent] via
  /// `prism_quic_clamp_ack_delay_exponent(raw_exponent, out_exponent)`.
  bool clampQuicAckDelayExponent(
    int rawExponent,
    Pointer<Uint32> outExponent,
  ) {
    if (outExponent == nullptr ||
        rawExponent < 0 ||
        rawExponent > 0xFFFFFFFF) {
      return false;
    }
    return _quicClampAckDelayExponentFn(rawExponent, outExponent) == prismOk;
  }

  /// Safe Dart wrapper for `prism_quic_clamp_ack_delay_exponent` that
  /// allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampQuicAckDelayExponentValue(int rawExponent) {
    if (rawExponent < 0 || rawExponent > 0xFFFFFFFF) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> exponentBuf =
        allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outExponentPtr = exponentBuf.cast<Uint32>()
        ..value = 0;
      if (!clampQuicAckDelayExponent(rawExponent, outExponentPtr)) {
        return null;
      }
      return outExponentPtr.value;
    } finally {
      allocator.freeBytes(exponentBuf);
    }
  }

  /// Clamps a WebGPU `maxBindGroupsPlusVertexBuffers` limit ([rawLimit],
  /// unsigned 32-bit) against [tierMax] into [outLimit] via
  /// `prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers(raw_limit, tier_max, out_limit)`.
  bool clampWebGpuMaxBindGroupsPlusVertexBuffers(
    int rawLimit,
    int tierMax,
    Pointer<Uint32> outLimit,
  ) {
    if (outLimit == nullptr ||
        rawLimit < 0 ||
        rawLimit > 0xFFFFFFFF ||
        tierMax < 0 ||
        tierMax > 0xFFFFFFFF) {
      return false;
    }
    return _webGpuClampMaxBindGroupsPlusVertexBuffersFn(
          rawLimit,
          tierMax,
          outLimit,
        ) ==
        prismOk;
  }

  /// Safe Dart wrapper for `prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers`
  /// that allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampWebGpuMaxBindGroupsPlusVertexBuffersValue(
    int rawLimit,
    int tierMax,
  ) {
    if (rawLimit < 0 ||
        rawLimit > 0xFFFFFFFF ||
        tierMax < 0 ||
        tierMax > 0xFFFFFFFF) {
      return null;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> limitBuf = allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outLimitPtr = limitBuf.cast<Uint32>()..value = 0;
      if (!clampWebGpuMaxBindGroupsPlusVertexBuffers(
        rawLimit,
        tierMax,
        outLimitPtr,
      )) {
        return null;
      }
      return outLimitPtr.value;
    } finally {
      allocator.freeBytes(limitBuf);
    }
  }

  /// Coarsens a raw WebRTC ICE candidate-pair jitter value ([rawMs]) into
  /// [outMs] via `prism_webrtc_coarsen_ice_pair_jitter_ms(raw_ms, out_ms)`.
  bool coarsenWebRtcIcePairJitterMs(double rawMs, Pointer<Double> outMs) {
    if (outMs == nullptr) {
      return false;
    }
    return _webRtcCoarsenIcePairJitterMsFn(rawMs, outMs) == prismOk;
  }

  /// Safe Dart wrapper for `prism_webrtc_coarsen_ice_pair_jitter_ms` that
  /// allocates a native zero-initialized `double` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// allocator failure or C-ABI error.
  double? coarsenWebRtcIcePairJitterMsValue(double rawMs) {
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> outBuf = allocator.allocateBytes(sizeOf<Double>());
    try {
      final Pointer<Double> outMsPtr = outBuf.cast<Double>()..value = 0.0;
      if (!coarsenWebRtcIcePairJitterMs(rawMs, outMsPtr)) {
        return null;
      }
      final double coarsened = outMsPtr.value;
      return coarsened.isFinite ? coarsened : null;
    } finally {
      allocator.freeBytes(outBuf);
    }
  }

  /// Clamps a WebGPU sampler `maxAnisotropy` value ([rawAnisotropy], unsigned
  /// 32-bit) against [tierMax] into [outAnisotropy] via
  /// `prism_webgpu_clamp_sampler_max_anisotropy(raw_anisotropy, tier_max, out_anisotropy)`.
  bool clampWebGpuSamplerMaxAnisotropy(
    int rawAnisotropy,
    int tierMax,
    Pointer<Uint32> outAnisotropy,
  ) {
    if (outAnisotropy == nullptr ||
        rawAnisotropy < 0 ||
        rawAnisotropy > 0xFFFFFFFF ||
        tierMax < 0 ||
        tierMax > 0xFFFFFFFF) {
      return false;
    }
    return _webGpuClampSamplerMaxAnisotropyFn(
          rawAnisotropy,
          tierMax,
          outAnisotropy,
        ) ==
        prismOk;
  }

  /// Safe Dart wrapper for `prism_webgpu_clamp_sampler_max_anisotropy` that
  /// allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampWebGpuSamplerMaxAnisotropyValue(
    int rawAnisotropy,
    int tierMax,
  ) {
    if (rawAnisotropy < 0 ||
        rawAnisotropy > 0xFFFFFFFF ||
        tierMax < 0 ||
        tierMax > 0xFFFFFFFF) {
      return null;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> anisotropyBuf =
        allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outAnisotropyPtr = anisotropyBuf.cast<Uint32>()
        ..value = 0;
      if (!clampWebGpuSamplerMaxAnisotropy(
        rawAnisotropy,
        tierMax,
        outAnisotropyPtr,
      )) {
        return null;
      }
      return outAnisotropyPtr.value;
    } finally {
      allocator.freeBytes(anisotropyBuf);
    }
  }

  /// Clamps a TLS 1.3 KeyUpdate record cadence ([rawRecords], unsigned 64-bit)
  /// into [outRecords] via
  /// `prism_tls_clamp_key_update_record_cadence(raw_records, out_records)`.
  bool clampTlsKeyUpdateRecordCadence(
    int rawRecords,
    Pointer<Uint64> outRecords,
  ) {
    if (outRecords == nullptr || rawRecords < 0) {
      return false;
    }
    return _tlsClampKeyUpdateRecordCadenceFn(rawRecords, outRecords) ==
        prismOk;
  }

  /// Safe Dart wrapper for `prism_tls_clamp_key_update_record_cadence` that
  /// allocates a native zero-initialized `uint64_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampTlsKeyUpdateRecordCadenceValue(int rawRecords) {
    if (rawRecords < 0) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> recordsBuf = allocator.allocateBytes(sizeOf<Uint64>());
    try {
      final Pointer<Uint64> outRecordsPtr = recordsBuf.cast<Uint64>()
        ..value = 0;
      if (!clampTlsKeyUpdateRecordCadence(rawRecords, outRecordsPtr)) {
        return null;
      }
      return outRecordsPtr.value;
    } finally {
      allocator.freeBytes(recordsBuf);
    }
  }

  /// Clamps and quantizes a Canvas 2D shadow blur radius ([rawRadiusPx]) into
  /// [outRadiusPx] via
  /// `prism_canvas_clamp_shadow_blur_radius_px(raw_radius_px, out_radius_px)`.
  bool clampCanvasShadowBlurRadiusPx(
    double rawRadiusPx,
    Pointer<Double> outRadiusPx,
  ) {
    if (outRadiusPx == nullptr) {
      return false;
    }
    return _canvasClampShadowBlurRadiusPxFn(rawRadiusPx, outRadiusPx) ==
        prismOk;
  }

  /// Safe Dart wrapper for `prism_canvas_clamp_shadow_blur_radius_px` that
  /// allocates a native zero-initialized `double` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// allocator failure or C-ABI error.
  double? clampCanvasShadowBlurRadiusPxValue(double rawRadiusPx) {
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> outBuf = allocator.allocateBytes(sizeOf<Double>());
    try {
      final Pointer<Double> outRadiusPtr = outBuf.cast<Double>()..value = 0.0;
      if (!clampCanvasShadowBlurRadiusPx(rawRadiusPx, outRadiusPtr)) {
        return null;
      }
      final double clamped = outRadiusPtr.value;
      return clamped.isFinite ? clamped : null;
    } finally {
      allocator.freeBytes(outBuf);
    }
  }

  /// Coarsens a raw Element Timing renderTime value ([rawMs]) into [outMs]
  /// via `prism_timing_coarsen_element_render_time_ms(raw_ms, out_ms)`.
  bool coarsenTimingElementRenderTimeMs(double rawMs, Pointer<Double> outMs) {
    if (outMs == nullptr) {
      return false;
    }
    return _timingCoarsenElementRenderTimeMsFn(rawMs, outMs) == prismOk;
  }

  /// Safe Dart wrapper for `prism_timing_coarsen_element_render_time_ms` that
  /// allocates a native zero-initialized `double` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// allocator failure or C-ABI error.
  double? coarsenTimingElementRenderTimeMsValue(double rawMs) {
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> outBuf = allocator.allocateBytes(sizeOf<Double>());
    try {
      final Pointer<Double> outMsPtr = outBuf.cast<Double>()..value = 0.0;
      if (!coarsenTimingElementRenderTimeMs(rawMs, outMsPtr)) {
        return null;
      }
      final double coarsened = outMsPtr.value;
      return coarsened.isFinite ? coarsened : null;
    } finally {
      allocator.freeBytes(outBuf);
    }
  }

  /// Clamps a WebGPU vertex buffer `arrayStride` value ([rawStride], unsigned
  /// 32-bit) against [tierMax] into [outStride] via
  /// `prism_webgpu_clamp_vertex_buffer_array_stride(raw_stride, tier_max, out_stride)`.
  bool clampWebGpuVertexBufferArrayStride(
    int rawStride,
    int tierMax,
    Pointer<Uint32> outStride,
  ) {
    if (outStride == nullptr ||
        rawStride < 0 ||
        rawStride > 0xFFFFFFFF ||
        tierMax < 0 ||
        tierMax > 0xFFFFFFFF) {
      return false;
    }
    return _webGpuClampVertexBufferArrayStrideFn(
          rawStride,
          tierMax,
          outStride,
        ) ==
        prismOk;
  }

  /// Safe Dart wrapper for `prism_webgpu_clamp_vertex_buffer_array_stride` that
  /// allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampWebGpuVertexBufferArrayStrideValue(
    int rawStride,
    int tierMax,
  ) {
    if (rawStride < 0 ||
        rawStride > 0xFFFFFFFF ||
        tierMax < 0 ||
        tierMax > 0xFFFFFFFF) {
      return null;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> strideBuf = allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outStridePtr = strideBuf.cast<Uint32>()..value = 0;
      if (!clampWebGpuVertexBufferArrayStride(
        rawStride,
        tierMax,
        outStridePtr,
      )) {
        return null;
      }
      return outStridePtr.value;
    } finally {
      allocator.freeBytes(strideBuf);
    }
  }

  /// Buckets a QUIC PATH_CHALLENGE padding length ([rawBytes], unsigned 32-bit)
  /// into [outBytes] via
  /// `prism_quic_bucket_path_challenge_padding_bytes(raw_bytes, out_bytes)`.
  bool bucketQuicPathChallengePaddingBytes(
    int rawBytes,
    Pointer<Uint32> outBytes,
  ) {
    if (outBytes == nullptr || rawBytes < 0 || rawBytes > 0xFFFFFFFF) {
      return false;
    }
    return _quicBucketPathChallengePaddingBytesFn(rawBytes, outBytes) ==
        prismOk;
  }

  /// Safe Dart wrapper for `prism_quic_bucket_path_challenge_padding_bytes`
  /// that allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? bucketQuicPathChallengePaddingBytesValue(int rawBytes) {
    if (rawBytes < 0 || rawBytes > 0xFFFFFFFF) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> bytesBuf = allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outBytesPtr = bytesBuf.cast<Uint32>()..value = 0;
      if (!bucketQuicPathChallengePaddingBytes(rawBytes, outBytesPtr)) {
        return null;
      }
      return outBytesPtr.value;
    } finally {
      allocator.freeBytes(bytesBuf);
    }
  }

  /// Clamps a WebGL2 `MAX_UNIFORM_BLOCK_SIZE` value ([rawBytes], unsigned
  /// 32-bit) against [tierMax] into [outBytes] via
  /// `prism_webgl2_clamp_max_uniform_block_size_bytes(raw_bytes, tier_max, out_bytes)`.
  bool clampWebGl2MaxUniformBlockSizeBytes(
    int rawBytes,
    int tierMax,
    Pointer<Uint32> outBytes,
  ) {
    if (outBytes == nullptr ||
        rawBytes < 0 ||
        rawBytes > 0xFFFFFFFF ||
        tierMax < 0 ||
        tierMax > 0xFFFFFFFF) {
      return false;
    }
    return _webGl2ClampMaxUniformBlockSizeBytesFn(
          rawBytes,
          tierMax,
          outBytes,
        ) ==
        prismOk;
  }

  /// Safe Dart wrapper for `prism_webgl2_clamp_max_uniform_block_size_bytes`
  /// that allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampWebGl2MaxUniformBlockSizeBytesValue(
    int rawBytes,
    int tierMax,
  ) {
    if (rawBytes < 0 ||
        rawBytes > 0xFFFFFFFF ||
        tierMax < 0 ||
        tierMax > 0xFFFFFFFF) {
      return null;
    }
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> bytesBuf = allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outBytesPtr = bytesBuf.cast<Uint32>()..value = 0;
      if (!clampWebGl2MaxUniformBlockSizeBytes(
        rawBytes,
        tierMax,
        outBytesPtr,
      )) {
        return null;
      }
      return outBytesPtr.value;
    } finally {
      allocator.freeBytes(bytesBuf);
    }
  }

  /// Clamps a WebAssembly multi-memory count ([rawCount], unsigned 32-bit)
  /// into [outCount] via
  /// `prism_wasm_clamp_multi_memory_count(raw_count, out_count)`.
  bool clampWasmMultiMemoryCount(
    int rawCount,
    Pointer<Uint32> outCount,
  ) {
    if (outCount == nullptr || rawCount < 0 || rawCount > 0xFFFFFFFF) {
      return false;
    }
    return _wasmClampMultiMemoryCountFn(rawCount, outCount) == prismOk;
  }

  /// Safe Dart wrapper for `prism_wasm_clamp_multi_memory_count` that
  /// allocates a native zero-initialized `uint32_t` out-parameter via
  /// [_NativeMemoryAllocator] (pure `dart:ffi`, zero third-party packages)
  /// and guarantees cleanup in a `try`/`finally` block. Returns `null` on
  /// invalid arguments or error.
  int? clampWasmMultiMemoryCountValue(int rawCount) {
    if (rawCount < 0 || rawCount > 0xFFFFFFFF) return null;
    final _NativeMemoryAllocator? allocator = _NativeMemoryAllocator.instance();
    if (allocator == null) return null;

    final Pointer<Uint8> countBuf = allocator.allocateBytes(sizeOf<Uint32>());
    try {
      final Pointer<Uint32> outCountPtr = countBuf.cast<Uint32>()..value = 0;
      if (!clampWasmMultiMemoryCount(rawCount, outCountPtr)) {
        return null;
      }
      return outCountPtr.value;
    } finally {
      allocator.freeBytes(countBuf);
    }
  }
}
