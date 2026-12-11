// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.90 — Live C++20 `prismd` Control Plane Store (8 verified applyable engine patches, 35 C++20 overlay modules, 64 C-ABI symbols, 177 `prismd` components, 410 real-device captures)
// Zero third-party Dart dependencies (Dart SDK + Flutter SDK only).

import 'dart:async';

import 'package:flutter/foundation.dart';

import '../api/prism_api_client.dart';

enum ProfileStatus {
  ready('Ready'),
  launching('Launching'),
  running('Running'),
  stopping('Stopping'),
  error('Error');

  const ProfileStatus(this.label);
  final String label;

  static ProfileStatus fromWire(String? value) => switch (value?.toLowerCase()) {
        'ready' || 'idle' || 'stopped' => ProfileStatus.ready,
        'launching' || 'starting' => ProfileStatus.launching,
        'running' || 'active' => ProfileStatus.running,
        'stopping' => ProfileStatus.stopping,
        'error' || 'failed' => ProfileStatus.error,
        _ => ProfileStatus.ready,
      };
}

enum ProxyCheckState {
  unchecked('Unchecked'),
  checking('Checking'),
  online('Online'),
  offline('Offline'),
  timeout('Timeout');

  const ProxyCheckState(this.label);
  final String label;

  static ProxyCheckState fromWire(String? value) => switch (value?.toLowerCase()) {
        'checking' || 'pending' => ProxyCheckState.checking,
        'online' || 'ok' || 'healthy' => ProxyCheckState.online,
        'offline' || 'failed' || 'error' => ProxyCheckState.offline,
        'timeout' => ProxyCheckState.timeout,
        _ => ProxyCheckState.unchecked,
      };
}

enum DaemonConnectionState {
  disconnected('Disconnected'),
  connecting('Connecting'),
  connected('Connected'),
  reconnecting('Reconnecting');

  const DaemonConnectionState(this.label);
  final String label;
}

@immutable
class DaemonHealth {
  const DaemonHealth({
    required this.status,
    required this.daemon,
    required this.version,
    required this.engineVersion,
    required this.cpp20Modules,
    required this.nativeCppOnly,
    required this.jsInjection,
    required this.pythonRuntimeRequired,
    required this.activeRelays,
    required this.runningProfiles,
    required this.storedCaptures,
  });

  final String status;
  final String daemon;
  final String version;
  final String engineVersion;
  final int cpp20Modules;
  final bool nativeCppOnly;
  final bool jsInjection;
  final bool pythonRuntimeRequired;
  final int activeRelays;
  final int runningProfiles;
  final int storedCaptures;

  bool get isOk => status.toLowerCase() == 'ok';

  factory DaemonHealth.fromJson(Map<String, dynamic> json) {
    return DaemonHealth(
      status: (json['status'] ?? 'unknown').toString(),
      daemon: (json['daemon'] ?? 'prismd-cpp20').toString(),
      version: (json['version'] ?? '').toString(),
      engineVersion: (json['engine_version'] ?? '').toString(),
      cpp20Modules: json['cpp20_modules'] is num ? (json['cpp20_modules'] as num).toInt() : 0,
      nativeCppOnly: json['native_cpp_only'] == true,
      jsInjection: json['js_injection'] == true,
      pythonRuntimeRequired: json['python_runtime_required'] == true,
      activeRelays: json['active_relays'] is num ? (json['active_relays'] as num).toInt() : 0,
      runningProfiles:
          json['running_profiles'] is num ? (json['running_profiles'] as num).toInt() : 0,
      storedCaptures:
          json['stored_captures'] is num ? (json['stored_captures'] as num).toInt() : 0,
    );
  }
}

@immutable
class RegisteredEngineInfo {
  const RegisteredEngineInfo({
    required this.engine,
    required this.version,
    required this.sha256,
    required this.cppModules,
    required this.integrityValid,
  });

  final String engine;
  final String version;
  final String sha256;
  final int cppModules;
  final bool integrityValid;

  factory RegisteredEngineInfo.fromJson(Map<String, dynamic> json) {
    return RegisteredEngineInfo(
      engine: (json['engine'] ?? '').toString(),
      version: (json['version'] ?? '').toString(),
      sha256: (json['sha256'] ?? '').toString(),
      cppModules: json['cpp_modules'] is num ? (json['cpp_modules'] as num).toInt() : 0,
      integrityValid: json['integrity_valid'] == true,
    );
  }
}

@immutable
class EnginesStatusSnapshot {
  const EnginesStatusSnapshot({
    required this.stockChromeFaking,
    required this.installedCount,
    required this.engines,
  });

  final bool stockChromeFaking;
  final int installedCount;
  final List<RegisteredEngineInfo> engines;

  bool get hasVerifiedEngine => engines.any((RegisteredEngineInfo e) => e.integrityValid);

  factory EnginesStatusSnapshot.fromJson(Map<String, dynamic> json) {
    final dynamic rawList = json['engines'];
    final List<RegisteredEngineInfo> parsed = rawList is List
        ? rawList
            .whereType<Map<String, dynamic>>()
            .map(RegisteredEngineInfo.fromJson)
            .toList(growable: false)
        : const <RegisteredEngineInfo>[];
    return EnginesStatusSnapshot(
      stockChromeFaking: json['stock_chrome_faking'] == true,
      installedCount: json['installed_count'] is num
          ? (json['installed_count'] as num).toInt()
          : parsed.length,
      engines: parsed,
    );
  }
}

@immutable
class RunningProcessInfo {
  const RunningProcessInfo({
    required this.profileId,
    required this.pid,
    required this.proxyPort,
  });

  final String profileId;
  final int pid;
  final int proxyPort;

  factory RunningProcessInfo.fromJson(Map<String, dynamic> json) {
    return RunningProcessInfo(
      profileId: (json['profile_id'] ?? '').toString(),
      pid: json['pid'] is num ? (json['pid'] as num).toInt() : 0,
      proxyPort: json['proxy_port'] is num ? (json['proxy_port'] as num).toInt() : 0,
    );
  }
}

@immutable
class ProxyRelayInfo {
  const ProxyRelayInfo({
    required this.profileId,
    required this.localHost,
    required this.localPort,
    required this.upstreamScheme,
    required this.authenticated,
  });

