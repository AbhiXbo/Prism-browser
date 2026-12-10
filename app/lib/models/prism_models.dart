// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.7 — C++20 prismd Control Plane /api/v1/* Data Models
// Zero third-party Dart packages (Flutter SDK foundation only).

import 'package:flutter/foundation.dart';

const Object _unset = Object();

const String kPrismSchemaVersion = '0.1.0-alpha.7';

String _asString(dynamic value, [String fallback = '']) =>
    value == null ? fallback : value.toString();

String? _asNullableString(dynamic value) {
  if (value == null) return null;
  final String s = value.toString();
  return s.isEmpty ? null : s;
}

int _asInt(dynamic value, [int fallback = 0]) {
  if (value is int) return value;
  if (value is num) return value.toInt();
  if (value is String) return int.tryParse(value) ?? fallback;
  return fallback;
}

int? _asNullableInt(dynamic value) {
  if (value == null) return null;
  if (value is int) return value;
  if (value is num) return value.toInt();
  if (value is String) return int.tryParse(value);
  return null;
}

double _asDouble(dynamic value, [double fallback = 0.0]) {
  if (value is double) return value;
  if (value is num) return value.toDouble();
  if (value is String) return double.tryParse(value) ?? fallback;
  return fallback;
}

double? _asNullableDouble(dynamic value) {
  if (value == null) return null;
  if (value is double) return value;
  if (value is num) return value.toDouble();
  if (value is String) return double.tryParse(value);
  return null;
}

bool _asBool(dynamic value, [bool fallback = false]) {
  if (value is bool) return value;
  if (value is num) return value != 0;
  if (value is String) {
    final String norm = value.trim().toLowerCase();
    if (norm == 'true' || norm == '1') return true;
    if (norm == 'false' || norm == '0') return false;
  }
  return fallback;
}

DateTime _asDateTime(dynamic value, [DateTime? fallback]) {
  final DateTime? parsed = _asNullableDateTime(value);
  return parsed ?? fallback ?? DateTime.fromMillisecondsSinceEpoch(0, isUtc: true);
}

DateTime? _asNullableDateTime(dynamic value) {
  if (value == null) return null;
  if (value is DateTime) return value.toUtc();
  if (value is int) {
    final int ms = value > 100000000000 ? value : value * 1000;
    return DateTime.fromMillisecondsSinceEpoch(ms, isUtc: true);
  }
  if (value is String && value.isNotEmpty) {
    return DateTime.tryParse(value)?.toUtc();
  }
  return null;
}

List<String> _asStringList(dynamic value) {
  if (value is Iterable) {
    return List<String>.unmodifiable(value.map((dynamic e) => e.toString()));
  }
  return const <String>[];
}

List<int> _asIntList(dynamic value) {
  if (value is Iterable) {
    return List<int>.unmodifiable(value.map((dynamic e) => _asInt(e)));
  }
  return const <int>[];
}

List<double> _asDoubleList(dynamic value) {
  if (value is Iterable) {
    return List<double>.unmodifiable(value.map((dynamic e) => _asDouble(e)));
  }
  return const <double>[];
}

Map<String, dynamic> _asDynamicMap(dynamic value) {
  if (value is Map) {
    return Map<String, dynamic>.unmodifiable(
      value.map((dynamic k, dynamic v) => MapEntry<String, dynamic>(k.toString(), v)),
    );
  }
  return const <String, dynamic>{};
}

enum ProfileStatus {
  stopped,
  idle,
  starting,
  running,
  stopping,
  error;

  static ProfileStatus fromJson(dynamic value) {
    final String norm = _asString(value).trim().toLowerCase();
    if (norm == 'ready') return ProfileStatus.stopped;
    if (norm == 'launching') return ProfileStatus.starting;
    if (norm == 'active') return ProfileStatus.running;
    if (norm == 'failed') return ProfileStatus.error;
    return ProfileStatus.values.firstWhere(
      (ProfileStatus e) => e.name == norm,
      orElse: () => ProfileStatus.stopped,
    );
  }

  String toJson() => name;
}

enum EngineFlavor {
  chromium,
  gecko;

  static EngineFlavor fromJson(dynamic value) {
    final String norm = _asString(value).trim().toLowerCase();
    if (norm == 'gecko' || norm == 'firefox') return EngineFlavor.gecko;
    return EngineFlavor.chromium;
  }

  String toJson() => name;
}

enum ProxyProtocol {
  http,
  https,
  socks5,
  vless,
  vmess,
  trojan,
  shadowsocks,
  wireguard,
  direct;

  static ProxyProtocol fromJson(dynamic value) {
    final String norm = _asString(value).trim().toLowerCase();
    return ProxyProtocol.values.firstWhere(
      (ProxyProtocol e) => e.name == norm,
      orElse: () => ProxyProtocol.socks5,
    );
  }

