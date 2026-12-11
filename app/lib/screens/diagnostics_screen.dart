// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.90 — Live Native FFI & C++20 prismd Diagnostics Screen
// Zero third-party Dart dependencies (Flutter SDK + dart:ffi + dart:io + dart:convert).

import 'dart:convert';
import 'dart:ffi';
import 'dart:io' show File, HttpClient, HttpClientRequest, HttpClientResponse, Platform;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../core/api/prism_api_client.dart';
import '../core/native/prism_engine_ffi.dart';

typedef _MallocNative = Pointer<Uint8> Function(IntPtr size);
typedef _MallocDart = Pointer<Uint8> Function(int size);
typedef _FreeNative = Void Function(Pointer<Uint8> ptr);
typedef _FreeDart = void Function(Pointer<Uint8> ptr);

/// Pure dart:ffi C-string allocator backed by platform libc/CRT (no package:ffi).
class _NativeCStringAllocator {
  _NativeCStringAllocator._(this._malloc, this._free);

  final _MallocDart _malloc;
  final _FreeDart _free;

  static _NativeCStringAllocator? tryOpen() {
    try {
      final DynamicLibrary crt =
          Platform.isWindows ? _openWindowsCrt() : DynamicLibrary.process();
      final _MallocDart mallocFn =
          crt.lookupFunction<_MallocNative, _MallocDart>('malloc');
      final _FreeDart freeFn =
          crt.lookupFunction<_FreeNative, _FreeDart>('free');
      return _NativeCStringAllocator._(mallocFn, freeFn);
    } catch (_) {
      return null;
    }
  }

  static DynamicLibrary _openWindowsCrt() {
    try {
      return DynamicLibrary.open('ucrtbase.dll');
    } catch (_) {
      return DynamicLibrary.open('msvcrt.dll');
    }
  }

  Pointer<Utf8Char> allocate(String value) {
    final List<int> bytes = utf8.encode(value);
    final Pointer<Uint8> ptr = _malloc(bytes.length + 1);
    if (ptr == nullptr) {
      throw StateError('Native malloc returned nullptr');
    }
    final Uint8List view = ptr.asTypedList(bytes.length + 1);
    view.setAll(0, bytes);
    view[bytes.length] = 0;
    return ptr.cast<Utf8Char>();
  }

  void free(Pointer<Utf8Char> ptr) {
    if (ptr != nullptr) {
      _free(ptr.cast<Uint8>());
    }
  }

  T withCString<T>(String value, T Function(Pointer<Utf8Char> ptr) action) {
    final Pointer<Utf8Char> ptr = allocate(value);
    try {
      return action(ptr);
    } finally {
      free(ptr);
    }
  }
}

enum _DiagStatus { pass, warn, offline }

class _DiagCheck {
  const _DiagCheck({
    required this.id,
    required this.layer,
    required this.name,
    required this.status,
    required this.detail,
  });

  final String id;
  final String layer;
  final String name;
  final _DiagStatus status;
  final String detail;

  Map<String, dynamic> toJson() => <String, dynamic>{
        'id': id,
        'layer': layer,
        'name': name,
        'status': status.name.toUpperCase(),
        'detail': detail,
      };
}

class _FfiProbeResult {
  const _FfiProbeResult({
    required this.available,
    required this.librarySource,
    required this.version,
    required this.moduleCount,
    required this.hardwareBusResults,
    required this.webAuthnIsolated,
    required this.error,
    required this.checks,
  });

  final bool available;
  final String librarySource;
  final String? version;
  final int? moduleCount;
  final Map<String, bool> hardwareBusResults;
  final bool? webAuthnIsolated;
  final String? error;
  final List<_DiagCheck> checks;
}

class _ApiProbeResult {
  const _ApiProbeResult({
    required this.reachable,
    required this.health,
    required this.enginesStatus,
    required this.processes,
    required this.auditLogs,
    required this.auditVerify,
    required this.auditChainValid,
    required this.rfpIsolationStatus,
    required this.relayPoolDiagnostics,
    required this.cookieIsolationAudit,
    required this.vaultRotationPlan,
    required this.dnsPartitionAudit,
    required this.shaderCoherenceStatus,
    required this.storagePartitionAudit,
    required this.tlsPartitionStatus,
    required this.enginePatchSummary,
    required this.anchorScreenSummary,
    required this.networkHeaderCoherence,
    required this.mediaSurfaceIsolation,
    required this.canvasWebGpuCoherence,
    required this.vaultZeroKnowledgeAudit,
    required this.webRtcLeakAudit,
    required this.localeSensorCoherence,
    required this.webCodecsPeripheralGuard,
    required this.fpiNetworkSummary,
    required this.timingPrecisionAudit,
    required this.relayCircuitIsolation,
    required this.chipsBounceIsolation,
    required this.vaultKdfIntegrity,
    required this.fontSubframeCoherence,
    required this.networkEchAlpsStatus,
    required this.audioWebAuthnGuard,
    required this.cookieStoreSyncIsolation,
    required this.webgpuPipelineIsolation,
    required this.letterboxSctpAudit,
    required this.qpackTicketPartition,
    required this.bfcacheImeGuard,
    required this.svcbGreaseGuard,
    required this.broadcastClipboardGuard,
    required this.http2AlpnCoherence,
    required this.pointerViewportGuard,
    required this.quicGreaseCoherence,
    required this.wasmFontVisibilityGuard,
    required this.quicSpinbitSettingsGuard,
    required this.dtlsRelaxedSimdAudit,
    required this.vaultKeyRotationAudit,
    required this.relayDnsLeakGuard,
    required this.tlsKeyshareWeblocksGuard,
    required this.resizeObserverTextAudit,
    required this.privacySandboxFpiGuard,
    required this.loafQuicDatagramAudit,
    required this.cssMediaFontSynthesisGuard,
    required this.webRtcWasmGcAudit,
    required this.svgTlsRecordGuard,
    required this.webGpuSubgridFpiAudit,
    required this.vaultPassphraseHygiene,
    required this.relayCircuitEntropyAudit,
    required this.canvasTextMetricsGuard,
    required this.http3QpackEntropyAudit,
    required this.webaudioFftEntropyGuard,
    required this.quicTransportOrderAudit,
    required this.webgpuWorkgroupIsolationGuard,
    required this.fpiTokensLocksAudit,
    required this.webgpuStorageAlignmentGuard,
    required this.fontsColrPaletteAudit,
    required this.scrollTimelinePrivacyGuard,
    required this.quicUdpPayloadAudit,
    required this.webgl2CanvasBlurGuard,
    required this.quicAckFpiAudit,
    required this.webgpuIceJitterGuard,
    required this.quicStreamFpiAudit,
    required this.webgpuSamplerAnisotropyGuard,
    required this.tlsKeyUpdateFpiAudit,
    required this.canvasShadowBlurGuard,
    required this.quicIdleFpiLocksAudit,
    required this.elementRenderTimingGuard,
    required this.http3PriorityFpiAudit,
    required this.webgl2UniformBlockGuard,
    required this.wasmMultiMemoryFpiAudit,
    required this.daemonError,
    required this.checks,
  });

  final bool reachable;
  final Map<String, dynamic>? health;
  final Map<String, dynamic>? enginesStatus;
  final Map<String, dynamic>? processes;
  final Map<String, dynamic>? auditLogs;
  final Map<String, dynamic>? auditVerify;
  final bool? auditChainValid;
  final _EndpointOutcome rfpIsolationStatus;
  final _EndpointOutcome relayPoolDiagnostics;
  final _EndpointOutcome cookieIsolationAudit;
  final _EndpointOutcome vaultRotationPlan;
  final _EndpointOutcome dnsPartitionAudit;
  final _EndpointOutcome shaderCoherenceStatus;
  final _EndpointOutcome storagePartitionAudit;
  final _EndpointOutcome tlsPartitionStatus;
  final _EndpointOutcome enginePatchSummary;
  final _EndpointOutcome anchorScreenSummary;
  final _EndpointOutcome networkHeaderCoherence;
  final _EndpointOutcome mediaSurfaceIsolation;
  final _EndpointOutcome canvasWebGpuCoherence;
  final _EndpointOutcome vaultZeroKnowledgeAudit;
  final _EndpointOutcome webRtcLeakAudit;
  final _EndpointOutcome localeSensorCoherence;
  final _EndpointOutcome webCodecsPeripheralGuard;
  final _EndpointOutcome fpiNetworkSummary;
  final _EndpointOutcome timingPrecisionAudit;
  final _EndpointOutcome relayCircuitIsolation;
  final _EndpointOutcome chipsBounceIsolation;
  final _EndpointOutcome vaultKdfIntegrity;
  final _EndpointOutcome fontSubframeCoherence;
  final _EndpointOutcome networkEchAlpsStatus;
  final _EndpointOutcome audioWebAuthnGuard;
  final _EndpointOutcome cookieStoreSyncIsolation;
  final _EndpointOutcome webgpuPipelineIsolation;
  final _EndpointOutcome letterboxSctpAudit;
  final _EndpointOutcome qpackTicketPartition;
  final _EndpointOutcome bfcacheImeGuard;
  final _EndpointOutcome svcbGreaseGuard;
  final _EndpointOutcome broadcastClipboardGuard;
  final _EndpointOutcome http2AlpnCoherence;
  final _EndpointOutcome pointerViewportGuard;
  final _EndpointOutcome quicGreaseCoherence;
  final _EndpointOutcome wasmFontVisibilityGuard;
  final _EndpointOutcome quicSpinbitSettingsGuard;
  final _EndpointOutcome dtlsRelaxedSimdAudit;
  final _EndpointOutcome vaultKeyRotationAudit;
  final _EndpointOutcome relayDnsLeakGuard;
  final _EndpointOutcome tlsKeyshareWeblocksGuard;
  final _EndpointOutcome resizeObserverTextAudit;
  final _EndpointOutcome privacySandboxFpiGuard;
  final _EndpointOutcome loafQuicDatagramAudit;
  final _EndpointOutcome cssMediaFontSynthesisGuard;
  final _EndpointOutcome webRtcWasmGcAudit;
  final _EndpointOutcome svgTlsRecordGuard;
  final _EndpointOutcome webGpuSubgridFpiAudit;
  final _EndpointOutcome vaultPassphraseHygiene;
  final _EndpointOutcome relayCircuitEntropyAudit;
  final _EndpointOutcome canvasTextMetricsGuard;
  final _EndpointOutcome http3QpackEntropyAudit;
  final _EndpointOutcome webaudioFftEntropyGuard;
  final _EndpointOutcome quicTransportOrderAudit;
  final _EndpointOutcome webgpuWorkgroupIsolationGuard;
  final _EndpointOutcome fpiTokensLocksAudit;
  final _EndpointOutcome webgpuStorageAlignmentGuard;
  final _EndpointOutcome fontsColrPaletteAudit;
  final _EndpointOutcome scrollTimelinePrivacyGuard;
  final _EndpointOutcome quicUdpPayloadAudit;
  final _EndpointOutcome webgl2CanvasBlurGuard;
  final _EndpointOutcome quicAckFpiAudit;
  final _EndpointOutcome webgpuIceJitterGuard;
  final _EndpointOutcome quicStreamFpiAudit;
  final _EndpointOutcome webgpuSamplerAnisotropyGuard;
  final _EndpointOutcome tlsKeyUpdateFpiAudit;
  final _EndpointOutcome canvasShadowBlurGuard;
  final _EndpointOutcome quicIdleFpiLocksAudit;
  final _EndpointOutcome elementRenderTimingGuard;
  final _EndpointOutcome http3PriorityFpiAudit;
  final _EndpointOutcome webgl2UniformBlockGuard;
  final _EndpointOutcome wasmMultiMemoryFpiAudit;
  final String? daemonError;
  final List<_DiagCheck> checks;
}

class _EndpointOutcome {
  const _EndpointOutcome({this.data, this.error});

  final Map<String, dynamic>? data;
  final String? error;

  bool get ok => data != null && error == null;
}

/// Live Diagnostics Screen backed by BOTH `PrismEngineFfi` (native C++20 library)
/// and `PrismApiClient` (local C++20 `prismd` `/api/v1/*`).
class DiagnosticsScreen extends StatefulWidget {
  const DiagnosticsScreen({
    super.key,
    this.client,
    this.libraryPath,
  });

  final PrismApiClient? client;
  final String? libraryPath;

  @override
  State<DiagnosticsScreen> createState() => _DiagnosticsScreenState();
}

class _DiagnosticsScreenState extends State<DiagnosticsScreen> {
  static const int _expectedModuleCount = 35;
  static const int _expectedCAbiSymbols = 64;
  static const String _targetReleaseTag = 'v0.1.0-alpha.90';
  static const int _expectedChromiumPatches = 715;
  static const int _expectedGeckoPatches = 710;
  static const int _expectedTotalPatches = 1425;
  static const int _expectedPrismdComponents = 159;
  static const int _expectedRealDeviceCaptures = 358;
  static const int _expectedCpp20DaemonSuites = 118;
  static const String _overlayCoverageSummary =
      '35 hardened C++20 overlay modules · 64 C-ABI symbols (WebRTC/Sensor/Intl/Media)';
  static const List<String> _hardwareBusSurfaces = <String>[
    'webnfc',
    'webserial',
    'webmidi',
    'webxr',
  ];

  static const Color _passColor = Color(0xFF22C55E);
  static const Color _warnColor = Color(0xFFF59E0B);
  static const Color _offlineColor = Color(0xFFEF4444);

  late final PrismApiClient _client = widget.client ?? PrismApiClient();

  bool _loading = false;
  DateTime? _lastRunAt;
  _FfiProbeResult? _ffiResult;
  _ApiProbeResult? _apiResult;

  @override
  void initState() {
    super.initState();
    _runDiagnostics();
  }

  Future<void> _runDiagnostics() async {
    if (_loading) return;
    setState(() => _loading = true);

    final _FfiProbeResult ffiResult = _probeNativeFfi();
    final _ApiProbeResult apiResult = await _probeControlPlane();

    if (!mounted) return;
    setState(() {
      _ffiResult = ffiResult;
      _apiResult = apiResult;
      _lastRunAt = DateTime.now().toUtc();
      _loading = false;
    });
  }

  /// Attempts to open `libprism_engine` from explicit path, env override,
  /// default platform loader path, or relative workspace build paths.
  (PrismEngineFfi, String) _openNativeLibrary() {
    final String defaultName = PrismEngineFfi.defaultLibraryName();
    final List<String?> candidates = <String?>[];

    if (widget.libraryPath != null && widget.libraryPath!.trim().isNotEmpty) {
      candidates.add(widget.libraryPath!.trim());
    }
    final String? envPath = Platform.environment['PRISM_ENGINE_LIB'];
    if (envPath != null && envPath.trim().isNotEmpty) {
      candidates.add(envPath.trim());
    }
    // Standard dynamic loader lookup (LD_LIBRARY_PATH / rpath / system dir).
    candidates.add(null);

    // Local relative build outputs if present on disk.
    for (final String rel in <String>[
      'engine/ffi/$defaultName',
      '../engine/ffi/$defaultName',
    ]) {
      if (File(rel).existsSync()) {
        candidates.add(rel);
      }
    }

    Object? lastError;
    for (final String? candidate in candidates) {
      try {
        final PrismEngineFfi ffi = PrismEngineFfi.open(libraryPath: candidate);
        return (ffi, candidate ?? defaultName);
      } catch (e) {
        lastError = e;
      }
    }
    throw StateError(
      'Unable to load $defaultName (${lastError ?? "library not found"})',
    );
  }

  _FfiProbeResult _probeNativeFfi() {
    final String defaultName = PrismEngineFfi.defaultLibraryName();
    late final PrismEngineFfi ffi;
    late final String source;
    try {
      final (PrismEngineFfi opened, String loadedFrom) = _openNativeLibrary();
      ffi = opened;
      source = loadedFrom;
    } catch (e) {
      final String errText = e.toString();
      return _FfiProbeResult(
        available: false,
        librarySource: defaultName,
        version: null,
        moduleCount: null,
        hardwareBusResults: const <String, bool>{},
        webAuthnIsolated: null,
        error: errText,
        checks: <_DiagCheck>[
          _DiagCheck(
            id: 'FFI-01',
            layer: 'Native FFI',
            name: 'Native Library & Version ($defaultName)',
            status: _DiagStatus.offline,
            detail: 'Library unavailable: $errText',
          ),
          _DiagCheck(
            id: 'FFI-02',
            layer: 'Native FFI',
            name: 'C++20 Overlay Modules & C-ABI ($_expectedModuleCount modules · $_expectedCAbiSymbols C-ABI symbols)',
            status: _DiagStatus.offline,
            detail: 'Skipped — native $defaultName is offline.',
          ),
          _DiagCheck(
            id: 'FFI-03',
            layer: 'Native FFI',
            name: 'Hardware-Bus Isolation Guard',
            status: _DiagStatus.offline,
            detail: 'Skipped — native $defaultName is offline.',
          ),
          _DiagCheck(
            id: 'FFI-04',
            layer: 'Native FFI',
            name: 'WebAuthn / FIDO2 Cross-Profile Isolation',
            status: _DiagStatus.offline,
            detail: 'Skipped — native $defaultName is offline.',
          ),
        ],
      );
    }

    final List<_DiagCheck> checks = <_DiagCheck>[];

    // FFI-01: Live version string
    String? version;
    try {
      version = ffi.version();
      final bool versionOk = version.isNotEmpty && version != 'unknown';
      checks.add(
        _DiagCheck(
          id: 'FFI-01',
          layer: 'Native FFI',
          name: 'Native Library & Version',
          status: versionOk ? _DiagStatus.pass : _DiagStatus.warn,
          detail: versionOk
              ? 'Loaded $source · version $version'
              : 'Loaded $source but version string returned "$version"',
        ),
      );
    } catch (e) {
      checks.add(
        _DiagCheck(
          id: 'FFI-01',
          layer: 'Native FFI',
          name: 'Native Library & Version',
          status: _DiagStatus.warn,
          detail: 'Loaded $source but prism_engine_version() failed: $e',
        ),
      );
    }

    // FFI-02: Live 35-module count
    int? moduleCount;
    try {
      moduleCount = ffi.moduleCount();
      final bool countOk = moduleCount >= _expectedModuleCount;
      checks.add(
        _DiagCheck(
          id: 'FFI-02',
          layer: 'Native FFI',
          name: 'C++20 Module Count',
          status: countOk ? _DiagStatus.pass : _DiagStatus.warn,
          detail: countOk
              ? '$moduleCount / $_expectedModuleCount hardened C++20 overlay modules active ($_expectedCAbiSymbols C-ABI symbols)'
              : 'Reported $moduleCount modules (expected $_expectedModuleCount · $_expectedCAbiSymbols C-ABI symbols)',
        ),
      );
    } catch (e) {
      checks.add(
        _DiagCheck(
          id: 'FFI-02',
          layer: 'Native FFI',
          name: 'C++20 Module Count',
          status: _DiagStatus.warn,
          detail: 'prism_engine_module_count() failed: $e',
        ),
      );
    }

    // FFI-03 & FFI-04 require C-string marshaling via pure dart:ffi libc/CRT.
    final _NativeCStringAllocator? allocator = _NativeCStringAllocator.tryOpen();
    final Map<String, bool> busResults = <String, bool>{};
    bool? webAuthnIsolated;

    if (allocator == null) {
      checks.add(
        const _DiagCheck(
          id: 'FFI-03',
          layer: 'Native FFI',
          name: 'Hardware-Bus Isolation Guard',
          status: _DiagStatus.warn,
          detail: 'Platform libc/CRT malloc/free unavailable; cannot run surface probes.',
        ),
      );
      checks.add(
        const _DiagCheck(
          id: 'FFI-04',
          layer: 'Native FFI',
          name: 'WebAuthn / FIDO2 Cross-Profile Isolation',
          status: _DiagStatus.warn,
          detail: 'Platform libc/CRT malloc/free unavailable; cannot run isolation self-test.',
        ),
      );
    } else {
      // FFI-03: Hardware-bus guard checks across all 4 surfaces
      try {
        for (final String surface in _hardwareBusSurfaces) {
          busResults[surface] = allocator.withCString<bool>(
            surface,
            (Pointer<Utf8Char> ptr) => ffi.isHardwareBusBlocked(ptr),
          );
        }
        final int blockedCount =
            busResults.values.where((bool blocked) => blocked).length;
        final List<String> allowedSurfaces = busResults.entries
            .where((MapEntry<String, bool> e) => !e.value)
            .map((MapEntry<String, bool> e) => e.key)
            .toList();
        final bool allBlocked = blockedCount == _hardwareBusSurfaces.length;
        checks.add(
          _DiagCheck(
            id: 'FFI-03',
            layer: 'Native FFI',
            name: 'Hardware-Bus Isolation Guard',
            status: allBlocked ? _DiagStatus.pass : _DiagStatus.warn,
            detail: allBlocked
                ? '$blockedCount/${_hardwareBusSurfaces.length} surfaces blocked '
                    '(${_hardwareBusSurfaces.join(", ")})'
                : 'Unblocked surfaces detected: ${allowedSurfaces.join(", ")} '
                    '($blockedCount/${_hardwareBusSurfaces.length} blocked)',
          ),
        );
      } catch (e) {
        checks.add(
          _DiagCheck(
            id: 'FFI-03',
            layer: 'Native FFI',
            name: 'Hardware-Bus Isolation Guard',
            status: _DiagStatus.warn,
            detail: 'Hardware-bus probe failed: $e',
          ),
        );
      }

      // FFI-04: WebAuthn cross-profile isolation self-test
      try {
        webAuthnIsolated = allocator.withCString<bool>(
          'prism-diag-owner',
          (Pointer<Utf8Char> ownerPtr) => allocator.withCString<bool>(
            'diagnostics.prism.local',
            (Pointer<Utf8Char> rpPtr) => allocator.withCString<bool>(
              'prism-diag-attacker',
              (Pointer<Utf8Char> attackerPtr) =>
                  ffi.verifyWebAuthnIsolation(ownerPtr, rpPtr, attackerPtr),
            ),
          ),
        );
        checks.add(
          _DiagCheck(
            id: 'FFI-04',
            layer: 'Native FFI',
            name: 'WebAuthn / FIDO2 Cross-Profile Isolation',
            status: webAuthnIsolated ? _DiagStatus.pass : _DiagStatus.warn,
            detail: webAuthnIsolated
                ? 'Cross-profile assertion denied (isolated CTAP credential scope verified)'
                : 'Self-test failed: cross-profile WebAuthn assertion was not denied',
          ),
        );
      } catch (e) {
        checks.add(
          _DiagCheck(
            id: 'FFI-04',
            layer: 'Native FFI',
            name: 'WebAuthn / FIDO2 Cross-Profile Isolation',
            status: _DiagStatus.warn,
            detail: 'WebAuthn isolation self-test failed: $e',
          ),
        );
      }
    }

    return _FfiProbeResult(
      available: true,
      librarySource: source,
      version: version,
      moduleCount: moduleCount,
      hardwareBusResults: busResults,
      webAuthnIsolated: webAuthnIsolated,
      error: null,
      checks: checks,
    );
  }

  Future<_EndpointOutcome> _callEndpoint(
    Future<Map<String, dynamic>> Function() fn,
  ) async {
    try {
      final Map<String, dynamic> data = await fn();
      return _EndpointOutcome(data: data);
    } catch (e) {
      return _EndpointOutcome(error: e.toString());
    }
  }

  /// Loopback-only GET helper matching `PrismApiClient` request semantics for
  /// Wave 22–30 privacy, vault, and relay endpoints served by local C++20 `prismd`.
  Future<_EndpointOutcome> _callLoopbackGetEndpoint(String path) async {
    final Uri uri = Uri(
      scheme: 'http',
      host: _client.host,
      port: _client.port,
      path: path,
    );
    if (!PrismApiClient.isLoopbackUri(uri)) {
      return const _EndpointOutcome(
        error: 'Blocked non-loopback control plane URI',
      );
    }
    final HttpClient httpClient = HttpClient();
    httpClient.connectionTimeout = _client.timeout;
    try {
      final HttpClientRequest req =
          await httpClient.getUrl(uri).timeout(_client.timeout);
      req.headers.set('Accept', 'application/json');
      final HttpClientResponse resp = await req.close().timeout(_client.timeout);
      final String body =
          await resp.transform(utf8.decoder).join().timeout(_client.timeout);
      if (resp.statusCode < 200 || resp.statusCode >= 300) {
        final String trimmedBody = body.trim();
        final String httpErr = trimmedBody.isEmpty
            ? 'HTTP ${resp.statusCode}'
            : 'HTTP ${resp.statusCode}: $trimmedBody';
        return _EndpointOutcome(
          error: PrismApiClient.redactSensitiveText(httpErr),
        );
      }
      final Object? decoded = jsonDecode(body);
      if (decoded is Map<String, dynamic>) {
        return _EndpointOutcome(data: decoded);
      }
      return const _EndpointOutcome(
        error: 'Unexpected non-object JSON payload',
      );
    } catch (e) {
      return _EndpointOutcome(
        error: PrismApiClient.redactSensitiveText(e.toString()),
      );
    } finally {
      httpClient.close(force: true);
    }
  }

  /// Calls `/api/v1/audit-logs/verify`, preserving HTTP 409 Conflict JSON
  /// (`{"chain_valid": false, ...}`) as a reachable integrity failure rather
  /// than an offline transport error.
  Future<_EndpointOutcome> _callAuditVerify() async {
    try {
      final Map<String, dynamic> data = await _client.verifyAuditLogs();
      return _EndpointOutcome(data: data);
    } on PrismApiException catch (e) {
      if (e.statusCode == 409 && e.details != null) {
        return _EndpointOutcome(data: e.details);
      }
      return _EndpointOutcome(error: e.toString());
    } catch (e) {
      return _EndpointOutcome(error: e.toString());
    }
  }