  final String profileId;
  final String localHost;
  final int localPort;
  final String upstreamScheme;
  final bool authenticated;

  String get endpointLabel => '$localHost:$localPort (${upstreamScheme.toUpperCase()})';

  factory ProxyRelayInfo.fromJson(Map<String, dynamic> json) {
    return ProxyRelayInfo(
      profileId: (json['profile_id'] ?? '').toString(),
      localHost: (json['local_host'] ?? '127.0.0.1').toString(),
      localPort: json['local_port'] is num ? (json['local_port'] as num).toInt() : 0,
      upstreamScheme: (json['upstream_scheme'] ?? 'http').toString(),
      authenticated: json['authenticated'] == true,
    );
  }
}

@immutable
class DeviceCaptureInfo {
  const DeviceCaptureInfo({
    required this.captureId,
    required this.osFamily,
    required this.gpuRenderer,
    required this.sha256,
  });

  final String captureId;
  final String osFamily;
  final String gpuRenderer;
  final String sha256;

  factory DeviceCaptureInfo.fromJson(Map<String, dynamic> json) {
    return DeviceCaptureInfo(
      captureId: (json['capture_id'] ?? '').toString(),
      osFamily: (json['os_family'] ?? '').toString(),
      gpuRenderer: (json['gpu_renderer'] ?? '').toString(),
      sha256: (json['sha256'] ?? '').toString(),
    );
  }
}

@immutable
class VaultEnvelope {
  const VaultEnvelope({
    required this.alg,
    required this.kdf,
    required this.iterations,
    required this.saltHex,
    required this.ivHex,
    required this.tagHex,
    required this.ciphertextHex,
  });

  final String alg;
  final String kdf;
  final int iterations;
  final String saltHex;
  final String ivHex;
  final String tagHex;
  final String ciphertextHex;

  factory VaultEnvelope.fromJson(Map<String, dynamic> json) {
    return VaultEnvelope(
      alg: (json['alg'] ?? 'AES-256-GCM').toString(),
      kdf: (json['kdf'] ?? 'PBKDF2-HMAC-SHA256').toString(),
      iterations: json['iterations'] is num ? (json['iterations'] as num).toInt() : 200000,
      saltHex: (json['salt_hex'] ?? '').toString(),
      ivHex: (json['iv_hex'] ?? '').toString(),
      tagHex: (json['tag_hex'] ?? '').toString(),
      ciphertextHex: (json['ciphertext_hex'] ?? '').toString(),
    );
  }
}

@immutable
class ProxyCheckResult {
  const ProxyCheckResult({
    required this.profileId,
    required this.state,
    this.latencyMs,
    this.exitIp,
    this.countryCode,
    this.error,
    required this.checkedAt,
  });

  final String profileId;
  final ProxyCheckState state;
  final int? latencyMs;
  final String? exitIp;
  final String? countryCode;
  final String? error;
  final DateTime checkedAt;

  factory ProxyCheckResult.fromJson(Map<String, dynamic> json) {
    return ProxyCheckResult(
      profileId: (json['profile_id'] ?? json['profileId'] ?? '').toString(),
      state: ProxyCheckState.fromWire(json['state']?.toString()),
      latencyMs: (json['latency_ms'] ?? json['latencyMs']) is num
          ? ((json['latency_ms'] ?? json['latencyMs']) as num).round()
          : null,
      exitIp: (json['exit_ip'] ?? json['exitIp'])?.toString(),
      countryCode: (json['country_code'] ?? json['countryCode'])?.toString(),
      error: json['error']?.toString(),
      checkedAt: DateTime.tryParse((json['checked_at'] ?? '').toString()) ?? DateTime.now(),
    );
  }
}

@immutable
class PrismProfile {
  const PrismProfile({
    required this.id,
    required this.name,
    required this.os,
    required this.group,
    required this.tags,
    required this.status,
    this.anchorId = 'windows-11-rtx3060',
    this.engineFlavor = 'chromium',
    this.createdAt,
    this.pid,
    this.proxyPort,
    this.proxyLabel,
    this.proxyCheck,
    this.debugPort,
    this.lastUsedAt,
  });

  final String id;
  final String name;
  final String os;
  final String group;
  final List<String> tags;
  final ProfileStatus status;
  final String anchorId;
  final String engineFlavor;
  final DateTime? createdAt;
  final int? pid;
  final int? proxyPort;
  final String? proxyLabel;
  final ProxyCheckResult? proxyCheck;
  final int? debugPort;
  final DateTime? lastUsedAt;

  static String _inferOsFromAnchor(String anchorId, String? explicitOs) {
    if (explicitOs != null && explicitOs.trim().isNotEmpty) {
      return explicitOs.trim().toLowerCase();
    }
    final String lower = anchorId.toLowerCase();
    if (lower.contains('mac') || lower.contains('darwin')) return 'macos';
    if (lower.contains('android')) return 'android';
    if (lower.contains('linux') || lower.contains('ubuntu')) return 'linux';
    return 'windows';
  }

  PrismProfile copyWith({
    String? name,
    String? os,
    String? group,
    List<String>? tags,
    ProfileStatus? status,
    String? anchorId,
    String? engineFlavor,
    DateTime? createdAt,
    int? pid,
    bool clearPid = false,
    int? proxyPort,
    bool clearProxyPort = false,
    String? proxyLabel,
    bool clearProxyLabel = false,
    ProxyCheckResult? proxyCheck,
    int? debugPort,
    bool clearDebugPort = false,
    DateTime? lastUsedAt,
  }) {
    return PrismProfile(
      id: id,
      name: name ?? this.name,
      os: os ?? this.os,
      group: group ?? this.group,
      tags: tags ?? this.tags,
      status: status ?? this.status,
      anchorId: anchorId ?? this.anchorId,
      engineFlavor: engineFlavor ?? this.engineFlavor,
      createdAt: createdAt ?? this.createdAt,
      pid: clearPid ? null : (pid ?? this.pid),
      proxyPort: clearProxyPort ? null : (proxyPort ?? this.proxyPort),
      proxyLabel: clearProxyLabel ? null : (proxyLabel ?? this.proxyLabel),
      proxyCheck: proxyCheck ?? this.proxyCheck,
      debugPort: clearDebugPort ? null : (debugPort ?? this.debugPort),
      lastUsedAt: lastUsedAt ?? this.lastUsedAt,
    );
  }