  String toJson() => name;
}

enum ProxyHealthStatus {
  unchecked,
  healthy,
  degraded,
  offline,
  checking;

  static ProxyHealthStatus fromJson(dynamic value) {
    final String norm = _asString(value).trim().toLowerCase();
    return ProxyHealthStatus.values.firstWhere(
      (ProxyHealthStatus e) => e.name == norm,
      orElse: () => ProxyHealthStatus.unchecked,
    );
  }

  String toJson() => name;
}

/// Response model for `GET /api/v1/health`.
@immutable
final class ControlPlaneHealth {
  const ControlPlaneHealth({
    required this.status,
    required this.version,
    required this.nativeCppOnly,
    required this.jsInjection,
    required this.uptimeSeconds,
  });

  final String status;
  final String version;
  final bool nativeCppOnly;
  final bool jsInjection;
  final double uptimeSeconds;

  bool get isHealthy => status.toLowerCase() == 'ok' && nativeCppOnly && !jsInjection;

  factory ControlPlaneHealth.fromJson(Map<String, dynamic> json) {
    return ControlPlaneHealth(
      status: _asString(json['status'], 'unknown'),
      version: _asString(json['version'], kPrismSchemaVersion),
      nativeCppOnly: _asBool(json['native_cpp_only'], true),
      jsInjection: _asBool(json['js_injection'], false),
      uptimeSeconds: _asDouble(json['uptime_s'] ?? json['uptimeSeconds']),
    );
  }

  Map<String, dynamic> toJson() => <String, dynamic>{
        'status': status,
        'version': version,
        'native_cpp_only': nativeCppOnly,
        'js_injection': jsInjection,
        'uptime_s': uptimeSeconds,
      };
}

/// Response model for `GET /api/v1/stats`.
@immutable
final class ControlPlaneStats {
  const ControlPlaneStats({
    required this.totalProfiles,
    required this.runningProfiles,
    required this.totalProxies,
  });

  final int totalProfiles;
  final int runningProfiles;
  final int totalProxies;

  factory ControlPlaneStats.fromJson(Map<String, dynamic> json) {
    return ControlPlaneStats(
      totalProfiles: _asInt(json['total_profiles'] ?? json['totalProfiles']),
      runningProfiles: _asInt(json['running_profiles'] ?? json['runningProfiles']),
      totalProxies: _asInt(json['total_proxies'] ?? json['totalProxies']),
    );
  }

  Map<String, dynamic> toJson() => <String, dynamic>{
        'total_profiles': totalProfiles,
        'running_profiles': runningProfiles,
        'total_proxies': totalProxies,
      };
}

/// Item model for `GET /api/v1/anchors` and `GET /api/v1/anchors/{id}`.
@immutable
final class HardwareAnchorInfo {
  const HardwareAnchorInfo({
    required this.anchorId,
    required this.label,
    required this.osFamily,
    required this.osVersion,
    required this.platform,
    required this.architecture,
    required this.bitness,
    required this.userAgent,
    required this.secChUa,
    required this.secChUaPlatform,
    required this.secChUaPlatformVersion,
    required this.webglVendor,
    required this.webglRenderer,
    required this.graphicsBackend,
    this.cpuCoresOptions = const <int>[],
    this.memoryGbOptions = const <int>[],
    this.resolutions = const <List<int>>[],
    this.dprOptions = const <double>[],
    this.audioSampleRate = 48000,
    this.maxTouchPoints = 0,
    this.languagesDefault = const <String>['en-US', 'en'],
    this.fontsSubset = const <String>[],
  });

  final String anchorId;
  final String label;
  final String osFamily;
  final String osVersion;
  final String platform;
  final String architecture;
  final String bitness;
  final String userAgent;
  final String secChUa;
  final String secChUaPlatform;
  final String secChUaPlatformVersion;
  final String webglVendor;
  final String webglRenderer;
  final String graphicsBackend;
  final List<int> cpuCoresOptions;
  final List<int> memoryGbOptions;
  final List<List<int>> resolutions;
  final List<double> dprOptions;
  final int audioSampleRate;
  final int maxTouchPoints;
  final List<String> languagesDefault;
  final List<String> fontsSubset;