  Future<_ApiProbeResult> _probeControlPlane() async {
    final List<_EndpointOutcome> results = await Future.wait<_EndpointOutcome>(
      <Future<_EndpointOutcome>>[
        _callEndpoint(_client.getHealth),
        _callEndpoint(_client.getEnginesStatus),
        _callEndpoint(_client.listProcesses),
        _callEndpoint(_client.auditLogs),
        _callAuditVerify(),
        _callEndpoint(_client.getRfpIsolationStatus),
        _callEndpoint(_client.getRelayPoolDiagnostics),
        _callEndpoint(_client.getCookieIsolationAudit),
        _callEndpoint(_client.getVaultRotationPlan),
        _callEndpoint(_client.getDnsPartitionAudit),
        _callEndpoint(_client.getShaderCoherenceStatus),
        _callEndpoint(_client.getStoragePartitionAudit),
        _callEndpoint(_client.getTlsPartitionStatus),
        _callEndpoint(_client.getEnginePatchSummary),
        _callEndpoint(_client.getAnchorScreenSummary),
        _callEndpoint(_client.getNetworkHeaderCoherence),
        _callEndpoint(_client.getMediaSurfaceIsolation),
        _callEndpoint(_client.getCanvasWebGpuCoherence),
        _callEndpoint(_client.getVaultZeroKnowledgeAudit),
        _callEndpoint(_client.getWebRtcLeakAudit),
        _callEndpoint(_client.getLocaleSensorCoherence),
        _callEndpoint(_client.getWebCodecsPeripheralGuard),
        _callEndpoint(_client.getFpiNetworkSummary),
        _callEndpoint(_client.getTimingPrecisionAudit),
        _callEndpoint(_client.getRelayCircuitIsolation),
        _callEndpoint(_client.getChipsBounceIsolation),
        _callEndpoint(_client.getVaultKdfIntegrity),
        _callEndpoint(_client.getFontSubframeCoherence),
        _callEndpoint(_client.getNetworkEchAlpsStatus),
        _callEndpoint(_client.getAudioWebAuthnGuard),
        _callEndpoint(_client.getCookieStoreSyncIsolation),
        _callEndpoint(_client.getWebgpuPipelineIsolation),
        _callEndpoint(_client.getLetterboxSctpAudit),
        _callEndpoint(_client.getQpackTicketPartition),
        _callEndpoint(_client.getBfcacheImeGuard),
        _callEndpoint(_client.getSvcbGreaseGuard),
        _callEndpoint(_client.getBroadcastClipboardGuard),
        _callEndpoint(_client.getHttp2AlpnCoherence),
        _callEndpoint(_client.getPointerViewportGuard),
        _callEndpoint(_client.getQuicGreaseCoherence),
        _callEndpoint(_client.getWasmFontVisibilityGuard),
        _callEndpoint(_client.getQuicSpinbitSettingsGuard),
        _callEndpoint(_client.getDtlsRelaxedSimdAudit),
        _callEndpoint(_client.getVaultKeyRotationAudit),
        _callEndpoint(_client.getRelayDnsLeakGuard),
        _callEndpoint(_client.getTlsKeyshareWeblocksGuard),
        _callEndpoint(_client.getResizeObserverTextAudit),
        _callEndpoint(_client.getPrivacySandboxFpiGuard),
        _callEndpoint(_client.getLoafQuicDatagramAudit),
        _callLoopbackGetEndpoint('/api/v1/privacy/css-media-font-synthesis-guard'),
        _callLoopbackGetEndpoint('/api/v1/privacy/webrtc-wasm-gc-audit'),
        _callLoopbackGetEndpoint('/api/v1/privacy/svg-tls-record-guard'),
        _callLoopbackGetEndpoint('/api/v1/privacy/webgpu-subgrid-fpi-audit'),
        _callLoopbackGetEndpoint('/api/v1/privacy/vault-passphrase-hygiene'),
        _callLoopbackGetEndpoint('/api/v1/privacy/relay-circuit-entropy-audit'),
        _callLoopbackGetEndpoint('/api/v1/privacy/canvas-text-metrics-guard'),
        _callLoopbackGetEndpoint('/api/v1/privacy/http3-qpack-entropy-audit'),
        _callLoopbackGetEndpoint('/api/v1/privacy/webaudio-fft-entropy-guard'),
        _callLoopbackGetEndpoint('/api/v1/privacy/quic-transport-order-audit'),
        _callLoopbackGetEndpoint('/api/v1/privacy/webgpu-workgroup-isolation-guard'),
        _callLoopbackGetEndpoint('/api/v1/privacy/fpi-tokens-locks-audit'),
        _callLoopbackGetEndpoint('/api/v1/privacy/webgpu-storage-alignment-guard'),
        _callLoopbackGetEndpoint('/api/v1/privacy/fonts-colr-palette-audit'),
        _callLoopbackGetEndpoint('/api/v1/privacy/scroll-timeline-privacy-guard'),
        _callLoopbackGetEndpoint('/api/v1/privacy/quic-udp-payload-audit'),
        _callLoopbackGetEndpoint('/api/v1/privacy/webgl2-canvas-blur-guard'),
        _callLoopbackGetEndpoint('/api/v1/privacy/quic-ack-fpi-audit'),
        _callLoopbackGetEndpoint('/api/v1/privacy/webgpu-ice-jitter-guard'),
        _callLoopbackGetEndpoint('/api/v1/privacy/quic-stream-fpi-audit'),
        _callLoopbackGetEndpoint('/api/v1/privacy/webgpu-sampler-anisotropy-guard'),
        _callLoopbackGetEndpoint('/api/v1/privacy/tls-key-update-fpi-audit'),
        _callLoopbackGetEndpoint('/api/v1/privacy/canvas-shadow-blur-guard'),
        _callLoopbackGetEndpoint('/api/v1/privacy/quic-idle-fpi-locks-audit'),
        _callLoopbackGetEndpoint('/api/v1/privacy/element-render-timing-guard'),
        _callLoopbackGetEndpoint('/api/v1/privacy/http3-priority-fpi-audit'),
        _callLoopbackGetEndpoint('/api/v1/privacy/webgl2-uniform-block-guard'),
        _callLoopbackGetEndpoint('/api/v1/privacy/wasm-multi-memory-fpi-audit'),
      ],
    );

    final _EndpointOutcome healthOut = results[0];
    final _EndpointOutcome enginesOut = results[1];
    final _EndpointOutcome processesOut = results[2];
    final _EndpointOutcome auditLogsOut = results[3];
    final _EndpointOutcome auditVerifyOut = results[4];
    final _EndpointOutcome rfpOut = results[5];
    final _EndpointOutcome relayPoolOut = results[6];
    final _EndpointOutcome cookieAuditOut = results[7];
    final _EndpointOutcome vaultRotationOut = results[8];
    final _EndpointOutcome dnsPartitionOut = results[9];
    final _EndpointOutcome shaderCoherenceOut = results[10];
    final _EndpointOutcome storagePartitionOut = results[11];
    final _EndpointOutcome tlsPartitionOut = results[12];
    final _EndpointOutcome enginePatchOut = results[13];
    final _EndpointOutcome anchorScreenOut = results[14];
    final _EndpointOutcome networkHeaderOut = results[15];
    final _EndpointOutcome mediaSurfaceOut = results[16];
    final _EndpointOutcome canvasWebGpuOut = results[17];
    final _EndpointOutcome vaultZeroKnowledgeOut = results[18];
    final _EndpointOutcome webRtcLeakOut = results[19];
    final _EndpointOutcome localeSensorOut = results[20];
    final _EndpointOutcome webCodecsPeripheralOut = results[21];
    final _EndpointOutcome fpiNetworkOut = results[22];
    final _EndpointOutcome timingPrecisionOut = results[23];
    final _EndpointOutcome relayCircuitOut = results[24];
    final _EndpointOutcome chipsBounceOut = results[25];
    final _EndpointOutcome vaultKdfOut = results[26];
    final _EndpointOutcome fontSubframeOut = results[27];
    final _EndpointOutcome networkEchAlpsOut = results[28];
    final _EndpointOutcome audioWebAuthnOut = results[29];
    final _EndpointOutcome cookieStoreSyncOut = results[30];
    final _EndpointOutcome webgpuPipelineOut = results[31];
    final _EndpointOutcome letterboxSctpOut = results[32];
    final _EndpointOutcome qpackTicketOut = results[33];
    final _EndpointOutcome bfcacheImeOut = results[34];
    final _EndpointOutcome svcbGreaseOut = results[35];
    final _EndpointOutcome broadcastClipboardOut = results[36];
    final _EndpointOutcome http2AlpnOut = results[37];
    final _EndpointOutcome pointerViewportOut = results[38];
    final _EndpointOutcome quicGreaseOut = results[39];
    final _EndpointOutcome wasmFontVisibilityOut = results[40];
    final _EndpointOutcome quicSpinbitSettingsOut = results[41];
    final _EndpointOutcome dtlsRelaxedSimdOut = results[42];
    final _EndpointOutcome vaultKeyRotationAuditOut = results[43];
    final _EndpointOutcome relayDnsLeakGuardOut = results[44];
    final _EndpointOutcome tlsKeyshareWeblocksGuardOut = results[45];
    final _EndpointOutcome resizeObserverTextAuditOut = results[46];
    final _EndpointOutcome privacySandboxFpiGuardOut = results[47];
    final _EndpointOutcome loafQuicDatagramAuditOut = results[48];
    final _EndpointOutcome cssMediaFontSynthesisGuardOut = results[49];
    final _EndpointOutcome webRtcWasmGcAuditOut = results[50];
    final _EndpointOutcome svgTlsRecordGuardOut = results[51];
    final _EndpointOutcome webGpuSubgridFpiAuditOut = results[52];
    final _EndpointOutcome vaultPassphraseHygieneOut = results[53];
    final _EndpointOutcome relayCircuitEntropyAuditOut = results[54];
    final _EndpointOutcome canvasTextMetricsGuardOut = results[55];
    final _EndpointOutcome http3QpackEntropyAuditOut = results[56];
    final _EndpointOutcome webaudioFftEntropyGuardOut = results[57];
    final _EndpointOutcome quicTransportOrderAuditOut = results[58];
    final _EndpointOutcome webgpuWorkgroupIsolationGuardOut = results[59];
    final _EndpointOutcome fpiTokensLocksAuditOut = results[60];
    final _EndpointOutcome webgpuStorageAlignmentGuardOut = results[61];
    final _EndpointOutcome fontsColrPaletteAuditOut = results[62];
    final _EndpointOutcome scrollTimelinePrivacyGuardOut = results[63];
    final _EndpointOutcome quicUdpPayloadAuditOut = results[64];
    final _EndpointOutcome webgl2CanvasBlurGuardOut = results[65];
    final _EndpointOutcome quicAckFpiAuditOut = results[66];
    final _EndpointOutcome webgpuIceJitterGuardOut = results[67];
    final _EndpointOutcome quicStreamFpiAuditOut = results[68];
    final _EndpointOutcome webgpuSamplerAnisotropyGuardOut = results[69];
    final _EndpointOutcome tlsKeyUpdateFpiAuditOut = results[70];
    final _EndpointOutcome canvasShadowBlurGuardOut = results[71];
    final _EndpointOutcome quicIdleFpiLocksAuditOut = results[72];
    final _EndpointOutcome elementRenderTimingGuardOut = results[73];
    final _EndpointOutcome http3PriorityFpiAuditOut = results[74];
    final _EndpointOutcome webgl2UniformBlockGuardOut = results[75];
    final _EndpointOutcome wasmMultiMemoryFpiAuditOut = results[76];

    final List<_DiagCheck> checks = <_DiagCheck>[];

    // API-01: /api/v1/health
    if (!healthOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-01',
          layer: 'C++20 prismd',
          name: 'Daemon Health (/api/v1/health)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable at ${_client.baseUrl}: ${healthOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> h = healthOut.data!;
      final String statusStr = (h['status'] ?? 'unknown').toString();
      final String daemonName = (h['daemon'] ?? 'prismd-cpp20').toString();
      final String version = (h['version'] ?? 'unknown').toString();
      final String engineVersion = (h['engine_version'] ?? 'unknown').toString();
      final int cppModules = _asInt(h['cpp20_modules']);
      final bool nativeOnly = h['native_cpp_only'] == true;
      final bool jsInjection = h['js_injection'] == true;
      final bool pythonRequired = h['python_runtime_required'] == true;
      final int activeRelays = _asInt(h['active_relays']);
      final int runningProfiles = _asInt(h['running_profiles']);
      final int storedCaptures = _asInt(h['stored_captures']);
      final bool healthy =
          statusStr == 'ok' && nativeOnly && !jsInjection && !pythonRequired;
      checks.add(
        _DiagCheck(
          id: 'API-01',
          layer: 'C++20 prismd',
          name: 'Daemon Health (/api/v1/health)',
          status: healthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$daemonName v$version · engine $engineVersion '
              '($cppModules C++20 modules) · native_cpp_only=$nativeOnly · '
              'js_injection=$jsInjection · relays=$activeRelays · '
              'running=$runningProfiles · captures=$storedCaptures',
        ),
      );
    }

    // API-02: /api/v1/engines/status
    if (!enginesOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-02',
          layer: 'C++20 prismd',
          name: 'Verified Engine Registry (/api/v1/engines/status)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${enginesOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> e = enginesOut.data!;
      final bool stockFaking = e['stock_chrome_faking'] == true;
      final List<dynamic> enginesList = e['engines'] is List<dynamic>
          ? e['engines'] as List<dynamic>
          : (e['installed'] is List<dynamic>
              ? e['installed'] as List<dynamic>
              : const <dynamic>[]);
      final int installedCount =
          e['installed_count'] != null ? _asInt(e['installed_count']) : enginesList.length;
      int verifiedCount = 0;
      for (final dynamic item in enginesList) {
        if (item is Map<String, dynamic>) {
          if (item['integrity_valid'] == true || item['verified'] == true) {
            verifiedCount++;
          }
        }
      }
      final bool enginesReady =
          !stockFaking && installedCount > 0 && verifiedCount == enginesList.length;
      checks.add(
        _DiagCheck(
          id: 'API-02',
          layer: 'C++20 prismd',
          name: 'Verified Engine Registry (/api/v1/engines/status)',
          status: enginesReady ? _DiagStatus.pass : _DiagStatus.warn,
          detail: installedCount == 0
              ? '0 SHA-256 verified engine binaries registered (stock_chrome_faking=$stockFaking)'
              : '$installedCount registered · $verifiedCount SHA-256 integrity verified · '
                  'stock_chrome_faking=$stockFaking',
        ),
      );
    }

    // API-03: /api/v1/processes
    if (!processesOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-03',
          layer: 'C++20 prismd',
          name: 'Managed Browser Processes (/api/v1/processes)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${processesOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> p = processesOut.data!;
      final List<dynamic> procList = p['processes'] is List<dynamic>
          ? p['processes'] as List<dynamic>
          : const <dynamic>[];
      final int count = p['count'] != null ? _asInt(p['count']) : procList.length;
      final List<String> summaries = <String>[];
      for (final dynamic item in procList.take(3)) {
        if (item is Map<String, dynamic>) {
          final String pid = (item['pid'] ?? '?').toString();
          final String prof = (item['profile_id'] ?? '?').toString();
          final int port = _asInt(item['proxy_port']);
          summaries.add(port > 0 ? '$prof(pid=$pid, proxy=:$port)' : '$prof(pid=$pid)');
        }
      }
      checks.add(
        _DiagCheck(
          id: 'API-03',
          layer: 'C++20 prismd',
          name: 'Managed Browser Processes (/api/v1/processes)',
          status: _DiagStatus.pass,
          detail: count == 0
              ? '0 active managed browser processes'
              : '$count active process${count == 1 ? "" : "es"}: ${summaries.join(", ")}'
                  '${procList.length > 3 ? " (+${procList.length - 3} more)" : ""}',
        ),
      );
    }

    // API-04: /api/v1/audit-logs
    bool? logsChainValid;
    if (!auditLogsOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-04',
          layer: 'C++20 prismd',
          name: 'SHA-256 Audit Ledger (/api/v1/audit-logs)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${auditLogsOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> a = auditLogsOut.data!;
      final List<dynamic> entries = a['entries'] is List<dynamic>
          ? a['entries'] as List<dynamic>
          : const <dynamic>[];
      final int count = a['count'] != null ? _asInt(a['count']) : entries.length;
      final bool chainValid = a['chain_valid'] == true;
      logsChainValid = chainValid;
      String latestNote = '';
      if (entries.isNotEmpty && entries.last is Map<String, dynamic>) {
        final Map<String, dynamic> last = entries.last as Map<String, dynamic>;
        final String seq = (last['seq'] ?? '?').toString();
        final String evt = (last['event'] ?? 'event').toString();
        latestNote = ' · latest #$seq ($evt)';
      }
      checks.add(
        _DiagCheck(
          id: 'API-04',
          layer: 'C++20 prismd',
          name: 'SHA-256 Audit Ledger (/api/v1/audit-logs)',
          status: chainValid ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$count recent entries · chain_valid=$chainValid$latestNote',
        ),
      );
    }

    // API-05: /api/v1/audit-logs/verify
    bool? verifyChainValid;
    if (!auditVerifyOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-05',
          layer: 'C++20 prismd',
          name: 'SHA-256 Audit Chain Verification (/api/v1/audit-logs/verify)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${auditVerifyOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> v = auditVerifyOut.data!;
      final bool chainValid = v['chain_valid'] == true;
      verifyChainValid = chainValid;
      final String platform = (v['platform'] ?? Platform.operatingSystem).toString();
      checks.add(
        _DiagCheck(
          id: 'API-05',
          layer: 'C++20 prismd',
          name: 'SHA-256 Audit Chain Verification (/api/v1/audit-logs/verify)',
          status: chainValid ? _DiagStatus.pass : _DiagStatus.warn,
          detail: chainValid
              ? 'SHA-256 hash chain verified intact (platform=$platform)'
              : 'SHA-256 hash chain FAILED integrity check (platform=$platform)',
        ),
      );
    }

    // API-06: /api/v1/privacy/rfp-isolation-status
    if (!rfpOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-06',
          layer: 'C++20 prismd',
          name: 'RFP & First-Party Isolation (/api/v1/privacy/rfp-isolation-status)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${rfpOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> r = rfpOut.data!;
      final bool fpi = r['first_party_isolation_enforced'] == true;
      final bool letterboxing = r['letterboxing_enabled'] == true;
      final int stepX = _asInt(r['letterbox_step_x']);
      final int stepY = _asInt(r['letterbox_step_y']);
      final bool rafCoarsened = r['raf_timing_coarsened'] == true;
      final bool fontIso = r['cross_os_font_isolation'] == true;
      final int totalProfiles = _asInt(r['total_profiles']);
      final int isolatedProfiles = _asInt(r['isolated_profiles']);
      final double coveragePct = _asDouble(r['isolation_coverage_pct']);
      final bool rfpHealthy = fpi &&
          letterboxing &&
          rafCoarsened &&
          fontIso &&
          (totalProfiles == 0 || isolatedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-06',
          layer: 'C++20 prismd',
          name: 'RFP & First-Party Isolation (/api/v1/privacy/rfp-isolation-status)',
          status: rfpHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: 'FPI=$fpi · letterbox=${stepX}x$stepY ($letterboxing) · '
              'rAF_coarsened=$rafCoarsened · font_isolation=$fontIso · '
              '$isolatedProfiles/$totalProfiles profiles '
              '(${coveragePct.toStringAsFixed(1)}%)',
        ),
      );
    }

    // API-07: /api/v1/relays/pool-diagnostics
    if (!relayPoolOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-07',
          layer: 'C++20 prismd',
          name: 'Relay Pool Diagnostics (/api/v1/relays/pool-diagnostics)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${relayPoolOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> rp = relayPoolOut.data!;
      final int totalProfiles = _asInt(rp['total_profiles']);
      final int proxyBound = _asInt(rp['proxy_bound_profiles']);
      final int directProfiles = _asInt(rp['direct_profiles']);
      final int activeRelays = _asInt(rp['active_relays']);
      final bool loopbackOnly = rp['loopback_only_bind'] == true;
      final bool dnsLeakGuard = rp['dns_leak_guard_enforced'] == true;
      final double coveragePct = _asDouble(rp['proxy_coverage_pct']);
      final bool relayHealthy = loopbackOnly && dnsLeakGuard;
      checks.add(
        _DiagCheck(
          id: 'API-07',
          layer: 'C++20 prismd',
          name: 'Relay Pool Diagnostics (/api/v1/relays/pool-diagnostics)',
          status: relayHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$activeRelays active relays · '
              '$proxyBound/$totalProfiles proxy-bound ($directProfiles direct, '
              '${coveragePct.toStringAsFixed(1)}%) · '
              'loopback_only=$loopbackOnly · dns_leak_guard=$dnsLeakGuard',
        ),
      );
    }