  factory PrismProfile.fromJson(Map<String, dynamic> json) {
    final dynamic rawTags = json['tags'];
    final List<String> tags = rawTags is List
        ? rawTags.map((dynamic e) => e.toString().trim()).where((String e) => e.isNotEmpty).toList()
        : const <String>[];
    final dynamic rawProxyCheck = json['proxy_check'] ?? json['proxyCheck'];
    final String anchorId = (json['anchor_id'] ?? 'windows-11-rtx3060').toString();
    final String engineFlavor = (json['engine_flavor'] ?? json['engine'] ?? 'chromium').toString();
    return PrismProfile(
      id: (json['id'] ?? '').toString(),
      name: (json['name'] ?? 'Untitled Profile').toString(),
      os: _inferOsFromAnchor(anchorId, json['os']?.toString()),
      group: (json['group_name'] ?? json['group'] ?? 'default').toString(),
      tags: tags,
      status: ProfileStatus.fromWire(json['status']?.toString()),
      anchorId: anchorId,
      engineFlavor: engineFlavor,
      createdAt: DateTime.tryParse((json['created_at'] ?? '').toString()),
      pid: json['pid'] is num ? (json['pid'] as num).toInt() : null,
      proxyPort: json['proxy_port'] is num ? (json['proxy_port'] as num).toInt() : null,
      proxyLabel: (json['proxy_label'] ?? json['proxyLabel'])?.toString(),
      proxyCheck:
          rawProxyCheck is Map<String, dynamic> ? ProxyCheckResult.fromJson(rawProxyCheck) : null,
      debugPort: (json['debug_port'] ?? json['debugPort']) is num
          ? ((json['debug_port'] ?? json['debugPort']) as num).toInt()
          : null,
      lastUsedAt: DateTime.tryParse((json['last_used_at'] ?? '').toString()),
    );
  }
}

@immutable
class PrismQueryFilter {
  const PrismQueryFilter({
    this.tags = const <String>[],
    this.osList = const <String>[],
    this.statuses = const <String>[],
    this.groups = const <String>[],
    this.freeTerms = const <String>[],
  });

  static const PrismQueryFilter empty = PrismQueryFilter();
  final List<String> tags;
  final List<String> osList;
  final List<String> statuses;
  final List<String> groups;
  final List<String> freeTerms;

  bool get isEmpty =>
      tags.isEmpty &&
      osList.isEmpty &&
      statuses.isEmpty &&
      groups.isEmpty &&
      freeTerms.isEmpty;

  static PrismQueryFilter parse(String rawQuery) {
    final String trimmed = rawQuery.trim();
    if (trimmed.isEmpty) return PrismQueryFilter.empty;
    final List<String> tags = <String>[];
    final List<String> osList = <String>[];
    final List<String> statuses = <String>[];
    final List<String> groups = <String>[];
    final List<String> freeTerms = <String>[];
    final RegExp tokenRegex = RegExp(r'''(\w+:"[^"]+"|\w+:'[^']+'|\S+)''');
    for (final RegExpMatch match in tokenRegex.allMatches(trimmed)) {
      final String token = match.group(0)!;
      final int idx = token.indexOf(':');
      if (idx > 0 && idx < token.length - 1) {
        final String key = token.substring(0, idx).toLowerCase();
        String val = token.substring(idx + 1).trim();
        if ((val.startsWith('"') && val.endsWith('"')) ||
            (val.startsWith("'") && val.endsWith("'"))) {
          val = val.substring(1, val.length - 1);
        }
        final String norm = val.toLowerCase();
        switch (key) {
          case 'tag' || 'tags':
            tags.add(norm);
          case 'os':
            osList.add(norm);
          case 'status':
            statuses.add(norm);
          case 'group':
            groups.add(norm);
          default:
            freeTerms.add(token.toLowerCase());
        }
      } else {
        freeTerms.add(token.toLowerCase());
      }
    }
    return PrismQueryFilter(
      tags: tags,
      osList: osList,
      statuses: statuses,
      groups: groups,
      freeTerms: freeTerms,
    );
  }

  bool matches(PrismProfile p) {
    if (tags.isNotEmpty) {
      final Set<String> pt = p.tags.map((String t) => t.toLowerCase()).toSet();
      if (!tags.every((String req) => pt.any((String t) => t == req || t.contains(req)))) {
        return false;
      }
    }
    if (osList.isNotEmpty && !osList.any((String o) => p.os.toLowerCase().contains(o))) {
      return false;
    }
    if (statuses.isNotEmpty &&
        !statuses.any((String s) => p.status.name.toLowerCase().startsWith(s))) {
      return false;
    }
    if (groups.isNotEmpty && !groups.any((String g) => p.group.toLowerCase().contains(g))) {
      return false;
    }
    if (freeTerms.isNotEmpty) {
      final String hay =
          '${p.id} ${p.name} ${p.group} ${p.os} ${p.anchorId} ${p.engineFlavor} ${p.tags.join(' ')}'
              .toLowerCase();
      if (!freeTerms.every(hay.contains)) return false;
    }
    return true;
  }
}

class PrismStore extends ChangeNotifier {
  static const String storeVersion = 'v0.1.0-alpha.90';
  static const String defaultBaseUrl = 'http://127.0.0.1:17777';

  PrismStore({
    PrismApiClient? apiClient,
    this.pollInterval = const Duration(seconds: 5),
  }) : _apiClient = apiClient ?? PrismApiClient();

  final PrismApiClient _apiClient;
  final Duration pollInterval;

  final Map<String, PrismProfile> _profiles = <String, PrismProfile>{};
  final Map<String, RunningProcessInfo> _processes = <String, RunningProcessInfo>{};
  final Map<String, ProxyRelayInfo> _relays = <String, ProxyRelayInfo>{};
  final Map<String, String> _boundCaptureIds = <String, String>{};
  final List<DeviceCaptureInfo> _captures = <DeviceCaptureInfo>[];
  final Set<String> _selectedIds = <String>{};