  factory HardwareAnchorInfo.fromJson(Map<String, dynamic> json) {
    final List<List<int>> parsedRes = <List<int>>[];
    if (json['resolutions'] is Iterable) {
      for (final dynamic item in json['resolutions'] as Iterable<dynamic>) {
        if (item is Iterable) {
          final List<int> pair = _asIntList(item);
          if (pair.length >= 2) {
            parsedRes.add(List<int>.unmodifiable(<int>[pair[0], pair[1]]));
          }
        }
      }
    }
    return HardwareAnchorInfo(
      anchorId: _asString(json['anchor_id'] ?? json['anchorId']),
      label: _asString(json['label']),
      osFamily: _asString(json['os_family'] ?? json['osFamily'], 'windows'),
      osVersion: _asString(json['os_version'] ?? json['osVersion']),
      platform: _asString(json['platform'], 'Win32'),
      architecture: _asString(json['architecture'], 'x86'),
      bitness: _asString(json['bitness'], '64'),
      userAgent: _asString(json['user_agent'] ?? json['userAgent']),
      secChUa: _asString(json['sec_ch_ua'] ?? json['secChUa']),
      secChUaPlatform: _asString(json['sec_ch_ua_platform'] ?? json['secChUaPlatform']),
      secChUaPlatformVersion:
          _asString(json['sec_ch_ua_platform_version'] ?? json['secChUaPlatformVersion']),
      webglVendor: _asString(json['webgl_vendor'] ?? json['webglVendor']),
      webglRenderer: _asString(json['webgl_renderer'] ?? json['webglRenderer']),
      graphicsBackend: _asString(json['graphics_backend'] ?? json['graphicsBackend'], 'd3d11'),
      cpuCoresOptions: _asIntList(json['cpu_cores_options']),
      memoryGbOptions: _asIntList(json['memory_gb_options']),
      resolutions: List<List<int>>.unmodifiable(parsedRes),
      dprOptions: _asDoubleList(json['dpr_options']),
      audioSampleRate: _asInt(json['audio_sample_rate'], 48000),
      maxTouchPoints: _asInt(json['max_touch_points']),
      languagesDefault: _asStringList(json['languages_default']),
      fontsSubset: _asStringList(json['fonts_subset']),
    );
  }

  Map<String, dynamic> toJson() => <String, dynamic>{
        'anchor_id': anchorId,
        'label': label,
        'os_family': osFamily,
        'os_version': osVersion,
        'platform': platform,
        'architecture': architecture,
        'bitness': bitness,
        'user_agent': userAgent,
        'sec_ch_ua': secChUa,
        'sec_ch_ua_platform': secChUaPlatform,
        'sec_ch_ua_platform_version': secChUaPlatformVersion,
        'webgl_vendor': webglVendor,
        'webgl_renderer': webglRenderer,
        'graphics_backend': graphicsBackend,
        'cpu_cores_options': cpuCoresOptions,
        'memory_gb_options': memoryGbOptions,
        'resolutions': resolutions,
        'dpr_options': dprOptions,
        'audio_sample_rate': audioSampleRate,
        'max_touch_points': maxTouchPoints,
        'languages_default': languagesDefault,
        'fonts_subset': fontsSubset,
      };
}

/// Response model for `GET /api/v1/engines/status`.
@immutable
final class EngineStatusReport {
  const EngineStatusReport({
    required this.nativeCppOnly,
    required this.requiredCpp20Modules,
    this.installed = const <Map<String, dynamic>>[],
  });

  final bool nativeCppOnly;
  final int requiredCpp20Modules;
  final List<Map<String, dynamic>> installed;

  factory EngineStatusReport.fromJson(Map<String, dynamic> json) {
    final List<Map<String, dynamic>> items = <Map<String, dynamic>>[];
    if (json['installed'] is Iterable) {
      for (final dynamic entry in json['installed'] as Iterable<dynamic>) {
        if (entry is Map) {
          items.add(_asDynamicMap(entry));
        }
      }
    }
    return EngineStatusReport(
      nativeCppOnly: _asBool(json['native_cpp_only'], true),
      requiredCpp20Modules: _asInt(json['required_cpp20_modules'], 35),
      installed: List<Map<String, dynamic>>.unmodifiable(items),
    );
  }

  Map<String, dynamic> toJson() => <String, dynamic>{
        'native_cpp_only': nativeCppOnly,
        'required_cpp20_modules': requiredCpp20Modules,
        'installed': installed,
      };
}

/// Coherent per-profile fingerprint schema produced by C++20 `prismd`
/// and consumed natively by C++ `prism_profile_loader` (`prism_profile.json`).
@immutable
final class FingerprintConfig {
  const FingerprintConfig({
    this.anchorId = 'windows-11-rtx3060',
    this.osFamily = 'windows',
    this.osVersion = '15.0.0',
    required this.platform,
    this.architecture = 'x86',
    this.bitness = '64',
    required this.userAgent,
    this.secChUa = '"Chromium";v="159", "Google Chrome";v="159", "Not_A Brand";v="24"',
    this.secChUaPlatform = '"Windows"',
    this.secChUaPlatformVersion = '"15.0.0"',
    required this.webglVendor,
    required this.webglRenderer,
    this.graphicsBackend = 'd3d11',
    required this.cpuCores,
    required this.deviceMemoryGb,
    required this.screenWidth,
    required this.screenHeight,
    required this.dpr,
    this.audioSampleRate = 48000,
    this.maxTouchPoints = 0,
    this.languages = const <String>['en-US', 'en'],
    required this.locale,
    required this.timezone,
    required this.webrtcPolicy,
    required this.canvasSeed,
    this.audioSeed = 0,
    this.rectsSeed = 0,
    this.fonts = const <String>[],
    this.nativeCppEnforcement = true,
  });