    // API-08: /api/v1/privacy/cookie-isolation-audit
    if (!cookieAuditOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-08',
          layer: 'C++20 prismd',
          name: 'Cookie Jar Isolation Audit (/api/v1/privacy/cookie-isolation-audit)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${cookieAuditOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> c = cookieAuditOut.data!;
      final bool dbPartitioned = c['per_profile_db_partitioned'] == true;
      final bool fpiJar = c['first_party_cookie_jar_enforced'] == true;
      final bool keyWrapped = c['portable_cookie_key_wrapped'] == true;
      final int totalProfiles = _asInt(c['total_profiles']);
      final int isolatedJars = _asInt(c['isolated_cookie_jars']);
      final double pct = _asDouble(c['isolation_compliance_pct']);
      final bool cookieHealthy = dbPartitioned &&
          fpiJar &&
          keyWrapped &&
          (totalProfiles == 0 || isolatedJars == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-08',
          layer: 'C++20 prismd',
          name: 'Cookie Jar Isolation Audit (/api/v1/privacy/cookie-isolation-audit)',
          status: cookieHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$isolatedJars/$totalProfiles isolated jars '
              '(${pct.toStringAsFixed(1)}%) · db_partitioned=$dbPartitioned · '
              'fpi_jar=$fpiJar · key_wrapped=$keyWrapped',
        ),
      );
    }

    // API-09: /api/v1/vault/rotation-plan
    if (!vaultRotationOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-09',
          layer: 'C++20 prismd',
          name: 'Vault Key Rotation Plan (/api/v1/vault/rotation-plan)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${vaultRotationOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> vr = vaultRotationOut.data!;
      final String cipher = (vr['active_cipher'] ?? 'unknown').toString();
      final String kdf = (vr['active_kdf'] ?? 'unknown').toString();
      final bool zeroDowntime = vr['zero_downtime_supported'] == true;
      final int totalProfiles = _asInt(vr['total_profiles']);
      final int totalSnapshots = _asInt(vr['total_snapshots']);
      final int batchSize = _asInt(vr['recommended_batch_size']);
      final int estimatedBatches = _asInt(vr['estimated_batches']);
      final bool rotationHealthy =
          zeroDowntime && cipher.isNotEmpty && kdf.isNotEmpty;
      checks.add(
        _DiagCheck(
          id: 'API-09',
          layer: 'C++20 prismd',
          name: 'Vault Key Rotation Plan (/api/v1/vault/rotation-plan)',
          status: rotationHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$cipher ($kdf) · zero_downtime=$zeroDowntime · '
              '$totalProfiles profiles, $totalSnapshots snapshots · '
              '$estimatedBatches batch${estimatedBatches == 1 ? "" : "es"} '
              '@ size $batchSize',
        ),
      );
    }

    // API-10: /api/v1/privacy/dns-partition-audit
    if (!dnsPartitionOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-10',
          layer: 'C++20 prismd',
          name: 'DNS Partition Audit (/api/v1/privacy/dns-partition-audit)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${dnsPartitionOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> d = dnsPartitionOut.data!;
      final bool cacheIsolated = d['per_profile_dns_cache_isolated'] == true;
      final bool tunnelEnforced = d['proxy_tunnel_dns_enforced'] == true;
      final bool fallbackDisabled = d['host_os_dns_fallback_disabled'] == true;
      final int totalProfiles = _asInt(d['total_profiles']);
      final int tunneledProfiles = _asInt(d['proxy_tunneled_profiles']);
      final int activeRelays = _asInt(d['active_relays']);
      final double coveragePct = _asDouble(d['dns_isolation_coverage_pct']);
      final bool dnsHealthy = cacheIsolated &&
          tunnelEnforced &&
          fallbackDisabled &&
          (totalProfiles == 0 || coveragePct >= 100.0);
      checks.add(
        _DiagCheck(
          id: 'API-10',
          layer: 'C++20 prismd',
          name: 'DNS Partition Audit (/api/v1/privacy/dns-partition-audit)',
          status: dnsHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$tunneledProfiles/$totalProfiles proxy-tunneled · '
              '$activeRelays active relay${activeRelays == 1 ? "" : "s"} '
              '(${coveragePct.toStringAsFixed(1)}% DNS isolation) · '
              'cache_isolated=$cacheIsolated · tunnel_dns=$tunnelEnforced · '
              'host_fallback_disabled=$fallbackDisabled',
        ),
      );
    }

    // API-11: /api/v1/engine/shader-coherence-status
    if (!shaderCoherenceOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-11',
          layer: 'C++20 prismd',
          name: 'Shader & Audio Coherence (/api/v1/engine/shader-coherence-status)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${shaderCoherenceOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> sc = shaderCoherenceOut.data!;
      final bool webgl2Anchored = sc['webgl2_precision_anchored'] == true;
      final bool canvasDeterministic = sc['canvas_warmup_deterministic'] == true;
      final bool webaudioFloor = sc['webaudio_fft_floor_enforced'] == true;
      final int totalAnchors = _asInt(sc['total_anchors']);
      final int d3d11 = _asInt(sc['d3d11_anchors']);
      final int metal = _asInt(sc['metal_anchors']);
      final int vulkan = _asInt(sc['vulkan_anchors']);
      final int opengl = _asInt(sc['opengl_anchors']);
      final int totalProfiles = _asInt(sc['total_profiles']);
      final bool shaderHealthy = webgl2Anchored &&
          canvasDeterministic &&
          webaudioFloor &&
          totalAnchors > 0;
      checks.add(
        _DiagCheck(
          id: 'API-11',
          layer: 'C++20 prismd',
          name: 'Shader & Audio Coherence (/api/v1/engine/shader-coherence-status)',
          status: shaderHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$totalAnchors anchors (D3D11=$d3d11, Metal=$metal, '
              'Vulkan=$vulkan, OpenGL=$opengl) · $totalProfiles profiles · '
              'webgl2_precision=$webgl2Anchored · '
              'canvas_warmup=$canvasDeterministic · '
              'webaudio_fft_floor=$webaudioFloor',
        ),
      );
    }

    // API-12: /api/v1/privacy/storage-partition-audit
    if (!storagePartitionOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-12',
          layer: 'C++20 prismd',
          name: 'Storage Partition Audit (/api/v1/privacy/storage-partition-audit)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${storagePartitionOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> sp = storagePartitionOut.data!;
      final bool fpiKey = sp['fpi_storage_key_enforced'] == true;
      final bool broadcastIsolated = sp['broadcast_channel_isolated'] == true;
      final bool sharedWorkerIsolated = sp['shared_worker_isolated'] == true;
      final bool webLocksIsolated = sp['web_locks_isolated'] == true;
      final bool quotaBucketing = sp['quota_gib_bucketing_enabled'] == true;
      final int totalProfiles = _asInt(sp['total_profiles']);
      final int partitionedProfiles = _asInt(sp['partitioned_profiles']);
      final double coveragePct = _asDouble(sp['partition_coverage_pct']);
      final bool storageHealthy = fpiKey &&
          broadcastIsolated &&
          sharedWorkerIsolated &&
          webLocksIsolated &&
          quotaBucketing &&
          (totalProfiles == 0 || partitionedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-12',
          layer: 'C++20 prismd',
          name: 'Storage Partition Audit (/api/v1/privacy/storage-partition-audit)',
          status: storageHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$partitionedProfiles/$totalProfiles partitioned '
              '(${coveragePct.toStringAsFixed(1)}%) · '
              'fpi_key=$fpiKey · broadcast=$broadcastIsolated · '
              'shared_worker=$sharedWorkerIsolated · '
              'web_locks=$webLocksIsolated · '
              'quota_bucketing=$quotaBucketing',
        ),
      );
    }

    // API-13: /api/v1/privacy/tls-partition-status
    if (!tlsPartitionOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-13',
          layer: 'C++20 prismd',
          name: 'TLS & QUIC Partition Status (/api/v1/privacy/tls-partition-status)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${tlsPartitionOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> tp = tlsPartitionOut.data!;
      final bool sessionTicket = tp['session_ticket_fpi_isolated'] == true;
      final bool ocspCache = tp['ocsp_cache_isolated'] == true;
      final bool clientCert = tp['client_cert_cache_isolated'] == true;
      final bool quicCoalescing = tp['quic_coalescing_isolated'] == true;
      final int totalProfiles = _asInt(tp['total_profiles']);
      final int activeRelays = _asInt(tp['active_relays']);
      final double coveragePct = _asDouble(tp['tls_isolation_coverage_pct']);
      final bool tlsHealthy = sessionTicket &&
          ocspCache &&
          clientCert &&
          quicCoalescing &&
          (totalProfiles == 0 || coveragePct >= 100.0);
      checks.add(
        _DiagCheck(
          id: 'API-13',
          layer: 'C++20 prismd',
          name: 'TLS & QUIC Partition Status (/api/v1/privacy/tls-partition-status)',
          status: tlsHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$totalProfiles profile${totalProfiles == 1 ? "" : "s"} · '
              '$activeRelays active relay${activeRelays == 1 ? "" : "s"} '
              '(${coveragePct.toStringAsFixed(1)}% TLS isolation) · '
              'session_ticket=$sessionTicket · ocsp=$ocspCache · '
              'client_cert=$clientCert · quic_coalescing=$quicCoalescing',
        ),
      );
    }

    // API-14: /api/v1/engines/patch-summary (v0.1.0-alpha.90 engine readiness)
    if (!enginePatchOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-14',
          layer: 'C++20 prismd',
          name: 'Engine Patch Series ($_targetReleaseTag /api/v1/engines/patch-summary)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${enginePatchOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> ep = enginePatchOut.data!;
      final int chromiumPatches = _asInt(ep['chromium_patches']);
      final int geckoPatches = _asInt(ep['gecko_patches']);
      final int totalPatches = ep['total_patches'] != null
          ? _asInt(ep['total_patches'])
          : chromiumPatches + geckoPatches;
      final bool chromiumPresent = ep['chromium_series_present'] == true;
      final bool geckoPresent = ep['gecko_series_present'] == true;
      final bool patchReady = chromiumPresent &&
          geckoPresent &&
          chromiumPatches >= _expectedChromiumPatches &&
          geckoPatches >= _expectedGeckoPatches &&
          totalPatches >= _expectedTotalPatches;
      checks.add(
        _DiagCheck(
          id: 'API-14',
          layer: 'C++20 prismd',
          name: 'Engine Patch Series ($_targetReleaseTag /api/v1/engines/patch-summary)',
          status: patchReady ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$totalPatches/$_expectedTotalPatches patches verified '
              '(Chromium M159=$chromiumPatches/$_expectedChromiumPatches, '
              'Gecko 159=$geckoPatches/$_expectedGeckoPatches) · '
              'series_present=($chromiumPresent/$geckoPresent)',
        ),
      );
    }

    // API-15: /api/v1/anchors/screen-summary (ScreenDetails & viewport isolation)
    if (!anchorScreenOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-15',
          layer: 'C++20 prismd',
          name: 'Anchored Screen Isolation (/api/v1/anchors/screen-summary)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${anchorScreenOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> sc = anchorScreenOut.data!;
      final int totalAnchors = _asInt(sc['total_anchors']);
      final int uniqueResolutions = _asInt(sc['unique_resolutions']);
      final int uniqueDprs = _asInt(sc['unique_dprs']);
      final bool screenReady =
          totalAnchors > 0 && uniqueResolutions > 0 && uniqueDprs > 0;
      checks.add(
        _DiagCheck(
          id: 'API-15',
          layer: 'C++20 prismd',
          name: 'Anchored Screen Isolation (/api/v1/anchors/screen-summary)',
          status: screenReady ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$totalAnchors display-anchored profiles · '
              '$uniqueResolutions resolutions · $uniqueDprs DPR tiers',
        ),
      );
    }

    // API-16: /api/v1/privacy/network-header-coherence
    if (!networkHeaderOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-16',
          layer: 'C++20 prismd',
          name: 'Network Header Coherence (/api/v1/privacy/network-header-coherence)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${networkHeaderOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> nh = networkHeaderOut.data!;
      final bool acceptLang = nh['accept_language_rfp_normalized'] == true;
      final bool refererTrimmed = nh['referer_strict_trimmed'] == true;
      final bool clientHints = nh['client_hints_os_coherent'] == true;
      final bool wsSseIsolated = nh['websocket_sse_fpi_isolated'] == true;
      final int totalProfiles = _asInt(nh['total_profiles']);
      final int coherentProfiles = _asInt(nh['coherent_profiles']);
      final double coveragePct = _asDouble(nh['coherence_coverage_pct']);
      final bool nhHealthy = acceptLang &&
          refererTrimmed &&
          clientHints &&
          wsSseIsolated &&
          (totalProfiles == 0 || coherentProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-16',
          layer: 'C++20 prismd',
          name: 'Network Header Coherence (/api/v1/privacy/network-header-coherence)',
          status: nhHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$coherentProfiles/$totalProfiles coherent '
              '(${coveragePct.toStringAsFixed(1)}%) · '
              'accept_lang_rfp=$acceptLang · referer_trim=$refererTrimmed · '
              'client_hints_os=$clientHints · ws_sse_fpi=$wsSseIsolated',
        ),
      );
    }

    // API-17: /api/v1/privacy/media-surface-isolation
    if (!mediaSurfaceOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-17',
          layer: 'C++20 prismd',
          name: 'Media Surface Isolation (/api/v1/privacy/media-surface-isolation)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${mediaSurfaceOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> ms = mediaSurfaceOut.data!;
      final bool audioSinkId = ms['audio_sinkid_isolated'] == true;
      final bool batteryVibration = ms['battery_vibration_suppressed'] == true;
      final bool wakeLockEyeDropper = ms['wake_lock_eyedropper_guarded'] == true;
      final bool webrtcRtp = ms['webrtc_rtp_order_anchored'] == true;
      final int totalProfiles = _asInt(ms['total_profiles']);
      final int isolatedProfiles = _asInt(ms['isolated_profiles']);
      final double coveragePct = _asDouble(ms['isolation_coverage_pct']);
      final bool msHealthy = audioSinkId &&
          batteryVibration &&
          wakeLockEyeDropper &&
          webrtcRtp &&
          (totalProfiles == 0 || isolatedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-17',
          layer: 'C++20 prismd',
          name: 'Media Surface Isolation (/api/v1/privacy/media-surface-isolation)',
          status: msHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$isolatedProfiles/$totalProfiles isolated '
              '(${coveragePct.toStringAsFixed(1)}%) · '
              'audio_sinkid=$audioSinkId · battery_vibration=$batteryVibration · '
              'wake_lock_eyedropper=$wakeLockEyeDropper · webrtc_rtp=$webrtcRtp',
        ),
      );
    }

    // API-18: /api/v1/engine/canvas-webgpu-coherence
    if (!canvasWebGpuOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-18',
          layer: 'C++20 prismd',
          name: 'Canvas & WebGPU Coherence (/api/v1/engine/canvas-webgpu-coherence)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${canvasWebGpuOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> cw = canvasWebGpuOut.data!;
      final bool colorSpace = cw['color_space_anchored'] == true;
      final bool pngFilter = cw['png_filter_deterministic'] == true;
      final bool tsCoarsened = cw['webgpu_timestamp_coarsened'] == true;
      final int tsBucketUs = _asInt(cw['webgpu_timestamp_bucket_us']);
      final bool canvasFormat = cw['preferred_canvas_format_anchored'] == true;
      final int totalProfiles = _asInt(cw['total_profiles']);
      final int coherentProfiles = _asInt(cw['coherent_profiles']);
      final double coveragePct = _asDouble(cw['coherence_coverage_pct']);
      final bool cwHealthy = colorSpace &&
          pngFilter &&
          tsCoarsened &&
          tsBucketUs > 0 &&
          canvasFormat &&
          (totalProfiles == 0 || coherentProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-18',
          layer: 'C++20 prismd',
          name: 'Canvas & WebGPU Coherence (/api/v1/engine/canvas-webgpu-coherence)',
          status: cwHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$coherentProfiles/$totalProfiles coherent '
              '(${coveragePct.toStringAsFixed(1)}%) · '
              'color_space=$colorSpace · png_filter=$pngFilter · '
              'webgpu_ts=$tsCoarsened (${tsBucketUs}us) · '
              'canvas_format=$canvasFormat',
        ),
      );
    }

    // API-19: /api/v1/vault/zero-knowledge-audit
    if (!vaultZeroKnowledgeOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-19',
          layer: 'C++20 prismd',
          name: 'Vault Zero-Knowledge Audit (/api/v1/vault/zero-knowledge-audit)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${vaultZeroKnowledgeOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> zk = vaultZeroKnowledgeOut.data!;
      final String cipher = (zk['cipher'] ?? 'unknown').toString();
      final String kdf = (zk['kdf'] ?? 'unknown').toString();
      final bool zeroPlaintext = zk['zero_plaintext_at_rest'] == true;
      final bool localCustody = zk['local_key_custody_only'] == true;
      final bool aeadVerified = zk['aead_tag_verified'] == true;
      final int auditedProfiles = _asInt(zk['audited_profiles']);
      final int auditedSnapshots = _asInt(zk['audited_snapshots']);
      final double scorePct = _asDouble(zk['compliance_score_pct']);
      final bool zkHealthy = cipher.isNotEmpty &&
          kdf.isNotEmpty &&
          zeroPlaintext &&
          localCustody &&
          aeadVerified &&
          scorePct >= 100.0;
      checks.add(
        _DiagCheck(
          id: 'API-19',
          layer: 'C++20 prismd',
          name: 'Vault Zero-Knowledge Audit (/api/v1/vault/zero-knowledge-audit)',
          status: zkHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$cipher ($kdf) · ${scorePct.toStringAsFixed(1)}% score · '
              '$auditedProfiles profiles, $auditedSnapshots snapshots · '
              'zero_plaintext=$zeroPlaintext · local_custody=$localCustody · '
              'aead_verified=$aeadVerified',
        ),
      );
    }

    // API-20: /api/v1/privacy/webrtc-leak-audit
    if (!webRtcLeakOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-20',
          layer: 'C++20 prismd',
          name: 'WebRTC Leak Audit (/api/v1/privacy/webrtc-leak-audit)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${webRtcLeakOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> wla = webRtcLeakOut.data!;
      final bool lanBlocked = wla['private_lan_ip_blocked'] == true;
      final bool mdnsStripped = wla['mdns_local_host_stripped'] == true;
      final bool iceEphemeral = wla['ephemeral_ice_ufrag_enforced'] == true;
      final int totalProfiles = _asInt(wla['total_profiles']);
      final int proxyProtected = _asInt(wla['proxy_protected_profiles']);
      final int activeRelays = _asInt(wla['active_relays']);
      final double protectionPct = _asDouble(wla['leak_protection_pct']);
      final bool wlaHealthy = lanBlocked &&
          mdnsStripped &&
          iceEphemeral &&
          (totalProfiles == 0 || proxyProtected == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-20',
          layer: 'C++20 prismd',
          name: 'WebRTC Leak Audit (/api/v1/privacy/webrtc-leak-audit)',
          status: wlaHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$proxyProtected/$totalProfiles proxy-protected · '
              '$activeRelays active relay${activeRelays == 1 ? "" : "s"} '
              '(${protectionPct.toStringAsFixed(1)}% leak protection) · '
              'lan_ip_blocked=$lanBlocked · mdns_stripped=$mdnsStripped · '
              'ephemeral_ice_ufrag=$iceEphemeral',
        ),
      );
    }

    // API-21: /api/v1/privacy/locale-sensor-coherence
    if (!localeSensorOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-21',
          layer: 'C++20 prismd',
          name: 'Locale & Sensor Coherence (/api/v1/privacy/locale-sensor-coherence)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${localeSensorOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> lsc = localeSensorOut.data!;
      final bool bcp47Tz = lsc['bcp47_timezone_coherent'] == true;
      final bool touchClamped = lsc['desktop_touch_points_clamped'] == true;
      final bool motionBlocked = lsc['desktop_motion_sensors_blocked'] == true;
      final bool mediaMasked = lsc['media_device_labels_masked'] == true;
      final int totalProfiles = _asInt(lsc['total_profiles']);
      final int coherentProfiles = _asInt(lsc['coherent_profiles']);
      final double coveragePct = _asDouble(lsc['coherence_coverage_pct']);
      final bool lscHealthy = bcp47Tz &&
          touchClamped &&
          motionBlocked &&
          mediaMasked &&
          (totalProfiles == 0 || coherentProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-21',
          layer: 'C++20 prismd',
          name: 'Locale & Sensor Coherence (/api/v1/privacy/locale-sensor-coherence)',
          status: lscHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$coherentProfiles/$totalProfiles coherent '
              '(${coveragePct.toStringAsFixed(1)}%) · '
              'bcp47_tz=$bcp47Tz · touch_clamped=$touchClamped · '
              'motion_blocked=$motionBlocked · media_labels_masked=$mediaMasked',
        ),
      );
    }

    // API-22: /api/v1/privacy/webcodecs-peripheral-guard
    if (!webCodecsPeripheralOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-22',
          layer: 'C++20 prismd',
          name: 'WebCodecs & Peripheral Guard (/api/v1/privacy/webcodecs-peripheral-guard)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${webCodecsPeripheralOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> wpg = webCodecsPeripheralOut.data!;
      final bool clamped = wpg['webcodecs_concurrency_clamped'] == true;
      final int maxDecoders = _asInt(wpg['max_concurrent_decoders']);
      final bool peripheralBlocked =
          wpg['peripheral_apis_blocked_by_default'] == true;
      final bool btSuppressed = wpg['bluetooth_discovery_suppressed'] == true;
      final int totalProfiles = _asInt(wpg['total_profiles']);
      final int guardedProfiles = _asInt(wpg['guarded_profiles']);
      final double coveragePct = _asDouble(wpg['guard_coverage_pct']);
      final bool wpgHealthy = clamped &&
          maxDecoders > 0 &&
          peripheralBlocked &&
          btSuppressed &&
          (totalProfiles == 0 || guardedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-22',
          layer: 'C++20 prismd',
          name: 'WebCodecs & Peripheral Guard (/api/v1/privacy/webcodecs-peripheral-guard)',
          status: wpgHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$guardedProfiles/$totalProfiles guarded '
              '(${coveragePct.toStringAsFixed(1)}%) · '
              'webcodecs_clamped=$clamped (max_decoders=$maxDecoders) · '
              'peripheral_blocked=$peripheralBlocked · '
              'bt_suppressed=$btSuppressed',
        ),
      );
    }

    // API-23: /api/v1/privacy/fpi-network-summary
    if (!fpiNetworkOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-23',
          layer: 'C++20 prismd',
          name: 'FPI Network Summary (/api/v1/privacy/fpi-network-summary)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${fpiNetworkOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> fns = fpiNetworkOut.data!;
      final bool dnsPrefetch = fns['dns_prefetch_isolated'] == true;
      final bool http3Grease = fns['http3_grease_coherent'] == true;
      final bool cspPartitioned = fns['csp_reporting_partitioned'] == true;
      final bool adTopics = fns['ad_topics_suppressed'] == true;
      final bool storageAccess = fns['storage_access_strict'] == true;
      final int totalProfiles = _asInt(fns['total_profiles']);
      final int activeRelays = _asInt(fns['active_relays']);
      final double fpiPct = _asDouble(fns['fpi_compliance_pct']);
      final bool fnsHealthy = dnsPrefetch &&
          http3Grease &&
          cspPartitioned &&
          adTopics &&
          storageAccess &&
          (totalProfiles == 0 || fpiPct >= 100.0);
      checks.add(
        _DiagCheck(
          id: 'API-23',
          layer: 'C++20 prismd',
          name: 'FPI Network Summary (/api/v1/privacy/fpi-network-summary)',
          status: fnsHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$totalProfiles profile${totalProfiles == 1 ? "" : "s"} · '
              '$activeRelays active relay${activeRelays == 1 ? "" : "s"} '
              '(${fpiPct.toStringAsFixed(1)}% FPI network) · '
              'dns_prefetch=$dnsPrefetch · h3_grease=$http3Grease · '
              'csp=$cspPartitioned · ad_topics=$adTopics · '
              'storage_access=$storageAccess',
        ),
      );
    }

    // API-24: /api/v1/privacy/timing-precision-audit
    if (!timingPrecisionOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-24',
          layer: 'C++20 prismd',
          name: 'Timing Precision Audit (/api/v1/privacy/timing-precision-audit)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${timingPrecisionOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> tpa = timingPrecisionOut.data!;
      final bool timerCoarsened = tpa['timer_coarsening_enabled'] == true;
      final int resolutionUs = _asInt(tpa['performance_now_resolution_us']);
      final bool sabIsolated = tpa['shared_array_buffer_isolated'] == true;
      final bool deterministicJitter =
          tpa['deterministic_jitter_per_profile'] == true;
      final int totalProfiles = _asInt(tpa['total_profiles']);
      final int auditedProfiles = _asInt(tpa['audited_profiles']);
      final double coveragePct = _asDouble(tpa['coverage_pct']);
      final bool tpaHealthy = timerCoarsened &&
          resolutionUs > 0 &&
          sabIsolated &&
          deterministicJitter &&
          (totalProfiles == 0 || auditedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-24',
          layer: 'C++20 prismd',
          name: 'Timing Precision Audit (/api/v1/privacy/timing-precision-audit)',
          status: tpaHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$auditedProfiles/$totalProfiles audited '
              '(${coveragePct.toStringAsFixed(1)}%) · '
              'timer_coarsened=$timerCoarsened (${resolutionUs}us) · '
              'sab_isolated=$sabIsolated · '
              'deterministic_jitter=$deterministicJitter',
        ),
      );
    }

    // API-25: /api/v1/relays/circuit-isolation
    if (!relayCircuitOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-25',
          layer: 'C++20 prismd',
          name: 'Relay Circuit Isolation (/api/v1/relays/circuit-isolation)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${relayCircuitOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> rci = relayCircuitOut.data!;
      final bool circuitIsolated =
          rci['per_profile_circuit_isolation'] == true;
      final bool credRedaction = rci['credential_redaction_enforced'] == true;
      final int totalProfiles = _asInt(rci['total_profiles']);
      final int relayBacked = _asInt(rci['relay_backed_profiles']);
      final int directProfiles = _asInt(rci['direct_profiles']);
      final int isolatedCircuits = _asInt(rci['isolated_circuits']);
      final double coveragePct = _asDouble(rci['isolation_coverage_pct']);
      final bool rciHealthy = circuitIsolated &&
          credRedaction &&
          (totalProfiles == 0 || isolatedCircuits == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-25',
          layer: 'C++20 prismd',
          name: 'Relay Circuit Isolation (/api/v1/relays/circuit-isolation)',
          status: rciHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$isolatedCircuits/$totalProfiles isolated circuits '
              '(${coveragePct.toStringAsFixed(1)}%) · '
              'relay_backed=$relayBacked · direct=$directProfiles · '
              'per_profile_isolation=$circuitIsolated · '
              'credential_redaction=$credRedaction',
        ),
      );
    }

    // API-26: /api/v1/privacy/chips-bounce-isolation
    if (!chipsBounceOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-26',
          layer: 'C++20 prismd',
          name: 'CHIPS & Bounce Isolation (/api/v1/privacy/chips-bounce-isolation)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${chipsBounceOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> cbi = chipsBounceOut.data!;
      final bool chipsEnforced =
          cbi['chips_partitioned_cookies_enforced'] == true;
      final bool bouncePurge = cbi['bounce_tracking_purge_enabled'] == true;
      final bool bucketsIsolated = cbi['storage_buckets_isolated'] == true;
      final int totalProfiles = _asInt(cbi['total_profiles']);
      final int protectedProfiles = _asInt(cbi['protected_profiles']);
      final double coveragePct = _asDouble(cbi['protection_coverage_pct']);
      final bool cbiHealthy = chipsEnforced &&
          bouncePurge &&
          bucketsIsolated &&
          (totalProfiles == 0 || protectedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-26',
          layer: 'C++20 prismd',
          name: 'CHIPS & Bounce Isolation (/api/v1/privacy/chips-bounce-isolation)',
          status: cbiHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$protectedProfiles/$totalProfiles protected '
              '(${coveragePct.toStringAsFixed(1)}%) · '
              'chips_partitioned=$chipsEnforced · '
              'bounce_purge=$bouncePurge · '
              'storage_buckets=$bucketsIsolated',
        ),
      );
    }

    // API-27: /api/v1/vault/kdf-integrity
    if (!vaultKdfOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-27',
          layer: 'C++20 prismd',
          name: 'Vault KDF Integrity (/api/v1/vault/kdf-integrity)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${vaultKdfOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> vki = vaultKdfOut.data!;
      final bool aes256Gcm = vki['aes_256_gcm_enforced'] == true;
      final bool portableKeyIsolated =
          vki['portable_profile_key_isolated'] == true;
      final bool zeroPlaintext = vki['zero_plaintext_leakage'] == true;
      final int kdfMinIterations = _asInt(vki['kdf_min_iterations']);
      final int totalProfiles = _asInt(vki['total_profiles']);
      final int encryptedProfiles = _asInt(vki['encrypted_profiles']);
      final double coveragePct = _asDouble(vki['integrity_coverage_pct']);
      final bool vkiHealthy = aes256Gcm &&
          portableKeyIsolated &&
          zeroPlaintext &&
          kdfMinIterations >= 200000 &&
          (totalProfiles == 0 || encryptedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-27',
          layer: 'C++20 prismd',
          name: 'Vault KDF Integrity (/api/v1/vault/kdf-integrity)',
          status: vkiHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$encryptedProfiles/$totalProfiles encrypted '
              '(${coveragePct.toStringAsFixed(1)}%) · '
              'aes256_gcm=$aes256Gcm · '
              'kdf_min_iter=$kdfMinIterations · '
              'key_isolated=$portableKeyIsolated · '
              'zero_plaintext=$zeroPlaintext',
        ),
      );
    }

    // API-28: /api/v1/privacy/font-subframe-coherence
    if (!fontSubframeOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-28',
          layer: 'C++20 prismd',
          name: 'Font & Subframe Coherence (/api/v1/privacy/font-subframe-coherence)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${fontSubframeOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> fsc = fontSubframeOut.data!;
      final bool osBundledFonts = fsc['os_bundled_fonts_enforced'] == true;
      final int maxExposedFonts = _asInt(fsc['max_exposed_fonts']);
      final bool subframeCoarsened = fsc['subframe_commit_coarsened'] == true;
      final bool offscreenCanvasSeeded = fsc['offscreen_canvas_seeded'] == true;
      final int totalProfiles = _asInt(fsc['total_profiles']);
      final int coherentProfiles = _asInt(fsc['coherent_profiles']);
      final double coherencePct = _asDouble(fsc['coherence_pct']);
      final bool fscHealthy = osBundledFonts &&
          maxExposedFonts > 0 &&
          subframeCoarsened &&
          offscreenCanvasSeeded &&
          (totalProfiles == 0 || coherentProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-28',
          layer: 'C++20 prismd',
          name: 'Font & Subframe Coherence (/api/v1/privacy/font-subframe-coherence)',
          status: fscHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$coherentProfiles/$totalProfiles coherent '
              '(${coherencePct.toStringAsFixed(1)}%) · '
              'os_fonts=$osBundledFonts (max=$maxExposedFonts) · '
              'subframe_coarsened=$subframeCoarsened · '
              'offscreen_canvas=$offscreenCanvasSeeded',
        ),
      );
    }

    // API-29: /api/v1/privacy/network-ech-alps-status
    if (!networkEchAlpsOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-29',
          layer: 'C++20 prismd',
          name: 'Network ECH & ALPS Status (/api/v1/privacy/network-ech-alps-status)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${networkEchAlpsOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> nea = networkEchAlpsOut.data!;
      final bool echPartitioned = nea['ech_config_partitioned'] == true;
      final bool tlsAlpsCoherent = nea['tls_alps_coherent'] == true;
      final bool earlyHintsIsolated = nea['early_hints_103_isolated'] == true;
      final bool nelSuppressed = nea['nel_reporting_suppressed'] == true;
      final int totalProfiles = _asInt(nea['total_profiles']);
      final int isolatedProfiles = _asInt(nea['isolated_profiles']);
      final double isolationPct = _asDouble(nea['isolation_pct']);
      final bool neaHealthy = echPartitioned &&
          tlsAlpsCoherent &&
          earlyHintsIsolated &&
          nelSuppressed &&
          (totalProfiles == 0 || isolatedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-29',
          layer: 'C++20 prismd',
          name: 'Network ECH & ALPS Status (/api/v1/privacy/network-ech-alps-status)',
          status: neaHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$isolatedProfiles/$totalProfiles isolated '
              '(${isolationPct.toStringAsFixed(1)}%) · '
              'ech_partitioned=$echPartitioned · '
              'tls_alps=$tlsAlpsCoherent · '
              'early_hints_103=$earlyHintsIsolated · '
              'nel_suppressed=$nelSuppressed',
        ),
      );
    }

    // API-30: /api/v1/privacy/audio-webauthn-guard
    if (!audioWebAuthnOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-30',
          layer: 'C++20 prismd',
          name: 'Audio & WebAuthn Guard (/api/v1/privacy/audio-webauthn-guard)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${audioWebAuthnOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> awg = audioWebAuthnOut.data!;
      final bool biquadDeterministic = awg['biquad_coeff_deterministic'] == true;
      final bool compressorClamped = awg['compressor_reduction_clamped'] == true;
      final bool webAuthnPrfIsolated = awg['webauthn_prf_isolated'] == true;
      final bool mediaSessionCoarsened = awg['media_session_coarsened'] == true;
      final int totalProfiles = _asInt(awg['total_profiles']);
      final int guardedProfiles = _asInt(awg['guarded_profiles']);
      final double coveragePct = _asDouble(awg['guard_coverage_pct']);
      final bool awgHealthy = biquadDeterministic &&
          compressorClamped &&
          webAuthnPrfIsolated &&
          mediaSessionCoarsened &&
          (totalProfiles == 0 || guardedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-30',
          layer: 'C++20 prismd',
          name: 'Audio & WebAuthn Guard (/api/v1/privacy/audio-webauthn-guard)',
          status: awgHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$guardedProfiles/$totalProfiles guarded '
              '(${coveragePct.toStringAsFixed(1)}%) · '
              'biquad=$biquadDeterministic · '
              'compressor=$compressorClamped · '
              'webauthn_prf=$webAuthnPrfIsolated · '
              'media_session=$mediaSessionCoarsened',
        ),
      );
    }

    // API-31: /api/v1/privacy/cookiestore-sync-isolation
    if (!cookieStoreSyncOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-31',
          layer: 'C++20 prismd',
          name: 'CookieStore & Sync Isolation (/api/v1/privacy/cookiestore-sync-isolation)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${cookieStoreSyncOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> csi = cookieStoreSyncOut.data!;
      final bool cookieStoreFpi = csi['cookie_store_fpi_enforced'] == true;
      final bool backgroundSyncIsolated = csi['background_sync_isolated'] == true;
      final bool pushPartitioned = csi['push_subscription_partitioned'] == true;
      final bool dohBootstrapIsolated = csi['doh_bootstrap_isolated'] == true;
      final int totalProfiles = _asInt(csi['total_profiles']);
      final int isolatedProfiles = _asInt(csi['isolated_profiles']);
      final double coveragePct = _asDouble(csi['isolation_coverage_pct']);
      final bool csiHealthy = cookieStoreFpi &&
          backgroundSyncIsolated &&
          pushPartitioned &&
          dohBootstrapIsolated &&
          (totalProfiles == 0 || isolatedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-31',
          layer: 'C++20 prismd',
          name: 'CookieStore & Sync Isolation (/api/v1/privacy/cookiestore-sync-isolation)',
          status: csiHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$isolatedProfiles/$totalProfiles isolated '
              '(${coveragePct.toStringAsFixed(1)}%) · '
              'cookie_store_fpi=$cookieStoreFpi · '
              'bg_sync=$backgroundSyncIsolated · '
              'push=$pushPartitioned · '
              'doh_bootstrap=$dohBootstrapIsolated',
        ),
      );
    }

    // API-32: /api/v1/privacy/webgpu-pipeline-isolation
    if (!webgpuPipelineOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-32',
          layer: 'C++20 prismd',
          name: 'WebGPU Pipeline Isolation (/api/v1/privacy/webgpu-pipeline-isolation)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${webgpuPipelineOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> wpi = webgpuPipelineOut.data!;
      final bool pipelineCachePartitioned =
          wpi['pipeline_cache_partitioned'] == true;
      final bool wgslF32Deterministic = wpi['wgsl_f32_deterministic'] == true;
      final bool shaderWarmupIsolated = wpi['shader_warmup_isolated'] == true;
      final int totalProfiles = _asInt(wpi['total_profiles']);
      final int isolatedProfiles = _asInt(wpi['isolated_profiles']);
      final double isolationPct = _asDouble(wpi['isolation_pct']);
      final bool wpiHealthy = pipelineCachePartitioned &&
          wgslF32Deterministic &&
          shaderWarmupIsolated &&
          (totalProfiles == 0 || isolatedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-32',
          layer: 'C++20 prismd',
          name: 'WebGPU Pipeline Isolation (/api/v1/privacy/webgpu-pipeline-isolation)',
          status: wpiHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$isolatedProfiles/$totalProfiles isolated '
              '(${isolationPct.toStringAsFixed(1)}%) · '
              'pipeline_cache=$pipelineCachePartitioned · '
              'wgsl_f32=$wgslF32Deterministic · '
              'shader_warmup=$shaderWarmupIsolated',
        ),
      );
    }

    // API-33: /api/v1/privacy/letterbox-sctp-audit
    if (!letterboxSctpOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-33',
          layer: 'C++20 prismd',
          name: 'Letterbox & SCTP Audit (/api/v1/privacy/letterbox-sctp-audit)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${letterboxSctpOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> lsa = letterboxSctpOut.data!;
      final bool letterboxEnforced = lsa['letterbox_200x100_enforced'] == true;
      final bool containerQueryClamped = lsa['container_query_clamped'] == true;
      final bool wcoGeometryClamped = lsa['wco_geometry_clamped'] == true;
      final bool sctpGuarded = lsa['sctp_datachannel_guarded'] == true;
      final int totalProfiles = _asInt(lsa['total_profiles']);
      final int compliantProfiles = _asInt(lsa['compliant_profiles']);
      final double compliancePct = _asDouble(lsa['compliance_pct']);
      final bool lsaHealthy = letterboxEnforced &&
          containerQueryClamped &&
          wcoGeometryClamped &&
          sctpGuarded &&
          (totalProfiles == 0 || compliantProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-33',
          layer: 'C++20 prismd',
          name: 'Letterbox & SCTP Audit (/api/v1/privacy/letterbox-sctp-audit)',
          status: lsaHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$compliantProfiles/$totalProfiles compliant '
              '(${compliancePct.toStringAsFixed(1)}%) · '
              'letterbox_200x100=$letterboxEnforced · '
              'container_query=$containerQueryClamped · '
              'wco_geometry=$wcoGeometryClamped · '
              'sctp_datachannel=$sctpGuarded',
        ),
      );
    }

    // API-34: /api/v1/privacy/qpack-ticket-partition
    if (!qpackTicketOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-34',
          layer: 'C++20 prismd',
          name: 'QPACK & TLS Ticket Partition (/api/v1/privacy/qpack-ticket-partition)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${qpackTicketOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> qtp = qpackTicketOut.data!;
      final bool qpackTablePartitioned = qtp['qpack_table_partitioned'] == true;
      final bool tlsTicketFpiIsolated = qtp['tls_ticket_fpi_isolated'] == true;
      final bool webTransportMtuClamped = qtp['webtransport_mtu_clamped'] == true;
      final int totalProfiles = _asInt(qtp['total_profiles']);
      final int isolatedProfiles = _asInt(qtp['isolated_profiles']);
      final double isolationPct = _asDouble(qtp['isolation_pct']);
      final bool qtpHealthy = qpackTablePartitioned &&
          tlsTicketFpiIsolated &&
          webTransportMtuClamped &&
          (totalProfiles == 0 || isolatedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-34',
          layer: 'C++20 prismd',
          name: 'QPACK & TLS Ticket Partition (/api/v1/privacy/qpack-ticket-partition)',
          status: qtpHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$isolatedProfiles/$totalProfiles isolated '
              '(${isolationPct.toStringAsFixed(1)}%) · '
              'qpack_table=$qpackTablePartitioned · '
              'tls_ticket_fpi=$tlsTicketFpiIsolated · '
              'webtransport_mtu=$webTransportMtuClamped',
        ),
      );
    }

    // API-35: /api/v1/privacy/bfcache-ime-guard
    if (!bfcacheImeOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-35',
          layer: 'C++20 prismd',
          name: 'BFCache & IME Guard (/api/v1/privacy/bfcache-ime-guard)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${bfcacheImeOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> big = bfcacheImeOut.data!;
      final bool bfcacheCrossSiteEvicted = big['bfcache_cross_site_evicted'] == true;
      final bool prerenderFpiGuarded = big['prerender_fpi_guarded'] == true;
      final bool imeBoundsLetterboxed = big['ime_bounds_letterboxed'] == true;
      final bool virtualKeyboardClamped = big['virtual_keyboard_clamped'] == true;
      final int totalProfiles = _asInt(big['total_profiles']);
      final int guardedProfiles = _asInt(big['guarded_profiles']);
      final double guardPct = _asDouble(big['guard_pct']);
      final bool bigHealthy = bfcacheCrossSiteEvicted &&
          prerenderFpiGuarded &&
          imeBoundsLetterboxed &&
          virtualKeyboardClamped &&
          (totalProfiles == 0 || guardedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-35',
          layer: 'C++20 prismd',
          name: 'BFCache & IME Guard (/api/v1/privacy/bfcache-ime-guard)',
          status: bigHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$guardedProfiles/$totalProfiles guarded '
              '(${guardPct.toStringAsFixed(1)}%) · '
              'bfcache_evict=$bfcacheCrossSiteEvicted · '
              'prerender_fpi=$prerenderFpiGuarded · '
              'ime_bounds=$imeBoundsLetterboxed · '
              'virtual_keyboard=$virtualKeyboardClamped',
        ),
      );
    }

    // API-36: /api/v1/privacy/svcb-grease-guard
    if (!svcbGreaseOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-36',
          layer: 'C++20 prismd',
          name: 'SVCB/ECH Retry & HTTP/3 GREASE Guard (/api/v1/privacy/svcb-grease-guard)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${svcbGreaseOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> sgg = svcbGreaseOut.data!;
      final bool svcbEchRetryPartitioned = sgg['svcb_ech_retry_partitioned'] == true;
      final bool http3GreaseSeeded = sgg['http3_grease_seeded'] == true;
      final bool periodicBgSyncGated = sgg['periodic_bg_sync_gated'] == true;
      final int totalProfiles = _asInt(sgg['total_profiles']);
      final int protectedProfiles = _asInt(sgg['protected_profiles']);
      final double protectionPct = _asDouble(sgg['protection_pct']);
      final bool sggHealthy = svcbEchRetryPartitioned &&
          http3GreaseSeeded &&
          periodicBgSyncGated &&
          (totalProfiles == 0 || protectedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-36',
          layer: 'C++20 prismd',
          name: 'SVCB/ECH Retry & HTTP/3 GREASE Guard (/api/v1/privacy/svcb-grease-guard)',
          status: sggHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$protectedProfiles/$totalProfiles protected '
              '(${protectionPct.toStringAsFixed(1)}%) · '
              'svcb_ech_retry=$svcbEchRetryPartitioned · '
              'http3_grease=$http3GreaseSeeded · '
              'periodic_bg_sync=$periodicBgSyncGated',
        ),
      );
    }

    // API-37: /api/v1/privacy/broadcast-clipboard-guard
    if (!broadcastClipboardOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-37',
          layer: 'C++20 prismd',
          name: 'BroadcastChannel & Clipboard Guard (/api/v1/privacy/broadcast-clipboard-guard)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${broadcastClipboardOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> bcg = broadcastClipboardOut.data!;
      final bool broadcastChannelFpiIsolated =
          bcg['broadcast_channel_fpi_isolated'] == true;
      final bool clipboardCustomFormatGuarded =
          bcg['clipboard_custom_format_guarded'] == true;
      final bool canvasColorspaceAnchored =
          bcg['canvas_colorspace_anchored'] == true;
      final bool fullscreenLetterboxClamped =
          bcg['fullscreen_letterbox_clamped'] == true;
      final int totalProfiles = _asInt(bcg['total_profiles']);
      final int isolatedProfiles = _asInt(bcg['isolated_profiles']);
      final double isolationPct = _asDouble(bcg['isolation_pct']);
      final bool bcgHealthy = broadcastChannelFpiIsolated &&
          clipboardCustomFormatGuarded &&
          canvasColorspaceAnchored &&
          fullscreenLetterboxClamped &&
          (totalProfiles == 0 || isolatedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-37',
          layer: 'C++20 prismd',
          name: 'BroadcastChannel & Clipboard Guard (/api/v1/privacy/broadcast-clipboard-guard)',
          status: bcgHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$isolatedProfiles/$totalProfiles isolated '
              '(${isolationPct.toStringAsFixed(1)}%) · '
              'broadcast_fpi=$broadcastChannelFpiIsolated · '
              'clipboard_custom=$clipboardCustomFormatGuarded · '
              'canvas_colorspace=$canvasColorspaceAnchored · '
              'fullscreen_letterbox=$fullscreenLetterboxClamped',
        ),
      );
    }

    // API-38: /api/v1/privacy/http2-alpn-coherence
    if (!http2AlpnOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-38',
          layer: 'C++20 prismd',
          name: 'HTTP/2 Window & TLS ALPN Coherence (/api/v1/privacy/http2-alpn-coherence)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${http2AlpnOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> hac = http2AlpnOut.data!;
      final bool http2WindowAnchored = hac['http2_window_anchored'] == true;
      final bool tlsAlpnOrderValid = hac['tls_alpn_order_valid'] == true;
      final bool swNavPreloadFpiGated = hac['sw_nav_preload_fpi_gated'] == true;
      final int totalProfiles = _asInt(hac['total_profiles']);
      final int coherentProfiles = _asInt(hac['coherent_profiles']);
      final double coherencePct = _asDouble(hac['coherence_pct']);
      final bool hacHealthy = http2WindowAnchored &&
          tlsAlpnOrderValid &&
          swNavPreloadFpiGated &&
          (totalProfiles == 0 || coherentProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-38',
          layer: 'C++20 prismd',
          name: 'HTTP/2 Window & TLS ALPN Coherence (/api/v1/privacy/http2-alpn-coherence)',
          status: hacHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$coherentProfiles/$totalProfiles coherent '
              '(${coherencePct.toStringAsFixed(1)}%) · '
              'http2_window=$http2WindowAnchored · '
              'tls_alpn_order=$tlsAlpnOrderValid · '
              'sw_nav_preload=$swNavPreloadFpiGated',
        ),
      );
    }

    // API-39: /api/v1/privacy/pointer-viewport-guard
    if (!pointerViewportOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-39',
          layer: 'C++20 prismd',
          name: 'Pointer Lock & Visual Viewport Guard (/api/v1/privacy/pointer-viewport-guard)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${pointerViewportOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> pvg = pointerViewportOut.data!;
      final bool pointerLockCoarsened = pvg['pointer_lock_coarsened'] == true;
      final bool visualViewportLetterboxed =
          pvg['visual_viewport_letterboxed'] == true;
      final bool hdrDynamicRangeAnchored =
          pvg['hdr_dynamic_range_anchored'] == true;
      final bool indexedDbFpiBucketed = pvg['indexeddb_fpi_bucketed'] == true;
      final int totalProfiles = _asInt(pvg['total_profiles']);
      final int guardedProfiles = _asInt(pvg['guarded_profiles']);
      final double guardPct = _asDouble(pvg['guard_pct']);
      final bool pvgHealthy = pointerLockCoarsened &&
          visualViewportLetterboxed &&
          hdrDynamicRangeAnchored &&
          indexedDbFpiBucketed &&
          (totalProfiles == 0 || guardedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-39',
          layer: 'C++20 prismd',
          name: 'Pointer Lock & Visual Viewport Guard (/api/v1/privacy/pointer-viewport-guard)',
          status: pvgHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$guardedProfiles/$totalProfiles guarded '
              '(${guardPct.toStringAsFixed(1)}%) · '
              'pointer_lock=$pointerLockCoarsened · '
              'visual_viewport=$visualViewportLetterboxed · '
              'hdr_range=$hdrDynamicRangeAnchored · '
              'indexeddb_fpi=$indexedDbFpiBucketed',
        ),
      );
    }

    // API-40: /api/v1/privacy/quic-grease-coherence
    if (!quicGreaseOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-40',
          layer: 'C++20 prismd',
          name: 'QUIC Initial Padding & HTTP/3 GREASE Coherence (/api/v1/privacy/quic-grease-coherence)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${quicGreaseOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> qgc = quicGreaseOut.data!;
      final bool quicInitialPadded = qgc['quic_initial_padded'] == true;
      final bool http3GreaseAnchored = qgc['http3_grease_anchored'] == true;
      final bool fetchKeepaliveFpiPartitioned =
          qgc['fetch_keepalive_fpi_partitioned'] == true;
      final int totalProfiles = _asInt(qgc['total_profiles']);
      final int coherentProfiles = _asInt(qgc['coherent_profiles']);
      final double coherencePct = _asDouble(qgc['coherence_pct']);
      final bool qgcHealthy = quicInitialPadded &&
          http3GreaseAnchored &&
          fetchKeepaliveFpiPartitioned &&
          (totalProfiles == 0 || coherentProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-40',
          layer: 'C++20 prismd',
          name: 'QUIC Initial Padding & HTTP/3 GREASE Coherence (/api/v1/privacy/quic-grease-coherence)',
          status: qgcHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$coherentProfiles/$totalProfiles coherent '
              '(${coherencePct.toStringAsFixed(1)}%) · '
              'quic_initial_padded=$quicInitialPadded · '
              'http3_grease=$http3GreaseAnchored · '
              'fetch_keepalive_fpi=$fetchKeepaliveFpiPartitioned',
        ),
      );
    }

    // API-41: /api/v1/privacy/wasm-font-visibility-guard
    if (!wasmFontVisibilityOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-41',
          layer: 'C++20 prismd',
          name: 'Wasm Memory & Bundled Font Visibility Guard (/api/v1/privacy/wasm-font-visibility-guard)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${wasmFontVisibilityOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> wfv = wasmFontVisibilityOut.data!;
      final bool wasmMemoryPagesClamped =
          wfv['wasm_memory_pages_clamped'] == true;
      final bool bundledFontVisibilityEnforced =
          wfv['bundled_font_visibility_enforced'] == true;
      final bool storageTextureFormatAnchored =
          wfv['storage_texture_format_anchored'] == true;
      final bool scrollendTimingCoarsened =
          wfv['scrollend_timing_coarsened'] == true;
      final int totalProfiles = _asInt(wfv['total_profiles']);
      final int guardedProfiles = _asInt(wfv['guarded_profiles']);
      final double guardPct = _asDouble(wfv['guard_pct']);
      final bool wfvHealthy = wasmMemoryPagesClamped &&
          bundledFontVisibilityEnforced &&
          storageTextureFormatAnchored &&
          scrollendTimingCoarsened &&
          (totalProfiles == 0 || guardedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-41',
          layer: 'C++20 prismd',
          name: 'Wasm Memory & Bundled Font Visibility Guard (/api/v1/privacy/wasm-font-visibility-guard)',
          status: wfvHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$guardedProfiles/$totalProfiles guarded '
              '(${guardPct.toStringAsFixed(1)}%) · '
              'wasm_pages=$wasmMemoryPagesClamped · '
              'bundled_fonts=$bundledFontVisibilityEnforced · '
              'storage_texture=$storageTextureFormatAnchored · '
              'scrollend_timing=$scrollendTimingCoarsened',
        ),
      );
    }

    // API-42: /api/v1/privacy/quic-spinbit-settings-guard
    if (!quicSpinbitSettingsOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-42',
          layer: 'C++20 prismd',
          name: 'QUIC Spin Bit & HTTP/2 SETTINGS Guard (/api/v1/privacy/quic-spinbit-settings-guard)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${quicSpinbitSettingsOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> qss = quicSpinbitSettingsOut.data!;
      final bool quicSpinBitZeroed = qss['quic_spin_bit_zeroed'] == true;
      final bool http2SettingsOrderValid =
          qss['http2_settings_order_valid'] == true;
      final bool earlyHintsFpiPartitioned =
          qss['early_hints_fpi_partitioned'] == true;
      final int totalProfiles = _asInt(qss['total_profiles']);
      final int guardedProfiles = _asInt(qss['guarded_profiles']);
      final double guardPct = _asDouble(qss['guard_pct']);
      final bool qssHealthy = quicSpinBitZeroed &&
          http2SettingsOrderValid &&
          earlyHintsFpiPartitioned &&
          (totalProfiles == 0 || guardedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-42',
          layer: 'C++20 prismd',
          name: 'QUIC Spin Bit & HTTP/2 SETTINGS Guard (/api/v1/privacy/quic-spinbit-settings-guard)',
          status: qssHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$guardedProfiles/$totalProfiles guarded '
              '(${guardPct.toStringAsFixed(1)}%) · '
              'quic_spin_bit=$quicSpinBitZeroed · '
              'http2_settings=$http2SettingsOrderValid · '
              'early_hints_fpi=$earlyHintsFpiPartitioned',
        ),
      );
    }

    // API-43: /api/v1/privacy/dtls-relaxed-simd-audit
    if (!dtlsRelaxedSimdOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-43',
          layer: 'C++20 prismd',
          name: 'DTLS Ephemeral & Wasm Relaxed SIMD Audit (/api/v1/privacy/dtls-relaxed-simd-audit)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${dtlsRelaxedSimdOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> drs = dtlsRelaxedSimdOut.data!;
      final bool dtlsEphemeralPerFpi = drs['dtls_ephemeral_per_fpi'] == true;
      final bool wasmRelaxedSimdGated = drs['wasm_relaxed_simd_gated'] == true;
      final bool intersectionTimingCoarsened =
          drs['intersection_timing_coarsened'] == true;
      final bool speculationRulesFpiGated =
          drs['speculation_rules_fpi_gated'] == true;
      final int totalProfiles = _asInt(drs['total_profiles']);
      final int auditedProfiles = _asInt(drs['audited_profiles']);
      final double auditPct = _asDouble(drs['audit_pct']);
      final bool drsHealthy = dtlsEphemeralPerFpi &&
          wasmRelaxedSimdGated &&
          intersectionTimingCoarsened &&
          speculationRulesFpiGated &&
          (totalProfiles == 0 || auditedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-43',
          layer: 'C++20 prismd',
          name: 'DTLS Ephemeral & Wasm Relaxed SIMD Audit (/api/v1/privacy/dtls-relaxed-simd-audit)',
          status: drsHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$auditedProfiles/$totalProfiles audited '
              '(${auditPct.toStringAsFixed(1)}%) · '
              'dtls_ephemeral=$dtlsEphemeralPerFpi · '
              'wasm_relaxed_simd=$wasmRelaxedSimdGated · '
              'intersection_timing=$intersectionTimingCoarsened · '
              'speculation_rules_fpi=$speculationRulesFpiGated',
        ),
      );
    }

    // API-44: /api/v1/privacy/vault-key-rotation-audit
    if (!vaultKeyRotationAuditOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-44',
          layer: 'C++20 prismd',
          name: 'Vault Key Rotation & Argon2 KDF Audit (/api/v1/privacy/vault-key-rotation-audit)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${vaultKeyRotationAuditOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> vkr = vaultKeyRotationAuditOut.data!;
      final bool aeadCipherAes256Gcm = vkr['aead_cipher_aes256_gcm'] == true;
      final bool argon2KdfHardened = vkr['argon2_kdf_hardened'] == true;
      final bool zeroKnowledgePassphraseIsolated =
          vkr['zero_knowledge_passphrase_isolated'] == true;
      final int totalProfiles = _asInt(vkr['total_profiles']);
      final int auditedProfiles = _asInt(vkr['audited_profiles']);
      final double auditPct = _asDouble(vkr['audit_pct']);
      final bool vkrHealthy = aeadCipherAes256Gcm &&
          argon2KdfHardened &&
          zeroKnowledgePassphraseIsolated &&
          (totalProfiles == 0 || auditedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-44',
          layer: 'C++20 prismd',
          name: 'Vault Key Rotation & Argon2 KDF Audit (/api/v1/privacy/vault-key-rotation-audit)',
          status: vkrHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$auditedProfiles/$totalProfiles audited '
              '(${auditPct.toStringAsFixed(1)}%) · '
              'aead_aes256_gcm=$aeadCipherAes256Gcm · '
              'argon2_kdf=$argon2KdfHardened · '
              'zk_passphrase=$zeroKnowledgePassphraseIsolated',
        ),
      );
    }

    // API-45: /api/v1/privacy/relay-dns-leak-guard
    if (!relayDnsLeakGuardOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-45',
          layer: 'C++20 prismd',
          name: 'Relay DNS Leak Guard (/api/v1/privacy/relay-dns-leak-guard)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${relayDnsLeakGuardOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> rdl = relayDnsLeakGuardOut.data!;
      final bool socks5hRemoteDnsEnforced =
          rdl['socks5h_remote_dns_enforced'] == true;
      final bool dohFpiCircuitIsolated =
          rdl['doh_fpi_circuit_isolated'] == true;
      final bool webrtcLocalIpMasked = rdl['webrtc_local_ip_masked'] == true;
      final bool dnsPrefetchDisabled = rdl['dns_prefetch_disabled'] == true;
      final int totalProfiles = _asInt(rdl['total_profiles']);
      final int guardedProfiles = _asInt(rdl['guarded_profiles']);
      final double guardPct = _asDouble(rdl['guard_pct']);
      final bool rdlHealthy = socks5hRemoteDnsEnforced &&
          dohFpiCircuitIsolated &&
          webrtcLocalIpMasked &&
          dnsPrefetchDisabled &&
          (totalProfiles == 0 || guardedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-45',
          layer: 'C++20 prismd',
          name: 'Relay DNS Leak Guard (/api/v1/privacy/relay-dns-leak-guard)',
          status: rdlHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$guardedProfiles/$totalProfiles guarded '
              '(${guardPct.toStringAsFixed(1)}%) · '
              'socks5h_dns=$socks5hRemoteDnsEnforced · '
              'doh_fpi=$dohFpiCircuitIsolated · '
              'webrtc_ip=$webrtcLocalIpMasked · '
              'dns_prefetch_off=$dnsPrefetchDisabled',
        ),
      );
    }

    // API-46: /api/v1/privacy/tls-keyshare-weblocks-guard
    if (!tlsKeyshareWeblocksGuardOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-46',
          layer: 'C++20 prismd',
          name: 'TLS KeyShare & Web Locks Guard (/api/v1/privacy/tls-keyshare-weblocks-guard)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${tlsKeyshareWeblocksGuardOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> tkw = tlsKeyshareWeblocksGuardOut.data!;
      final bool tlsKeyShareOrderAnchored =
          tkw['tls_key_share_order_anchored'] == true;
      final bool webLocksFpiPartitioned =
          tkw['web_locks_fpi_partitioned'] == true;
      final bool sharedStorageDisabled =
          tkw['shared_storage_disabled'] == true;
      final int totalProfiles = _asInt(tkw['total_profiles']);
      final int guardedProfiles = _asInt(tkw['guarded_profiles']);
      final double guardPct = _asDouble(tkw['guard_pct']);
      final bool tkwHealthy = tlsKeyShareOrderAnchored &&
          webLocksFpiPartitioned &&
          sharedStorageDisabled &&
          (totalProfiles == 0 || guardedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-46',
          layer: 'C++20 prismd',
          name: 'TLS KeyShare & Web Locks Guard (/api/v1/privacy/tls-keyshare-weblocks-guard)',
          status: tkwHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$guardedProfiles/$totalProfiles guarded '
              '(${guardPct.toStringAsFixed(1)}%) · '
              'tls_key_share=$tlsKeyShareOrderAnchored · '
              'web_locks_fpi=$webLocksFpiPartitioned · '
              'shared_storage_off=$sharedStorageDisabled',
        ),
      );
    }

    // API-47: /api/v1/privacy/resize-observer-text-audit
    if (!resizeObserverTextAuditOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-47',
          layer: 'C++20 prismd',
          name: 'ResizeObserver & Text Metrics Audit (/api/v1/privacy/resize-observer-text-audit)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${resizeObserverTextAuditOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> rot = resizeObserverTextAuditOut.data!;
      final bool resizeObserverQuantized =
          rot['resize_observer_quantized'] == true;
      final bool canvasTextMetricsQuantized =
          rot['canvas_text_metrics_quantized'] == true;
      final bool fontFeatureSettingsAnchored =
          rot['font_feature_settings_anchored'] == true;
      final bool iceEphemeralUfragIsolated =
          rot['ice_ephemeral_ufrag_isolated'] == true;
      final int totalProfiles = _asInt(rot['total_profiles']);
      final int auditedProfiles = _asInt(rot['audited_profiles']);
      final double auditPct = _asDouble(rot['audit_pct']);
      final bool rotHealthy = resizeObserverQuantized &&
          canvasTextMetricsQuantized &&
          fontFeatureSettingsAnchored &&
          iceEphemeralUfragIsolated &&
          (totalProfiles == 0 || auditedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-47',
          layer: 'C++20 prismd',
          name: 'ResizeObserver & Text Metrics Audit (/api/v1/privacy/resize-observer-text-audit)',
          status: rotHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$auditedProfiles/$totalProfiles audited '
              '(${auditPct.toStringAsFixed(1)}%) · '
              'resize_observer=$resizeObserverQuantized · '
              'canvas_text=$canvasTextMetricsQuantized · '
              'font_features=$fontFeatureSettingsAnchored · '
              'ice_ufrag=$iceEphemeralUfragIsolated',
        ),
      );
    }

    // API-48: /api/v1/privacy/privacy-sandbox-fpi-guard
    if (!privacySandboxFpiGuardOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-48',
          layer: 'C++20 prismd',
          name: 'Privacy Sandbox & FPI Guard (/api/v1/privacy/privacy-sandbox-fpi-guard)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${privacySandboxFpiGuardOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> psf = privacySandboxFpiGuardOut.data!;
      final bool topicsApiDisabled = psf['topics_api_disabled'] == true;
      final bool fencedFramesFpiGated =
          psf['fenced_frames_fpi_gated'] == true;
      final bool trustTokensDisabled = psf['trust_tokens_disabled'] == true;
      final int totalProfiles = _asInt(psf['total_profiles']);
      final int guardedProfiles = _asInt(psf['guarded_profiles']);
      final double guardPct = _asDouble(psf['guard_pct']);
      final bool psfHealthy = topicsApiDisabled &&
          fencedFramesFpiGated &&
          trustTokensDisabled &&
          (totalProfiles == 0 || guardedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-48',
          layer: 'C++20 prismd',
          name: 'Privacy Sandbox & FPI Guard (/api/v1/privacy/privacy-sandbox-fpi-guard)',
          status: psfHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$guardedProfiles/$totalProfiles guarded '
              '(${guardPct.toStringAsFixed(1)}%) · '
              'topics_off=$topicsApiDisabled · '
              'fenced_frames_fpi=$fencedFramesFpiGated · '
              'trust_tokens_off=$trustTokensDisabled',
        ),
      );
    }

    // API-49: /api/v1/privacy/loaf-quic-datagram-audit
    if (!loafQuicDatagramAuditOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-49',
          layer: 'C++20 prismd',
          name: 'LoAF & QUIC Datagram Audit (/api/v1/privacy/loaf-quic-datagram-audit)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${loafQuicDatagramAuditOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> lqd = loafQuicDatagramAuditOut.data!;
      final bool loafTimingCoarsened = lqd['loaf_timing_coarsened'] == true;
      final bool quicDatagramMtuClamped =
          lqd['quic_datagram_mtu_clamped'] == true;
      final bool tlsSigalgsOrderAnchored =
          lqd['tls_sigalgs_order_anchored'] == true;
      final bool samplerAnisotropyAnchored =
          lqd['sampler_anisotropy_anchored'] == true;
      final int totalProfiles = _asInt(lqd['total_profiles']);
      final int auditedProfiles = _asInt(lqd['audited_profiles']);
      final double auditPct = _asDouble(lqd['audit_pct']);
      final bool lqdHealthy = loafTimingCoarsened &&
          quicDatagramMtuClamped &&
          tlsSigalgsOrderAnchored &&
          samplerAnisotropyAnchored &&
          (totalProfiles == 0 || auditedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-49',
          layer: 'C++20 prismd',
          name: 'LoAF & QUIC Datagram Audit (/api/v1/privacy/loaf-quic-datagram-audit)',
          status: lqdHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$auditedProfiles/$totalProfiles audited '
              '(${auditPct.toStringAsFixed(1)}%) · '
              'loaf_timing=$loafTimingCoarsened · '
              'quic_mtu=$quicDatagramMtuClamped · '
              'tls_sigalgs=$tlsSigalgsOrderAnchored · '
              'anisotropy=$samplerAnisotropyAnchored',
        ),
      );
    }

    // API-50: /api/v1/privacy/css-media-font-synthesis-guard
    if (!cssMediaFontSynthesisGuardOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-50',
          layer: 'C++20 prismd',
          name: 'CSS Media & Font-Synthesis Guard (/api/v1/privacy/css-media-font-synthesis-guard)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${cssMediaFontSynthesisGuardOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> cmf = cssMediaFontSynthesisGuardOut.data!;
      final bool prefersReducedMotionAnchored =
          cmf['prefers_reduced_motion_anchored'] == true;
      final bool fontSynthesisClamped = cmf['font_synthesis_clamped'] == true;
      final bool svgCtmQuantized = cmf['svg_ctm_quantized'] == true;
      final int totalProfiles = _asInt(cmf['total_profiles']);
      final int guardedProfiles = _asInt(cmf['guarded_profiles']);
      final double guardPct = _asDouble(cmf['guard_pct']);
      final bool cmfHealthy = prefersReducedMotionAnchored &&
          fontSynthesisClamped &&
          svgCtmQuantized &&
          (totalProfiles == 0 || guardedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-50',
          layer: 'C++20 prismd',
          name: 'CSS Media & Font-Synthesis Guard (/api/v1/privacy/css-media-font-synthesis-guard)',
          status: cmfHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$guardedProfiles/$totalProfiles guarded '
              '(${guardPct.toStringAsFixed(1)}%) · '
              'reduced_motion=$prefersReducedMotionAnchored · '
              'font_synthesis=$fontSynthesisClamped · '
              'svg_ctm=$svgCtmQuantized',
        ),
      );
    }

    // API-51: /api/v1/privacy/webrtc-wasm-gc-audit
    if (!webRtcWasmGcAuditOut.ok) {
      checks.add(
        _DiagCheck(
          id: 'API-51',
          layer: 'C++20 prismd',
          name: 'WebRTC Encoded Transform & WasmGC Audit (/api/v1/privacy/webrtc-wasm-gc-audit)',
          status: _DiagStatus.offline,
          detail: 'C++20 prismd unreachable: ${webRtcWasmGcAuditOut.error}',
        ),
      );
    } else {
      final Map<String, dynamic> wwg = webRtcWasmGcAuditOut.data!;
      final bool webrtcEncodedTransformCoarsened =
          wwg['webrtc_encoded_transform_coarsened'] == true;
      final bool wasmGcTimingClamped = wwg['wasm_gc_timing_clamped'] == true;
      final bool webaudioHrtfAnchored = wwg['webaudio_hrtf_anchored'] == true;
      final bool intlDisplayNamesAnchored =
          wwg['intl_display_names_anchored'] == true;
      final int totalProfiles = _asInt(wwg['total_profiles']);
      final int auditedProfiles = _asInt(wwg['audited_profiles']);
      final double auditPct = _asDouble(wwg['audit_pct']);
      final bool wwgHealthy = webrtcEncodedTransformCoarsened &&
          wasmGcTimingClamped &&
          webaudioHrtfAnchored &&
          intlDisplayNamesAnchored &&
          (totalProfiles == 0 || auditedProfiles == totalProfiles);
      checks.add(
        _DiagCheck(
          id: 'API-51',
          layer: 'C++20 prismd',
          name: 'WebRTC Encoded Transform & WasmGC Audit (/api/v1/privacy/webrtc-wasm-gc-audit)',
          status: wwgHealthy ? _DiagStatus.pass : _DiagStatus.warn,
          detail: '$auditedProfiles/$totalProfiles audited '
              '(${auditPct.toStringAsFixed(1)}%) · '
              'webrtc_et=$webrtcEncodedTransformCoarsened · '
              'wasm_gc=$wasmGcTimingClamped · '
              'hrtf=$webaudioHrtfAnchored · '
              'display_names=$intlDisplayNamesAnchored',
        ),
      );
    }

    // API-52: /api/v1/privacy/svg-tls-record-guard
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-52',
      name: 'SVG Path & TLS Record-Size Guard (/api/v1/privacy/svg-tls-record-guard)',
      outcome: svgTlsRecordGuardOut,
      verb: 'guarded',
    );

    // API-53: /api/v1/privacy/webgpu-subgrid-fpi-audit
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-53',
      name: 'WebGPU Subgrid & FPI Audit (/api/v1/privacy/webgpu-subgrid-fpi-audit)',
      outcome: webGpuSubgridFpiAuditOut,
      verb: 'audited',
    );

    // API-54: /api/v1/privacy/vault-passphrase-hygiene
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-54',
      name: 'Vault Passphrase Hygiene Audit (/api/v1/privacy/vault-passphrase-hygiene)',
      outcome: vaultPassphraseHygieneOut,
      verb: 'audited',
    );

    // API-55: /api/v1/privacy/relay-circuit-entropy-audit
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-55',
      name: 'Relay Circuit Entropy Audit (/api/v1/privacy/relay-circuit-entropy-audit)',
      outcome: relayCircuitEntropyAuditOut,
      verb: 'audited',
    );

    // API-56: /api/v1/privacy/canvas-text-metrics-guard
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-56',
      name: 'Canvas TextMetrics Guard (/api/v1/privacy/canvas-text-metrics-guard)',
      outcome: canvasTextMetricsGuardOut,
      verb: 'guarded',
    );

    // API-57: /api/v1/privacy/http3-qpack-entropy-audit
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-57',
      name: 'HTTP/3 QPACK Entropy Audit (/api/v1/privacy/http3-qpack-entropy-audit)',
      outcome: http3QpackEntropyAuditOut,
      verb: 'audited',
    );

    // API-58: /api/v1/privacy/webaudio-fft-entropy-guard
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-58',
      name: 'WebAudio FFT Entropy Guard (/api/v1/privacy/webaudio-fft-entropy-guard)',
      outcome: webaudioFftEntropyGuardOut,
      verb: 'guarded',
    );

    // API-59: /api/v1/privacy/quic-transport-order-audit
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-59',
      name: 'QUIC Transport Order Audit (/api/v1/privacy/quic-transport-order-audit)',
      outcome: quicTransportOrderAuditOut,
      verb: 'audited',
    );

    // API-60: /api/v1/privacy/webgpu-workgroup-isolation-guard
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-60',
      name: 'WebGPU Workgroup Isolation Guard (/api/v1/privacy/webgpu-workgroup-isolation-guard)',
      outcome: webgpuWorkgroupIsolationGuardOut,
      verb: 'guarded',
    );

    // API-61: /api/v1/privacy/fpi-tokens-locks-audit
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-61',
      name: 'FPI Tokens & Locks Audit (/api/v1/privacy/fpi-tokens-locks-audit)',
      outcome: fpiTokensLocksAuditOut,
      verb: 'audited',
    );

    // API-62: /api/v1/privacy/webgpu-storage-alignment-guard
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-62',
      name: 'WebGPU Storage Alignment Guard (/api/v1/privacy/webgpu-storage-alignment-guard)',
      outcome: webgpuStorageAlignmentGuardOut,
      verb: 'guarded',
    );

    // API-63: /api/v1/privacy/fonts-colr-palette-audit
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-63',
      name: 'Fonts COLRv1 Palette Audit (/api/v1/privacy/fonts-colr-palette-audit)',
      outcome: fontsColrPaletteAuditOut,
      verb: 'audited',
    );

    // API-64: /api/v1/privacy/scroll-timeline-privacy-guard
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-64',
      name: 'ScrollTimeline Privacy Guard (/api/v1/privacy/scroll-timeline-privacy-guard)',
      outcome: scrollTimelinePrivacyGuardOut,
      verb: 'guarded',
    );

    // API-65: /api/v1/privacy/quic-udp-payload-audit
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-65',
      name: 'QUIC UDP Payload Audit (/api/v1/privacy/quic-udp-payload-audit)',
      outcome: quicUdpPayloadAuditOut,
      verb: 'audited',
    );

    // API-66: /api/v1/privacy/webgl2-canvas-blur-guard
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-66',
      name: 'WebGL2 & Canvas Blur Guard (/api/v1/privacy/webgl2-canvas-blur-guard)',
      outcome: webgl2CanvasBlurGuardOut,
      verb: 'guarded',
    );

    // API-67: /api/v1/privacy/quic-ack-fpi-audit
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-67',
      name: 'QUIC ACK & FPI Audit (/api/v1/privacy/quic-ack-fpi-audit)',
      outcome: quicAckFpiAuditOut,
      verb: 'audited',
    );

    // API-68: /api/v1/privacy/webgpu-ice-jitter-guard
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-68',
      name: 'WebGPU & ICE Jitter Guard (/api/v1/privacy/webgpu-ice-jitter-guard)',
      outcome: webgpuIceJitterGuardOut,
      verb: 'guarded',
    );

    // API-69: /api/v1/privacy/quic-stream-fpi-audit
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-69',
      name: 'QUIC Stream & FPI Audit (/api/v1/privacy/quic-stream-fpi-audit)',
      outcome: quicStreamFpiAuditOut,
      verb: 'audited',
    );

    // API-70: /api/v1/privacy/webgpu-sampler-anisotropy-guard
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-70',
      name: 'WebGPU Sampler Anisotropy Guard (/api/v1/privacy/webgpu-sampler-anisotropy-guard)',
      outcome: webgpuSamplerAnisotropyGuardOut,
      verb: 'guarded',
    );

    // API-71: /api/v1/privacy/tls-key-update-fpi-audit
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-71',
      name: 'TLS KeyUpdate & FPI Audit (/api/v1/privacy/tls-key-update-fpi-audit)',
      outcome: tlsKeyUpdateFpiAuditOut,
      verb: 'audited',
    );

    // API-72: /api/v1/privacy/canvas-shadow-blur-guard
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-72',
      name: 'Canvas Shadow Blur Guard (/api/v1/privacy/canvas-shadow-blur-guard)',
      outcome: canvasShadowBlurGuardOut,
      verb: 'guarded',
    );

    // API-73: /api/v1/privacy/quic-idle-fpi-locks-audit
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-73',
      name: 'QUIC Idle FPI Locks Audit (/api/v1/privacy/quic-idle-fpi-locks-audit)',
      outcome: quicIdleFpiLocksAuditOut,
      verb: 'audited',
    );

    // API-74: /api/v1/privacy/element-render-timing-guard
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-74',
      name: 'Element Render Timing Guard (/api/v1/privacy/element-render-timing-guard)',
      outcome: elementRenderTimingGuardOut,
      verb: 'guarded',
    );

    // API-75: /api/v1/privacy/http3-priority-fpi-audit
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-75',
      name: 'HTTP/3 Priority FPI Audit (/api/v1/privacy/http3-priority-fpi-audit)',
      outcome: http3PriorityFpiAuditOut,
      verb: 'audited',
    );

    // API-76: /api/v1/privacy/webgl2-uniform-block-guard
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-76',
      name: 'WebGL2 Uniform Block Guard (/api/v1/privacy/webgl2-uniform-block-guard)',
      outcome: webgl2UniformBlockGuardOut,
      verb: 'guarded',
    );

    // API-77: /api/v1/privacy/wasm-multi-memory-fpi-audit
    _appendWaveGuardCheck(
      checks: checks,
      id: 'API-77',
      name: 'Wasm Multi-Memory FPI Audit (/api/v1/privacy/wasm-multi-memory-fpi-audit)',
      outcome: wasmMultiMemoryFpiAuditOut,
      verb: 'audited',
    );

    final bool anyReachable = healthOut.ok ||
        enginesOut.ok ||
        processesOut.ok ||
        auditLogsOut.ok ||
        auditVerifyOut.ok ||
        rfpOut.ok ||
        relayPoolOut.ok ||
        cookieAuditOut.ok ||
        vaultRotationOut.ok ||
        dnsPartitionOut.ok ||
        shaderCoherenceOut.ok ||
        storagePartitionOut.ok ||
        tlsPartitionOut.ok ||
        enginePatchOut.ok ||
        anchorScreenOut.ok ||
        networkHeaderOut.ok ||
        mediaSurfaceOut.ok ||
        canvasWebGpuOut.ok ||
        vaultZeroKnowledgeOut.ok ||
        webRtcLeakOut.ok ||
        localeSensorOut.ok ||
        webCodecsPeripheralOut.ok ||
        fpiNetworkOut.ok ||
        timingPrecisionOut.ok ||
        relayCircuitOut.ok ||
        chipsBounceOut.ok ||
        vaultKdfOut.ok ||
        fontSubframeOut.ok ||
        networkEchAlpsOut.ok ||
        audioWebAuthnOut.ok ||
        cookieStoreSyncOut.ok ||
        webgpuPipelineOut.ok ||
        letterboxSctpOut.ok ||
        qpackTicketOut.ok ||
        bfcacheImeOut.ok ||
        svcbGreaseOut.ok ||
        broadcastClipboardOut.ok ||
        http2AlpnOut.ok ||
        pointerViewportOut.ok ||
        quicGreaseOut.ok ||
        wasmFontVisibilityOut.ok ||
        quicSpinbitSettingsOut.ok ||
        dtlsRelaxedSimdOut.ok ||
        vaultKeyRotationAuditOut.ok ||
        relayDnsLeakGuardOut.ok ||
        tlsKeyshareWeblocksGuardOut.ok ||
        resizeObserverTextAuditOut.ok ||
        privacySandboxFpiGuardOut.ok ||
        loafQuicDatagramAuditOut.ok ||
        cssMediaFontSynthesisGuardOut.ok ||
        webRtcWasmGcAuditOut.ok ||
        svgTlsRecordGuardOut.ok ||
        webGpuSubgridFpiAuditOut.ok ||
        vaultPassphraseHygieneOut.ok ||
        relayCircuitEntropyAuditOut.ok ||
        canvasTextMetricsGuardOut.ok ||
        http3QpackEntropyAuditOut.ok ||
        webaudioFftEntropyGuardOut.ok ||
        quicTransportOrderAuditOut.ok ||
        webgpuWorkgroupIsolationGuardOut.ok ||
        fpiTokensLocksAuditOut.ok ||
        webgpuStorageAlignmentGuardOut.ok ||
        fontsColrPaletteAuditOut.ok ||
        scrollTimelinePrivacyGuardOut.ok ||
        quicUdpPayloadAuditOut.ok ||
        webgl2CanvasBlurGuardOut.ok ||
        quicAckFpiAuditOut.ok ||
        webgpuIceJitterGuardOut.ok ||
        quicStreamFpiAuditOut.ok ||
        webgpuSamplerAnisotropyGuardOut.ok ||
        tlsKeyUpdateFpiAuditOut.ok ||
        canvasShadowBlurGuardOut.ok ||
        quicIdleFpiLocksAuditOut.ok ||
        elementRenderTimingGuardOut.ok ||
        http3PriorityFpiAuditOut.ok ||
        webgl2UniformBlockGuardOut.ok ||
        wasmMultiMemoryFpiAuditOut.ok;

    final bool? overallChainValid = verifyChainValid ?? logsChainValid;
    final String? daemonError = healthOut.ok
        ? null
        : (healthOut.error ??
            storagePartitionOut.error ??
            tlsPartitionOut.error);

    return _ApiProbeResult(
      reachable: anyReachable,
      health: healthOut.data,
      enginesStatus: enginesOut.data,
      processes: processesOut.data,
      auditLogs: auditLogsOut.data,
      auditVerify: auditVerifyOut.data,
      auditChainValid: overallChainValid,
      rfpIsolationStatus: rfpOut,
      relayPoolDiagnostics: relayPoolOut,
      cookieIsolationAudit: cookieAuditOut,
      vaultRotationPlan: vaultRotationOut,
      dnsPartitionAudit: dnsPartitionOut,
      shaderCoherenceStatus: shaderCoherenceOut,
      storagePartitionAudit: storagePartitionOut,
      tlsPartitionStatus: tlsPartitionOut,
      enginePatchSummary: enginePatchOut,
      anchorScreenSummary: anchorScreenOut,
      networkHeaderCoherence: networkHeaderOut,
      mediaSurfaceIsolation: mediaSurfaceOut,
      canvasWebGpuCoherence: canvasWebGpuOut,
      vaultZeroKnowledgeAudit: vaultZeroKnowledgeOut,
      webRtcLeakAudit: webRtcLeakOut,
      localeSensorCoherence: localeSensorOut,
      webCodecsPeripheralGuard: webCodecsPeripheralOut,
      fpiNetworkSummary: fpiNetworkOut,
      timingPrecisionAudit: timingPrecisionOut,
      relayCircuitIsolation: relayCircuitOut,
      chipsBounceIsolation: chipsBounceOut,
      vaultKdfIntegrity: vaultKdfOut,
      fontSubframeCoherence: fontSubframeOut,
      networkEchAlpsStatus: networkEchAlpsOut,
      audioWebAuthnGuard: audioWebAuthnOut,
      cookieStoreSyncIsolation: cookieStoreSyncOut,
      webgpuPipelineIsolation: webgpuPipelineOut,
      letterboxSctpAudit: letterboxSctpOut,
      qpackTicketPartition: qpackTicketOut,
      bfcacheImeGuard: bfcacheImeOut,
      svcbGreaseGuard: svcbGreaseOut,
      broadcastClipboardGuard: broadcastClipboardOut,
      http2AlpnCoherence: http2AlpnOut,
      pointerViewportGuard: pointerViewportOut,
      quicGreaseCoherence: quicGreaseOut,
      wasmFontVisibilityGuard: wasmFontVisibilityOut,
      quicSpinbitSettingsGuard: quicSpinbitSettingsOut,
      dtlsRelaxedSimdAudit: dtlsRelaxedSimdOut,
      vaultKeyRotationAudit: vaultKeyRotationAuditOut,
      relayDnsLeakGuard: relayDnsLeakGuardOut,
      tlsKeyshareWeblocksGuard: tlsKeyshareWeblocksGuardOut,
      resizeObserverTextAudit: resizeObserverTextAuditOut,
      privacySandboxFpiGuard: privacySandboxFpiGuardOut,
      loafQuicDatagramAudit: loafQuicDatagramAuditOut,
      cssMediaFontSynthesisGuard: cssMediaFontSynthesisGuardOut,
      webRtcWasmGcAudit: webRtcWasmGcAuditOut,
      svgTlsRecordGuard: svgTlsRecordGuardOut,
      webGpuSubgridFpiAudit: webGpuSubgridFpiAuditOut,
      vaultPassphraseHygiene: vaultPassphraseHygieneOut,
      relayCircuitEntropyAudit: relayCircuitEntropyAuditOut,
      canvasTextMetricsGuard: canvasTextMetricsGuardOut,
      http3QpackEntropyAudit: http3QpackEntropyAuditOut,
      webaudioFftEntropyGuard: webaudioFftEntropyGuardOut,
      quicTransportOrderAudit: quicTransportOrderAuditOut,
      webgpuWorkgroupIsolationGuard: webgpuWorkgroupIsolationGuardOut,
      fpiTokensLocksAudit: fpiTokensLocksAuditOut,
      webgpuStorageAlignmentGuard: webgpuStorageAlignmentGuardOut,
      fontsColrPaletteAudit: fontsColrPaletteAuditOut,
      scrollTimelinePrivacyGuard: scrollTimelinePrivacyGuardOut,
      quicUdpPayloadAudit: quicUdpPayloadAuditOut,
      webgl2CanvasBlurGuard: webgl2CanvasBlurGuardOut,
      quicAckFpiAudit: quicAckFpiAuditOut,
      webgpuIceJitterGuard: webgpuIceJitterGuardOut,
      quicStreamFpiAudit: quicStreamFpiAuditOut,
      webgpuSamplerAnisotropyGuard: webgpuSamplerAnisotropyGuardOut,
      tlsKeyUpdateFpiAudit: tlsKeyUpdateFpiAuditOut,
      canvasShadowBlurGuard: canvasShadowBlurGuardOut,
      quicIdleFpiLocksAudit: quicIdleFpiLocksAuditOut,
      elementRenderTimingGuard: elementRenderTimingGuardOut,
      http3PriorityFpiAudit: http3PriorityFpiAuditOut,
      webgl2UniformBlockGuard: webgl2UniformBlockGuardOut,
      wasmMultiMemoryFpiAudit: wasmMultiMemoryFpiAuditOut,
      daemonError: daemonError,
      checks: checks,
    );
  }

  void _appendWaveGuardCheck({
    required List<_DiagCheck> checks,
    required String id,
    required String name,
    required _EndpointOutcome outcome,
    required String verb,
  }) {
    if (!outcome.ok) {
      final String errMsg = (outcome.error ?? '').trim();
      final String detail = errMsg.startsWith('HTTP ')
          ? 'C++20 prismd returned $errMsg'
          : errMsg.isNotEmpty
              ? 'C++20 prismd unreachable: $errMsg'
              : 'C++20 prismd unreachable or endpoint unavailable';
      checks.add(
        _DiagCheck(
          id: id,
          layer: 'C++20 prismd',
          name: name,
          status: _DiagStatus.offline,
          detail: detail,
        ),
      );
      return;
    }
    final Map<String, dynamic> data = outcome.data!;
    final _DiagStatus status = _evaluateWaveGuardStatus(data);
    final String summary = _formatWaveGuardSummary(data, verb: verb);
    final List<String> flags = _extractWaveGuardMetrics(data);
    checks.add(
      _DiagCheck(
        id: id,
        layer: 'C++20 prismd',
        name: name,
        status: status,
        detail: flags.isEmpty ? summary : '$summary · ${flags.join(" · ")}',
      ),
    );
  }

  _DiagStatus _evaluateWaveGuardStatus(Map<String, dynamic> data) {
    if (data.isEmpty || data['error'] != null) return _DiagStatus.warn;
    final int total = _asInt(data['total_profiles']);
    final Object? rawPassed = data['guarded_profiles'] ??
        data['audited_profiles'] ??
        data['compliant_profiles'] ??
        data['hygienic_profiles'];
    final bool countsOk =
        total == 0 || rawPassed == null || _asInt(rawPassed) == total;
    final List<bool> boolFlags = data.entries
        .where((MapEntry<String, dynamic> e) => e.value is bool)
        .map((MapEntry<String, dynamic> e) => e.value as bool)
        .toList(growable: false);
    if (boolFlags.isNotEmpty) {
      return (countsOk && boolFlags.every((bool v) => v))
          ? _DiagStatus.pass
          : _DiagStatus.warn;
    }
    final String statusStr = (data['status'] ?? '').toString().toLowerCase();
    final bool statusOk =
        statusStr.isEmpty || statusStr == 'ok' || statusStr == 'pass';
    return (countsOk && statusOk) ? _DiagStatus.pass : _DiagStatus.warn;
  }

  String _formatWaveGuardSummary(
    Map<String, dynamic> data, {
    required String verb,
    String? label,
  }) {
    if (data.isEmpty) {
      return 'No telemetry payload returned yet.';
    }
    if (data['error'] != null) {
      return 'Telemetry error: ${data['error']}';
    }
    final int total = _asInt(data['total_profiles']);
    final Object? rawPassed = data['guarded_profiles'] ??
        data['audited_profiles'] ??
        data['compliant_profiles'] ??
        data['hygienic_profiles'];
    final int passed = rawPassed != null ? _asInt(rawPassed) : total;
    if (total == 0) {
      final String suffix = label != null ? ' · $label' : '';
      return '0 / 0 profiles $verb (no profiles registered yet$suffix)';
    }
    final Object? rawPct = data['guard_pct'] ??
        data['audit_pct'] ??
        data['hygiene_pct'] ??
        data['compliance_pct'];
    final double pct = rawPct != null
        ? _asDouble(rawPct)
        : (passed * 100.0 / total);
    final String suffix = label != null ? ' $label' : '';
    return '$passed / $total profiles $verb (${pct.toStringAsFixed(1)}%$suffix)';
  }

  List<String> _extractWaveGuardMetrics(Map<String, dynamic> data) {
    const Set<String> skipKeys = <String>{
      'total_profiles',
      'guarded_profiles',
      'audited_profiles',
      'compliant_profiles',
      'hygienic_profiles',
      'guard_pct',
      'audit_pct',
      'hygiene_pct',
      'compliance_pct',
      'status',
      'endpoint',
      'error',
    };
    final List<String> chips = <String>[];
    for (final MapEntry<String, dynamic> entry in data.entries) {
      if (skipKeys.contains(entry.key)) continue;
      final String keyLabel = entry.key
          .split('_')
          .where((String p) => p.isNotEmpty)
          .map((String p) => '${p[0].toUpperCase()}${p.substring(1)}')
          .join(' ');
      final dynamic val = entry.value;
      if (val is bool) {
        chips.add('$keyLabel: ${val ? "ENFORCED" : "CHECK"}');
      } else if (val is num || val is String) {
        chips.add('$keyLabel: $val');
      }
      if (chips.length >= 4) break;
    }
    if (chips.isEmpty) {
      if (data.isEmpty) return const <String>[];
      final String fallback = data['error'] != null ? 'WARN' : 'OK';
      chips.add('Status: ${(data['status'] ?? fallback).toString().toUpperCase()}');
    }
    return chips;
  }

  int _asInt(Object? value) {
    if (value is int) return value;
    if (value is num) return value.toInt();
    if (value is String) return int.tryParse(value) ?? 0;
    return 0;
  }

  double _asDouble(Object? value) {
    if (value is double) return value;
    if (value is num) return value.toDouble();
    if (value is String) return double.tryParse(value) ?? 0.0;
    return 0.0;
  }

  List<_DiagCheck> get _allChecks => <_DiagCheck>[
        if (_ffiResult != null) ..._ffiResult!.checks,
        if (_apiResult != null) ..._apiResult!.checks,
      ];

  _DiagStatus get _overallStatus {
    final List<_DiagCheck> checks = _allChecks;
    if (checks.isEmpty) return _DiagStatus.offline;
    final bool ffiUp = _ffiResult?.available ?? false;
    final bool apiUp = _apiResult?.reachable ?? false;
    if (!ffiUp && !apiUp) return _DiagStatus.offline;
    if (checks.every((_DiagCheck c) => c.status == _DiagStatus.pass)) {
      return _DiagStatus.pass;
    }
    return _DiagStatus.warn;
  }

  Color _statusColor(_DiagStatus status) {
    switch (status) {
      case _DiagStatus.pass:
        return _passColor;
      case _DiagStatus.warn:
        return _warnColor;
      case _DiagStatus.offline:
        return _offlineColor;
    }
  }

  IconData _statusIcon(_DiagStatus status) {
    switch (status) {
      case _DiagStatus.pass:
        return Icons.check_circle_rounded;
      case _DiagStatus.warn:
        return Icons.warning_amber_rounded;
      case _DiagStatus.offline:
        return Icons.cloud_off_rounded;
    }
  }

  String _statusLabel(_DiagStatus status) {
    switch (status) {
      case _DiagStatus.pass:
        return 'PASS';
      case _DiagStatus.warn:
        return 'WARN';
      case _DiagStatus.offline:
        return 'OFFLINE';
    }
  }

  String _exportJson() {
    final List<_DiagCheck> checks = _allChecks;
    final int passCount =
        checks.where((_DiagCheck c) => c.status == _DiagStatus.pass).length;
    final int warnCount =
        checks.where((_DiagCheck c) => c.status == _DiagStatus.warn).length;
    final int offlineCount =
        checks.where((_DiagCheck c) => c.status == _DiagStatus.offline).length;

    return const JsonEncoder.withIndent('  ').convert(<String, dynamic>{
      'generated_at_utc': _lastRunAt?.toIso8601String(),
      'overall_status': _statusLabel(_overallStatus),
      'platform': Platform.operatingSystem,
      'control_plane_url': _client.baseUrl,
      'license_policy': 'Permissive MIT / Apache-2.0 clean-room licensing only',
      'summary': <String, int>{
        'pass': passCount,
        'warn': warnCount,
        'offline': offlineCount,
        'total': checks.length,
      },
      'native_ffi': <String, dynamic>{
        'available': _ffiResult?.available ?? false,
        'library': _ffiResult?.librarySource ?? PrismEngineFfi.defaultLibraryName(),
        'version': _ffiResult?.version,
        'module_count': _ffiResult?.moduleCount,
        'expected_module_count': _expectedModuleCount,
        'expected_c_abi_symbols': _expectedCAbiSymbols,
        'hardware_bus_blocked': _ffiResult?.hardwareBusResults ?? <String, bool>{},
        'webauthn_isolated': _ffiResult?.webAuthnIsolated,
        'error': _ffiResult?.error,
      },
      'prismd_control_plane': <String, dynamic>{
        'reachable': _apiResult?.reachable ?? false,
        'health': _apiResult?.health,
        'engines_status': _apiResult?.enginesStatus,
        'processes': _apiResult?.processes,
        'audit_logs_count': _apiResult?.auditLogs?['count'],
        'sha256_audit_chain_valid': _apiResult?.auditChainValid,
        'audit_verify': _apiResult?.auditVerify,
        'rfp_isolation_status': _apiResult?.rfpIsolationStatus.data,
        'relay_pool_diagnostics': _apiResult?.relayPoolDiagnostics.data,
        'cookie_isolation_audit': _apiResult?.cookieIsolationAudit.data,
        'vault_rotation_plan': _apiResult?.vaultRotationPlan.data,
        'dns_partition_audit': _apiResult?.dnsPartitionAudit.data,
        'shader_coherence_status': _apiResult?.shaderCoherenceStatus.data,
        'storage_partition_audit': _apiResult?.storagePartitionAudit.data,
        'tls_partition_status': _apiResult?.tlsPartitionStatus.data,
        'engine_patch_summary': _apiResult?.enginePatchSummary.data,
        'anchor_screen_summary': _apiResult?.anchorScreenSummary.data,
        'network_header_coherence': _apiResult?.networkHeaderCoherence.data,
        'media_surface_isolation': _apiResult?.mediaSurfaceIsolation.data,
        'canvas_webgpu_coherence': _apiResult?.canvasWebGpuCoherence.data,
        'vault_zero_knowledge_audit': _apiResult?.vaultZeroKnowledgeAudit.data,
        'webrtc_leak_audit': _apiResult?.webRtcLeakAudit.data,
        'locale_sensor_coherence': _apiResult?.localeSensorCoherence.data,
        'webcodecs_peripheral_guard': _apiResult?.webCodecsPeripheralGuard.data,
        'fpi_network_summary': _apiResult?.fpiNetworkSummary.data,
        'timing_precision_audit': _apiResult?.timingPrecisionAudit.data,
        'relay_circuit_isolation': _apiResult?.relayCircuitIsolation.data,
        'chips_bounce_isolation': _apiResult?.chipsBounceIsolation.data,
        'vault_kdf_integrity': _apiResult?.vaultKdfIntegrity.data,
        'font_subframe_coherence': _apiResult?.fontSubframeCoherence.data,
        'network_ech_alps_status': _apiResult?.networkEchAlpsStatus.data,
        'audio_webauthn_guard': _apiResult?.audioWebAuthnGuard.data,
        'cookiestore_sync_isolation': _apiResult?.cookieStoreSyncIsolation.data,
        'webgpu_pipeline_isolation': _apiResult?.webgpuPipelineIsolation.data,
        'letterbox_sctp_audit': _apiResult?.letterboxSctpAudit.data,
        'qpack_ticket_partition': _apiResult?.qpackTicketPartition.data,
        'bfcache_ime_guard': _apiResult?.bfcacheImeGuard.data,
        'svcb_grease_guard': _apiResult?.svcbGreaseGuard.data,
        'broadcast_clipboard_guard': _apiResult?.broadcastClipboardGuard.data,
        'http2_alpn_coherence': _apiResult?.http2AlpnCoherence.data,
        'pointer_viewport_guard': _apiResult?.pointerViewportGuard.data,
        'quic_grease_coherence': _apiResult?.quicGreaseCoherence.data,
        'wasm_font_visibility_guard': _apiResult?.wasmFontVisibilityGuard.data,
        'quic_spinbit_settings_guard': _apiResult?.quicSpinbitSettingsGuard.data,
        'dtls_relaxed_simd_audit': _apiResult?.dtlsRelaxedSimdAudit.data,
        'vault_key_rotation_audit': _apiResult?.vaultKeyRotationAudit.data,
        'relay_dns_leak_guard': _apiResult?.relayDnsLeakGuard.data,
        'tls_keyshare_weblocks_guard': _apiResult?.tlsKeyshareWeblocksGuard.data,
        'resize_observer_text_audit': _apiResult?.resizeObserverTextAudit.data,
        'privacy_sandbox_fpi_guard': _apiResult?.privacySandboxFpiGuard.data,
        'loaf_quic_datagram_audit': _apiResult?.loafQuicDatagramAudit.data,
        'css_media_font_synthesis_guard': _apiResult?.cssMediaFontSynthesisGuard.data,
        'webrtc_wasm_gc_audit': _apiResult?.webRtcWasmGcAudit.data,
        'svg_tls_record_guard': _apiResult?.svgTlsRecordGuard.data,
        'webgpu_subgrid_fpi_audit': _apiResult?.webGpuSubgridFpiAudit.data,
        'vault_passphrase_hygiene': _apiResult?.vaultPassphraseHygiene.data,
        'relay_circuit_entropy_audit': _apiResult?.relayCircuitEntropyAudit.data,
        'canvas_text_metrics_guard': _apiResult?.canvasTextMetricsGuard.data,
        'http3_qpack_entropy_audit': _apiResult?.http3QpackEntropyAudit.data,
        'webaudio_fft_entropy_guard': _apiResult?.webaudioFftEntropyGuard.data,
        'quic_transport_order_audit': _apiResult?.quicTransportOrderAudit.data,
        'webgpu_workgroup_isolation_guard': _apiResult?.webgpuWorkgroupIsolationGuard.data,
        'fpi_tokens_locks_audit': _apiResult?.fpiTokensLocksAudit.data,
        'webgpu_storage_alignment_guard': _apiResult?.webgpuStorageAlignmentGuard.data,
        'fonts_colr_palette_audit': _apiResult?.fontsColrPaletteAudit.data,
        'scroll_timeline_privacy_guard': _apiResult?.scrollTimelinePrivacyGuard.data,
        'quic_udp_payload_audit': _apiResult?.quicUdpPayloadAudit.data,
        'webgl2_canvas_blur_guard': _apiResult?.webgl2CanvasBlurGuard.data,
        'quic_ack_fpi_audit': _apiResult?.quicAckFpiAudit.data,
        'webgpu_ice_jitter_guard': _apiResult?.webgpuIceJitterGuard.data,
        'quic_stream_fpi_audit': _apiResult?.quicStreamFpiAudit.data,
        'webgpu_sampler_anisotropy_guard': _apiResult?.webgpuSamplerAnisotropyGuard.data,
        'tls_key_update_fpi_audit': _apiResult?.tlsKeyUpdateFpiAudit.data,
        'canvas_shadow_blur_guard': _apiResult?.canvasShadowBlurGuard.data,
        'quic_idle_fpi_locks_audit': _apiResult?.quicIdleFpiLocksAudit.data,
        'element_render_timing_guard': _apiResult?.elementRenderTimingGuard.data,
        'http3_priority_fpi_audit': _apiResult?.http3PriorityFpiAudit.data,
        'webgl2_uniform_block_guard': _apiResult?.webgl2UniformBlockGuard.data,
        'wasm_multi_memory_fpi_audit': _apiResult?.wasmMultiMemoryFpiAudit.data,
      },
      'release_readiness': <String, dynamic>{
        'target_release': _targetReleaseTag,
        'expected_overlay_modules': _expectedModuleCount,
        'expected_c_abi_symbols': _expectedCAbiSymbols,
        'expected_chromium_patches': _expectedChromiumPatches,
        'expected_gecko_patches': _expectedGeckoPatches,
        'expected_total_patches': _expectedTotalPatches,
        'expected_prismd_components': _expectedPrismdComponents,
        'expected_real_device_captures': _expectedRealDeviceCaptures,
        'expected_cpp20_daemon_suites': _expectedCpp20DaemonSuites,
        'overlay_coverage': _overlayCoverageSummary,
        'webgpu_timestamp_guard': '0382/0377',
        'screen_details_guard': '0377/0372',
      },
      'checks': checks.map((_DiagCheck c) => c.toJson()).toList(),
    });
  }

  String _exportMarkdown() {
    final List<_DiagCheck> checks = _allChecks;
    final int passCount =
        checks.where((_DiagCheck c) => c.status == _DiagStatus.pass).length;
    final int warnCount =
        checks.where((_DiagCheck c) => c.status == _DiagStatus.warn).length;
    final int offlineCount =
        checks.where((_DiagCheck c) => c.status == _DiagStatus.offline).length;

    final String chainText = _apiResult?.auditChainValid == null
        ? 'OFFLINE'
        : (_apiResult!.auditChainValid! ? 'VERIFIED INTACT' : 'INTEGRITY FAILED');

    final StringBuffer buf = StringBuffer()
      ..writeln('# Prism Browser $_targetReleaseTag — Live Diagnostics Report')
      ..writeln()
      ..writeln('- **Timestamp (UTC)**: ${_lastRunAt?.toIso8601String() ?? "not yet run"}')
      ..writeln('- **Overall Status**: ${_statusLabel(_overallStatus)} '
          '($passCount PASS, $warnCount WARN, $offlineCount OFFLINE)')
      ..writeln('- **C++20 prismd**: `${_client.baseUrl}` '
          '(${(_apiResult?.reachable ?? false) ? "ONLINE" : "OFFLINE"})')
      ..writeln('- **SHA-256 Audit Chain**: $chainText')
      ..writeln('- **Native FFI**: `${_ffiResult?.librarySource ?? PrismEngineFfi.defaultLibraryName()}` '
          '(${(_ffiResult?.available ?? false) ? "LOADED v${_ffiResult?.version ?? "unknown"}" : "OFFLINE"})')
      ..writeln('- **Release Readiness ($_targetReleaseTag)**: '
          'Target $_expectedTotalPatches dual-engine patches '
          '($_expectedChromiumPatches Chromium M159 + $_expectedGeckoPatches Gecko 159) · '
          '$_expectedPrismdComponents prismd components · '
          '$_expectedRealDeviceCaptures real-device captures · '
          '$_expectedCpp20DaemonSuites C++20 daemon suites · '
          '$_overlayCoverageSummary')
      ..writeln()
      ..writeln('| ID | Layer | Check | Status | Detail |')
      ..writeln('| --- | --- | --- | --- | --- |');
    for (final _DiagCheck c in checks) {
      final String safeDetail = c.detail.replaceAll('|', '\\|').replaceAll('\n', ' ');
      buf.writeln(
        '| ${c.id} | ${c.layer} | ${c.name} | ${_statusLabel(c.status)} | $safeDetail |',
      );
    }
    return buf.toString();
  }

  void _copyToClipboard(String content, String message) {
    Clipboard.setData(ClipboardData(text: content));
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(content: Text(message)),
    );
  }

  Widget _buildStatusPill(_DiagStatus status) {
    final Color color = _statusColor(status);
    return Container(
      padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 4),
      decoration: BoxDecoration(
        color: color.withAlpha(36),
        borderRadius: BorderRadius.circular(999),
        border: Border.all(color: color.withAlpha(140)),
      ),
      child: Text(
        _statusLabel(status),
        style: TextStyle(
          color: color,
          fontWeight: FontWeight.w700,
          fontSize: 12,
        ),
      ),
    );
  }

  Widget _buildLayerSummaryCard({
    required IconData icon,
    required String title,
    required _DiagStatus status,
    required String subtitle,
    VoidCallback? onRetry,
  }) {
    final Color color = _statusColor(status);
    return Card(
      child: ListTile(
        leading: Icon(icon, color: color),
        title: Text(title, style: const TextStyle(fontWeight: FontWeight.w600)),
        subtitle: Text(subtitle),
        trailing: onRetry == null
            ? _buildStatusPill(status)
            : Row(
                mainAxisSize: MainAxisSize.min,
                children: <Widget>[
                  _buildStatusPill(status),
                  const SizedBox(width: 4),
                  IconButton(
                    tooltip: 'Retry probe',
                    onPressed: _loading ? null : onRetry,
                    icon: const Icon(Icons.refresh_rounded, size: 18),
                  ),
                ],
              ),
      ),
    );
  }

  String _shortHash(Object? raw) {
    final String s = (raw ?? '').toString();
    if (s.length <= 16) return s;
    return '${s.substring(0, 16)}…';
  }

  Widget _buildTelemetryStatusCard({
    required BuildContext context,
    required IconData icon,
    required String title,
    required String endpoint,
    required _EndpointOutcome? outcome,
    required _DiagStatus Function(Map<String, dynamic> data) statusBuilder,
    required String Function(Map<String, dynamic> data) summaryBuilder,
    required List<String> Function(Map<String, dynamic> data) metricsBuilder,
  }) {
    final ColorScheme cs = Theme.of(context).colorScheme;

    if (outcome == null) {
      return Card(
        margin: const EdgeInsets.only(bottom: 8),
        child: ListTile(
          leading: const SizedBox(
            width: 20,
            height: 20,
            child: CircularProgressIndicator(strokeWidth: 2),
          ),
          title: Text(title, style: const TextStyle(fontWeight: FontWeight.w600)),
          subtitle: Text('Loading live telemetry from $endpoint…'),
        ),
      );
    }

    if (!outcome.ok) {
      return Card(
        margin: const EdgeInsets.only(bottom: 8),
        child: Padding(
          padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 12),
          child: Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: <Widget>[
              Icon(Icons.error_outline_rounded, color: _offlineColor),
              const SizedBox(width: 12),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    Row(
                      children: <Widget>[
                        Expanded(
                          child: Text(
                            title,
                            style: const TextStyle(fontWeight: FontWeight.w600),
                          ),
                        ),
                        const SizedBox(width: 8),
                        _buildStatusPill(_DiagStatus.offline),
                      ],
                    ),
                    const SizedBox(height: 4),
                    Text(
                      '$endpoint — '
                      '${(outcome.error != null && outcome.error!.trim().isNotEmpty) ? outcome.error! : "C++20 prismd offline or endpoint unavailable"}',
                      style: Theme.of(context)
                          .textTheme
                          .bodySmall
                          ?.copyWith(color: cs.error),
                    ),
                  ],
                ),
              ),
              const SizedBox(width: 8),
              TextButton.icon(
                onPressed: _loading ? null : _runDiagnostics,
                icon: _loading
                    ? const SizedBox(
                        width: 14,
                        height: 14,
                        child: CircularProgressIndicator(strokeWidth: 2),
                      )
                    : const Icon(Icons.refresh_rounded, size: 16),
                label: Text(_loading ? 'Retrying…' : 'Retry'),
              ),
            ],
          ),
        ),
      );
    }

    final Map<String, dynamic> data = outcome.data!;
    if (data.isEmpty) {
      return Card(
        margin: const EdgeInsets.only(bottom: 8),
        child: Padding(
          padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 12),
          child: Row(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: <Widget>[
              Icon(icon, color: _warnColor, size: 22),
              const SizedBox(width: 12),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    Row(
                      children: <Widget>[
                        Expanded(
                          child: Text(
                            title,
                            style: const TextStyle(fontWeight: FontWeight.w600),
                          ),
                        ),
                        const SizedBox(width: 8),
                        _buildStatusPill(_DiagStatus.warn),
                      ],
                    ),
                    const SizedBox(height: 4),
                    Text(
                      '$endpoint — No telemetry fields reported yet.',
                      style: Theme.of(context)
                          .textTheme
                          .bodySmall
                          ?.copyWith(color: cs.onSurfaceVariant),
                    ),
                  ],
                ),
              ),
              const SizedBox(width: 8),
              TextButton.icon(
                onPressed: _loading ? null : _runDiagnostics,
                icon: _loading
                    ? const SizedBox(
                        width: 14,
                        height: 14,
                        child: CircularProgressIndicator(strokeWidth: 2),
                      )
                    : const Icon(Icons.refresh_rounded, size: 16),
                label: Text(_loading ? 'Retrying…' : 'Retry'),
              ),
            ],
          ),
        ),
      );
    }

    final _DiagStatus status = statusBuilder(data);
    final Color color = _statusColor(status);
    final List<String> metrics = metricsBuilder(data);

    return Card(
      margin: const EdgeInsets.only(bottom: 8),
      child: Padding(
        padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 12),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: <Widget>[
            Row(
              children: <Widget>[
                Icon(icon, color: color, size: 22),
                const SizedBox(width: 12),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: <Widget>[
                      Text(
                        title,
                        style: const TextStyle(fontWeight: FontWeight.w600),
                      ),
                      Text(
                        endpoint,
                        style: Theme.of(context).textTheme.labelSmall?.copyWith(
                              fontFamily: 'monospace',
                              color: cs.onSurfaceVariant,
                            ),
                      ),
                    ],
                  ),
                ),
                const SizedBox(width: 8),
                _buildStatusPill(status),
              ],
            ),
            const SizedBox(height: 8),
            Text(
              summaryBuilder(data),
              style: Theme.of(context).textTheme.bodyMedium,
            ),
            if (metrics.isNotEmpty) ...<Widget>[
              const SizedBox(height: 8),
              Wrap(
                spacing: 6,
                runSpacing: 6,
                children: metrics
                    .map(
                      (String label) => Container(
                        padding: const EdgeInsets.symmetric(
                          horizontal: 8,
                          vertical: 4,
                        ),
                        decoration: BoxDecoration(
                          color: cs.surfaceContainerHighest,
                          borderRadius: BorderRadius.circular(6),
                        ),
                        child: Text(
                          label,
                          style: Theme.of(context).textTheme.labelSmall?.copyWith(
                                fontFamily: 'monospace',
                              ),
                        ),
                      ),
                    )
                    .toList(),
              ),
            ],
          ],
        ),
      ),
    );
  }

  Widget _buildDaemonOfflineBanner(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final String errDetail = (_apiResult?.daemonError ?? '').trim();

    return Card(
      color: cs.errorContainer,
      margin: const EdgeInsets.only(bottom: 16),
      child: Padding(
        padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 14),
        child: Row(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: <Widget>[
            Icon(Icons.cloud_off_rounded, color: cs.onErrorContainer, size: 24),
            const SizedBox(width: 12),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: <Widget>[
                  Text(
                    'C++20 prismd Daemon Offline',
                    style: Theme.of(context).textTheme.titleSmall?.copyWith(
                          fontWeight: FontWeight.w700,
                          color: cs.onErrorContainer,
                        ),
                  ),
                  const SizedBox(height: 4),
                  Text(
                    'Control plane unreachable at ${_client.baseUrl}. '
                    'Start local prismd and retry to inspect storage/TLS partition audits, '
                    '$_targetReleaseTag patch readiness, and the SHA-256 audit ledger.',
                    style: Theme.of(context).textTheme.bodySmall?.copyWith(
                          color: cs.onErrorContainer,
                        ),
                  ),
                  if (errDetail.isNotEmpty) ...<Widget>[
                    const SizedBox(height: 6),
                    Text(
                      errDetail,
                      style: Theme.of(context).textTheme.labelSmall?.copyWith(
                            fontFamily: 'monospace',
                            color: cs.onErrorContainer.withAlpha(220),
                          ),
                    ),
                  ],
                ],
              ),
            ),
            const SizedBox(width: 12),
            FilledButton.tonalIcon(
              onPressed: _loading ? null : _runDiagnostics,
              icon: _loading
                  ? const SizedBox(
                      width: 14,
                      height: 14,
                      child: CircularProgressIndicator(strokeWidth: 2),
                    )
                  : const Icon(Icons.refresh_rounded, size: 16),
              label: Text(_loading ? 'Retrying…' : 'Retry Connection'),
            ),
          ],
        ),
      ),
    );
  }

  Widget _buildReleaseReadinessCard(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final _ApiProbeResult? api = _apiResult;

    if (api == null) {
      return Card(
        margin: const EdgeInsets.only(bottom: 12),
        child: const ListTile(
          leading: SizedBox(
            width: 20,
            height: 20,
            child: CircularProgressIndicator(strokeWidth: 2),
          ),
          title: Text(
            '$_targetReleaseTag Engine Patch & C++20 Overlay Readiness',
            style: TextStyle(fontWeight: FontWeight.w600),
          ),
          subtitle: Text(
            'Probing $_expectedTotalPatches dual-engine patches, $_overlayCoverageSummary, WebGPU/shader coherence, and anchored screen geometry…',
          ),
        ),
      );
    }

    final _EndpointOutcome patchOut = api.enginePatchSummary;
    final _EndpointOutcome shaderOut = api.shaderCoherenceStatus;
    final _EndpointOutcome screenOut = api.anchorScreenSummary;
    final _EndpointOutcome rfpOut = api.rfpIsolationStatus;

    final bool anySignalReachable =
        patchOut.ok || shaderOut.ok || screenOut.ok || rfpOut.ok;

    if (!anySignalReachable) {
      return Card(
        margin: const EdgeInsets.only(bottom: 12),
        child: Padding(
          padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 14),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.start,
            children: <Widget>[
              Row(
                children: <Widget>[
                  Icon(Icons.rocket_launch_outlined, color: _offlineColor, size: 22),
                  const SizedBox(width: 12),
                  const Expanded(
                    child: Text(
                      '$_targetReleaseTag Engine Patch & C++20 Overlay Readiness',
                      style: TextStyle(fontWeight: FontWeight.w600),
                    ),
                  ),
                  const SizedBox(width: 8),
                  _buildStatusPill(_DiagStatus.offline),
                ],
              ),
              const SizedBox(height: 8),
              Text(
                'Awaiting C++20 prismd telemetry. $_targetReleaseTag baseline targets '
                '$_expectedTotalPatches dual-engine patches '
                '($_expectedChromiumPatches Chromium M159 + $_expectedGeckoPatches Gecko 159), '
                '$_expectedPrismdComponents prismd components, '
                '$_expectedRealDeviceCaptures real-device captures, and '
                '$_expectedCpp20DaemonSuites C++20 daemon suites with $_overlayCoverageSummary.',
                style: Theme.of(context)
                    .textTheme
                    .bodySmall
                    ?.copyWith(color: cs.onSurfaceVariant),
              ),
              const SizedBox(height: 8),
              Align(
                alignment: Alignment.centerRight,
                child: TextButton.icon(
                  onPressed: _loading ? null : _runDiagnostics,
                  icon: _loading
                      ? const SizedBox(
                          width: 14,
                          height: 14,
                          child: CircularProgressIndicator(strokeWidth: 2),
                        )
                      : const Icon(Icons.refresh_rounded, size: 16),
                  label: Text(_loading ? 'Retrying…' : 'Retry Readiness Probe'),
                ),
              ),
            ],
          ),
        ),
      );
    }

    final Map<String, dynamic>? ep = patchOut.data;
    final int chromiumPatches = ep != null ? _asInt(ep['chromium_patches']) : 0;
    final int geckoPatches = ep != null ? _asInt(ep['gecko_patches']) : 0;
    final int totalPatches = ep != null
        ? (ep['total_patches'] != null
            ? _asInt(ep['total_patches'])
            : chromiumPatches + geckoPatches)
        : 0;
    final bool patchReady = ep != null &&
        ep['chromium_series_present'] == true &&
        ep['gecko_series_present'] == true &&
        chromiumPatches >= _expectedChromiumPatches &&
        geckoPatches >= _expectedGeckoPatches &&
        totalPatches >= _expectedTotalPatches;

    final Map<String, dynamic>? sh = shaderOut.data;
    final int gpuAnchors = sh != null ? _asInt(sh['total_anchors']) : 0;
    final bool webgl2Anchored = sh?['webgl2_precision_anchored'] == true;
    final bool canvasDeterministic = sh?['canvas_warmup_deterministic'] == true;
    final bool webgpuShaderReady =
        sh != null && webgl2Anchored && canvasDeterministic && gpuAnchors > 0;

    final Map<String, dynamic>? sc = screenOut.data;
    final int screenAnchors = sc != null ? _asInt(sc['total_anchors']) : 0;
    final int uniqueResolutions = sc != null ? _asInt(sc['unique_resolutions']) : 0;
    final int uniqueDprs = sc != null ? _asInt(sc['unique_dprs']) : 0;
    final Map<String, dynamic>? rfp = rfpOut.data;
    final bool letterboxingEnabled = rfp?['letterboxing_enabled'] == true;
    final int stepX = rfp != null ? _asInt(rfp['letterbox_step_x']) : 0;
    final int stepY = rfp != null ? _asInt(rfp['letterbox_step_y']) : 0;
    final bool screenReady = sc != null &&
        screenAnchors > 0 &&
        uniqueResolutions > 0 &&
        uniqueDprs > 0 &&
        (rfp == null ||
            (rfp['first_party_isolation_enforced'] == true &&
                letterboxingEnabled));

    final _DiagStatus readinessStatus =
        (patchReady && webgpuShaderReady && screenReady)
            ? _DiagStatus.pass
            : _DiagStatus.warn;
    final Color statusColor = _statusColor(readinessStatus);

    final List<String> badges = <String>[
      patchOut.ok
          ? 'Patches: $totalPatches/$_expectedTotalPatches (Cr $chromiumPatches · Gk $geckoPatches)'
          : 'Patches: offline (target $_expectedTotalPatches)',
      'prismd Components: $_expectedPrismdComponents',
      'Real-Device Captures: $_expectedRealDeviceCaptures',
      'C++20 Daemon Suites: $_expectedCpp20DaemonSuites',
      'C++20 Overlay: $_expectedModuleCount hardened modules · $_expectedCAbiSymbols C-ABI symbols',
      'WebGPU Timestamp Guard: 0382/0377',
      shaderOut.ok
          ? 'GPU Coherence: ${webgpuShaderReady ? "READY" : "CHECK"} ($gpuAnchors anchors)'
          : 'GPU Coherence: offline',
      'ScreenDetails Guard: 0377/0372',
      screenOut.ok
          ? 'Screen Anchors: $screenAnchors ($uniqueResolutions res · $uniqueDprs DPR)'
          : 'Screen Anchors: offline',
      if (rfpOut.ok)
        'Letterbox: ${letterboxingEnabled ? "${stepX}x$stepY" : "OFF"}',
    ];

    return Card(
      margin: const EdgeInsets.only(bottom: 12),
      child: Padding(
        padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 14),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: <Widget>[
            Row(
              children: <Widget>[
                Icon(Icons.rocket_launch_outlined, color: statusColor, size: 22),
                const SizedBox(width: 12),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: <Widget>[
                      const Text(
                        '$_targetReleaseTag Engine Patch & C++20 Overlay Readiness',
                        style: TextStyle(fontWeight: FontWeight.w600),
                      ),
                      Text(
                        '$_expectedTotalPatches Dual-Engine Patches · $_expectedPrismdComponents prismd Components · $_expectedRealDeviceCaptures Real-Device Captures · $_expectedCpp20DaemonSuites C++20 Daemon Suites',
                        style: Theme.of(context).textTheme.labelSmall?.copyWith(
                              color: cs.onSurfaceVariant,
                            ),
                      ),
                    ],
                  ),
                ),
                const SizedBox(width: 8),
                _buildStatusPill(readinessStatus),
              ],
            ),
            const SizedBox(height: 8),
            Text(
              'Dual-engine patch series ${patchReady ? "meets" : "tracking"} $_targetReleaseTag '
              '($totalPatches/$_expectedTotalPatches dual-engine patches; $_overlayCoverageSummary) · '
              'WebGPU/WebGL2 coherence ${webgpuShaderReady ? "ready" : "degraded"} ($gpuAnchors GPU anchors) · '
              'Screen isolation ${screenReady ? "ready" : "degraded"} '
              '($screenAnchors anchored presets across $uniqueResolutions resolutions).',
              style: Theme.of(context).textTheme.bodyMedium,
            ),
            const SizedBox(height: 8),
            Wrap(
              spacing: 6,
              runSpacing: 6,
              children: badges
                  .map(
                    (String label) => Container(
                      padding: const EdgeInsets.symmetric(
                        horizontal: 8,
                        vertical: 4,
                      ),
                      decoration: BoxDecoration(
                        color: cs.surfaceContainerHighest,
                        borderRadius: BorderRadius.circular(6),
                      ),
                      child: Text(
                        label,
                        style: Theme.of(context).textTheme.labelSmall?.copyWith(
                              fontFamily: 'monospace',
                            ),
                      ),
                    ),
                  )
                  .toList(),
            ),
          ],
        ),
      ),
    );
  }

  Widget _buildPrivacyVaultTelemetrySection(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final _ApiProbeResult? api = _apiResult;

    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: <Widget>[
        Row(
          children: <Widget>[
            Expanded(
              child: Text(
                'Privacy, Vault & Engine Telemetry',
                style: Theme.of(context)
                    .textTheme
                    .titleMedium
                    ?.copyWith(fontWeight: FontWeight.w600),
              ),
            ),
            if (_loading)
              Row(
                mainAxisSize: MainAxisSize.min,
                children: <Widget>[
                  const SizedBox(
                    width: 14,
                    height: 14,
                    child: CircularProgressIndicator(strokeWidth: 2),
                  ),
                  const SizedBox(width: 6),
                  Text(
                    'Syncing…',
                    style: Theme.of(context)
                        .textTheme
                        .bodySmall
                        ?.copyWith(color: cs.onSurfaceVariant),
                  ),
                ],
              ),
          ],
        ),
        const SizedBox(height: 8),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.shield_outlined,
          title: 'RFP & First-Party Isolation',
          endpoint: '/api/v1/privacy/rfp-isolation-status',
          outcome: api?.rfpIsolationStatus,
          statusBuilder: (Map<String, dynamic> r) {
            final int total = _asInt(r['total_profiles']);
            final int isolated = _asInt(r['isolated_profiles']);
            final bool ok = r['first_party_isolation_enforced'] == true &&
                r['letterboxing_enabled'] == true &&
                r['raf_timing_coarsened'] == true &&
                r['cross_os_font_isolation'] == true &&
                (total == 0 || isolated == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> r) {
            final int isolated = _asInt(r['isolated_profiles']);
            final int total = _asInt(r['total_profiles']);
            final double pct = _asDouble(r['isolation_coverage_pct']);
            return '$isolated / $total profiles isolated '
                '(${pct.toStringAsFixed(1)}% coverage)';
          },
          metricsBuilder: (Map<String, dynamic> r) => <String>[
            'FPI: ${r['first_party_isolation_enforced'] == true ? "ON" : "OFF"}',
            'Letterbox: ${r['letterboxing_enabled'] == true ? "${_asInt(r['letterbox_step_x'])}x${_asInt(r['letterbox_step_y'])}" : "OFF"}',
            'rAF Coarsening: ${r['raf_timing_coarsened'] == true ? "ON" : "OFF"}',
            'Cross-OS Font Isolation: ${r['cross_os_font_isolation'] == true ? "ON" : "OFF"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.hub_outlined,
          title: 'Relay Pool Diagnostics',
          endpoint: '/api/v1/relays/pool-diagnostics',
          outcome: api?.relayPoolDiagnostics,
          statusBuilder: (Map<String, dynamic> rp) {
            final bool ok = rp['loopback_only_bind'] == true &&
                rp['dns_leak_guard_enforced'] == true;
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> rp) {
            final int active = _asInt(rp['active_relays']);
            final int bound = _asInt(rp['proxy_bound_profiles']);
            final int total = _asInt(rp['total_profiles']);
            final int direct = _asInt(rp['direct_profiles']);
            final double pct = _asDouble(rp['proxy_coverage_pct']);
            return '$active active relay${active == 1 ? "" : "s"} · '
                '$bound/$total proxy-bound · $direct direct '
                '(${pct.toStringAsFixed(1)}% coverage)';
          },
          metricsBuilder: (Map<String, dynamic> rp) => <String>[
            'Loopback-Only Bind: ${rp['loopback_only_bind'] == true ? "YES" : "NO"}',
            'DNS Leak Guard: ${rp['dns_leak_guard_enforced'] == true ? "ENFORCED" : "OFF"}',
            'Active Relays: ${_asInt(rp['active_relays'])}',
            'Proxy-Bound: ${_asInt(rp['proxy_bound_profiles'])}/${_asInt(rp['total_profiles'])}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.cookie_outlined,
          title: 'Cookie Jar Isolation Audit',
          endpoint: '/api/v1/privacy/cookie-isolation-audit',
          outcome: api?.cookieIsolationAudit,
          statusBuilder: (Map<String, dynamic> c) {
            final int total = _asInt(c['total_profiles']);
            final int isolated = _asInt(c['isolated_cookie_jars']);
            final bool ok = c['per_profile_db_partitioned'] == true &&
                c['first_party_cookie_jar_enforced'] == true &&
                c['portable_cookie_key_wrapped'] == true &&
                (total == 0 || isolated == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> c) {
            final int isolated = _asInt(c['isolated_cookie_jars']);
            final int total = _asInt(c['total_profiles']);
            final double pct = _asDouble(c['isolation_compliance_pct']);
            return '$isolated / $total isolated cookie jars '
                '(${pct.toStringAsFixed(1)}% isolation)';
          },
          metricsBuilder: (Map<String, dynamic> c) => <String>[
            'DB Partitioned: ${c['per_profile_db_partitioned'] == true ? "YES" : "NO"}',
            'First-Party Jar: ${c['first_party_cookie_jar_enforced'] == true ? "ENFORCED" : "OFF"}',
            'Portable Key Wrapped: ${c['portable_cookie_key_wrapped'] == true ? "YES" : "NO"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.key_rounded,
          title: 'Vault Key Rotation Plan',
          endpoint: '/api/v1/vault/rotation-plan',
          outcome: api?.vaultRotationPlan,
          statusBuilder: (Map<String, dynamic> vr) {
            final String cipher = (vr['active_cipher'] ?? '').toString();
            final String kdf = (vr['active_kdf'] ?? '').toString();
            final bool ok = vr['zero_downtime_supported'] == true &&
                cipher.isNotEmpty &&
                kdf.isNotEmpty;
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> vr) {
            final String cipher = (vr['active_cipher'] ?? 'unknown').toString();
            final String kdf = (vr['active_kdf'] ?? 'unknown').toString();
            final int profiles = _asInt(vr['total_profiles']);
            final int snapshots = _asInt(vr['total_snapshots']);
            final int batches = _asInt(vr['estimated_batches']);
            final int batchSize = _asInt(vr['recommended_batch_size']);
            return '$cipher · $kdf · $profiles profiles & $snapshots snapshots '
                '($batches batch${batches == 1 ? "" : "es"} @ size $batchSize)';
          },
          metricsBuilder: (Map<String, dynamic> vr) => <String>[
            'Zero-Downtime: ${vr['zero_downtime_supported'] == true ? "SUPPORTED" : "NO"}',
            'Cipher: ${vr['active_cipher'] ?? "unknown"}',
            'KDF: ${vr['active_kdf'] ?? "unknown"}',
            'Batches: ${_asInt(vr['estimated_batches'])} (size ${_asInt(vr['recommended_batch_size'])})',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.dns_outlined,
          title: 'DNS Partition Audit',
          endpoint: '/api/v1/privacy/dns-partition-audit',
          outcome: api?.dnsPartitionAudit,
          statusBuilder: (Map<String, dynamic> d) {
            final int total = _asInt(d['total_profiles']);
            final double pct = _asDouble(d['dns_isolation_coverage_pct']);
            final bool ok = d['per_profile_dns_cache_isolated'] == true &&
                d['proxy_tunnel_dns_enforced'] == true &&
                d['host_os_dns_fallback_disabled'] == true &&
                (total == 0 || pct >= 100.0);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> d) {
            final int tunneled = _asInt(d['proxy_tunneled_profiles']);
            final int total = _asInt(d['total_profiles']);
            final int relays = _asInt(d['active_relays']);
            final double pct = _asDouble(d['dns_isolation_coverage_pct']);
            return '$tunneled/$total proxy-tunneled · '
                '$relays active relay${relays == 1 ? "" : "s"} '
                '(${pct.toStringAsFixed(1)}% DNS isolation)';
          },
          metricsBuilder: (Map<String, dynamic> d) => <String>[
            'DNS Cache Isolated: ${d['per_profile_dns_cache_isolated'] == true ? "YES" : "NO"}',
            'Proxy Tunnel DNS: ${d['proxy_tunnel_dns_enforced'] == true ? "ENFORCED" : "OFF"}',
            'Host DNS Fallback: ${d['host_os_dns_fallback_disabled'] == true ? "DISABLED" : "ENABLED"}',
            'Active Relays: ${_asInt(d['active_relays'])}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.gradient_rounded,
          title: 'Shader & Audio Coherence',
          endpoint: '/api/v1/engine/shader-coherence-status',
          outcome: api?.shaderCoherenceStatus,
          statusBuilder: (Map<String, dynamic> sc) {
            final bool ok = sc['webgl2_precision_anchored'] == true &&
                sc['canvas_warmup_deterministic'] == true &&
                sc['webaudio_fft_floor_enforced'] == true &&
                _asInt(sc['total_anchors']) > 0;
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> sc) {
            final int anchors = _asInt(sc['total_anchors']);
            final int profiles = _asInt(sc['total_profiles']);
            final int d3d11 = _asInt(sc['d3d11_anchors']);
            final int metal = _asInt(sc['metal_anchors']);
            final int vulkan = _asInt(sc['vulkan_anchors']);
            final int opengl = _asInt(sc['opengl_anchors']);
            return '$anchors GPU anchors · $profiles profiles '
                '(D3D11: $d3d11, Metal: $metal, Vulkan: $vulkan, OpenGL: $opengl)';
          },
          metricsBuilder: (Map<String, dynamic> sc) => <String>[
            'WebGL2 Precision: ${sc['webgl2_precision_anchored'] == true ? "ANCHORED" : "OFF"}',
            'Canvas Warmup: ${sc['canvas_warmup_deterministic'] == true ? "DETERMINISTIC" : "OFF"}',
            'WebAudio FFT Floor: ${sc['webaudio_fft_floor_enforced'] == true ? "ENFORCED" : "OFF"}',
            'Anchors: ${_asInt(sc['total_anchors'])} (D3D11 ${_asInt(sc['d3d11_anchors'])} · Metal ${_asInt(sc['metal_anchors'])} · Vulkan ${_asInt(sc['vulkan_anchors'])} · OpenGL ${_asInt(sc['opengl_anchors'])})',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.storage_outlined,
          title: 'Storage Partition Audit',
          endpoint: '/api/v1/privacy/storage-partition-audit',
          outcome: api?.storagePartitionAudit,
          statusBuilder: (Map<String, dynamic> sp) {
            final int total = _asInt(sp['total_profiles']);
            final int partitioned = _asInt(sp['partitioned_profiles']);
            final bool ok = sp['fpi_storage_key_enforced'] == true &&
                sp['broadcast_channel_isolated'] == true &&
                sp['shared_worker_isolated'] == true &&
                sp['web_locks_isolated'] == true &&
                sp['quota_gib_bucketing_enabled'] == true &&
                (total == 0 || partitioned == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> sp) {
            final int partitioned = _asInt(sp['partitioned_profiles']);
            final int total = _asInt(sp['total_profiles']);
            final double pct = _asDouble(sp['partition_coverage_pct']);
            return '$partitioned / $total profiles partitioned '
                '(${pct.toStringAsFixed(1)}% coverage)';
          },
          metricsBuilder: (Map<String, dynamic> sp) => <String>[
            'FPI Storage Key: ${sp['fpi_storage_key_enforced'] == true ? "ENFORCED" : "OFF"}',
            'BroadcastChannel: ${sp['broadcast_channel_isolated'] == true ? "ISOLATED" : "OFF"}',
            'SharedWorker: ${sp['shared_worker_isolated'] == true ? "ISOLATED" : "OFF"}',
            'Web Locks: ${sp['web_locks_isolated'] == true ? "ISOLATED" : "OFF"}',
            'Quota GiB Bucketing: ${sp['quota_gib_bucketing_enabled'] == true ? "ON" : "OFF"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.lock_outline_rounded,
          title: 'TLS & QUIC Partition Status',
          endpoint: '/api/v1/privacy/tls-partition-status',
          outcome: api?.tlsPartitionStatus,
          statusBuilder: (Map<String, dynamic> tp) {
            final int total = _asInt(tp['total_profiles']);
            final double pct = _asDouble(tp['tls_isolation_coverage_pct']);
            final bool ok = tp['session_ticket_fpi_isolated'] == true &&
                tp['ocsp_cache_isolated'] == true &&
                tp['client_cert_cache_isolated'] == true &&
                tp['quic_coalescing_isolated'] == true &&
                (total == 0 || pct >= 100.0);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> tp) {
            final int total = _asInt(tp['total_profiles']);
            final int relays = _asInt(tp['active_relays']);
            final double pct = _asDouble(tp['tls_isolation_coverage_pct']);
            return '$total profile${total == 1 ? "" : "s"} · '
                '$relays active relay${relays == 1 ? "" : "s"} '
                '(${pct.toStringAsFixed(1)}% TLS isolation)';
          },
          metricsBuilder: (Map<String, dynamic> tp) => <String>[
            'Session Tickets FPI: ${tp['session_ticket_fpi_isolated'] == true ? "ISOLATED" : "OFF"}',
            'OCSP Cache: ${tp['ocsp_cache_isolated'] == true ? "ISOLATED" : "OFF"}',
            'Client Cert Cache: ${tp['client_cert_cache_isolated'] == true ? "ISOLATED" : "OFF"}',
            'QUIC Coalescing: ${tp['quic_coalescing_isolated'] == true ? "ISOLATED" : "OFF"}',
            'Active Relays: ${_asInt(tp['active_relays'])}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.http_rounded,
          title: 'Network Header Coherence',
          endpoint: '/api/v1/privacy/network-header-coherence',
          outcome: api?.networkHeaderCoherence,
          statusBuilder: (Map<String, dynamic> nh) {
            final int total = _asInt(nh['total_profiles']);
            final int coherent = _asInt(nh['coherent_profiles']);
            final bool ok = nh['accept_language_rfp_normalized'] == true &&
                nh['referer_strict_trimmed'] == true &&
                nh['client_hints_os_coherent'] == true &&
                nh['websocket_sse_fpi_isolated'] == true &&
                (total == 0 || coherent == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> nh) {
            final int coherent = _asInt(nh['coherent_profiles']);
            final int total = _asInt(nh['total_profiles']);
            final double pct = _asDouble(nh['coherence_coverage_pct']);
            return '$coherent / $total profiles header-coherent '
                '(${pct.toStringAsFixed(1)}% coverage)';
          },
          metricsBuilder: (Map<String, dynamic> nh) => <String>[
            'Accept-Language RFP: ${nh['accept_language_rfp_normalized'] == true ? "NORMALIZED" : "OFF"}',
            'Referer Trim: ${nh['referer_strict_trimmed'] == true ? "STRICT" : "OFF"}',
            'Client Hints OS: ${nh['client_hints_os_coherent'] == true ? "COHERENT" : "OFF"}',
            'WS/SSE FPI: ${nh['websocket_sse_fpi_isolated'] == true ? "ISOLATED" : "OFF"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.perm_media_outlined,
          title: 'Media Surface Isolation',
          endpoint: '/api/v1/privacy/media-surface-isolation',
          outcome: api?.mediaSurfaceIsolation,
          statusBuilder: (Map<String, dynamic> ms) {
            final int total = _asInt(ms['total_profiles']);
            final int isolated = _asInt(ms['isolated_profiles']);
            final bool ok = ms['audio_sinkid_isolated'] == true &&
                ms['battery_vibration_suppressed'] == true &&
                ms['wake_lock_eyedropper_guarded'] == true &&
                ms['webrtc_rtp_order_anchored'] == true &&
                (total == 0 || isolated == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> ms) {
            final int isolated = _asInt(ms['isolated_profiles']);
            final int total = _asInt(ms['total_profiles']);
            final double pct = _asDouble(ms['isolation_coverage_pct']);
            return '$isolated / $total profiles media-isolated '
                '(${pct.toStringAsFixed(1)}% coverage)';
          },
          metricsBuilder: (Map<String, dynamic> ms) => <String>[
            'Audio sinkId: ${ms['audio_sinkid_isolated'] == true ? "ISOLATED" : "OFF"}',
            'Battery/Vibration: ${ms['battery_vibration_suppressed'] == true ? "SUPPRESSED" : "OFF"}',
            'WakeLock/EyeDropper: ${ms['wake_lock_eyedropper_guarded'] == true ? "GUARDED" : "OFF"}',
            'WebRTC RTP Order: ${ms['webrtc_rtp_order_anchored'] == true ? "ANCHORED" : "OFF"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.palette_outlined,
          title: 'Canvas & WebGPU Coherence',
          endpoint: '/api/v1/engine/canvas-webgpu-coherence',
          outcome: api?.canvasWebGpuCoherence,
          statusBuilder: (Map<String, dynamic> cw) {
            final int total = _asInt(cw['total_profiles']);
            final int coherent = _asInt(cw['coherent_profiles']);
            final bool ok = cw['color_space_anchored'] == true &&
                cw['png_filter_deterministic'] == true &&
                cw['webgpu_timestamp_coarsened'] == true &&
                _asInt(cw['webgpu_timestamp_bucket_us']) > 0 &&
                cw['preferred_canvas_format_anchored'] == true &&
                (total == 0 || coherent == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> cw) {
            final int coherent = _asInt(cw['coherent_profiles']);
            final int total = _asInt(cw['total_profiles']);
            final double pct = _asDouble(cw['coherence_coverage_pct']);
            final int bucketUs = _asInt(cw['webgpu_timestamp_bucket_us']);
            return '$coherent / $total profiles canvas/WebGPU-coherent '
                '(${pct.toStringAsFixed(1)}% · ${bucketUs}us timestamp bucket)';
          },
          metricsBuilder: (Map<String, dynamic> cw) => <String>[
            'Color Space: ${cw['color_space_anchored'] == true ? "ANCHORED" : "OFF"}',
            'PNG Filter: ${cw['png_filter_deterministic'] == true ? "DETERMINISTIC" : "OFF"}',
            'WebGPU Timestamp: ${cw['webgpu_timestamp_coarsened'] == true ? "${_asInt(cw['webgpu_timestamp_bucket_us'])}us" : "OFF"}',
            'Canvas Format: ${cw['preferred_canvas_format_anchored'] == true ? "ANCHORED" : "OFF"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.verified_user_outlined,
          title: 'Vault Zero-Knowledge Audit',
          endpoint: '/api/v1/vault/zero-knowledge-audit',
          outcome: api?.vaultZeroKnowledgeAudit,
          statusBuilder: (Map<String, dynamic> zk) {
            final String cipher = (zk['cipher'] ?? '').toString();
            final String kdf = (zk['kdf'] ?? '').toString();
            final double score = _asDouble(zk['compliance_score_pct']);
            final bool ok = cipher.isNotEmpty &&
                kdf.isNotEmpty &&
                zk['zero_plaintext_at_rest'] == true &&
                zk['local_key_custody_only'] == true &&
                zk['aead_tag_verified'] == true &&
                score >= 100.0;
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> zk) {
            final String cipher = (zk['cipher'] ?? 'unknown').toString();
            final String kdf = (zk['kdf'] ?? 'unknown').toString();
            final int profiles = _asInt(zk['audited_profiles']);
            final int snapshots = _asInt(zk['audited_snapshots']);
            final double score = _asDouble(zk['compliance_score_pct']);
            return '$cipher · $kdf · ${score.toStringAsFixed(1)}% score '
                '($profiles profiles, $snapshots snapshots audited)';
          },
          metricsBuilder: (Map<String, dynamic> zk) => <String>[
            'Cipher: ${zk['cipher'] ?? "unknown"}',
            'KDF: ${zk['kdf'] ?? "unknown"}',
            'Zero Plaintext: ${zk['zero_plaintext_at_rest'] == true ? "YES" : "NO"}',
            'Local Key Custody: ${zk['local_key_custody_only'] == true ? "ONLY" : "NO"}',
            'AEAD Tag: ${zk['aead_tag_verified'] == true ? "VERIFIED" : "NO"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.router_outlined,
          title: 'WebRTC Leak Audit',
          endpoint: '/api/v1/privacy/webrtc-leak-audit',
          outcome: api?.webRtcLeakAudit,
          statusBuilder: (Map<String, dynamic> wla) {
            final int total = _asInt(wla['total_profiles']);
            final int proxyProtected = _asInt(wla['proxy_protected_profiles']);
            final bool ok = wla['private_lan_ip_blocked'] == true &&
                wla['mdns_local_host_stripped'] == true &&
                wla['ephemeral_ice_ufrag_enforced'] == true &&
                (total == 0 || proxyProtected == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> wla) {
            final int proxyProtected = _asInt(wla['proxy_protected_profiles']);
            final int total = _asInt(wla['total_profiles']);
            final int relays = _asInt(wla['active_relays']);
            final double pct = _asDouble(wla['leak_protection_pct']);
            return '$proxyProtected / $total proxy-protected · '
                '$relays active relay${relays == 1 ? "" : "s"} '
                '(${pct.toStringAsFixed(1)}% leak protection)';
          },
          metricsBuilder: (Map<String, dynamic> wla) => <String>[
            'Private LAN IP: ${wla['private_lan_ip_blocked'] == true ? "BLOCKED" : "EXPOSED"}',
            'mDNS .local: ${wla['mdns_local_host_stripped'] == true ? "STRIPPED" : "EXPOSED"}',
            'ICE ufrag: ${wla['ephemeral_ice_ufrag_enforced'] == true ? "EPHEMERAL" : "STATIC"}',
            'Active Relays: ${_asInt(wla['active_relays'])}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.language_rounded,
          title: 'Locale & Sensor Coherence',
          endpoint: '/api/v1/privacy/locale-sensor-coherence',
          outcome: api?.localeSensorCoherence,
          statusBuilder: (Map<String, dynamic> lsc) {
            final int total = _asInt(lsc['total_profiles']);
            final int coherent = _asInt(lsc['coherent_profiles']);
            final bool ok = lsc['bcp47_timezone_coherent'] == true &&
                lsc['desktop_touch_points_clamped'] == true &&
                lsc['desktop_motion_sensors_blocked'] == true &&
                lsc['media_device_labels_masked'] == true &&
                (total == 0 || coherent == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> lsc) {
            final int coherent = _asInt(lsc['coherent_profiles']);
            final int total = _asInt(lsc['total_profiles']);
            final double pct = _asDouble(lsc['coherence_coverage_pct']);
            return '$coherent / $total profiles locale/sensor-coherent '
                '(${pct.toStringAsFixed(1)}% coverage)';
          },
          metricsBuilder: (Map<String, dynamic> lsc) => <String>[
            'BCP-47 / TZ: ${lsc['bcp47_timezone_coherent'] == true ? "COHERENT" : "DRIFT"}',
            'Desktop Touch: ${lsc['desktop_touch_points_clamped'] == true ? "CLAMPED" : "OFF"}',
            'Motion Sensors: ${lsc['desktop_motion_sensors_blocked'] == true ? "BLOCKED" : "OPEN"}',
            'Media Labels: ${lsc['media_device_labels_masked'] == true ? "MASKED" : "EXPOSED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.devices_other_outlined,
          title: 'WebCodecs & Peripheral Guard',
          endpoint: '/api/v1/privacy/webcodecs-peripheral-guard',
          outcome: api?.webCodecsPeripheralGuard,
          statusBuilder: (Map<String, dynamic> wpg) {
            final int total = _asInt(wpg['total_profiles']);
            final int guarded = _asInt(wpg['guarded_profiles']);
            final bool ok = wpg['webcodecs_concurrency_clamped'] == true &&
                _asInt(wpg['max_concurrent_decoders']) > 0 &&
                wpg['peripheral_apis_blocked_by_default'] == true &&
                wpg['bluetooth_discovery_suppressed'] == true &&
                (total == 0 || guarded == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> wpg) {
            final int guarded = _asInt(wpg['guarded_profiles']);
            final int total = _asInt(wpg['total_profiles']);
            final int maxDecoders = _asInt(wpg['max_concurrent_decoders']);
            final double pct = _asDouble(wpg['guard_coverage_pct']);
            return '$guarded / $total profiles guarded '
                '(${pct.toStringAsFixed(1)}% · max $maxDecoders decoders)';
          },
          metricsBuilder: (Map<String, dynamic> wpg) => <String>[
            'WebCodecs Clamp: ${wpg['webcodecs_concurrency_clamped'] == true ? "MAX ${_asInt(wpg['max_concurrent_decoders'])}" : "OFF"}',
            'Peripheral APIs: ${wpg['peripheral_apis_blocked_by_default'] == true ? "BLOCKED" : "OPEN"}',
            'Bluetooth Discovery: ${wpg['bluetooth_discovery_suppressed'] == true ? "SUPPRESSED" : "OPEN"}',
            'Guarded: ${_asInt(wpg['guarded_profiles'])}/${_asInt(wpg['total_profiles'])}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.public_outlined,
          title: 'FPI Network Summary',
          endpoint: '/api/v1/privacy/fpi-network-summary',
          outcome: api?.fpiNetworkSummary,
          statusBuilder: (Map<String, dynamic> fns) {
            final int total = _asInt(fns['total_profiles']);
            final double pct = _asDouble(fns['fpi_compliance_pct']);
            final bool ok = fns['dns_prefetch_isolated'] == true &&
                fns['http3_grease_coherent'] == true &&
                fns['csp_reporting_partitioned'] == true &&
                fns['ad_topics_suppressed'] == true &&
                fns['storage_access_strict'] == true &&
                (total == 0 || pct >= 100.0);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> fns) {
            final int total = _asInt(fns['total_profiles']);
            final int relays = _asInt(fns['active_relays']);
            final double pct = _asDouble(fns['fpi_compliance_pct']);
            return '$total profile${total == 1 ? "" : "s"} · '
                '$relays active relay${relays == 1 ? "" : "s"} '
                '(${pct.toStringAsFixed(1)}% FPI network isolation)';
          },
          metricsBuilder: (Map<String, dynamic> fns) => <String>[
            'DNS Prefetch: ${fns['dns_prefetch_isolated'] == true ? "ISOLATED" : "OFF"}',
            'HTTP/3 GREASE: ${fns['http3_grease_coherent'] == true ? "COHERENT" : "OFF"}',
            'CSP Reporting: ${fns['csp_reporting_partitioned'] == true ? "PARTITIONED" : "OFF"}',
            'Ad Topics: ${fns['ad_topics_suppressed'] == true ? "SUPPRESSED" : "OPEN"}',
            'Storage Access: ${fns['storage_access_strict'] == true ? "STRICT" : "RELAXED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.timer_outlined,
          title: 'Timing Precision Audit',
          endpoint: '/api/v1/privacy/timing-precision-audit',
          outcome: api?.timingPrecisionAudit,
          statusBuilder: (Map<String, dynamic> tpa) {
            final int total = _asInt(tpa['total_profiles']);
            final int audited = _asInt(tpa['audited_profiles']);
            final bool ok = tpa['timer_coarsening_enabled'] == true &&
                _asInt(tpa['performance_now_resolution_us']) > 0 &&
                tpa['shared_array_buffer_isolated'] == true &&
                tpa['deterministic_jitter_per_profile'] == true &&
                (total == 0 || audited == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> tpa) {
            final int audited = _asInt(tpa['audited_profiles']);
            final int total = _asInt(tpa['total_profiles']);
            final int resUs = _asInt(tpa['performance_now_resolution_us']);
            final double pct = _asDouble(tpa['coverage_pct']);
            return '$audited / $total profiles audited '
                '(${pct.toStringAsFixed(1)}% · ${resUs}us resolution)';
          },
          metricsBuilder: (Map<String, dynamic> tpa) => <String>[
            'Timer Coarsening: ${tpa['timer_coarsening_enabled'] == true ? "${_asInt(tpa['performance_now_resolution_us'])}us" : "OFF"}',
            'SharedArrayBuffer: ${tpa['shared_array_buffer_isolated'] == true ? "ISOLATED" : "SHARED"}',
            'Per-Profile Jitter: ${tpa['deterministic_jitter_per_profile'] == true ? "DETERMINISTIC" : "OFF"}',
            'Audited: ${_asInt(tpa['audited_profiles'])}/${_asInt(tpa['total_profiles'])}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.device_hub_outlined,
          title: 'Relay Circuit Isolation',
          endpoint: '/api/v1/relays/circuit-isolation',
          outcome: api?.relayCircuitIsolation,
          statusBuilder: (Map<String, dynamic> rci) {
            final int total = _asInt(rci['total_profiles']);
            final int isolated = _asInt(rci['isolated_circuits']);
            final bool ok = rci['per_profile_circuit_isolation'] == true &&
                rci['credential_redaction_enforced'] == true &&
                (total == 0 || isolated == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> rci) {
            final int isolated = _asInt(rci['isolated_circuits']);
            final int total = _asInt(rci['total_profiles']);
            final int relayBacked = _asInt(rci['relay_backed_profiles']);
            final int direct = _asInt(rci['direct_profiles']);
            final double pct = _asDouble(rci['isolation_coverage_pct']);
            return '$isolated / $total isolated circuits · '
                '$relayBacked relay-backed · $direct direct '
                '(${pct.toStringAsFixed(1)}% coverage)';
          },
          metricsBuilder: (Map<String, dynamic> rci) => <String>[
            'Per-Profile Circuit: ${rci['per_profile_circuit_isolation'] == true ? "ISOLATED" : "SHARED"}',
            'Credential Redaction: ${rci['credential_redaction_enforced'] == true ? "ENFORCED" : "OFF"}',
            'Relay-Backed: ${_asInt(rci['relay_backed_profiles'])}',
            'Direct: ${_asInt(rci['direct_profiles'])}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.cookie_outlined,
          title: 'CHIPS & Bounce Isolation',
          endpoint: '/api/v1/privacy/chips-bounce-isolation',
          outcome: api?.chipsBounceIsolation,
          statusBuilder: (Map<String, dynamic> cbi) {
            final int total = _asInt(cbi['total_profiles']);
            final int protected = _asInt(cbi['protected_profiles']);
            final bool ok = cbi['chips_partitioned_cookies_enforced'] == true &&
                cbi['bounce_tracking_purge_enabled'] == true &&
                cbi['storage_buckets_isolated'] == true &&
                (total == 0 || protected == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> cbi) {
            final int protected = _asInt(cbi['protected_profiles']);
            final int total = _asInt(cbi['total_profiles']);
            final double pct = _asDouble(cbi['protection_coverage_pct']);
            return '$protected / $total profiles protected '
                '(${pct.toStringAsFixed(1)}% CHIPS & bounce coverage)';
          },
          metricsBuilder: (Map<String, dynamic> cbi) => <String>[
            'CHIPS Cookies: ${cbi['chips_partitioned_cookies_enforced'] == true ? "PARTITIONED" : "OFF"}',
            'Bounce Purge: ${cbi['bounce_tracking_purge_enabled'] == true ? "ENABLED" : "OFF"}',
            'Storage Buckets: ${cbi['storage_buckets_isolated'] == true ? "ISOLATED" : "SHARED"}',
            'Protected: ${_asInt(cbi['protected_profiles'])}/${_asInt(cbi['total_profiles'])}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.enhanced_encryption_outlined,
          title: 'Vault KDF Integrity',
          endpoint: '/api/v1/vault/kdf-integrity',
          outcome: api?.vaultKdfIntegrity,
          statusBuilder: (Map<String, dynamic> vki) {
            final int total = _asInt(vki['total_profiles']);
            final int encrypted = _asInt(vki['encrypted_profiles']);
            final bool ok = vki['aes_256_gcm_enforced'] == true &&
                vki['portable_profile_key_isolated'] == true &&
                vki['zero_plaintext_leakage'] == true &&
                _asInt(vki['kdf_min_iterations']) >= 200000 &&
                (total == 0 || encrypted == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> vki) {
            final int encrypted = _asInt(vki['encrypted_profiles']);
            final int total = _asInt(vki['total_profiles']);
            final int minIter = _asInt(vki['kdf_min_iterations']);
            final double pct = _asDouble(vki['integrity_coverage_pct']);
            return '$encrypted / $total profiles encrypted '
                '(${pct.toStringAsFixed(1)}% · min $minIter KDF iterations)';
          },
          metricsBuilder: (Map<String, dynamic> vki) => <String>[
            'AES-256-GCM: ${vki['aes_256_gcm_enforced'] == true ? "ENFORCED" : "OFF"}',
            'KDF Iterations: >=${_asInt(vki['kdf_min_iterations'])}',
            'Portable Key: ${vki['portable_profile_key_isolated'] == true ? "ISOLATED" : "SHARED"}',
            'Zero Plaintext: ${vki['zero_plaintext_leakage'] == true ? "VERIFIED" : "WARN"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.font_download_outlined,
          title: 'Font & Subframe Coherence',
          endpoint: '/api/v1/privacy/font-subframe-coherence',
          outcome: api?.fontSubframeCoherence,
          statusBuilder: (Map<String, dynamic> fsc) {
            final int total = _asInt(fsc['total_profiles']);
            final int coherent = _asInt(fsc['coherent_profiles']);
            final bool ok = fsc['os_bundled_fonts_enforced'] == true &&
                _asInt(fsc['max_exposed_fonts']) > 0 &&
                fsc['subframe_commit_coarsened'] == true &&
                fsc['offscreen_canvas_seeded'] == true &&
                (total == 0 || coherent == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> fsc) {
            final int coherent = _asInt(fsc['coherent_profiles']);
            final int total = _asInt(fsc['total_profiles']);
            final int maxFonts = _asInt(fsc['max_exposed_fonts']);
            final double pct = _asDouble(fsc['coherence_pct']);
            return '$coherent / $total profiles coherent '
                '(${pct.toStringAsFixed(1)}% · max $maxFonts OS fonts)';
          },
          metricsBuilder: (Map<String, dynamic> fsc) => <String>[
            'OS Bundled Fonts: ${fsc['os_bundled_fonts_enforced'] == true ? "ENFORCED" : "OFF"}',
            'Max Exposed Fonts: ${_asInt(fsc['max_exposed_fonts'])}',
            'Subframe Commit: ${fsc['subframe_commit_coarsened'] == true ? "COARSENED" : "RAW"}',
            'OffscreenCanvas: ${fsc['offscreen_canvas_seeded'] == true ? "SEEDED" : "UNSEEDED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.vpn_lock_outlined,
          title: 'Network ECH & ALPS Status',
          endpoint: '/api/v1/privacy/network-ech-alps-status',
          outcome: api?.networkEchAlpsStatus,
          statusBuilder: (Map<String, dynamic> nea) {
            final int total = _asInt(nea['total_profiles']);
            final int isolated = _asInt(nea['isolated_profiles']);
            final bool ok = nea['ech_config_partitioned'] == true &&
                nea['tls_alps_coherent'] == true &&
                nea['early_hints_103_isolated'] == true &&
                nea['nel_reporting_suppressed'] == true &&
                (total == 0 || isolated == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> nea) {
            final int isolated = _asInt(nea['isolated_profiles']);
            final int total = _asInt(nea['total_profiles']);
            final double pct = _asDouble(nea['isolation_pct']);
            return '$isolated / $total profiles isolated '
                '(${pct.toStringAsFixed(1)}% ECH/ALPS/NEL isolation)';
          },
          metricsBuilder: (Map<String, dynamic> nea) => <String>[
            'ECH Config: ${nea['ech_config_partitioned'] == true ? "PARTITIONED" : "SHARED"}',
            'TLS ALPS: ${nea['tls_alps_coherent'] == true ? "COHERENT" : "OFF"}',
            '103 Early Hints: ${nea['early_hints_103_isolated'] == true ? "ISOLATED" : "SHARED"}',
            'NEL Reporting: ${nea['nel_reporting_suppressed'] == true ? "SUPPRESSED" : "OPEN"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.graphic_eq_outlined,
          title: 'Audio & WebAuthn Guard',
          endpoint: '/api/v1/privacy/audio-webauthn-guard',
          outcome: api?.audioWebAuthnGuard,
          statusBuilder: (Map<String, dynamic> awg) {
            final int total = _asInt(awg['total_profiles']);
            final int guarded = _asInt(awg['guarded_profiles']);
            final bool ok = awg['biquad_coeff_deterministic'] == true &&
                awg['compressor_reduction_clamped'] == true &&
                awg['webauthn_prf_isolated'] == true &&
                awg['media_session_coarsened'] == true &&
                (total == 0 || guarded == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> awg) {
            final int guarded = _asInt(awg['guarded_profiles']);
            final int total = _asInt(awg['total_profiles']);
            final double pct = _asDouble(awg['guard_coverage_pct']);
            return '$guarded / $total profiles guarded '
                '(${pct.toStringAsFixed(1)}% Audio/WebAuthn guard)';
          },
          metricsBuilder: (Map<String, dynamic> awg) => <String>[
            'Biquad Coeffs: ${awg['biquad_coeff_deterministic'] == true ? "DETERMINISTIC" : "DRIFT"}',
            'Compressor Reduction: ${awg['compressor_reduction_clamped'] == true ? "CLAMPED" : "RAW"}',
            'WebAuthn PRF: ${awg['webauthn_prf_isolated'] == true ? "ISOLATED" : "SHARED"}',
            'Media Session: ${awg['media_session_coarsened'] == true ? "COARSENED" : "RAW"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.sync_lock_outlined,
          title: 'CookieStore & Sync Isolation',
          endpoint: '/api/v1/privacy/cookiestore-sync-isolation',
          outcome: api?.cookieStoreSyncIsolation,
          statusBuilder: (Map<String, dynamic> csi) {
            final int total = _asInt(csi['total_profiles']);
            final int isolated = _asInt(csi['isolated_profiles']);
            final bool ok = csi['cookie_store_fpi_enforced'] == true &&
                csi['background_sync_isolated'] == true &&
                csi['push_subscription_partitioned'] == true &&
                csi['doh_bootstrap_isolated'] == true &&
                (total == 0 || isolated == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> csi) {
            final int isolated = _asInt(csi['isolated_profiles']);
            final int total = _asInt(csi['total_profiles']);
            final double pct = _asDouble(csi['isolation_coverage_pct']);
            return '$isolated / $total profiles isolated '
                '(${pct.toStringAsFixed(1)}% CookieStore/Sync/DoH isolation)';
          },
          metricsBuilder: (Map<String, dynamic> csi) => <String>[
            'CookieStore FPI: ${csi['cookie_store_fpi_enforced'] == true ? "ENFORCED" : "OFF"}',
            'Background Sync: ${csi['background_sync_isolated'] == true ? "ISOLATED" : "SHARED"}',
            'Push Subscriptions: ${csi['push_subscription_partitioned'] == true ? "PARTITIONED" : "SHARED"}',
            'DoH Bootstrap: ${csi['doh_bootstrap_isolated'] == true ? "ISOLATED" : "SHARED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.memory_outlined,
          title: 'WebGPU Pipeline Isolation',
          endpoint: '/api/v1/privacy/webgpu-pipeline-isolation',
          outcome: api?.webgpuPipelineIsolation,
          statusBuilder: (Map<String, dynamic> wpi) {
            final int total = _asInt(wpi['total_profiles']);
            final int isolated = _asInt(wpi['isolated_profiles']);
            final bool ok = wpi['pipeline_cache_partitioned'] == true &&
                wpi['wgsl_f32_deterministic'] == true &&
                wpi['shader_warmup_isolated'] == true &&
                (total == 0 || isolated == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> wpi) {
            final int isolated = _asInt(wpi['isolated_profiles']);
            final int total = _asInt(wpi['total_profiles']);
            final double pct = _asDouble(wpi['isolation_pct']);
            return '$isolated / $total profiles isolated '
                '(${pct.toStringAsFixed(1)}% WebGPU pipeline isolation)';
          },
          metricsBuilder: (Map<String, dynamic> wpi) => <String>[
            'Pipeline Cache: ${wpi['pipeline_cache_partitioned'] == true ? "PARTITIONED" : "SHARED"}',
            'WGSL f32 Math: ${wpi['wgsl_f32_deterministic'] == true ? "DETERMINISTIC" : "DRIFT"}',
            'Shader Warmup: ${wpi['shader_warmup_isolated'] == true ? "ISOLATED" : "SHARED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.aspect_ratio_outlined,
          title: 'Letterbox & SCTP Audit',
          endpoint: '/api/v1/privacy/letterbox-sctp-audit',
          outcome: api?.letterboxSctpAudit,
          statusBuilder: (Map<String, dynamic> lsa) {
            final int total = _asInt(lsa['total_profiles']);
            final int compliant = _asInt(lsa['compliant_profiles']);
            final bool ok = lsa['letterbox_200x100_enforced'] == true &&
                lsa['container_query_clamped'] == true &&
                lsa['wco_geometry_clamped'] == true &&
                lsa['sctp_datachannel_guarded'] == true &&
                (total == 0 || compliant == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> lsa) {
            final int compliant = _asInt(lsa['compliant_profiles']);
            final int total = _asInt(lsa['total_profiles']);
            final double pct = _asDouble(lsa['compliance_pct']);
            return '$compliant / $total profiles compliant '
                '(${pct.toStringAsFixed(1)}% Letterbox/WCO/SCTP audit)';
          },
          metricsBuilder: (Map<String, dynamic> lsa) => <String>[
            'Letterbox 200x100: ${lsa['letterbox_200x100_enforced'] == true ? "ENFORCED" : "OFF"}',
            'Container Queries: ${lsa['container_query_clamped'] == true ? "CLAMPED" : "RAW"}',
            'WCO Geometry: ${lsa['wco_geometry_clamped'] == true ? "CLAMPED" : "RAW"}',
            'SCTP DataChannel: ${lsa['sctp_datachannel_guarded'] == true ? "GUARDED" : "OPEN"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.vpn_key_outlined,
          title: 'QPACK & TLS Ticket Partition',
          endpoint: '/api/v1/privacy/qpack-ticket-partition',
          outcome: api?.qpackTicketPartition,
          statusBuilder: (Map<String, dynamic> qtp) {
            final int total = _asInt(qtp['total_profiles']);
            final int isolated = _asInt(qtp['isolated_profiles']);
            final bool ok = qtp['qpack_table_partitioned'] == true &&
                qtp['tls_ticket_fpi_isolated'] == true &&
                qtp['webtransport_mtu_clamped'] == true &&
                (total == 0 || isolated == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> qtp) {
            final int isolated = _asInt(qtp['isolated_profiles']);
            final int total = _asInt(qtp['total_profiles']);
            final double pct = _asDouble(qtp['isolation_pct']);
            return '$isolated / $total profiles isolated '
                '(${pct.toStringAsFixed(1)}% QPACK/TLS ticket partition)';
          },
          metricsBuilder: (Map<String, dynamic> qtp) => <String>[
            'QPACK Table: ${qtp['qpack_table_partitioned'] == true ? "PARTITIONED" : "SHARED"}',
            'TLS Ticket FPI: ${qtp['tls_ticket_fpi_isolated'] == true ? "ISOLATED" : "SHARED"}',
            'WebTransport MTU: ${qtp['webtransport_mtu_clamped'] == true ? "CLAMPED" : "RAW"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.keyboard_outlined,
          title: 'BFCache & IME Guard',
          endpoint: '/api/v1/privacy/bfcache-ime-guard',
          outcome: api?.bfcacheImeGuard,
          statusBuilder: (Map<String, dynamic> big) {
            final int total = _asInt(big['total_profiles']);
            final int guarded = _asInt(big['guarded_profiles']);
            final bool ok = big['bfcache_cross_site_evicted'] == true &&
                big['prerender_fpi_guarded'] == true &&
                big['ime_bounds_letterboxed'] == true &&
                big['virtual_keyboard_clamped'] == true &&
                (total == 0 || guarded == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> big) {
            final int guarded = _asInt(big['guarded_profiles']);
            final int total = _asInt(big['total_profiles']);
            final double pct = _asDouble(big['guard_pct']);
            return '$guarded / $total profiles guarded '
                '(${pct.toStringAsFixed(1)}% BFCache/IME guard)';
          },
          metricsBuilder: (Map<String, dynamic> big) => <String>[
            'BFCache Eviction: ${big['bfcache_cross_site_evicted'] == true ? "EVICTED" : "RETAINED"}',
            'Prerender FPI: ${big['prerender_fpi_guarded'] == true ? "GUARDED" : "OPEN"}',
            'IME Bounds: ${big['ime_bounds_letterboxed'] == true ? "LETTERBOXED" : "RAW"}',
            'Virtual Keyboard: ${big['virtual_keyboard_clamped'] == true ? "CLAMPED" : "RAW"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.dns_outlined,
          title: 'SVCB/ECH Retry & HTTP/3 GREASE Guard',
          endpoint: '/api/v1/privacy/svcb-grease-guard',
          outcome: api?.svcbGreaseGuard,
          statusBuilder: (Map<String, dynamic> sgg) {
            final int total = _asInt(sgg['total_profiles']);
            final int protected = _asInt(sgg['protected_profiles']);
            final bool ok = sgg['svcb_ech_retry_partitioned'] == true &&
                sgg['http3_grease_seeded'] == true &&
                sgg['periodic_bg_sync_gated'] == true &&
                (total == 0 || protected == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> sgg) {
            final int protected = _asInt(sgg['protected_profiles']);
            final int total = _asInt(sgg['total_profiles']);
            final double pct = _asDouble(sgg['protection_pct']);
            return '$protected / $total profiles protected '
                '(${pct.toStringAsFixed(1)}% SVCB/GREASE guard)';
          },
          metricsBuilder: (Map<String, dynamic> sgg) => <String>[
            'SVCB/ECH Retry: ${sgg['svcb_ech_retry_partitioned'] == true ? "PARTITIONED" : "SHARED"}',
            'HTTP/3 GREASE: ${sgg['http3_grease_seeded'] == true ? "SEEDED" : "UNSEEDED"}',
            'Periodic BG Sync: ${sgg['periodic_bg_sync_gated'] == true ? "GATED" : "OPEN"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.content_paste_outlined,
          title: 'BroadcastChannel & Clipboard Guard',
          endpoint: '/api/v1/privacy/broadcast-clipboard-guard',
          outcome: api?.broadcastClipboardGuard,
          statusBuilder: (Map<String, dynamic> bcg) {
            final int total = _asInt(bcg['total_profiles']);
            final int isolated = _asInt(bcg['isolated_profiles']);
            final bool ok = bcg['broadcast_channel_fpi_isolated'] == true &&
                bcg['clipboard_custom_format_guarded'] == true &&
                bcg['canvas_colorspace_anchored'] == true &&
                bcg['fullscreen_letterbox_clamped'] == true &&
                (total == 0 || isolated == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> bcg) {
            final int isolated = _asInt(bcg['isolated_profiles']);
            final int total = _asInt(bcg['total_profiles']);
            final double pct = _asDouble(bcg['isolation_pct']);
            return '$isolated / $total profiles isolated '
                '(${pct.toStringAsFixed(1)}% Broadcast/Clipboard guard)';
          },
          metricsBuilder: (Map<String, dynamic> bcg) => <String>[
            'BroadcastChannel FPI: ${bcg['broadcast_channel_fpi_isolated'] == true ? "ISOLATED" : "SHARED"}',
            'Clipboard Custom Format: ${bcg['clipboard_custom_format_guarded'] == true ? "GUARDED" : "OPEN"}',
            'Canvas ColorSpace: ${bcg['canvas_colorspace_anchored'] == true ? "ANCHORED" : "RAW"}',
            'Fullscreen Letterbox: ${bcg['fullscreen_letterbox_clamped'] == true ? "CLAMPED" : "RAW"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.http_outlined,
          title: 'HTTP/2 Window & TLS ALPN Coherence',
          endpoint: '/api/v1/privacy/http2-alpn-coherence',
          outcome: api?.http2AlpnCoherence,
          statusBuilder: (Map<String, dynamic> hac) {
            final int total = _asInt(hac['total_profiles']);
            final int coherent = _asInt(hac['coherent_profiles']);
            final bool ok = hac['http2_window_anchored'] == true &&
                hac['tls_alpn_order_valid'] == true &&
                hac['sw_nav_preload_fpi_gated'] == true &&
                (total == 0 || coherent == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> hac) {
            final int coherent = _asInt(hac['coherent_profiles']);
            final int total = _asInt(hac['total_profiles']);
            final double pct = _asDouble(hac['coherence_pct']);
            return '$coherent / $total profiles coherent '
                '(${pct.toStringAsFixed(1)}% HTTP/2 & ALPN coherence)';
          },
          metricsBuilder: (Map<String, dynamic> hac) => <String>[
            'HTTP/2 Window: ${hac['http2_window_anchored'] == true ? "ANCHORED" : "RAW"}',
            'TLS ALPN Order: ${hac['tls_alpn_order_valid'] == true ? "VALID" : "MISMATCH"}',
            'SW Nav Preload: ${hac['sw_nav_preload_fpi_gated'] == true ? "FPI-GATED" : "OPEN"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.mouse_outlined,
          title: 'Pointer Lock & Visual Viewport Guard',
          endpoint: '/api/v1/privacy/pointer-viewport-guard',
          outcome: api?.pointerViewportGuard,
          statusBuilder: (Map<String, dynamic> pvg) {
            final int total = _asInt(pvg['total_profiles']);
            final int guarded = _asInt(pvg['guarded_profiles']);
            final bool ok = pvg['pointer_lock_coarsened'] == true &&
                pvg['visual_viewport_letterboxed'] == true &&
                pvg['hdr_dynamic_range_anchored'] == true &&
                pvg['indexeddb_fpi_bucketed'] == true &&
                (total == 0 || guarded == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> pvg) {
            final int guarded = _asInt(pvg['guarded_profiles']);
            final int total = _asInt(pvg['total_profiles']);
            final double pct = _asDouble(pvg['guard_pct']);
            return '$guarded / $total profiles guarded '
                '(${pct.toStringAsFixed(1)}% Pointer/Viewport guard)';
          },
          metricsBuilder: (Map<String, dynamic> pvg) => <String>[
            'Pointer Lock: ${pvg['pointer_lock_coarsened'] == true ? "COARSENED" : "RAW"}',
            'Visual Viewport: ${pvg['visual_viewport_letterboxed'] == true ? "LETTERBOXED" : "RAW"}',
            'HDR Dynamic Range: ${pvg['hdr_dynamic_range_anchored'] == true ? "ANCHORED" : "RAW"}',
            'IndexedDB FPI: ${pvg['indexeddb_fpi_bucketed'] == true ? "BUCKETED" : "SHARED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.network_check_outlined,
          title: 'QUIC Initial Padding & HTTP/3 GREASE Coherence',
          endpoint: '/api/v1/privacy/quic-grease-coherence',
          outcome: api?.quicGreaseCoherence,
          statusBuilder: (Map<String, dynamic> qgc) {
            final int total = _asInt(qgc['total_profiles']);
            final int coherent = _asInt(qgc['coherent_profiles']);
            final bool ok = qgc['quic_initial_padded'] == true &&
                qgc['http3_grease_anchored'] == true &&
                qgc['fetch_keepalive_fpi_partitioned'] == true &&
                (total == 0 || coherent == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> qgc) {
            final int coherent = _asInt(qgc['coherent_profiles']);
            final int total = _asInt(qgc['total_profiles']);
            final double pct = _asDouble(qgc['coherence_pct']);
            return '$coherent / $total profiles coherent '
                '(${pct.toStringAsFixed(1)}% QUIC & HTTP/3 GREASE coherence)';
          },
          metricsBuilder: (Map<String, dynamic> qgc) => <String>[
            'QUIC Initial Padding: ${qgc['quic_initial_padded'] == true ? "PADDED" : "RAW"}',
            'HTTP/3 GREASE: ${qgc['http3_grease_anchored'] == true ? "ANCHORED" : "RAW"}',
            'Fetch Keepalive FPI: ${qgc['fetch_keepalive_fpi_partitioned'] == true ? "PARTITIONED" : "SHARED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.font_download_outlined,
          title: 'Wasm Memory & Bundled Font Visibility Guard',
          endpoint: '/api/v1/privacy/wasm-font-visibility-guard',
          outcome: api?.wasmFontVisibilityGuard,
          statusBuilder: (Map<String, dynamic> wfv) {
            final int total = _asInt(wfv['total_profiles']);
            final int guarded = _asInt(wfv['guarded_profiles']);
            final bool ok = wfv['wasm_memory_pages_clamped'] == true &&
                wfv['bundled_font_visibility_enforced'] == true &&
                wfv['storage_texture_format_anchored'] == true &&
                wfv['scrollend_timing_coarsened'] == true &&
                (total == 0 || guarded == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> wfv) {
            final int guarded = _asInt(wfv['guarded_profiles']);
            final int total = _asInt(wfv['total_profiles']);
            final double pct = _asDouble(wfv['guard_pct']);
            return '$guarded / $total profiles guarded '
                '(${pct.toStringAsFixed(1)}% Wasm/Font visibility guard)';
          },
          metricsBuilder: (Map<String, dynamic> wfv) => <String>[
            'Wasm Memory Pages: ${wfv['wasm_memory_pages_clamped'] == true ? "CLAMPED" : "RAW"}',
            'Bundled Font Visibility: ${wfv['bundled_font_visibility_enforced'] == true ? "ENFORCED" : "OPEN"}',
            'Storage Texture Format: ${wfv['storage_texture_format_anchored'] == true ? "ANCHORED" : "RAW"}',
            'Scrollend Timing: ${wfv['scrollend_timing_coarsened'] == true ? "COARSENED" : "RAW"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.tune_outlined,
          title: 'QUIC Spin Bit & HTTP/2 SETTINGS Guard',
          endpoint: '/api/v1/privacy/quic-spinbit-settings-guard',
          outcome: api?.quicSpinbitSettingsGuard,
          statusBuilder: (Map<String, dynamic> qss) {
            final int total = _asInt(qss['total_profiles']);
            final int guarded = _asInt(qss['guarded_profiles']);
            final bool ok = qss['quic_spin_bit_zeroed'] == true &&
                qss['http2_settings_order_valid'] == true &&
                qss['early_hints_fpi_partitioned'] == true &&
                (total == 0 || guarded == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> qss) {
            final int guarded = _asInt(qss['guarded_profiles']);
            final int total = _asInt(qss['total_profiles']);
            final double pct = _asDouble(qss['guard_pct']);
            return '$guarded / $total profiles guarded '
                '(${pct.toStringAsFixed(1)}% QUIC Spin Bit & HTTP/2 SETTINGS guard)';
          },
          metricsBuilder: (Map<String, dynamic> qss) => <String>[
            'QUIC Spin Bit: ${qss['quic_spin_bit_zeroed'] == true ? "ZEROED" : "EXPOSED"}',
            'HTTP/2 SETTINGS Order: ${qss['http2_settings_order_valid'] == true ? "VALID" : "MISMATCH"}',
            'Early Hints FPI: ${qss['early_hints_fpi_partitioned'] == true ? "PARTITIONED" : "SHARED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.security_outlined,
          title: 'DTLS Ephemeral & Wasm Relaxed SIMD Audit',
          endpoint: '/api/v1/privacy/dtls-relaxed-simd-audit',
          outcome: api?.dtlsRelaxedSimdAudit,
          statusBuilder: (Map<String, dynamic> drs) {
            final int total = _asInt(drs['total_profiles']);
            final int audited = _asInt(drs['audited_profiles']);
            final bool ok = drs['dtls_ephemeral_per_fpi'] == true &&
                drs['wasm_relaxed_simd_gated'] == true &&
                drs['intersection_timing_coarsened'] == true &&
                drs['speculation_rules_fpi_gated'] == true &&
                (total == 0 || audited == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> drs) {
            final int audited = _asInt(drs['audited_profiles']);
            final int total = _asInt(drs['total_profiles']);
            final double pct = _asDouble(drs['audit_pct']);
            return '$audited / $total profiles audited '
                '(${pct.toStringAsFixed(1)}% DTLS & Wasm Relaxed SIMD audit)';
          },
          metricsBuilder: (Map<String, dynamic> drs) => <String>[
            'DTLS Ephemeral FPI: ${drs['dtls_ephemeral_per_fpi'] == true ? "PER-FPI" : "SHARED"}',
            'Wasm Relaxed SIMD: ${drs['wasm_relaxed_simd_gated'] == true ? "GATED" : "OPEN"}',
            'Intersection Timing: ${drs['intersection_timing_coarsened'] == true ? "COARSENED" : "RAW"}',
            'Speculation Rules FPI: ${drs['speculation_rules_fpi_gated'] == true ? "FPI-GATED" : "OPEN"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.vpn_key_outlined,
          title: 'Vault Key Rotation & Argon2 KDF Audit',
          endpoint: '/api/v1/privacy/vault-key-rotation-audit',
          outcome: api?.vaultKeyRotationAudit,
          statusBuilder: (Map<String, dynamic> vkr) {
            final int total = _asInt(vkr['total_profiles']);
            final int audited = _asInt(vkr['audited_profiles']);
            final bool ok = vkr['aead_cipher_aes256_gcm'] == true &&
                vkr['argon2_kdf_hardened'] == true &&
                vkr['zero_knowledge_passphrase_isolated'] == true &&
                (total == 0 || audited == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> vkr) {
            final int audited = _asInt(vkr['audited_profiles']);
            final int total = _asInt(vkr['total_profiles']);
            final double pct = _asDouble(vkr['audit_pct']);
            return '$audited / $total profiles audited '
                '(${pct.toStringAsFixed(1)}% Vault Key Rotation & Argon2 KDF audit)';
          },
          metricsBuilder: (Map<String, dynamic> vkr) => <String>[
            'AEAD AES-256-GCM: ${vkr['aead_cipher_aes256_gcm'] == true ? "ENFORCED" : "DISABLED"}',
            'Argon2 KDF: ${vkr['argon2_kdf_hardened'] == true ? "HARDENED" : "WEAK"}',
            'Zero-Knowledge Passphrase: ${vkr['zero_knowledge_passphrase_isolated'] == true ? "ISOLATED" : "EXPOSED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.dns_outlined,
          title: 'Relay DNS Leak Guard',
          endpoint: '/api/v1/privacy/relay-dns-leak-guard',
          outcome: api?.relayDnsLeakGuard,
          statusBuilder: (Map<String, dynamic> rdl) {
            final int total = _asInt(rdl['total_profiles']);
            final int guarded = _asInt(rdl['guarded_profiles']);
            final bool ok = rdl['socks5h_remote_dns_enforced'] == true &&
                rdl['doh_fpi_circuit_isolated'] == true &&
                rdl['webrtc_local_ip_masked'] == true &&
                rdl['dns_prefetch_disabled'] == true &&
                (total == 0 || guarded == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> rdl) {
            final int guarded = _asInt(rdl['guarded_profiles']);
            final int total = _asInt(rdl['total_profiles']);
            final double pct = _asDouble(rdl['guard_pct']);
            return '$guarded / $total profiles guarded '
                '(${pct.toStringAsFixed(1)}% Relay DNS Leak Guard)';
          },
          metricsBuilder: (Map<String, dynamic> rdl) => <String>[
            'SOCKS5h Remote DNS: ${rdl['socks5h_remote_dns_enforced'] == true ? "ENFORCED" : "LOCAL"}',
            'DoH FPI Circuit: ${rdl['doh_fpi_circuit_isolated'] == true ? "ISOLATED" : "SHARED"}',
            'WebRTC Local IP: ${rdl['webrtc_local_ip_masked'] == true ? "MASKED" : "EXPOSED"}',
            'DNS Prefetch: ${rdl['dns_prefetch_disabled'] == true ? "DISABLED" : "ENABLED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.vpn_key_outlined,
          title: 'TLS KeyShare & Web Locks Guard',
          endpoint: '/api/v1/privacy/tls-keyshare-weblocks-guard',
          outcome: api?.tlsKeyshareWeblocksGuard,
          statusBuilder: (Map<String, dynamic> tkw) {
            final int total = _asInt(tkw['total_profiles']);
            final int guarded = _asInt(tkw['guarded_profiles']);
            final bool ok = tkw['tls_key_share_order_anchored'] == true &&
                tkw['web_locks_fpi_partitioned'] == true &&
                tkw['shared_storage_disabled'] == true &&
                (total == 0 || guarded == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> tkw) {
            final int guarded = _asInt(tkw['guarded_profiles']);
            final int total = _asInt(tkw['total_profiles']);
            final double pct = _asDouble(tkw['guard_pct']);
            return '$guarded / $total profiles guarded '
                '(${pct.toStringAsFixed(1)}% TLS KeyShare & Web Locks Guard)';
          },
          metricsBuilder: (Map<String, dynamic> tkw) => <String>[
            'TLS KeyShare Order: ${tkw['tls_key_share_order_anchored'] == true ? "ANCHORED" : "UNANCHORED"}',
            'Web Locks FPI: ${tkw['web_locks_fpi_partitioned'] == true ? "PARTITIONED" : "SHARED"}',
            'Shared Storage: ${tkw['shared_storage_disabled'] == true ? "DISABLED" : "ENABLED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.font_download_outlined,
          title: 'ResizeObserver & Text Metrics Audit',
          endpoint: '/api/v1/privacy/resize-observer-text-audit',
          outcome: api?.resizeObserverTextAudit,
          statusBuilder: (Map<String, dynamic> rot) {
            final int total = _asInt(rot['total_profiles']);
            final int audited = _asInt(rot['audited_profiles']);
            final bool ok = rot['resize_observer_quantized'] == true &&
                rot['canvas_text_metrics_quantized'] == true &&
                rot['font_feature_settings_anchored'] == true &&
                rot['ice_ephemeral_ufrag_isolated'] == true &&
                (total == 0 || audited == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> rot) {
            final int audited = _asInt(rot['audited_profiles']);
            final int total = _asInt(rot['total_profiles']);
            final double pct = _asDouble(rot['audit_pct']);
            return '$audited / $total profiles audited '
                '(${pct.toStringAsFixed(1)}% ResizeObserver & Text Metrics Audit)';
          },
          metricsBuilder: (Map<String, dynamic> rot) => <String>[
            'ResizeObserver: ${rot['resize_observer_quantized'] == true ? "QUANTIZED" : "EXACT"}',
            'Canvas TextMetrics: ${rot['canvas_text_metrics_quantized'] == true ? "QUANTIZED" : "EXACT"}',
            'Font Features: ${rot['font_feature_settings_anchored'] == true ? "ANCHORED" : "UNANCHORED"}',
            'ICE Ephemeral ufrag: ${rot['ice_ephemeral_ufrag_isolated'] == true ? "ISOLATED" : "SHARED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.security_outlined,
          title: 'Privacy Sandbox & FPI Guard',
          endpoint: '/api/v1/privacy/privacy-sandbox-fpi-guard',
          outcome: api?.privacySandboxFpiGuard,
          statusBuilder: (Map<String, dynamic> psf) {
            final int total = _asInt(psf['total_profiles']);
            final int guarded = _asInt(psf['guarded_profiles']);
            final bool ok = psf['topics_api_disabled'] == true &&
                psf['fenced_frames_fpi_gated'] == true &&
                psf['trust_tokens_disabled'] == true &&
                (total == 0 || guarded == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> psf) {
            final int guarded = _asInt(psf['guarded_profiles']);
            final int total = _asInt(psf['total_profiles']);
            final double pct = _asDouble(psf['guard_pct']);
            return '$guarded / $total profiles guarded '
                '(${pct.toStringAsFixed(1)}% Privacy Sandbox & FPI Guard)';
          },
          metricsBuilder: (Map<String, dynamic> psf) => <String>[
            'Topics API: ${psf['topics_api_disabled'] == true ? "DISABLED" : "ENABLED"}',
            'Fenced Frames FPI: ${psf['fenced_frames_fpi_gated'] == true ? "GATED" : "OPEN"}',
            'Trust Tokens: ${psf['trust_tokens_disabled'] == true ? "DISABLED" : "ENABLED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.network_check_outlined,
          title: 'LoAF & QUIC Datagram Audit',
          endpoint: '/api/v1/privacy/loaf-quic-datagram-audit',
          outcome: api?.loafQuicDatagramAudit,
          statusBuilder: (Map<String, dynamic> lqd) {
            final int total = _asInt(lqd['total_profiles']);
            final int audited = _asInt(lqd['audited_profiles']);
            final bool ok = lqd['loaf_timing_coarsened'] == true &&
                lqd['quic_datagram_mtu_clamped'] == true &&
                lqd['tls_sigalgs_order_anchored'] == true &&
                lqd['sampler_anisotropy_anchored'] == true &&
                (total == 0 || audited == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> lqd) {
            final int audited = _asInt(lqd['audited_profiles']);
            final int total = _asInt(lqd['total_profiles']);
            final double pct = _asDouble(lqd['audit_pct']);
            return '$audited / $total profiles audited '
                '(${pct.toStringAsFixed(1)}% LoAF & QUIC Datagram Audit)';
          },
          metricsBuilder: (Map<String, dynamic> lqd) => <String>[
            'LoAF Timing: ${lqd['loaf_timing_coarsened'] == true ? "COARSENED" : "EXACT"}',
            'QUIC Datagram MTU: ${lqd['quic_datagram_mtu_clamped'] == true ? "CLAMPED" : "UNCLAMPED"}',
            'TLS SigAlgs Order: ${lqd['tls_sigalgs_order_anchored'] == true ? "ANCHORED" : "UNANCHORED"}',
            'Sampler Anisotropy: ${lqd['sampler_anisotropy_anchored'] == true ? "ANCHORED" : "UNANCHORED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.text_format_outlined,
          title: 'CSS Media & Font-Synthesis Guard',
          endpoint: '/api/v1/privacy/css-media-font-synthesis-guard',
          outcome: api?.cssMediaFontSynthesisGuard,
          statusBuilder: (Map<String, dynamic> cmf) {
            final int total = _asInt(cmf['total_profiles']);
            final int guarded = _asInt(cmf['guarded_profiles']);
            final bool ok = cmf['prefers_reduced_motion_anchored'] == true &&
                cmf['font_synthesis_clamped'] == true &&
                cmf['svg_ctm_quantized'] == true &&
                (total == 0 || guarded == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> cmf) {
            final int guarded = _asInt(cmf['guarded_profiles']);
            final int total = _asInt(cmf['total_profiles']);
            final double pct = _asDouble(cmf['guard_pct']);
            return '$guarded / $total profiles guarded '
                '(${pct.toStringAsFixed(1)}% CSS Media & Font-Synthesis Guard)';
          },
          metricsBuilder: (Map<String, dynamic> cmf) => <String>[
            'prefers-reduced-motion: ${cmf['prefers_reduced_motion_anchored'] == true ? "ANCHORED" : "UNANCHORED"}',
            'font-synthesis: ${cmf['font_synthesis_clamped'] == true ? "CLAMPED" : "UNCLAMPED"}',
            'SVG CTM: ${cmf['svg_ctm_quantized'] == true ? "QUANTIZED" : "EXACT"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.memory_outlined,
          title: 'WebRTC Encoded Transform & WasmGC Audit',
          endpoint: '/api/v1/privacy/webrtc-wasm-gc-audit',
          outcome: api?.webRtcWasmGcAudit,
          statusBuilder: (Map<String, dynamic> wwg) {
            final int total = _asInt(wwg['total_profiles']);
            final int audited = _asInt(wwg['audited_profiles']);
            final bool ok = wwg['webrtc_encoded_transform_coarsened'] == true &&
                wwg['wasm_gc_timing_clamped'] == true &&
                wwg['webaudio_hrtf_anchored'] == true &&
                wwg['intl_display_names_anchored'] == true &&
                (total == 0 || audited == total);
            return ok ? _DiagStatus.pass : _DiagStatus.warn;
          },
          summaryBuilder: (Map<String, dynamic> wwg) {
            final int audited = _asInt(wwg['audited_profiles']);
            final int total = _asInt(wwg['total_profiles']);
            final double pct = _asDouble(wwg['audit_pct']);
            return '$audited / $total profiles audited '
                '(${pct.toStringAsFixed(1)}% WebRTC & WasmGC Audit)';
          },
          metricsBuilder: (Map<String, dynamic> wwg) => <String>[
            'WebRTC Encoded Transform: ${wwg['webrtc_encoded_transform_coarsened'] == true ? "COARSENED" : "EXACT"}',
            'WasmGC Timing: ${wwg['wasm_gc_timing_clamped'] == true ? "CLAMPED" : "UNCLAMPED"}',
            'Web Audio HRTF: ${wwg['webaudio_hrtf_anchored'] == true ? "ANCHORED" : "UNANCHORED"}',
            'Intl.DisplayNames: ${wwg['intl_display_names_anchored'] == true ? "ANCHORED" : "UNANCHORED"}',
          ],
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.security_outlined,
          title: 'SVG Path & TLS Record-Size Guard',
          endpoint: '/api/v1/privacy/svg-tls-record-guard',
          outcome: api?.svgTlsRecordGuard,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'guarded',
            label: 'SVG & TLS Record-Size Guard',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.grid_view_outlined,
          title: 'WebGPU Subgrid & FPI Audit',
          endpoint: '/api/v1/privacy/webgpu-subgrid-fpi-audit',
          outcome: api?.webGpuSubgridFpiAudit,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'audited',
            label: 'WebGPU Subgrid & FPI Audit',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.password_outlined,
          title: 'Vault Passphrase Hygiene Audit',
          endpoint: '/api/v1/privacy/vault-passphrase-hygiene',
          outcome: api?.vaultPassphraseHygiene,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'audited',
            label: 'Vault Passphrase Hygiene',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.alt_route_outlined,
          title: 'Relay Circuit Entropy Audit',
          endpoint: '/api/v1/privacy/relay-circuit-entropy-audit',
          outcome: api?.relayCircuitEntropyAudit,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'audited',
            label: 'Relay Circuit Entropy Audit',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.text_fields_outlined,
          title: 'Canvas TextMetrics Guard',
          endpoint: '/api/v1/privacy/canvas-text-metrics-guard',
          outcome: api?.canvasTextMetricsGuard,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'guarded',
            label: 'Canvas TextMetrics Guard',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.http_outlined,
          title: 'HTTP/3 QPACK Entropy Audit',
          endpoint: '/api/v1/privacy/http3-qpack-entropy-audit',
          outcome: api?.http3QpackEntropyAudit,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'audited',
            label: 'HTTP/3 QPACK Entropy Audit',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.graphic_eq_outlined,
          title: 'WebAudio FFT Entropy Guard',
          endpoint: '/api/v1/privacy/webaudio-fft-entropy-guard',
          outcome: api?.webaudioFftEntropyGuard,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'guarded',
            label: 'WebAudio FFT Entropy Guard',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.swap_vert_outlined,
          title: 'QUIC Transport Order Audit',
          endpoint: '/api/v1/privacy/quic-transport-order-audit',
          outcome: api?.quicTransportOrderAudit,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'audited',
            label: 'QUIC Transport Order Audit',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.memory_outlined,
          title: 'WebGPU Workgroup Isolation Guard',
          endpoint: '/api/v1/privacy/webgpu-workgroup-isolation-guard',
          outcome: api?.webgpuWorkgroupIsolationGuard,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'guarded',
            label: 'WebGPU Workgroup Isolation Guard',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.lock_outline,
          title: 'FPI Tokens & Locks Audit',
          endpoint: '/api/v1/privacy/fpi-tokens-locks-audit',
          outcome: api?.fpiTokensLocksAudit,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'audited',
            label: 'FPI Tokens & Locks Audit',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.memory_outlined,
          title: 'WebGPU Storage Alignment Guard',
          endpoint: '/api/v1/privacy/webgpu-storage-alignment-guard',
          outcome: api?.webgpuStorageAlignmentGuard,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'guarded',
            label: 'WebGPU Storage Alignment Guard',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.font_download_outlined,
          title: 'Fonts COLRv1 Palette Audit',
          endpoint: '/api/v1/privacy/fonts-colr-palette-audit',
          outcome: api?.fontsColrPaletteAudit,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'audited',
            label: 'Fonts COLRv1 Palette Audit',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.timeline_outlined,
          title: 'ScrollTimeline Privacy Guard',
          endpoint: '/api/v1/privacy/scroll-timeline-privacy-guard',
          outcome: api?.scrollTimelinePrivacyGuard,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'guarded',
            label: 'ScrollTimeline Privacy Guard',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.router_outlined,
          title: 'QUIC UDP Payload Audit',
          endpoint: '/api/v1/privacy/quic-udp-payload-audit',
          outcome: api?.quicUdpPayloadAudit,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'audited',
            label: 'QUIC UDP Payload Audit',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.blur_on_outlined,
          title: 'WebGL2 & Canvas Blur Guard',
          endpoint: '/api/v1/privacy/webgl2-canvas-blur-guard',
          outcome: api?.webgl2CanvasBlurGuard,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'guarded',
            label: 'WebGL2 & Canvas Blur Guard',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.router_outlined,
          title: 'QUIC ACK & FPI Audit',
          endpoint: '/api/v1/privacy/quic-ack-fpi-audit',
          outcome: api?.quicAckFpiAudit,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'audited',
            label: 'QUIC ACK & FPI Audit',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.memory_outlined,
          title: 'WebGPU & ICE Jitter Guard',
          endpoint: '/api/v1/privacy/webgpu-ice-jitter-guard',
          outcome: api?.webgpuIceJitterGuard,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'guarded',
            label: 'WebGPU & ICE Jitter Guard',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.lan_outlined,
          title: 'QUIC Stream & FPI Audit',
          endpoint: '/api/v1/privacy/quic-stream-fpi-audit',
          outcome: api?.quicStreamFpiAudit,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'audited',
            label: 'QUIC Stream & FPI Audit',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.memory_outlined,
          title: 'WebGPU Sampler Anisotropy Guard',
          endpoint: '/api/v1/privacy/webgpu-sampler-anisotropy-guard',
          outcome: api?.webgpuSamplerAnisotropyGuard,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'guarded',
            label: 'WebGPU Sampler Anisotropy Guard',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.lock_outline,
          title: 'TLS KeyUpdate & FPI Audit',
          endpoint: '/api/v1/privacy/tls-key-update-fpi-audit',
          outcome: api?.tlsKeyUpdateFpiAudit,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'audited',
            label: 'TLS KeyUpdate & FPI Audit',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.blur_on_outlined,
          title: 'Canvas Shadow Blur Guard',
          endpoint: '/api/v1/privacy/canvas-shadow-blur-guard',
          outcome: api?.canvasShadowBlurGuard,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'guarded',
            label: 'Canvas Shadow Blur Guard',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.lock_outline,
          title: 'QUIC Idle FPI Locks Audit',
          endpoint: '/api/v1/privacy/quic-idle-fpi-locks-audit',
          outcome: api?.quicIdleFpiLocksAudit,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'audited',
            label: 'QUIC Idle FPI Locks Audit',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.timeline_outlined,
          title: 'Element Render Timing Guard',
          endpoint: '/api/v1/privacy/element-render-timing-guard',
          outcome: api?.elementRenderTimingGuard,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'guarded',
            label: 'Element Render Timing Guard',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.http_outlined,
          title: 'HTTP/3 Priority FPI Audit',
          endpoint: '/api/v1/privacy/http3-priority-fpi-audit',
          outcome: api?.http3PriorityFpiAudit,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'audited',
            label: 'HTTP/3 Priority FPI Audit',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.grid_on_outlined,
          title: 'WebGL2 Uniform Block Guard',
          endpoint: '/api/v1/privacy/webgl2-uniform-block-guard',
          outcome: api?.webgl2UniformBlockGuard,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'guarded',
            label: 'WebGL2 Uniform Block Guard',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
        _buildTelemetryStatusCard(
          context: context,
          icon: Icons.memory_outlined,
          title: 'Wasm Multi-Memory FPI Audit',
          endpoint: '/api/v1/privacy/wasm-multi-memory-fpi-audit',
          outcome: api?.wasmMultiMemoryFpiAudit,
          statusBuilder: _evaluateWaveGuardStatus,
          summaryBuilder: (Map<String, dynamic> data) => _formatWaveGuardSummary(
            data,
            verb: 'audited',
            label: 'Wasm Multi-Memory FPI Audit',
          ),
          metricsBuilder: _extractWaveGuardMetrics,
        ),
      ],
    );
  }

  @override
  Widget build(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final List<_DiagCheck> checks = _allChecks;
    final int passCount =
        checks.where((_DiagCheck c) => c.status == _DiagStatus.pass).length;
    final int warnCount =
        checks.where((_DiagCheck c) => c.status == _DiagStatus.warn).length;
    final int offlineCount =
        checks.where((_DiagCheck c) => c.status == _DiagStatus.offline).length;

    final _DiagStatus ffiSummaryStatus = _ffiResult == null
        ? _DiagStatus.offline
        : !_ffiResult!.available
            ? _DiagStatus.offline
            : _ffiResult!.checks.every((_DiagCheck c) => c.status == _DiagStatus.pass)
                ? _DiagStatus.pass
                : _DiagStatus.warn;

    final _DiagStatus apiSummaryStatus = _apiResult == null
        ? _DiagStatus.offline
        : !_apiResult!.reachable
            ? _DiagStatus.offline
            : _apiResult!.checks.every((_DiagCheck c) => c.status == _DiagStatus.pass)
                ? _DiagStatus.pass
                : _DiagStatus.warn;

    final _DiagStatus auditSummaryStatus = _apiResult == null ||
            _apiResult!.auditChainValid == null
        ? _DiagStatus.offline
        : _apiResult!.auditChainValid!
            ? _DiagStatus.pass
            : _DiagStatus.warn;

    final String ffiHeadline = _ffiResult == null
        ? 'Probing ${PrismEngineFfi.defaultLibraryName()}…'
        : _ffiResult!.available
            ? 'v${_ffiResult!.version ?? "unknown"} · '
                '${_ffiResult!.moduleCount ?? 0}/$_expectedModuleCount hardened C++20 overlay modules · $_expectedCAbiSymbols C-ABI symbols · '
                '${_ffiResult!.hardwareBusResults.values.where((bool b) => b).length}/'
                '${_hardwareBusSurfaces.length} bus guards blocked · '
                'WebAuthn isolation ${_ffiResult!.webAuthnIsolated == true ? "verified" : "failed"}'
            : 'Offline — ${_ffiResult!.error ?? "${PrismEngineFfi.defaultLibraryName()} unavailable"}';

    final int runningCount = _apiResult?.processes != null
        ? _asInt(_apiResult!.processes!['count'])
        : _asInt(_apiResult?.health?['running_profiles']);
    final int relayCount = _asInt(_apiResult?.health?['active_relays']);
    final int engineCount = _asInt(_apiResult?.enginesStatus?['installed_count']);

    final String apiHeadline = _apiResult == null
        ? 'Probing C++20 prismd at ${_client.baseUrl}…'
        : _apiResult!.reachable
            ? 'Online at ${_client.baseUrl} · '
                '${_apiResult!.health?['daemon'] ?? "prismd-cpp20"} '
                'v${_apiResult!.health?['version'] ?? "unknown"} · '
                '$engineCount engines · $runningCount processes · $relayCount relays'
            : 'Offline — C++20 prismd unreachable at ${_client.baseUrl}';

    final List<dynamic> recentAuditEntries =
        _apiResult?.auditLogs?['entries'] is List<dynamic>
            ? _apiResult!.auditLogs!['entries'] as List<dynamic>
            : const <dynamic>[];
    final int auditCount = _apiResult?.auditLogs != null
        ? _asInt(_apiResult!.auditLogs!['count'])
        : recentAuditEntries.length;
    final String auditPlatform =
        (_apiResult?.auditVerify?['platform'] ?? Platform.operatingSystem).toString();

    final String auditHeadline = _apiResult == null
        ? 'Verifying SHA-256 hash-chained audit ledger…'
        : _apiResult!.auditChainValid == null
            ? 'Offline — unable to reach /api/v1/audit-logs/verify'
            : _apiResult!.auditChainValid!
                ? 'SHA-256 chain verified intact · $auditCount recent entries · platform=$auditPlatform'
                : 'SHA-256 chain integrity FAILED · $auditCount entries inspected · platform=$auditPlatform';

    return ListView(
      padding: const EdgeInsets.all(20),
      children: <Widget>[
        Wrap(
          spacing: 12,
          runSpacing: 10,
          alignment: WrapAlignment.spaceBetween,
          crossAxisAlignment: WrapCrossAlignment.center,
          children: <Widget>[
            Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: <Widget>[
                Row(
                  mainAxisSize: MainAxisSize.min,
                  children: <Widget>[
                    Flexible(
                      child: Text(
                        'Live System Diagnostics',
                        style: Theme.of(context)
                            .textTheme
                            .headlineSmall
                            ?.copyWith(fontWeight: FontWeight.w700),
                      ),
                    ),
                    const SizedBox(width: 10),
                    _buildStatusPill(_overallStatus),
                  ],
                ),
                const SizedBox(height: 4),
                Text(
                  checks.isEmpty
                      ? 'Running live probes against Native FFI and C++20 prismd…'
                      : '$passCount PASS · $warnCount WARN · $offlineCount OFFLINE'
                          '${_lastRunAt != null ? "  •  Last probed ${_lastRunAt!.toIso8601String()}" : ""}',
                  style: Theme.of(context)
                      .textTheme
                      .bodySmall
                      ?.copyWith(color: cs.onSurfaceVariant),
                ),
              ],
            ),
            Wrap(
              spacing: 8,
              runSpacing: 8,
              children: <Widget>[
                FilledButton.icon(
                  onPressed: _loading ? null : _runDiagnostics,
                  icon: _loading
                      ? const SizedBox(
                          width: 16,
                          height: 16,
                          child: CircularProgressIndicator(strokeWidth: 2),
                        )
                      : const Icon(Icons.refresh_rounded, size: 18),
                  label: Text(_loading ? 'Probing…' : 'Run Diagnostics'),
                ),
                OutlinedButton.icon(
                  onPressed: checks.isEmpty
                      ? null
                      : () => _copyToClipboard(
                            _exportJson(),
                            'Copied live diagnostics JSON report.',
                          ),
                  icon: const Icon(Icons.data_object_rounded, size: 18),
                  label: const Text('Export JSON'),
                ),
                OutlinedButton.icon(
                  onPressed: checks.isEmpty
                      ? null
                      : () => _copyToClipboard(
                            _exportMarkdown(),
                            'Copied live diagnostics Markdown report.',
                          ),
                  icon: const Icon(Icons.description_outlined, size: 18),
                  label: const Text('Export Markdown'),
                ),
              ],
            ),
          ],
        ),
        const SizedBox(height: 16),
        _buildLayerSummaryCard(
          icon: Icons.memory_rounded,
          title: 'Native C++20 Engine FFI (${PrismEngineFfi.defaultLibraryName()})',
          status: ffiSummaryStatus,
          subtitle: ffiHeadline,
        ),
        const SizedBox(height: 8),
        _buildLayerSummaryCard(
          icon: Icons.dns_rounded,
          title: 'C++20 prismd Control Plane (${_client.baseUrl})',
          status: apiSummaryStatus,
          subtitle: apiHeadline,
          onRetry: apiSummaryStatus == _DiagStatus.offline ? _runDiagnostics : null,
        ),
        const SizedBox(height: 8),
        _buildLayerSummaryCard(
          icon: Icons.verified_user_rounded,
          title: 'SHA-256 Tamper-Evident Audit Chain',
          status: auditSummaryStatus,
          subtitle: auditHeadline,
        ),
        const SizedBox(height: 16),
        if (_apiResult != null && !_apiResult!.reachable)
          _buildDaemonOfflineBanner(context),
        _buildReleaseReadinessCard(context),
        _buildPrivacyVaultTelemetrySection(context),
        const SizedBox(height: 16),
        Text(
          'Live Diagnostic Checks (${checks.length})',
          style: Theme.of(context)
              .textTheme
              .titleMedium
              ?.copyWith(fontWeight: FontWeight.w600),
        ),
        const SizedBox(height: 8),
        if (_loading && checks.isEmpty)
          const Padding(
            padding: EdgeInsets.symmetric(vertical: 32),
            child: Center(child: CircularProgressIndicator()),
          )
        else
          for (final _DiagCheck check in checks)
            Card(
              margin: const EdgeInsets.only(bottom: 8),
              child: ListTile(
                dense: true,
                leading: Icon(
                  _statusIcon(check.status),
                  color: _statusColor(check.status),
                ),
                title: Text('${check.id} [${check.layer}] ${check.name}'),
                subtitle: Text(check.detail),
                trailing: _buildStatusPill(check.status),
              ),
            ),
        if (recentAuditEntries.isNotEmpty) ...<Widget>[
          const SizedBox(height: 16),
          Text(
            'Recent SHA-256 Audit Ledger Entries (${recentAuditEntries.length})',
            style: Theme.of(context)
                .textTheme
                .titleMedium
                ?.copyWith(fontWeight: FontWeight.w600),
          ),
          const SizedBox(height: 8),
          for (final dynamic rawEntry in recentAuditEntries.reversed.take(10))
            if (rawEntry is Map<String, dynamic>)
              Card(
                margin: const EdgeInsets.only(bottom: 6),
                child: ListTile(
                  dense: true,
                  leading: const Icon(Icons.receipt_long_rounded, size: 20),
                  title: Text(
                    '#${rawEntry['seq'] ?? '?'}  ${rawEntry['event'] ?? 'event'}',
                    style: const TextStyle(fontWeight: FontWeight.w600),
                  ),
                  subtitle: Text(
                    '${rawEntry['detail'] ?? ''}'
                    '${rawEntry['timestamp_utc'] != null ? "  •  ${rawEntry['timestamp_utc']}" : ""}',
                  ),
                  trailing: Text(
                    _shortHash(rawEntry['hash']),
                    style: Theme.of(context).textTheme.labelSmall?.copyWith(
                          fontFamily: 'monospace',
                          color: cs.onSurfaceVariant,
                        ),
                  ),
                ),
              ),
        ],
      ],
    );
  }
}