  DaemonConnectionState _connectionState = DaemonConnectionState.disconnected;
  DaemonHealth? _health;
  EnginesStatusSnapshot? _enginesStatus;
  Map<String, dynamic>? _cssMediaFontSynthesisGuard;
  Map<String, dynamic>? _webRtcWasmGcAudit;
  Map<String, dynamic>? _svgTlsRecordGuard;
  Map<String, dynamic>? _webGpuSubgridFpiAudit;
  Map<String, dynamic>? _vaultPassphraseHygiene;
  Map<String, dynamic>? _relayCircuitEntropyAudit;
  Map<String, dynamic>? _canvasTextMetricsGuard;
  Map<String, dynamic>? _http3QpackEntropyAudit;
  Map<String, dynamic>? _webAudioFftEntropyGuard;
  Map<String, dynamic>? _quicTransportOrderAudit;
  Map<String, dynamic>? _webGpuWorkgroupIsolationGuard;
  Map<String, dynamic>? _fpiTokensLocksAudit;
  Map<String, dynamic>? _webGpuStorageAlignmentGuard;
  Map<String, dynamic>? _fontsColrPaletteAudit;
  Map<String, dynamic>? _scrollTimelinePrivacyGuard;
  Map<String, dynamic>? _quicUdpPayloadAudit;
  Map<String, dynamic>? _webGl2CanvasBlurGuard;
  Map<String, dynamic>? _quicAckFpiAudit;
  Map<String, dynamic>? _canvasShadowBlurGuard;
  Map<String, dynamic>? _quicIdleFpiLocksAudit;
  Map<String, dynamic>? _elementRenderTimingGuard;
  Map<String, dynamic>? _http3PriorityFpiAudit;
  Map<String, dynamic>? _webgl2UniformBlockGuard;
  Map<String, dynamic>? _wasmMultiMemoryFpiAudit;
  PrismApiException? _engineNotInstalledError;
  String? _lastError;
  String _rawFilterQuery = '';
  PrismQueryFilter _activeFilter = PrismQueryFilter.empty;
  bool _disposed = false;
  Timer? _pollTimer;

  PrismApiClient get apiClient => _apiClient;
  List<PrismProfile> get profiles => List<PrismProfile>.unmodifiable(_profiles.values);
  List<PrismProfile> get filteredProfiles => _activeFilter.isEmpty
      ? profiles
      : _profiles.values.where(_activeFilter.matches).toList(growable: false);
  List<RunningProcessInfo> get processes =>
      List<RunningProcessInfo>.unmodifiable(_processes.values);
  List<ProxyRelayInfo> get relays => List<ProxyRelayInfo>.unmodifiable(_relays.values);
  List<DeviceCaptureInfo> get captures => List<DeviceCaptureInfo>.unmodifiable(_captures);
  Set<String> get selectedIds => Set<String>.unmodifiable(_selectedIds);
  DaemonConnectionState get connectionState => _connectionState;
  DaemonHealth? get health => _health;
  EnginesStatusSnapshot? get enginesStatus => _enginesStatus;
  Map<String, dynamic>? get cssMediaFontSynthesisGuard => _cssMediaFontSynthesisGuard;
  Map<String, dynamic>? get webRtcWasmGcAudit => _webRtcWasmGcAudit;
  Map<String, dynamic>? get svgTlsRecordGuard => _svgTlsRecordGuard;
  Map<String, dynamic>? get webGpuSubgridFpiAudit => _webGpuSubgridFpiAudit;
  Map<String, dynamic>? get vaultPassphraseHygiene => _vaultPassphraseHygiene;
  Map<String, dynamic>? get relayCircuitEntropyAudit => _relayCircuitEntropyAudit;
  Map<String, dynamic>? get canvasTextMetricsGuard => _canvasTextMetricsGuard;
  Map<String, dynamic>? get http3QpackEntropyAudit => _http3QpackEntropyAudit;
  Map<String, dynamic>? get webAudioFftEntropyGuard => _webAudioFftEntropyGuard;
  Map<String, dynamic>? get quicTransportOrderAudit => _quicTransportOrderAudit;
  Map<String, dynamic>? get webGpuWorkgroupIsolationGuard => _webGpuWorkgroupIsolationGuard;
  Map<String, dynamic>? get fpiTokensLocksAudit => _fpiTokensLocksAudit;
  Map<String, dynamic>? get webGpuStorageAlignmentGuard => _webGpuStorageAlignmentGuard;
  Map<String, dynamic>? get fontsColrPaletteAudit => _fontsColrPaletteAudit;
  Map<String, dynamic>? get scrollTimelinePrivacyGuard => _scrollTimelinePrivacyGuard;
  Map<String, dynamic>? get quicUdpPayloadAudit => _quicUdpPayloadAudit;
  Map<String, dynamic>? get webGl2CanvasBlurGuard => _webGl2CanvasBlurGuard;
  Map<String, dynamic>? get quicAckFpiAudit => _quicAckFpiAudit;
  Map<String, dynamic>? get canvasShadowBlurGuard => _canvasShadowBlurGuard;
  Map<String, dynamic>? get quicIdleFpiLocksAudit => _quicIdleFpiLocksAudit;
  Map<String, dynamic>? get elementRenderTimingGuard => _elementRenderTimingGuard;
  Map<String, dynamic>? get http3PriorityFpiAudit => _http3PriorityFpiAudit;
  Map<String, dynamic>? get webgl2UniformBlockGuard => _webgl2UniformBlockGuard;
  Map<String, dynamic>? get wasmMultiMemoryFpiAudit => _wasmMultiMemoryFpiAudit;
  PrismApiException? get engineNotInstalledError => _engineNotInstalledError;
  bool get hasEngineNotInstalledError => _engineNotInstalledError != null;
  String? get lastError => _lastError;
  String get rawFilterQuery => _rawFilterQuery;

  RunningProcessInfo? processForProfile(String profileId) => _processes[profileId];
  ProxyRelayInfo? relayForProfile(String profileId) => _relays[profileId];
  String? boundCaptureForProfile(String profileId) => _boundCaptureIds[profileId];