  final String anchorId;
  final String osFamily;
  final String osVersion;
  final String platform;
  final String architecture;
  final String bitness;
  final String userAgent;
  final String secChUa;
  final String secChUaPlatform;
  final String secChUaPlatformVersion;
  final String webglVendor;
  final String webglRenderer;
  final String graphicsBackend;
  final int cpuCores;
  final int deviceMemoryGb;
  final int screenWidth;
  final int screenHeight;
  final double dpr;
  final int audioSampleRate;
  final int maxTouchPoints;
  final List<String> languages;
  final String locale;
  final String timezone;
  final String webrtcPolicy;
  final int canvasSeed;
  final int audioSeed;
  final int rectsSeed;
  final List<String> fonts;
  final bool nativeCppEnforcement;

  factory FingerprintConfig.fromJson(Map<String, dynamic> json) {
    final List<String> langs = _asStringList(json['languages']);
    final String fallbackLocale = langs.isNotEmpty ? langs.first : 'en-US';
    return FingerprintConfig(
      anchorId: _asString(json['anchor_id'] ?? json['anchorId'], 'windows-11-rtx3060'),
      osFamily: _asString(json['os_family'] ?? json['osFamily'], 'windows'),
      osVersion: _asString(json['os_version'] ?? json['osVersion'], '15.0.0'),
      platform: _asString(json['platform'], 'Win32'),
      architecture: _asString(json['architecture'], 'x86'),
      bitness: _asString(json['bitness'], '64'),
      userAgent: _asString(json['user_agent'] ?? json['userAgent']),
      secChUa: _asString(
        json['sec_ch_ua'] ?? json['secChUa'],
        '"Chromium";v="159", "Google Chrome";v="159", "Not_A Brand";v="24"',
      ),
      secChUaPlatform: _asString(json['sec_ch_ua_platform'] ?? json['secChUaPlatform'], '"Windows"'),
      secChUaPlatformVersion:
          _asString(json['sec_ch_ua_platform_version'] ?? json['secChUaPlatformVersion'], '"15.0.0"'),
      webglVendor: _asString(json['webgl_vendor'] ?? json['webglVendor'], 'Google Inc. (NVIDIA)'),
      webglRenderer: _asString(json['webgl_renderer'] ?? json['webglRenderer']),
      graphicsBackend: _asString(json['graphics_backend'] ?? json['graphicsBackend'], 'd3d11'),
      cpuCores: _asInt(
        json['cpu_cores'] ?? json['hardware_concurrency'] ?? json['hardwareConcurrency'],
        8,
      ),
      deviceMemoryGb: _asInt(json['device_memory_gb'] ?? json['deviceMemoryGb'], 16),
      screenWidth: _asInt(json['screen_width'] ?? json['screenWidth'], 1920),
      screenHeight: _asInt(json['screen_height'] ?? json['screenHeight'], 1080),
      dpr: _asDouble(json['dpr'] ?? json['device_pixel_ratio'] ?? json['devicePixelRatio'], 1.0),
      audioSampleRate: _asInt(json['audio_sample_rate'] ?? json['audioSampleRate'], 48000),
      maxTouchPoints: _asInt(json['max_touch_points'] ?? json['maxTouchPoints'], 0),
      languages: langs.isNotEmpty ? langs : const <String>['en-US', 'en'],
      locale: _asString(json['locale'], fallbackLocale),
      timezone: _asString(json['timezone'], 'America/New_York'),
      webrtcPolicy: _asString(json['webrtc_policy'] ?? json['webrtcPolicy'], 'disable_non_proxied_udp'),
      canvasSeed: _asInt(json['canvas_seed'] ?? json['canvas_noise_seed'] ?? json['canvasNoiseSeed']),
      audioSeed: _asInt(json['audio_seed'] ?? json['audioSeed']),
      rectsSeed: _asInt(json['rects_seed'] ?? json['rectsSeed']),
      fonts: _asStringList(json['fonts']),
      nativeCppEnforcement: _asBool(json['native_cpp_enforcement'], true),
    );
  }

