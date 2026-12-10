// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.8 — Platform Backend Contract & Native C++20 prismd Manager
// Zero third-party Dart dependencies (Dart SDK + Flutter SDK only).
// Zero Python runtime dependency: desktop connects to and manages the native C++20 `prismd` binary.

import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'package:flutter/services.dart';

class BrowserProfile {
  final String id;
  final String name;
  final String targetOs;
  final String countryCode;
  final String status; // "idle" | "running" | "error"
  final bool ephemeral;
  final String? proxyLabel;
  final String? anchorId;
  final String? engineFlavor;
  final String? createdAt;

  const BrowserProfile({
    required this.id,
    required this.name,
    required this.targetOs,
    required this.countryCode,
    this.status = 'idle',
    this.ephemeral = false,
    this.proxyLabel,
    this.anchorId,
    this.engineFlavor,
    this.createdAt,
  });

  BrowserProfile copyWith({
    String? status,
    String? proxyLabel,
  }) =>
      BrowserProfile(
        id: id,
        name: name,
        targetOs: targetOs,
        countryCode: countryCode,
        status: status ?? this.status,
        ephemeral: ephemeral,
        proxyLabel: proxyLabel ?? this.proxyLabel,
        anchorId: anchorId,
        engineFlavor: engineFlavor,
        createdAt: createdAt,
      );

  static String _inferOsFromAnchor(String? anchorId) {
    final lower = (anchorId ?? '').toLowerCase();
    if (lower.contains('mac') || lower.contains('darwin') || lower.contains('apple')) {
      return 'macOS';
    }
    if (lower.contains('linux') || lower.contains('ubuntu') || lower.contains('debian')) {
      return 'Linux';
    }
    if (lower.contains('android')) {
      return 'Android';
    }
    return 'Windows';
  }

  factory BrowserProfile.fromJson(Map<String, dynamic> j) {
    final anchor = j['anchor_id']?.toString();
    return BrowserProfile(
      id: (j['id'] ?? '').toString(),
      name: (j['name'] ?? 'Untitled Profile').toString(),
      targetOs: (j['target_os'] ?? j['os'] ?? _inferOsFromAnchor(anchor)).toString(),
      countryCode: (j['country_code'] ?? 'US').toString(),
      status: (j['status'] ?? 'idle').toString(),
      ephemeral: j['ephemeral'] is bool ? j['ephemeral'] as bool : false,
      proxyLabel: j['proxy'] is Map
          ? '${j['proxy']['scheme']}://${j['proxy']['host']}:${j['proxy']['port']}'
          : (j['proxy_label']?.toString() ?? 'Direct'),
      anchorId: anchor,
      engineFlavor: j['engine_flavor']?.toString(),
      createdAt: j['created_at']?.toString(),
    );
  }
}

/// Snapshot of `GET /api/v1/health` returned by the native C++20 `prismd` daemon.
class PrismDaemonHealth {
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