  void bindCaptureToProfile(String profileId, String? captureId) {
    if (captureId == null || captureId.trim().isEmpty) {
      _boundCaptureIds.remove(profileId);
    } else {
      _boundCaptureIds[profileId] = captureId.trim();
    }
    _safeNotify();
  }

  void clearEngineNotInstalledError() {
    if (_engineNotInstalledError == null) return;
    _engineNotInstalledError = null;
    _safeNotify();
  }

  Future<void> initialize() async {
    await refreshAll();
    startPolling();
  }

  void startPolling() {
    if (_disposed) return;
    _pollTimer?.cancel();
    _pollTimer = Timer.periodic(pollInterval, (_) {
      if (!_disposed) {
        unawaited(refreshLiveTelemetry());
      }
    });
  }

  void stopPolling() {
    _pollTimer?.cancel();
    _pollTimer = null;
  }

  Future<void> refreshAll() async {
    if (_disposed) return;
    _connectionState = _connectionState == DaemonConnectionState.connected
        ? DaemonConnectionState.connected
        : DaemonConnectionState.connecting;
    _safeNotify();

    try {
      final List<Map<String, dynamic>> results =
          await Future.wait<Map<String, dynamic>>(<Future<Map<String, dynamic>>>[
        _apiClient.getHealth(),
        _apiClient.getEnginesStatus(),
        _apiClient.listProfiles(),
        _apiClient.listProcesses(),
        _apiClient.listProxies(),
        _apiClient.listDeviceCaptures(),
      ]);

      _health = DaemonHealth.fromJson(results[0]);
      _enginesStatus = EnginesStatusSnapshot.fromJson(results[1]);
      _applyProcessesPayload(results[3]);
      _applyRelaysPayload(results[4]);
      _applyCapturesPayload(results[5]);
      _applyProfilesPayload(results[2]);

      _connectionState = DaemonConnectionState.connected;
      _lastError = null;
      _safeNotify();
    } catch (err) {
      _connectionState = DaemonConnectionState.disconnected;
      _lastError = 'prismd unreachable (${_apiClient.baseUrl}): $err';
      _safeNotify();
    }
  }

  Future<void> refreshLiveTelemetry() async {
    if (_disposed) return;
    try {
      final List<Map<String, dynamic>> results =
          await Future.wait<Map<String, dynamic>>(<Future<Map<String, dynamic>>>[
        _apiClient.getHealth(),
        _apiClient.listProcesses(),
        _apiClient.listProxies(),
      ]);
      _health = DaemonHealth.fromJson(results[0]);
      _applyProcessesPayload(results[1]);
      _applyRelaysPayload(results[2]);
      _reconcileProfilesWithRuntime();
      _connectionState = DaemonConnectionState.connected;
      _lastError = null;
      _safeNotify();
    } catch (err) {
      _connectionState = DaemonConnectionState.reconnecting;
      _lastError = 'Telemetry refresh failed: $err';
      _safeNotify();
    }
  }

  // -- System & Engines -------------------------------------------------------