  Map<String, dynamic> toJson() => <String, dynamic>{
        'anchor_id': anchorId,
        'os_family': osFamily,
        'os_version': osVersion,
        'platform': platform,
        'architecture': architecture,
        'bitness': bitness,
        'user_agent': userAgent,
        'sec_ch_ua': secChUa,
        'sec_ch_ua_platform': secChUaPlatform,
        'sec_ch_ua_platform_version': secChUaPlatformVersion,
        'webgl_vendor': webglVendor,
        'webgl_renderer': webglRenderer,
        'graphics_backend': graphicsBackend,
        'cpu_cores': cpuCores,
        'device_memory_gb': deviceMemoryGb,
        'screen_width': screenWidth,
        'screen_height': screenHeight,
        'dpr': dpr,
        'audio_sample_rate': audioSampleRate,
        'max_touch_points': maxTouchPoints,
        'languages': languages,
        'locale': locale,
        'timezone': timezone,
        'webrtc_policy': webrtcPolicy,
        'canvas_seed': canvasSeed,
        'audio_seed': audioSeed,
        'rects_seed': rectsSeed,
        'fonts': fonts,
        'native_cpp_enforcement': nativeCppEnforcement,
      };

  FingerprintConfig copyWith({
    String? anchorId,
    String? osFamily,
    String? osVersion,
    String? platform,
    String? architecture,
    String? bitness,
    String? userAgent,
    String? secChUa,
    String? secChUaPlatform,
    String? secChUaPlatformVersion,
    String? webglVendor,
    String? webglRenderer,
    String? graphicsBackend,
    int? cpuCores,
    int? deviceMemoryGb,
    int? screenWidth,
    int? screenHeight,
    double? dpr,
    int? audioSampleRate,
    int? maxTouchPoints,
    List<String>? languages,
    String? locale,
    String? timezone,
    String? webrtcPolicy,
    int? canvasSeed,
    int? audioSeed,
    int? rectsSeed,
    List<String>? fonts,
    bool? nativeCppEnforcement,
  }) {
    return FingerprintConfig(
      anchorId: anchorId ?? this.anchorId,
      osFamily: osFamily ?? this.osFamily,
      osVersion: osVersion ?? this.osVersion,
      platform: platform ?? this.platform,
      architecture: architecture ?? this.architecture,
      bitness: bitness ?? this.bitness,
      userAgent: userAgent ?? this.userAgent,
      secChUa: secChUa ?? this.secChUa,
      secChUaPlatform: secChUaPlatform ?? this.secChUaPlatform,
      secChUaPlatformVersion: secChUaPlatformVersion ?? this.secChUaPlatformVersion,
      webglVendor: webglVendor ?? this.webglVendor,
      webglRenderer: webglRenderer ?? this.webglRenderer,
      graphicsBackend: graphicsBackend ?? this.graphicsBackend,
      cpuCores: cpuCores ?? this.cpuCores,
      deviceMemoryGb: deviceMemoryGb ?? this.deviceMemoryGb,
      screenWidth: screenWidth ?? this.screenWidth,
      screenHeight: screenHeight ?? this.screenHeight,
      dpr: dpr ?? this.dpr,
      audioSampleRate: audioSampleRate ?? this.audioSampleRate,
      maxTouchPoints: maxTouchPoints ?? this.maxTouchPoints,
      languages: languages != null ? List<String>.unmodifiable(languages) : this.languages,
      locale: locale ?? this.locale,
      timezone: timezone ?? this.timezone,
      webrtcPolicy: webrtcPolicy ?? this.webrtcPolicy,
      canvasSeed: canvasSeed ?? this.canvasSeed,
      audioSeed: audioSeed ?? this.audioSeed,
      rectsSeed: rectsSeed ?? this.rectsSeed,
      fonts: fonts != null ? List<String>.unmodifiable(fonts) : this.fonts,
      nativeCppEnforcement: nativeCppEnforcement ?? this.nativeCppEnforcement,
    );
  }
}

/// Profile record returned by `GET /api/v1/profiles`, `POST /api/v1/profiles`,
/// and `POST /api/v1/profiles/{id}/clone`.
@immutable
final class PrismProfile {
  const PrismProfile({
    required this.id,
    required this.name,
    required this.groupName,
    required this.status,
    required this.fingerprint,
    required this.createdAt,
    EngineFlavor? engineFlavor,
    EngineFlavor? engine,
    this.anchorId = 'windows-11-rtx3060',
    this.proxyId,
    this.tags = const <String>[],
    this.notes = '',
    this.pid,
    this.debugPort,
    this.lastLaunchedAt,
    this.updatedAt,
    this.deletedAt,
  }) : engine = engineFlavor ?? engine ?? EngineFlavor.chromium;

  final String id;
  final String name;
  final String groupName;
  final ProfileStatus status;
  final EngineFlavor engine;