  const PrismDaemonHealth({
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

  bool get isHealthy =>
      status == 'ok' &&
      daemon == 'prismd-cpp20' &&
      nativeCppOnly &&
      !pythonRuntimeRequired;

  factory PrismDaemonHealth.fromJson(Map<String, dynamic> j) => PrismDaemonHealth(
        status: (j['status'] ?? 'unknown').toString(),
        daemon: (j['daemon'] ?? '').toString(),
        version: (j['version'] ?? '').toString(),
        engineVersion: (j['engine_version'] ?? '').toString(),
        cpp20Modules: (j['cpp20_modules'] as num?)?.toInt() ?? 0,
        nativeCppOnly: j['native_cpp_only'] == true,
        jsInjection: j['js_injection'] == true,
        pythonRuntimeRequired: j['python_runtime_required'] == true,
        activeRelays: (j['active_relays'] as num?)?.toInt() ?? 0,
        runningProfiles: (j['running_profiles'] as num?)?.toInt() ?? 0,
        storedCaptures: (j['stored_captures'] as num?)?.toInt() ?? 0,
      );
}

/// Lifecycle manager for the native C++20 `prismd` control-plane binary
/// listening on `127.0.0.1:17777` (zero Python runtime dependency).
class PrismDaemonManager {
  static const String defaultHost = '127.0.0.1';
  static const int defaultPort = 17777;

  final String host;
  final int port;
  final String? binaryPath;
  final String? dataDir;

  Process? _process;
  Future<PrismDaemonHealth>? _startingFuture;

  PrismDaemonManager({
    this.host = defaultHost,
    this.port = defaultPort,
    this.binaryPath,
    this.dataDir,
  });

  bool get isManagedRunning => _process != null;
  int? get managedPid => _process?.pid;
  String get baseUrl => 'http://$host:$port';

  static String get nativeBinaryName => Platform.isWindows ? 'prismd.exe' : 'prismd';

  /// Resolves the native C++20 `prismd` executable path without any Python fallback.
  static String resolveBinaryPath({String? explicitPath}) {
    final sep = Platform.pathSeparator;
    final binName = nativeBinaryName;
    final candidates = <String>[];

    if (explicitPath != null && explicitPath.trim().isNotEmpty) {
      candidates.add(explicitPath.trim());
    }
    final envBin = Platform.environment['PRISMD_BINARY'];
    if (envBin != null && envBin.trim().isNotEmpty) {
      candidates.add(envBin.trim());
    }

    final exeDir = File(Platform.resolvedExecutable).parent.path;
    final cwd = Directory.current.path;
    candidates.addAll(<String>[
      '$exeDir$sep$binName',
      '$exeDir${sep}daemon$sep$binName',
      '$exeDir$sep..${sep}daemon$sep$binName',
      '$exeDir$sep..$sep..${sep}daemon$sep$binName',
      '$cwd${sep}daemon$sep$binName',
      '$cwd$sep..${sep}daemon$sep$binName',
      '$cwd${sep}daemon${sep}build$sep$binName',
      '$cwd${sep}build${sep}daemon$sep$binName',
    ]);

    for (final candidate in candidates) {
      final file = File(candidate);
      if (file.existsSync()) {
        return file.absolute.path;
      }
    }

    throw StateError(
      'Native C++20 $binName binary not found. Set PRISMD_BINARY or build daemon/$binName.',
    );
  }

  /// Probes `GET /api/v1/health` on the configured loopback endpoint.
  Future<PrismDaemonHealth?> probeHealth({
    Duration timeout = const Duration(seconds: 2),
  }) async {
    final client = HttpClient()..connectionTimeout = timeout;
    try {
      final uri = Uri(
        scheme: 'http',
        host: host,
        port: port,
        path: '/api/v1/health',
      );
      final req = await client.getUrl(uri).timeout(timeout);
      req.headers.set(HttpHeaders.acceptHeader, 'application/json');
      req.headers.set('Sec-Fetch-Site', 'same-origin');
      final resp = await req.close().timeout(timeout);
      final raw = await resp.transform(utf8.decoder).join().timeout(timeout);
      if (resp.statusCode != 200 || raw.isEmpty) {
        return null;
      }
      final decoded = jsonDecode(raw);
      if (decoded is! Map<String, dynamic>) {
        return null;
      }
      return PrismDaemonHealth.fromJson(decoded);
    } on Exception {
      return null;
    } finally {
      client.close(force: true);
    }
  }

  /// Ensures a healthy native C++20 `prismd` instance is serving on `host:port`.
  /// Reuses an already-running `prismd` daemon if healthy; otherwise spawns the
  /// native `prismd` binary directly and waits until `/api/v1/health` responds.
  Future<PrismDaemonHealth> ensureRunning({
    Duration startupTimeout = const Duration(seconds: 8),
  }) {
    final inflight = _startingFuture;
    if (inflight != null) {
      return inflight;
    }
    final future = _ensureRunningImpl(startupTimeout);
    _startingFuture = future;
    future.whenComplete(() {
      if (identical(_startingFuture, future)) {
        _startingFuture = null;
      }
    });
    return future;
  }

  Future<PrismDaemonHealth> _ensureRunningImpl(Duration startupTimeout) async {
    final existing = await probeHealth();
    if (existing != null && existing.isHealthy) {
      return existing;
    }

    if (Platform.isAndroid || Platform.isIOS) {
      throw UnsupportedError('Desktop prismd process management is not supported on mobile.');
    }

    final resolvedBin = resolveBinaryPath(explicitPath: binaryPath);
    final effectiveDataDir = dataDir ?? Platform.environment['PRISM_DATA_DIR'];
    final args = <String>[
      '--host',
      host,
      '--port',
      '$port',
      if (effectiveDataDir != null && effectiveDataDir.trim().isNotEmpty) ...<String>[
        '--data-dir',
        effectiveDataDir.trim(),
      ],
    ];

    final proc = await Process.start(resolvedBin, args);
    _process = proc;

    final readyCompleter = Completer<void>();
    var exited = false;
    int? exitStatus;

    proc.stdout
        .transform(utf8.decoder)
        .transform(const LineSplitter())
        .listen((String line) {
      if (line.contains('PRISMD_READY') && !readyCompleter.isCompleted) {
        readyCompleter.complete();
      }
    });
    proc.stderr.drain<void>();
    proc.exitCode.then((int code) {
      exited = true;
      exitStatus = code;
      if (identical(_process, proc)) {
        _process = null;
      }
      if (!readyCompleter.isCompleted) {
        readyCompleter.complete();
      }
    });

    final deadline = DateTime.now().add(startupTimeout);
    while (DateTime.now().isBefore(deadline)) {
      if (exited) {
        throw StateError('Native prismd exited prematurely with code $exitStatus.');
      }
      final health = await probeHealth(timeout: const Duration(milliseconds: 500));
      if (health != null && health.isHealthy) {
        return health;
      }
      await Future.any<void>(<Future<void>>[
        readyCompleter.future,
        Future<void>.delayed(const Duration(milliseconds: 150)),
      ]);
    }

    await stop();
    throw TimeoutException(
      'Timed out waiting for native prismd at $baseUrl/api/v1/health',
      startupTimeout,
    );
  }

  /// Gracefully terminates the managed `prismd` child process if owned by this manager.
  Future<void> stop({Duration gracePeriod = const Duration(seconds: 3)}) async {
    final proc = _process;
    if (proc == null) {
      return;
    }
    _process = null;
    proc.kill(ProcessSignal.sigterm);
    try {
      await proc.exitCode.timeout(gracePeriod);
    } on TimeoutException {
      proc.kill(ProcessSignal.sigkill);
      try {
        await proc.exitCode.timeout(const Duration(seconds: 1));
      } on TimeoutException {
        // Process termination already escalated to SIGKILL.
      }
    }
  }
}

/// Platform-agnostic backend contract shared by Desktop (Native C++20 `prismd`
/// Control Plane REST API on http://127.0.0.1:17777) and Mobile Companion
/// (Android/iOS native MethodChannel bridge).
abstract interface class PrismBackend {
  Future<PrismDaemonHealth?> checkHealth();
  Future<List<BrowserProfile>> listProfiles();
  Future<BrowserProfile> createProfile({
    required String name,
    required String targetOs,
    required String countryCode,
    bool ephemeral = false,
  });
  Future<void> launchProfile(String profileId);
  Future<void> stopProfile(String profileId);
  Future<void> deleteProfile(String profileId);
  Future<void> dispose();
}

class DaemonPrismBackend implements PrismBackend {
  static const String defaultBaseUrl = 'http://127.0.0.1:17777';

  final Uri _baseUri;
  final String bearerToken;
  final Duration connectTimeout;
  final Duration receiveTimeout;
  final bool autoStartDaemon;
  final PrismDaemonManager daemonManager;

  DaemonPrismBackend({
    String baseUrl = defaultBaseUrl,
    this.bearerToken = '',
    this.connectTimeout = const Duration(seconds: 2),
    this.receiveTimeout = const Duration(seconds: 10),
    this.autoStartDaemon = true,
    String? daemonBinaryPath,
    String? dataDir,
    PrismDaemonManager? daemonManager,
  })  : _baseUri = Uri.parse(baseUrl),
        daemonManager = daemonManager ??
            PrismDaemonManager(
              host: Uri.parse(baseUrl).host.isNotEmpty
                  ? Uri.parse(baseUrl).host
                  : PrismDaemonManager.defaultHost,
              port: Uri.parse(baseUrl).hasPort
                  ? Uri.parse(baseUrl).port
                  : PrismDaemonManager.defaultPort,
              binaryPath: daemonBinaryPath,
              dataDir: dataDir,
            );

  Uri _endpoint(String subPath) {
    final cleanBasePath = _baseUri.path.endsWith('/')
        ? _baseUri.path.substring(0, _baseUri.path.length - 1)
        : _baseUri.path;
    final prefix = cleanBasePath.endsWith('/api/v1')
        ? cleanBasePath
        : '$cleanBasePath/api/v1';
    return _baseUri.replace(path: '$prefix$subPath');
  }

  /// Connects to an already-running `prismd` daemon or launches the native C++20 binary.
  Future<PrismDaemonHealth> ensureDaemonRunning() => daemonManager.ensureRunning();

  @override
  Future<PrismDaemonHealth?> checkHealth() =>
      daemonManager.probeHealth(timeout: connectTimeout);

  Future<dynamic> _request(
    String method,
    String subPath, {
    Map<String, dynamic>? body,
    bool allowAutoStart = true,
  }) async {
    final client = HttpClient()..connectionTimeout = connectTimeout;
    try {
      final req = await client
          .openUrl(method, _endpoint(subPath))
          .timeout(connectTimeout);
      req.headers.set(HttpHeaders.acceptHeader, 'application/json');
      req.headers.set('Sec-Fetch-Site', 'same-origin');
      if (bearerToken.isNotEmpty) {
        req.headers.set(HttpHeaders.authorizationHeader, 'Bearer $bearerToken');
      }
      if (body != null) {
        final encoded = utf8.encode(jsonEncode(body));
        req.headers.contentType = ContentType.json;
        req.headers.contentLength = encoded.length;
        req.add(encoded);
      }
      final resp = await req.close().timeout(receiveTimeout);
      final raw = await resp.transform(utf8.decoder).join().timeout(receiveTimeout);
      if (resp.statusCode < 200 || resp.statusCode >= 300) {
        throw HttpException(
          'prismd Control Plane HTTP ${resp.statusCode}: $raw',
          uri: _endpoint(subPath),
        );
      }
      if (raw.isEmpty) {
        return <String, dynamic>{};
      }
      return jsonDecode(raw);
    } on SocketException {
      if (autoStartDaemon && allowAutoStart) {
        await daemonManager.ensureRunning();
        return _request(
          method,
          subPath,
          body: body,
          allowAutoStart: false,
        );
      }
      rethrow;
    } finally {
      client.close(force: true);
    }
  }

  static String _defaultAnchorForOs(String targetOs) {
    final lower = targetOs.toLowerCase();
    if (lower.contains('mac')) return 'macos-15-m4';
    if (lower.contains('linux')) return 'linux-ubuntu-x64';
    if (lower.contains('android')) return 'android-15-pixel';
    return 'windows-11-rtx4070';
  }

  @override
  Future<List<BrowserProfile>> listProfiles() async {
    final decoded = await _request('GET', '/profiles');
    final items = decoded is Map<String, dynamic>
        ? (decoded['profiles'] as List<dynamic>? ?? const <dynamic>[])
        : (decoded is List<dynamic> ? decoded : const <dynamic>[]);

    final runningIds = <String>{};
    try {
      final procsDecoded = await _request('GET', '/processes', allowAutoStart: false);
      if (procsDecoded is Map<String, dynamic>) {
        final procs = procsDecoded['processes'] as List<dynamic>? ?? const <dynamic>[];
        for (final entry in procs) {
          if (entry is Map && entry['profile_id'] != null) {
            runningIds.add(entry['profile_id'].toString());
          }
        }
      }
    } on Exception {
      // Process status enrichment is best-effort.
    }

    return items.map((e) {
      final profile = BrowserProfile.fromJson(Map<String, dynamic>.from(e as Map));
      if (runningIds.contains(profile.id)) {
        return profile.copyWith(status: 'running');
      }
      return profile;
    }).toList();
  }

  @override
  Future<BrowserProfile> createProfile({
    required String name,
    required String targetOs,
    required String countryCode,
    bool ephemeral = false,
    String? anchorId,
    String engineFlavor = 'chromium',
  }) async {
    final decoded = await _request('POST', '/profiles', body: <String, dynamic>{
      'name': name,
      'anchor_id': anchorId ?? _defaultAnchorForOs(targetOs),
      'engine_flavor': engineFlavor,
      'target_os': targetOs,
      'country_code': countryCode,
      'ephemeral': ephemeral,
    });
    return BrowserProfile.fromJson(Map<String, dynamic>.from(decoded as Map));
  }

  @override
  Future<void> launchProfile(
    String profileId, {
    String? binaryPath,
    String? captureId,
  }) async {
    final encoded = Uri.encodeComponent(profileId);
    final payload = <String, dynamic>{
      if (binaryPath != null && binaryPath.isNotEmpty) 'binary_path': binaryPath,
      if (captureId != null && captureId.isNotEmpty) 'capture_id': captureId,
    };
    await _request('POST', '/profiles/$encoded/launch', body: payload);
  }

  @override
  Future<void> stopProfile(String profileId) async {
    final encoded = Uri.encodeComponent(profileId);
    await _request('POST', '/profiles/$encoded/stop', body: <String, dynamic>{});
  }

  @override
  Future<void> deleteProfile(String profileId) async {
    final encoded = Uri.encodeComponent(profileId);
    await _request('DELETE', '/profiles/$encoded');
  }

  @override
  Future<void> dispose() => daemonManager.stop();
}

class MobileNativePrismBackend implements PrismBackend {
  static const _channel = MethodChannel('io.prismstudio/engine');
  final List<BrowserProfile> _localProfiles = [];

  @override
  Future<PrismDaemonHealth?> checkHealth() async => null;

  @override
  Future<List<BrowserProfile>> listProfiles() async =>
      List.unmodifiable(_localProfiles);

  @override
  Future<BrowserProfile> createProfile({
    required String name,
    required String targetOs,
    required String countryCode,
    bool ephemeral = false,
  }) async {
    final prof = BrowserProfile(
      id: 'mob_${DateTime.now().millisecondsSinceEpoch}',
      name: name,
      targetOs: targetOs,
      countryCode: countryCode,
      ephemeral: ephemeral,
    );
    _localProfiles.insert(0, prof);
    return prof;
  }

  @override
  Future<void> launchProfile(String profileId) async {
    await _channel.invokeMethod('startProfileSession', {'profileId': profileId});
  }

  @override
  Future<void> stopProfile(String profileId) async {
    await _channel.invokeMethod('stopProfileSession', {'profileId': profileId});
  }

  @override
  Future<void> deleteProfile(String profileId) async {
    await _channel.invokeMethod('clearProfileStorage', {'profileId': profileId});
    _localProfiles.removeWhere((p) => p.id == profileId);
  }

  @override
  Future<void> dispose() async {}
}

PrismBackend createPlatformBackend({
  String daemonToken = '',
  String baseUrl = DaemonPrismBackend.defaultBaseUrl,
  String? daemonBinaryPath,
  String? dataDir,
  bool autoStartDaemon = true,
}) {
  if (Platform.isAndroid || Platform.isIOS) {
    return MobileNativePrismBackend();
  }
  return DaemonPrismBackend(
    baseUrl: baseUrl,
    bearerToken: daemonToken,
    daemonBinaryPath: daemonBinaryPath,
    dataDir: dataDir,
    autoStartDaemon: autoStartDaemon,
  );
}