  Future<DaemonHealth?> fetchHealth() async {
    try {
      final Map<String, dynamic> resp = await _apiClient.getHealth();
      _health = DaemonHealth.fromJson(resp);
      _connectionState = DaemonConnectionState.connected;
      _lastError = null;
      _safeNotify();
      return _health;
    } catch (err) {
      _connectionState = DaemonConnectionState.disconnected;
      _lastError = 'Health check failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<EnginesStatusSnapshot?> fetchEnginesStatus() async {
    try {
      final Map<String, dynamic> resp = await _apiClient.getEnginesStatus();
      _enginesStatus = EnginesStatusSnapshot.fromJson(resp);
      _lastError = null;
      _safeNotify();
      return _enginesStatus;
    } catch (err) {
      _lastError = 'Engine status fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>> registerEngine({
    required String engine,
    required String version,
    required String binaryPath,
  }) async {
    try {
      final Map<String, dynamic> resp = await _apiClient.registerEngine(
        engine: engine,
        version: version,
        binaryPath: binaryPath,
      );
      _engineNotInstalledError = null;
      _lastError = null;
      await fetchEnginesStatus();
      return resp;
    } on PrismApiException catch (err) {
      _lastError = err.message;
      _safeNotify();
      rethrow;
    } catch (err) {
      _lastError = 'Engine registration failed: $err';
      _safeNotify();
      rethrow;
    }
  }

  // -- Profiles & Process Lifecycle -------------------------------------------

  Future<void> fetchProfiles({
    String? search,
    String? group,
    String? status,
  }) async {
    try {
      final List<Map<String, dynamic>> results =
          await Future.wait<Map<String, dynamic>>(<Future<Map<String, dynamic>>>[
        _apiClient.listProfiles(search: search, group: group, status: status),
        _apiClient.listProcesses(),
        _apiClient.listProxies(),
      ]);
      _applyProcessesPayload(results[1]);
      _applyRelaysPayload(results[2]);
      _applyProfilesPayload(results[0]);
      _connectionState = DaemonConnectionState.connected;
      _lastError = null;
      _safeNotify();
    } catch (err) {
      _lastError = 'Fetch profiles failed: $err';
      _safeNotify();
    }
  }

  Future<PrismProfile> createProfile({
    required String name,
    required String anchorId,
    String engineFlavor = 'chromium',
    List<String> tags = const <String>[],
    String? groupName,
    String? notes,
    String? proxyId,
    Map<String, dynamic>? fingerprint,
  }) async {
    try {
      final Map<String, dynamic> resp = await _apiClient.createProfile(
        name: name,
        anchorId: anchorId,
        engineFlavor: engineFlavor,
        tags: tags,
        groupName: groupName,
        notes: notes,
        proxyId: proxyId,
        fingerprint: fingerprint,
      );
      final PrismProfile created = PrismProfile.fromJson(resp);
      if (created.id.isNotEmpty) {
        _profiles[created.id] = created;
      }
      _lastError = null;
      _safeNotify();
      await fetchProfiles();
      return _profiles[created.id] ?? created;
    } catch (err) {
      _lastError = 'Create profile failed: $err';
      _safeNotify();
      rethrow;
    }
  }

  Future<void> deleteProfile(String id) async {
    try {
      await _apiClient.deleteProfile(id);
      _profiles.remove(id);
      _processes.remove(id);
      _relays.remove(id);
      _boundCaptureIds.remove(id);
      _selectedIds.remove(id);
      _lastError = null;
      _safeNotify();
    } catch (err) {
      _lastError = 'Delete profile failed: $err';
      _safeNotify();
      rethrow;
    }
  }

  Future<Map<String, dynamic>> launchProfile(
    String id, {
    String? binaryPath,
    String? captureId,
  }) async {
    final PrismProfile? existing = _profiles[id];
    if (existing != null) {
      _profiles[id] = existing.copyWith(status: ProfileStatus.launching);
      _safeNotify();
    }

    final String? effectiveCaptureId =
        (captureId != null && captureId.trim().isNotEmpty) ? captureId.trim() : _boundCaptureIds[id];

    try {
      final Map<String, dynamic> resp = await _apiClient.launchProfile(
        id,
        binaryPath: binaryPath,
        captureId: effectiveCaptureId,
      );
      _engineNotInstalledError = null;
      _lastError = null;

      final int pid = resp['pid'] is num ? (resp['pid'] as num).toInt() : 0;
      final int proxyPort = resp['proxy_port'] is num ? (resp['proxy_port'] as num).toInt() : 0;
      if (pid > 0) {
        _processes[id] = RunningProcessInfo(
          profileId: id,
          pid: pid,
          proxyPort: proxyPort,
        );
      }
      _reconcileProfilesWithRuntime();
      _safeNotify();
      await fetchProcesses();
      return resp;
    } on PrismApiException catch (err) {
      // Honest error handling: never fake a running state or synthetic PID.
      if (existing != null) {
        _profiles[id] = existing.copyWith(
          status: err.isEngineNotInstalled ? ProfileStatus.ready : ProfileStatus.error,
          clearPid: true,
        );
      }
      if (err.isEngineNotInstalled) {
        _engineNotInstalledError = err;
      }
      _lastError = err.message;
      _safeNotify();
      rethrow;
    } catch (err) {
      if (existing != null) {
        _profiles[id] = existing.copyWith(status: ProfileStatus.error, clearPid: true);
      }
      _lastError = 'Launch profile failed: $err';
      _safeNotify();
      rethrow;
    }
  }

  Future<Map<String, dynamic>> stopProfile(String id) async {
    final PrismProfile? existing = _profiles[id];
    if (existing != null) {
      _profiles[id] = existing.copyWith(status: ProfileStatus.stopping);
      _safeNotify();
    }
    try {
      final Map<String, dynamic> resp = await _apiClient.stopProfile(id);
      _processes.remove(id);
      _reconcileProfilesWithRuntime();
      _lastError = null;
      _safeNotify();
      await fetchProcesses();
      return resp;
    } catch (err) {
      if (existing != null) {
        _profiles[id] = existing;
      }
      _lastError = 'Stop profile failed: $err';
      _safeNotify();
      rethrow;
    }
  }

  Future<List<RunningProcessInfo>> fetchProcesses() async {
    try {
      final Map<String, dynamic> resp = await _apiClient.listProcesses();
      _applyProcessesPayload(resp);
      _reconcileProfilesWithRuntime();
      _lastError = null;
      _safeNotify();
      return processes;
    } catch (err) {
      _lastError = 'List processes failed: $err';
      _safeNotify();
      return processes;
    }
  }

  // -- Per-Profile Loopback Proxy Relays --------------------------------------

  Future<List<ProxyRelayInfo>> fetchProxies() async {
    try {
      final Map<String, dynamic> resp = await _apiClient.listProxies();
      _applyRelaysPayload(resp);
      _reconcileProfilesWithRuntime();
      _lastError = null;
      _safeNotify();
      return relays;
    } catch (err) {
      _lastError = 'List proxies failed: $err';
      _safeNotify();
      return relays;
    }
  }

  Future<ProxyRelayInfo> startProxyRelay({
    required String profileId,
    required String upstreamScheme,
    required String upstreamHost,
    required int upstreamPort,
    String username = '',
    String password = '',
  }) async {
    try {
      final Map<String, dynamic> resp = await _apiClient.startProxyRelay(
        profileId: profileId,
        upstreamScheme: upstreamScheme,
        upstreamHost: upstreamHost,
        upstreamPort: upstreamPort,
        username: username,
        password: password,
      );
      final ProxyRelayInfo relay = ProxyRelayInfo.fromJson(resp);
      if (relay.profileId.isNotEmpty) {
        _relays[relay.profileId] = relay;
      }
      _reconcileProfilesWithRuntime();
      _lastError = null;
      _safeNotify();
      await fetchProxies();
      return _relays[profileId] ?? relay;
    } catch (err) {
      _lastError = 'Start proxy relay failed: $err';
      _safeNotify();
      rethrow;
    }
  }

  Future<void> stopProxyRelay(String profileId) async {
    try {
      await _apiClient.stopProxyRelay(profileId);
      _relays.remove(profileId);
      _reconcileProfilesWithRuntime();
      _lastError = null;
      _safeNotify();
      await fetchProxies();
    } catch (err) {
      _lastError = 'Stop proxy relay failed: $err';
      _safeNotify();
      rethrow;
    }
  }

  // -- Real-Device Captures ---------------------------------------------------

  Future<List<DeviceCaptureInfo>> fetchDeviceCaptures() async {
    try {
      final Map<String, dynamic> resp = await _apiClient.listDeviceCaptures();
      _applyCapturesPayload(resp);
      _lastError = null;
      _safeNotify();
      return captures;
    } catch (err) {
      _lastError = 'List device captures failed: $err';
      _safeNotify();
      return captures;
    }
  }

  Future<Map<String, dynamic>> importDeviceCapture(Map<String, dynamic> captureJson) async {
    try {
      final Map<String, dynamic> resp = await _apiClient.importDeviceCapture(captureJson);
      _lastError = null;
      await fetchDeviceCaptures();
      return resp;
    } catch (err) {
      _lastError = 'Import device capture failed: $err';
      _safeNotify();
      rethrow;
    }
  }

  // -- OpenSSL AES-256-GCM Vault ----------------------------------------------

  Future<VaultEnvelope> vaultEncrypt({
    required String plaintext,
    required String passphrase,
  }) async {
    try {
      final Map<String, dynamic> resp = await _apiClient.vaultEncrypt(
        plaintext: plaintext,
        passphrase: passphrase,
      );
      _lastError = null;
      return VaultEnvelope.fromJson(resp);
    } catch (err) {
      _lastError = 'Vault encrypt failed: $err';
      _safeNotify();
      rethrow;
    }
  }

  Future<String> vaultDecrypt({
    required String saltHex,
    required String ivHex,
    required String tagHex,
    required String ciphertextHex,
    required String passphrase,
  }) async {
    try {
      final Map<String, dynamic> resp = await _apiClient.vaultDecrypt(
        saltHex: saltHex,
        ivHex: ivHex,
        tagHex: tagHex,
        ciphertextHex: ciphertextHex,
        passphrase: passphrase,
      );
      _lastError = null;
      return (resp['plaintext'] ?? '').toString();
    } catch (err) {
      _lastError = 'Vault decrypt failed: $err';
      _safeNotify();
      rethrow;
    }
  }

  // -- Privacy Audit Snapshots (Wave 22-25) -----------------------------------

  Future<Map<String, dynamic>?> fetchCssMediaFontSynthesisGuard() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getCssMediaFontSynthesisGuard();
      _cssMediaFontSynthesisGuard = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _cssMediaFontSynthesisGuard;
    } on PrismApiException catch (err) {
      _lastError = 'CSS media/font synthesis guard fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'CSS media/font synthesis guard fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchWebRtcWasmGcAudit() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getWebRtcWasmGcAudit();
      _webRtcWasmGcAudit = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _webRtcWasmGcAudit;
    } on PrismApiException catch (err) {
      _lastError = 'WebRTC/WASM GC audit fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'WebRTC/WASM GC audit fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchSvgTlsRecordGuard() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getSvgTlsRecordGuard();
      _svgTlsRecordGuard = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _svgTlsRecordGuard;
    } on PrismApiException catch (err) {
      _lastError = 'SVG/TLS record guard fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'SVG/TLS record guard fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchWebGpuSubgridFpiAudit() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getWebGpuSubgridFpiAudit();
      _webGpuSubgridFpiAudit = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _webGpuSubgridFpiAudit;
    } on PrismApiException catch (err) {
      _lastError = 'WebGPU/Subgrid FPI audit fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'WebGPU/Subgrid FPI audit fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchVaultPassphraseHygiene() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getVaultPassphraseHygiene();
      _vaultPassphraseHygiene = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _vaultPassphraseHygiene;
    } on PrismApiException catch (err) {
      _lastError = 'Vault passphrase hygiene fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'Vault passphrase hygiene fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchRelayCircuitEntropyAudit() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getRelayCircuitEntropyAudit();
      _relayCircuitEntropyAudit = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _relayCircuitEntropyAudit;
    } on PrismApiException catch (err) {
      _lastError = 'Relay circuit entropy audit fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'Relay circuit entropy audit fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchCanvasTextMetricsGuard() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getCanvasTextMetricsGuard();
      _canvasTextMetricsGuard = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _canvasTextMetricsGuard;
    } on PrismApiException catch (err) {
      _lastError = 'Canvas text metrics guard fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'Canvas text metrics guard fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchHttp3QpackEntropyAudit() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getHttp3QpackEntropyAudit();
      _http3QpackEntropyAudit = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _http3QpackEntropyAudit;
    } on PrismApiException catch (err) {
      _lastError = 'HTTP/3 QPACK entropy audit fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'HTTP/3 QPACK entropy audit fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchWebAudioFftEntropyGuard() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getWebAudioFftEntropyGuard();
      _webAudioFftEntropyGuard = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _webAudioFftEntropyGuard;
    } on PrismApiException catch (err) {
      _lastError = 'WebAudio FFT entropy guard fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'WebAudio FFT entropy guard fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchQuicTransportOrderAudit() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getQuicTransportOrderAudit();
      _quicTransportOrderAudit = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _quicTransportOrderAudit;
    } on PrismApiException catch (err) {
      _lastError = 'QUIC transport order audit fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'QUIC transport order audit fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchWebGpuWorkgroupIsolationGuard() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getWebGpuWorkgroupIsolationGuard();
      _webGpuWorkgroupIsolationGuard = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _webGpuWorkgroupIsolationGuard;
    } on PrismApiException catch (err) {
      _lastError = 'WebGPU workgroup isolation guard fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'WebGPU workgroup isolation guard fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchFpiTokensLocksAudit() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getFpiTokensLocksAudit();
      _fpiTokensLocksAudit = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _fpiTokensLocksAudit;
    } on PrismApiException catch (err) {
      _lastError = 'FPI tokens locks audit fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'FPI tokens locks audit fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchWebGpuStorageAlignmentGuard() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getWebGpuStorageAlignmentGuard();
      _webGpuStorageAlignmentGuard = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _webGpuStorageAlignmentGuard;
    } on PrismApiException catch (err) {
      _lastError = 'WebGPU storage alignment guard fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'WebGPU storage alignment guard fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchFontsColrPaletteAudit() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getFontsColrPaletteAudit();
      _fontsColrPaletteAudit = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _fontsColrPaletteAudit;
    } on PrismApiException catch (err) {
      _lastError = 'Fonts COLR palette audit fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'Fonts COLR palette audit fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchScrollTimelinePrivacyGuard() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getScrollTimelinePrivacyGuard();
      _scrollTimelinePrivacyGuard = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _scrollTimelinePrivacyGuard;
    } on PrismApiException catch (err) {
      _lastError = 'Scroll timeline privacy guard fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'Scroll timeline privacy guard fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchQuicUdpPayloadAudit() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getQuicUdpPayloadAudit();
      _quicUdpPayloadAudit = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _quicUdpPayloadAudit;
    } on PrismApiException catch (err) {
      _lastError = 'QUIC UDP payload audit fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'QUIC UDP payload audit fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchWebGl2CanvasBlurGuard() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getWebGl2CanvasBlurGuard();
      _webGl2CanvasBlurGuard = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _webGl2CanvasBlurGuard;
    } on PrismApiException catch (err) {
      _lastError = 'WebGL2/Canvas blur guard fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'WebGL2/Canvas blur guard fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchQuicAckFpiAudit() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getQuicAckFpiAudit();
      _quicAckFpiAudit = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _quicAckFpiAudit;
    } on PrismApiException catch (err) {
      _lastError = 'QUIC ACK FPI audit fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'QUIC ACK FPI audit fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchCanvasShadowBlurGuard() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getCanvasShadowBlurGuard();
      _canvasShadowBlurGuard = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _canvasShadowBlurGuard;
    } on PrismApiException catch (err) {
      _lastError = 'Canvas shadow blur guard fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'Canvas shadow blur guard fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchQuicIdleFpiLocksAudit() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getQuicIdleFpiLocksAudit();
      _quicIdleFpiLocksAudit = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _quicIdleFpiLocksAudit;
    } on PrismApiException catch (err) {
      _lastError = 'QUIC idle FPI locks audit fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'QUIC idle FPI locks audit fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchElementRenderTimingGuard() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getElementRenderTimingGuard();
      _elementRenderTimingGuard = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _elementRenderTimingGuard;
    } on PrismApiException catch (err) {
      _lastError = 'Element render timing guard fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'Element render timing guard fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchHttp3PriorityFpiAudit() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getHttp3PriorityFpiAudit();
      _http3PriorityFpiAudit = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _http3PriorityFpiAudit;
    } on PrismApiException catch (err) {
      _lastError = 'HTTP/3 priority FPI audit fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'HTTP/3 priority FPI audit fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchWebGl2UniformBlockGuard() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getWebGl2UniformBlockGuard();
      _webgl2UniformBlockGuard = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _webgl2UniformBlockGuard;
    } on PrismApiException catch (err) {
      _lastError = 'WebGL2 uniform block guard fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'WebGL2 uniform block guard fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  Future<Map<String, dynamic>?> fetchWasmMultiMemoryFpiAudit() async {
    if (_disposed) return null;
    try {
      final Map<String, dynamic> resp = await _apiClient.getWasmMultiMemoryFpiAudit();
      _wasmMultiMemoryFpiAudit = Map<String, dynamic>.unmodifiable(resp);
      _lastError = null;
      _safeNotify();
      return _wasmMultiMemoryFpiAudit;
    } on PrismApiException catch (err) {
      _lastError = 'WASM multi-memory FPI audit fetch failed: ${err.message}';
      _safeNotify();
      return null;
    } catch (err) {
      _lastError = 'WASM multi-memory FPI audit fetch failed: $err';
      _safeNotify();
      return null;
    }
  }

  // -- Filter & Selection -----------------------------------------------------

  void setFilterQuery(String q) {
    _rawFilterQuery = q;
    _activeFilter = PrismQueryFilter.parse(q);
    _safeNotify();
  }

  void toggleSelection(String id) {
    if (!_selectedIds.add(id)) {
      _selectedIds.remove(id);
    }
    _safeNotify();
  }

  // -- Internal Payload Reconciliation ----------------------------------------

  void _applyProfilesPayload(Map<String, dynamic> resp) {
    final dynamic rawList = resp['profiles'];
    final List<dynamic> list = rawList is List ? rawList : const <dynamic>[];
    _profiles.clear();
    for (final Map<String, dynamic> item in list.whereType<Map<String, dynamic>>()) {
      final PrismProfile p = PrismProfile.fromJson(item);
      if (p.id.isNotEmpty) {
        _profiles[p.id] = p;
      }
    }
    _selectedIds.removeWhere((String id) => !_profiles.containsKey(id));
    _reconcileProfilesWithRuntime();
  }

  void _applyProcessesPayload(Map<String, dynamic> resp) {
    final dynamic rawList = resp['processes'];
    final List<dynamic> list = rawList is List ? rawList : const <dynamic>[];
    _processes.clear();
    for (final Map<String, dynamic> item in list.whereType<Map<String, dynamic>>()) {
      final RunningProcessInfo info = RunningProcessInfo.fromJson(item);
      if (info.profileId.isNotEmpty) {
        _processes[info.profileId] = info;
      }
    }
  }

  void _applyRelaysPayload(Map<String, dynamic> resp) {
    final dynamic rawList = resp['relays'];
    final List<dynamic> list = rawList is List ? rawList : const <dynamic>[];
    _relays.clear();
    for (final Map<String, dynamic> item in list.whereType<Map<String, dynamic>>()) {
      final ProxyRelayInfo info = ProxyRelayInfo.fromJson(item);
      if (info.profileId.isNotEmpty) {
        _relays[info.profileId] = info;
      }
    }
  }

  void _applyCapturesPayload(Map<String, dynamic> resp) {
    final dynamic rawList = resp['captures'];
    final List<dynamic> list = rawList is List ? rawList : const <dynamic>[];
    _captures
      ..clear()
      ..addAll(list.whereType<Map<String, dynamic>>().map(DeviceCaptureInfo.fromJson));
  }

  void _reconcileProfilesWithRuntime() {
    for (final String id in _profiles.keys.toList()) {
      final PrismProfile p = _profiles[id]!;
      final RunningProcessInfo? proc = _processes[id];
      final ProxyRelayInfo? relay = _relays[id];
      final bool isRunning = proc != null && proc.pid > 0;
      final int? activeProxyPort =
          relay != null ? relay.localPort : (proc != null && proc.proxyPort > 0 ? proc.proxyPort : null);
      _profiles[id] = p.copyWith(
        status: isRunning ? ProfileStatus.running : ProfileStatus.ready,
        pid: isRunning ? proc.pid : null,
        clearPid: !isRunning,
        proxyPort: activeProxyPort,
        clearProxyPort: activeProxyPort == null,
        proxyLabel: relay?.endpointLabel,
        clearProxyLabel: relay == null,
        lastUsedAt: isRunning ? (p.lastUsedAt ?? DateTime.now()) : p.lastUsedAt,
      );
    }
  }

  void _safeNotify() {
    if (!_disposed) {
      notifyListeners();
    }
  }

  @override
  void dispose() {
    _disposed = true;
    _pollTimer?.cancel();
    super.dispose();
  }
}