  EngineFlavor get engineFlavor => engine;
  final String anchorId;
  final FingerprintConfig fingerprint;
  final String? proxyId;
  final List<String> tags;
  final String notes;
  final int? pid;
  final int? debugPort;
  final DateTime createdAt;
  final DateTime? updatedAt;
  final DateTime? lastLaunchedAt;
  final DateTime? deletedAt;

  factory PrismProfile.fromJson(Map<String, dynamic> json) {
    final Map<String, dynamic> fpJson = json['fingerprint'] is Map
        ? Map<String, dynamic>.from(json['fingerprint'] as Map<dynamic, dynamic>)
        : const <String, dynamic>{};
    final FingerprintConfig fp = FingerprintConfig.fromJson(fpJson);
    return PrismProfile(
      id: _asString(json['id']),
      name: _asString(json['name']),
      groupName: _asString(json['group_name'] ?? json['groupName'] ?? json['group'], 'Default'),
      status: ProfileStatus.fromJson(json['status']),
      engineFlavor: EngineFlavor.fromJson(
        json['engine_flavor'] ?? json['engineFlavor'] ?? json['engine'],
      ),
      anchorId: _asString(json['anchor_id'] ?? json['anchorId'], fp.anchorId),
      fingerprint: fp,
      proxyId: _asNullableString(json['proxy_id'] ?? json['proxyId']),
      tags: _asStringList(json['tags']),
      notes: _asString(json['notes']),
      pid: _asNullableInt(json['pid']),
      debugPort: _asNullableInt(json['debug_port'] ?? json['debugPort'] ?? json['cdp_port']),
      createdAt: _asDateTime(json['created_at'] ?? json['createdAt']),
      updatedAt: _asNullableDateTime(json['updated_at'] ?? json['updatedAt']),
      lastLaunchedAt: _asNullableDateTime(json['last_launched_at'] ?? json['lastLaunchedAt']),
      deletedAt: _asNullableDateTime(json['deleted_at'] ?? json['deletedAt']),
    );
  }

  Map<String, dynamic> toJson() => <String, dynamic>{
        'id': id,
        'name': name,
        'group_name': groupName,
        'tags': tags,
        'notes': notes,
        'engine_flavor': engine.toJson(),
        'engine': engine.toJson(),
        'anchor_id': anchorId,
        'fingerprint': fingerprint.toJson(),
        'proxy_id': proxyId,
        'status': status.toJson(),
        'pid': pid,
        'debug_port': debugPort,
        'last_launched_at': lastLaunchedAt?.toUtc().toIso8601String(),
        'created_at': createdAt.toUtc().toIso8601String(),
        'updated_at': updatedAt?.toUtc().toIso8601String(),
        'deleted_at': deletedAt?.toUtc().toIso8601String(),
      };

  PrismProfile copyWith({
    String? id,
    String? name,
    String? groupName,
    ProfileStatus? status,
    EngineFlavor? engineFlavor,
    EngineFlavor? engine,
    String? anchorId,
    FingerprintConfig? fingerprint,
    Object? proxyId = _unset,
    List<String>? tags,
    String? notes,
    Object? pid = _unset,
    Object? debugPort = _unset,
    DateTime? createdAt,
    Object? updatedAt = _unset,
    Object? lastLaunchedAt = _unset,
    Object? deletedAt = _unset,
  }) {
    return PrismProfile(
      id: id ?? this.id,
      name: name ?? this.name,
      groupName: groupName ?? this.groupName,
      status: status ?? this.status,
      engineFlavor: engineFlavor ?? engine ?? this.engine,
      anchorId: anchorId ?? this.anchorId,
      fingerprint: fingerprint ?? this.fingerprint,
      proxyId: identical(proxyId, _unset) ? this.proxyId : proxyId as String?,
      tags: tags != null ? List<String>.unmodifiable(tags) : this.tags,
      notes: notes ?? this.notes,
      pid: identical(pid, _unset) ? this.pid : pid as int?,
      debugPort: identical(debugPort, _unset) ? this.debugPort : debugPort as int?,
      createdAt: createdAt ?? this.createdAt,
      updatedAt: identical(updatedAt, _unset) ? this.updatedAt : updatedAt as DateTime?,
      lastLaunchedAt: identical(lastLaunchedAt, _unset)
          ? this.lastLaunchedAt
          : lastLaunchedAt as DateTime?,
      deletedAt: identical(deletedAt, _unset) ? this.deletedAt : deletedAt as DateTime?,
    );
  }
}

/// Proxy record returned by `GET /api/v1/proxies` and `POST /api/v1/proxies/bulk-import`.
@immutable
final class ProxyNode {
  const ProxyNode({
    required this.id,
    required this.scheme,
    required this.host,
    required this.port,
    this.username,
    this.status = ProxyHealthStatus.unchecked,
    this.p50Ms,
    this.p95Ms,
    this.exitCountry,
    this.exitIp,
    this.createdAt,
  });

  final String id;
  final ProxyProtocol scheme;
  final String host;
  final int port;
  final String? username;
  final ProxyHealthStatus status;
  final double? p50Ms;
  final double? p95Ms;
  final String? exitCountry;
  final String? exitIp;
  final DateTime? createdAt;

  String get endpointUri =>
      scheme == ProxyProtocol.direct ? 'direct://' : '${scheme.name}://$host:$port';

  factory ProxyNode.fromJson(Map<String, dynamic> json) {
    return ProxyNode(
      id: _asString(json['id']),
      scheme: ProxyProtocol.fromJson(json['scheme'] ?? json['protocol']),
      host: _asString(json['host']),
      port: _asInt(json['port'], 1080),
      username: _asNullableString(json['username']),
      status: ProxyHealthStatus.fromJson(json['status']),
      p50Ms: _asNullableDouble(json['p50_ms'] ?? json['latency_ms'] ?? json['latencyMs']),
      p95Ms: _asNullableDouble(json['p95_ms']),
      exitCountry: _asNullableString(
        json['exit_country'] ?? json['country_code'] ?? json['countryCode'],
      )?.toUpperCase(),
      exitIp: _asNullableString(json['exit_ip'] ?? json['exitIp']),
      createdAt: _asNullableDateTime(json['created_at'] ?? json['createdAt']),
    );
  }

  Map<String, dynamic> toJson() => <String, dynamic>{
        'id': id,
        'scheme': scheme.toJson(),
        'host': host,
        'port': port,
        'username': username,
        'status': status.toJson(),
        'p50_ms': p50Ms,
        'p95_ms': p95Ms,
        'exit_country': exitCountry,
        'exit_ip': exitIp,
        'created_at': createdAt?.toUtc().toIso8601String(),
      };
}

/// Contradiction item returned by `POST /api/v1/profiles/{id}/audit`.
@immutable
final class FingerprintContradiction {
  const FingerprintContradiction({
    required this.code,
    required this.severity,
    required this.message,
  });

  final String code;
  final String severity;
  final String message;

  bool get isCritical => severity.toUpperCase() == 'CRITICAL';

  factory FingerprintContradiction.fromJson(Map<String, dynamic> json) {
    return FingerprintContradiction(
      code: _asString(json['code']),
      severity: _asString(json['severity'], 'WARNING'),
      message: _asString(json['message']),
    );
  }

  Map<String, dynamic> toJson() => <String, dynamic>{
        'code': code,
        'severity': severity,
        'message': message,
      };
}

/// Response model for `POST /api/v1/profiles/{id}/audit`.
@immutable
final class ProfileAuditReport {
  const ProfileAuditReport({
    required this.profileId,
    required this.verdict,
    this.contradictions = const <FingerprintContradiction>[],
    this.nativeCppConfig = const <String, dynamic>{},
  });

  final String profileId;
  final String verdict;
  final List<FingerprintContradiction> contradictions;
  final Map<String, dynamic> nativeCppConfig;

  bool get passed => verdict.toUpperCase() == 'PASS' && contradictions.isEmpty;

  factory ProfileAuditReport.fromJson(Map<String, dynamic> json) {
    final List<FingerprintContradiction> items = <FingerprintContradiction>[];
    if (json['contradictions'] is Iterable) {
      for (final dynamic entry in json['contradictions'] as Iterable<dynamic>) {
        if (entry is Map) {
          items.add(FingerprintContradiction.fromJson(_asDynamicMap(entry)));
        }
      }
    }
    return ProfileAuditReport(
      profileId: _asString(json['profile_id'] ?? json['profileId']),
      verdict: _asString(json['verdict'], items.isEmpty ? 'PASS' : 'WARN'),
      contradictions: List<FingerprintContradiction>.unmodifiable(items),
      nativeCppConfig: _asDynamicMap(json['native_cpp_config']),
    );
  }

  Map<String, dynamic> toJson() => <String, dynamic>{
        'profile_id': profileId,
        'verdict': verdict,
        'contradictions': contradictions.map((FingerprintContradiction c) => c.toJson()).toList(),
        'native_cpp_config': nativeCppConfig,
      };
}

/// Audit log row returned by `GET /api/v1/audit-logs`.
@immutable
final class AuditLogEntry {
  const AuditLogEntry({
    required this.id,
    required this.timestamp,
    required this.level,
    required this.event,
    this.target = '',
    this.details = const <String, dynamic>{},
  });

  final int id;
  final DateTime timestamp;
  final String level;
  final String event;
  final String target;
  final Map<String, dynamic> details;

  factory AuditLogEntry.fromJson(Map<String, dynamic> json) {
    return AuditLogEntry(
      id: _asInt(json['id']),
      timestamp: _asDateTime(json['timestamp']),
      level: _asString(json['level'], 'info'),
      event: _asString(json['event']),
      target: _asString(json['target']),
      details: _asDynamicMap(json['details']),
    );
  }

  Map<String, dynamic> toJson() => <String, dynamic>{
        'id': id,
        'timestamp': timestamp.toUtc().toIso8601String(),
        'level': level,
        'event': event,
        'target': target,
        'details': details,
      };
}

/// Encrypted envelope returned by `POST /api/v1/sync/encrypt` and
/// `POST /api/v1/profiles/export-encrypted`.
@immutable
final class EncryptedSyncEnvelope {
  const EncryptedSyncEnvelope({
    required this.format,
    required this.kdf,
    required this.iterations,
    required this.saltB64,
    required this.nonceB64,
    required this.ciphertextB64,
    required this.macB64,
    this.aad,
    this.prismVersion = kPrismSchemaVersion,
  });

  final String format;
  final String kdf;
  final int iterations;
  final String saltB64;
  final String nonceB64;
  final String ciphertextB64;
  final String macB64;
  final String? aad;
  final String prismVersion;

  factory EncryptedSyncEnvelope.fromJson(Map<String, dynamic> json) {
    return EncryptedSyncEnvelope(
      format: _asString(json['format'] ?? json['version'], 'prism-sync-v1'),
      kdf: _asString(json['kdf'], 'pbkdf2-hmac-sha256'),
      iterations: _asInt(json['iterations'], 200000),
      saltB64: _asString(json['salt'] ?? json['salt_b64']),
      nonceB64: _asString(json['nonce'] ?? json['nonce_b64']),
      ciphertextB64: _asString(json['ciphertext'] ?? json['ciphertext_b64']),
      macB64: _asString(json['mac'] ?? json['mac_b64']),
      aad: _asNullableString(json['aad']),
      prismVersion: _asString(json['prism_version'] ?? json['prismVersion'], kPrismSchemaVersion),
    );
  }

  Map<String, dynamic> toJson() => <String, dynamic>{
        'format': format,
        'kdf': kdf,
        'iterations': iterations,
        'salt': saltB64,
        'nonce': nonceB64,
        'ciphertext': ciphertextB64,
        'mac': macB64,
        if (aad != null) 'aad': aad,
        'prism_version': prismVersion,
      };
}

/// Response model for `POST /api/v1/vault/totp`.
@immutable
final class TotpToken {
  const TotpToken({
    required this.code,
    required this.remainingSeconds,
    required this.period,
    this.label,
    this.issuer,
  });

  final String code;
  final int remainingSeconds;
  final int period;
  final String? label;
  final String? issuer;

  factory TotpToken.fromJson(Map<String, dynamic> json) {
    return TotpToken(
      code: _asString(json['code']),
      remainingSeconds: _asInt(json['remaining_seconds'] ?? json['remainingSeconds']),
      period: _asInt(json['period'], 30),
      label: _asNullableString(json['label']),
      issuer: _asNullableString(json['issuer']),
    );
  }

  Map<String, dynamic> toJson() => <String, dynamic>{
        'code': code,
        'remaining_seconds': remainingSeconds,
        'period': period,
        if (label != null) 'label': label,
        if (issuer != null) 'issuer': issuer,
      };
}

/// Cookie item returned by `POST /api/v1/vault/parse-cookies`.
@immutable
final class ParsedCookie {
  const ParsedCookie({
    required this.domain,
    required this.name,
    required this.value,
    this.path = '/',
    this.secure = false,
    this.httpOnly = false,
    this.sameSite = 'Lax',
    this.expires,
  });

  final String domain;
  final String name;
  final String value;
  final String path;
  final bool secure;
  final bool httpOnly;
  final String sameSite;
  final double? expires;

  factory ParsedCookie.fromJson(Map<String, dynamic> json) {
    return ParsedCookie(
      domain: _asString(json['domain']),
      name: _asString(json['name']),
      value: _asString(json['value']),
      path: _asString(json['path'], '/'),
      secure: _asBool(json['secure']),
      httpOnly: _asBool(json['httpOnly'] ?? json['http_only']),
      sameSite: _asString(json['sameSite'] ?? json['same_site'], 'Lax'),
      expires: _asNullableDouble(json['expires']),
    );
  }

  Map<String, dynamic> toJson() => <String, dynamic>{
        'domain': domain,
        'name': name,
        'value': value,
        'path': path,
        'secure': secure,
        'httpOnly': httpOnly,
        'sameSite': sameSite,
        'expires': expires,
      };
}
