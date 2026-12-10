// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.3 — Profile Fleet Screen wired to C++20 `prismd` Control Plane.

import 'dart:async';

import 'package:flutter/material.dart';

import '../core/api/prism_api_client.dart';
import '../core/state/prism_store.dart';
import '../widgets/fingerprint_editor_drawer.dart';

enum FleetProfileStatus { running, stopped, starting, error }

enum FleetProxyProtocol { socks5, http, vlessReality, wireGuard, direct }

enum _ControlPlaneConnectionState { connecting, connected, offline }

@immutable
class HardwareAnchorSummary {
  const HardwareAnchorSummary({
    required this.anchorId,
    required this.label,
    required this.osFamily,
  });

  final String anchorId;
  final String label;
  final String osFamily;

  static const List<HardwareAnchorSummary> builtInAnchors = <HardwareAnchorSummary>[
    HardwareAnchorSummary(
      anchorId: 'windows-11-rtx3060',
      label: 'Windows 11 · NVIDIA RTX 3060 (x86_64)',
      osFamily: 'windows',
    ),
    HardwareAnchorSummary(
      anchorId: 'macos-15-m3pro',
      label: 'macOS 15 Sequoia · Apple M3 Pro (arm64)',
      osFamily: 'macos',
    ),
    HardwareAnchorSummary(
      anchorId: 'linux-ubuntu24-rx7900',
      label: 'Ubuntu 24.04 · AMD Radeon RX 7900 (x86_64)',
      osFamily: 'linux',
    ),
    HardwareAnchorSummary(
      anchorId: 'android-15-pixel9',
      label: 'Android 15 · Qualcomm Adreno 750 (arm64)',
      osFamily: 'android',
    ),
  ];
}

@immutable
class FleetProxyInfo {
  const FleetProxyInfo({
    required this.protocol,
    required this.host,
    required this.port,
    required this.countryCode,
    this.authenticated = false,
    this.latencyMs,
  });

  final FleetProxyProtocol protocol;
  final String host;
  final int port;
  final String countryCode;
  final bool authenticated;
  final int? latencyMs;

  FleetProxyInfo copyWith({int? latencyMs, bool? authenticated}) => FleetProxyInfo(
        protocol: protocol,
        host: host,
        port: port,
        countryCode: countryCode,
        authenticated: authenticated ?? this.authenticated,
        latencyMs: latencyMs ?? this.latencyMs,
      );

  String get protocolLabel => switch (protocol) {
        FleetProxyProtocol.socks5 => 'SOCKS5',
        FleetProxyProtocol.http => 'HTTP',
        FleetProxyProtocol.vlessReality => 'VLESS+REALITY',
        FleetProxyProtocol.wireGuard => 'WG',
        FleetProxyProtocol.direct => 'DIRECT',
      };

  String get summaryLabel {
    if (protocol == FleetProxyProtocol.direct || port <= 0) {
      return 'DIRECT';
    }
    final String authTag = authenticated ? ' · auth' : '';
    return '$protocolLabel ($host:$port$authTag)';
  }

  static FleetProxyProtocol parseScheme(String scheme) {
    switch (scheme.toLowerCase()) {
      case 'socks5':
      case 'socks5h':
        return FleetProxyProtocol.socks5;
      case 'http':
      case 'https':
        return FleetProxyProtocol.http;
      default:
        return FleetProxyProtocol.direct;
    }
  }
}

@immutable
class FleetProfile {
  const FleetProfile({
    required this.id,
    required this.name,
    required this.group,
    required this.tags,
    required this.status,
    required this.proxy,
    required this.ephemeralRamfs,
    required this.fingerprint,
    this.anchorId = 'windows-11-rtx3060',
    this.engineFlavor = 'chromium',
    this.pid,
    this.proxyPort,
    this.boundCaptureId,
    this.ramUsageMb,
  });

  final String id;
  final String name;
  final String group;
  final List<String> tags;
  final FleetProfileStatus status;
  final FleetProxyInfo proxy;
  final bool ephemeralRamfs;
  final FingerprintSurfaceConfig fingerprint;
  final String anchorId;
  final String engineFlavor;
  final int? pid;
  final int? proxyPort;
  final String? boundCaptureId;
  final int? ramUsageMb;

  static FleetProfileStatus _parseStatus(String raw) {
    switch (raw.toLowerCase()) {
      case 'running':
        return FleetProfileStatus.running;
      case 'starting':
        return FleetProfileStatus.starting;
      case 'error':
        return FleetProfileStatus.error;
      default:
        return FleetProfileStatus.stopped;
    }
  }

  static FingerprintOsFamily _parseOsFamily(String anchorId, Map<String, dynamic> fp) {
    final String raw =
        '${fp['os_family'] ?? ''} ${fp['platform'] ?? ''} $anchorId'.toLowerCase();
    if (raw.contains('mac') || raw.contains('darwin')) {
      return FingerprintOsFamily.macOsSequoia;
    }
    if (raw.contains('android')) {
      return FingerprintOsFamily.android15;
    }
    if (raw.contains('linux') || raw.contains('ubuntu')) {
      return FingerprintOsFamily.linuxUbuntu;
    }
    return FingerprintOsFamily.windows11;
  }

  static GpuPreset _defaultGpuForOs(FingerprintOsFamily os) => switch (os) {
        FingerprintOsFamily.windows11 => GpuPreset.nvidiaRtx4090,
        FingerprintOsFamily.macOsSequoia => GpuPreset.appleM3Pro,
        FingerprintOsFamily.linuxUbuntu => GpuPreset.amdRadeon7900,
        FingerprintOsFamily.android15 => GpuPreset.adreno750,
      };

  factory FleetProfile.fromApiJson(
    Map<String, dynamic> json, {
    RunningProcessInfo? processInfo,
    ProxyRelayInfo? relayInfo,
    String? boundCaptureId,
  }) {
    final String id = (json['id'] ?? '').toString();
    final String name = (json['name'] ?? id).toString();
    final String group = (json['group_name'] ?? 'Default').toString();
    final List<String> tags = (json['tags'] is List)
        ? (json['tags'] as List<dynamic>).map((dynamic e) => e.toString()).toList()
        : <String>[];
    final String anchorId = (json['anchor_id'] ?? 'windows-11-rtx3060').toString();
    final String engineFlavor =
        (json['engine_flavor'] ?? json['engine'] ?? 'chromium').toString();
    final Map<String, dynamic> fpMap = json['fingerprint'] is Map<String, dynamic>
        ? json['fingerprint'] as Map<String, dynamic>
        : <String, dynamic>{};

    final FingerprintOsFamily osFamily = _parseOsFamily(anchorId, fpMap);
    final GpuPreset gpuPreset = _defaultGpuForOs(osFamily);
    final FingerprintSurfaceConfig baseFp = FingerprintSurfaceConfig.preset(
      osFamily: osFamily,
      gpuPreset: gpuPreset,
      seed: id.hashCode & 0x7FFFFFFF,
    );

    final FingerprintSurfaceConfig fingerprint = baseFp.copyWith(
      webglVendor: fpMap['webgl_vendor']?.toString(),
      webglRenderer: fpMap['webgl_renderer']?.toString(),
      screenWidth: fpMap['screen_width'] is int ? fpMap['screen_width'] as int : null,
      screenHeight: fpMap['screen_height'] is int ? fpMap['screen_height'] as int : null,
      devicePixelRatio: fpMap['dpr'] is num ? (fpMap['dpr'] as num).toDouble() : null,
      timezone: fpMap['timezone']?.toString(),
      locale: (fpMap['languages'] is List && (fpMap['languages'] as List<dynamic>).isNotEmpty)
          ? (fpMap['languages'] as List<dynamic>).first.toString()
          : null,
    );

    final FleetProxyInfo proxy = relayInfo != null
        ? FleetProxyInfo(
            protocol: FleetProxyInfo.parseScheme(relayInfo.upstreamScheme),
            host: relayInfo.localHost,
            port: relayInfo.localPort,
            countryCode: 'LOOPBACK',
            authenticated: relayInfo.authenticated,
          )
        : const FleetProxyInfo(
            protocol: FleetProxyProtocol.direct,
            host: 'direct',
            port: 0,
            countryCode: 'LOCAL',
          );

    final bool isRunning = processInfo != null && processInfo.pid > 0;
    final int? pid = isRunning
        ? processInfo.pid
        : (json['pid'] is num ? (json['pid'] as num).toInt() : null);
    final int? proxyPort = relayInfo?.localPort ??
        (processInfo != null && processInfo.proxyPort > 0 ? processInfo.proxyPort : null);

    return FleetProfile(
      id: id,
      name: name,
      group: group,
      tags: tags,
      status: isRunning
          ? FleetProfileStatus.running
          : _parseStatus((json['status'] ?? 'stopped').toString()),
      proxy: proxy,
      ephemeralRamfs: tags.any((String t) => t.toLowerCase() == 'ramfs'),
      fingerprint: fingerprint,
      anchorId: anchorId,
      engineFlavor: engineFlavor,
      pid: pid,
      proxyPort: proxyPort,
      boundCaptureId: boundCaptureId,
    );
  }

  FleetProfile copyWith({
    String? name,
    String? group,
    List<String>? tags,
    FleetProfileStatus? status,
    FleetProxyInfo? proxy,
    bool? ephemeralRamfs,
    FingerprintSurfaceConfig? fingerprint,
    String? anchorId,
    String? engineFlavor,
    int? pid,
    bool clearPid = false,
    int? proxyPort,
    bool clearProxyPort = false,
    String? boundCaptureId,
    bool clearBoundCapture = false,
    int? ramUsageMb,
    bool clearRam = false,
  }) {
    return FleetProfile(
      id: id,
      name: name ?? this.name,
      group: group ?? this.group,
      tags: tags ?? this.tags,
      status: status ?? this.status,
      proxy: proxy ?? this.proxy,
      ephemeralRamfs: ephemeralRamfs ?? this.ephemeralRamfs,
      fingerprint: fingerprint ?? this.fingerprint,
      anchorId: anchorId ?? this.anchorId,
      engineFlavor: engineFlavor ?? this.engineFlavor,
      pid: clearPid ? null : (pid ?? this.pid),
      proxyPort: clearProxyPort ? null : (proxyPort ?? this.proxyPort),
      boundCaptureId: clearBoundCapture ? null : (boundCaptureId ?? this.boundCaptureId),
      ramUsageMb: clearRam ? null : (ramUsageMb ?? this.ramUsageMb),
    );
  }
}

/// Parses `os:`, `tag:`, `status:`, `group:`, and free-text query tokens.
class ProfileFilterQuery {
  ProfileFilterQuery({
    required this.osFilters,
    required this.tagFilters,
    required this.statusFilters,
    required this.groupFilters,
    required this.freeTextTerms,
  });

  final List<String> osFilters;
  final List<String> tagFilters;
  final List<String> statusFilters;
  final List<String> groupFilters;
  final List<String> freeTextTerms;

  factory ProfileFilterQuery.parse(String raw) {
    final List<String> os = <String>[];
    final List<String> tag = <String>[];
    final List<String> status = <String>[];
    final List<String> group = <String>[];
    final List<String> text = <String>[];

    for (final String token in raw.trim().split(RegExp(r'\s+'))) {
      if (token.isEmpty) continue;
      final String lower = token.toLowerCase();
      if (lower.startsWith('os:')) {
        os.add(lower.substring(3));
      } else if (lower.startsWith('tag:')) {
        tag.add(lower.substring(4));
      } else if (lower.startsWith('status:')) {
        status.add(lower.substring(7));
      } else if (lower.startsWith('group:')) {
        group.add(lower.substring(6));
      } else {
        text.add(lower);
      }
    }
    return ProfileFilterQuery(
      osFilters: os,
      tagFilters: tag,
      statusFilters: status,
      groupFilters: group,
      freeTextTerms: text,
    );
  }

  bool matches(FleetProfile p) {
    if (osFilters.isNotEmpty &&
        !osFilters.any((String f) => p.fingerprint.osFamily.filterKey.contains(f))) {
      return false;
    }
    if (tagFilters.isNotEmpty &&
        !tagFilters.every((String f) => p.tags.any((String t) => t.toLowerCase().contains(f)))) {
      return false;
    }
    if (statusFilters.isNotEmpty) {
      final bool ok = statusFilters.any((String f) =>
          (f == 'ramfs' || f == 'ephemeral') ? p.ephemeralRamfs : p.status.name.contains(f));
      if (!ok) return false;
    }
    if (groupFilters.isNotEmpty &&
        !groupFilters.any((String f) => p.group.toLowerCase().contains(f))) {
      return false;
    }
    if (freeTextTerms.isNotEmpty) {
      final String hay =
          '${p.id} ${p.name} ${p.group} ${p.anchorId} ${p.engineFlavor} ${p.proxy.host} ${p.boundCaptureId ?? ''} ${p.tags.join(" ")}'
              .toLowerCase();
      for (final String term in freeTextTerms) {
        if (!hay.contains(term)) return false;
      }
    }
    return true;
  }
}

class ProfilesScreen extends StatefulWidget {
  const ProfilesScreen({
    super.key,
    this.initialProfiles,
    this.apiClient,
    this.store,
  });

  final List<FleetProfile>? initialProfiles;
  final PrismApiClient? apiClient;
  final PrismStore? store;

  @override
  State<ProfilesScreen> createState() => _ProfilesScreenState();
}

class _ProfilesScreenState extends State<ProfilesScreen> {
  static const double _desktopBreakpoint = 980.0;

  late final PrismApiClient _apiClient =
      widget.apiClient ?? widget.store?.apiClient ?? PrismApiClient();
  late List<FleetProfile> _profiles;
  Map<String, RunningProcessInfo> _runningProcesses = <String, RunningProcessInfo>{};
  Map<String, ProxyRelayInfo> _activeRelays = <String, ProxyRelayInfo>{};
  List<DeviceCaptureInfo> _captures = <DeviceCaptureInfo>[];
  final Map<String, String> _boundCaptureIds = <String, String>{};
  final Set<String> _selectedIds = <String>{};
  final Set<String> _busyProfileIds = <String>{};
  final TextEditingController _searchController = TextEditingController();

  _ControlPlaneConnectionState _connectionState = _ControlPlaneConnectionState.connecting;
  DaemonHealth? _health;
  String? _connectionError;
  bool _isRefreshing = false;
  bool _ramfsOnly = false;

  @override
  void initState() {
    super.initState();
    _profiles = List<FleetProfile>.from(widget.initialProfiles ?? const <FleetProfile>[]);
    _searchController.addListener(() => setState(() {}));
    unawaited(_syncFromControlPlane());
  }

  @override
  void dispose() {
    _searchController.dispose();
    super.dispose();
  }

  Future<void> _syncFromControlPlane({bool showLoadingBanner = false}) async {
    if (_isRefreshing) return;
    setState(() {
      _isRefreshing = true;
      if (showLoadingBanner || _connectionState != _ControlPlaneConnectionState.connected) {
        _connectionState = _ControlPlaneConnectionState.connecting;
      }
    });

    try {
      final List<Map<String, dynamic>> results =
          await Future.wait<Map<String, dynamic>>(<Future<Map<String, dynamic>>>[
        _apiClient.getHealth(),
        _apiClient.listProfiles(),
        _apiClient.listProcesses(),
        _apiClient.listProxies(),
        _apiClient.listDeviceCaptures(),
      ]);

      final DaemonHealth health = DaemonHealth.fromJson(results[0]);
      final Map<String, dynamic> profilesResp = results[1];
      final Map<String, dynamic> processesResp = results[2];
      final Map<String, dynamic> proxiesResp = results[3];
      final Map<String, dynamic> capturesResp = results[4];

      final Map<String, RunningProcessInfo> procMap = <String, RunningProcessInfo>{};
      final List<dynamic> rawProcs =
          processesResp['processes'] is List ? processesResp['processes'] as List<dynamic> : <dynamic>[];
      for (final Map<String, dynamic> item in rawProcs.whereType<Map<String, dynamic>>()) {
        final RunningProcessInfo info = RunningProcessInfo.fromJson(item);
        if (info.profileId.isNotEmpty) {
          procMap[info.profileId] = info;
        }
      }

      final Map<String, ProxyRelayInfo> relayMap = <String, ProxyRelayInfo>{};
      final List<dynamic> rawRelays =
          proxiesResp['relays'] is List ? proxiesResp['relays'] as List<dynamic> : <dynamic>[];
      for (final Map<String, dynamic> item in rawRelays.whereType<Map<String, dynamic>>()) {
        final ProxyRelayInfo info = ProxyRelayInfo.fromJson(item);
        if (info.profileId.isNotEmpty) {
          relayMap[info.profileId] = info;
        }
      }

      final List<dynamic> rawCaptures =
          capturesResp['captures'] is List ? capturesResp['captures'] as List<dynamic> : <dynamic>[];
      final List<DeviceCaptureInfo> fetchedCaptures = rawCaptures
          .whereType<Map<String, dynamic>>()
          .map(DeviceCaptureInfo.fromJson)
          .toList(growable: false);

      final List<dynamic> rawProfiles =
          profilesResp['profiles'] is List ? profilesResp['profiles'] as List<dynamic> : <dynamic>[];
      final List<FleetProfile> fetchedProfiles = rawProfiles
          .whereType<Map<String, dynamic>>()
          .map((Map<String, dynamic> item) {
        final String id = (item['id'] ?? '').toString();
        return FleetProfile.fromApiJson(
          item,
          processInfo: procMap[id],
          relayInfo: relayMap[id],
          boundCaptureId: _boundCaptureIds[id],
        );
      }).toList();

      if (!mounted) return;
      setState(() {
        _health = health;
        _runningProcesses = procMap;
        _activeRelays = relayMap;
        _captures = fetchedCaptures;
        _profiles = fetchedProfiles;
        _selectedIds.removeWhere((String id) => !_profiles.any((FleetProfile p) => p.id == id));
        _connectionError = null;
        _connectionState = _ControlPlaneConnectionState.connected;
        _isRefreshing = false;
      });
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _connectionState = _ControlPlaneConnectionState.offline;
        _connectionError = e.toString();
        _isRefreshing = false;
      });
    }
  }

  List<FleetProfile> get _visibleProfiles {
    final ProfileFilterQuery q = ProfileFilterQuery.parse(_searchController.text);
    return _profiles.where((FleetProfile p) {
      if (_ramfsOnly && !p.ephemeralRamfs) return false;
      return q.matches(p);
    }).toList(growable: false);
  }

  void _showSnack(String message, {bool isError = false}) {
    if (!mounted) return;
    final ColorScheme cs = Theme.of(context).colorScheme;
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(
        content: Text(message),
        backgroundColor: isError ? cs.error : null,
      ),
    );
  }

  Future<void> _showEngineNotInstalledDialog(FleetProfile profile, PrismApiException err) async {
    if (!mounted) return;
    await showDialog<void>(
      context: context,
      builder: (BuildContext ctx) {
        return AlertDialog(
          icon: Icon(
            Icons.warning_amber_rounded,
            color: Theme.of(ctx).colorScheme.error,
            size: 32,
          ),
          title: const Text('Patched Browser Engine Not Installed'),
          content: Column(
            mainAxisSize: MainAxisSize.min,
            crossAxisAlignment: CrossAxisAlignment.start,
            children: <Widget>[
              Text(
                'Could not launch "${profile.name}" (${profile.engineFlavor}) because no SHA-256 '
                'verified custom Prism engine binary is registered with prismd.',
              ),
              const SizedBox(height: 12),
              Text(
                'HTTP ${err.statusCode} • ${err.errorCode ?? 'EngineNotInstalledError'}',
                style: Theme.of(ctx)
                    .textTheme
                    .labelMedium
                    ?.copyWith(fontWeight: FontWeight.w700),
              ),
              const SizedBox(height: 6),
              SelectableText(
                err.message,
                style: const TextStyle(fontFamily: 'monospace', fontSize: 12),
              ),
              const SizedBox(height: 10),
              const Text(
                'Open the Native Engine tab to register a custom Chromium or Gecko binary '
                'via POST /api/v1/engines/register.',
              ),
            ],
          ),
          actions: <Widget>[
            FilledButton(
              onPressed: () => Navigator.of(ctx).pop(),
              child: const Text('Close'),
            ),
          ],
        );
      },
    );
  }

  Future<void> _launchProfile(FleetProfile p) async {
    if (_busyProfileIds.contains(p.id)) return;
    setState(() => _busyProfileIds.add(p.id));
    try {
      final String? captureId = _boundCaptureIds[p.id];
      final Map<String, dynamic> resp = await _apiClient.launchProfile(
        p.id,
        captureId: captureId,
      );
      if (!mounted) return;
      final dynamic pid = resp['pid'];
      final dynamic proxyPort = resp['proxy_port'];
      final String proxyNote =
          (proxyPort is num && proxyPort.toInt() > 0) ? ' · loopback :$proxyPort' : '';
      final String capNote =
          (captureId != null && captureId.isNotEmpty) ? ' · capture $captureId' : '';
      _showSnack('Launched "${p.name}" (PID ${pid ?? '-'}$proxyNote$capNote).');
      await _syncFromControlPlane();
    } on PrismApiException catch (e) {
      if (!mounted) return;
      if (e.isEngineNotInstalled) {
        await _showEngineNotInstalledDialog(p, e);
      } else {
        _showSnack('Launch failed (HTTP ${e.statusCode}): ${e.message}', isError: true);
      }
    } catch (e) {
      _showSnack('Launch failed: prismd unreachable ($e)', isError: true);
    } finally {
      if (mounted) {
        setState(() => _busyProfileIds.remove(p.id));
      }
    }
  }

  Future<void> _stopProfile(FleetProfile p) async {
    if (_busyProfileIds.contains(p.id)) return;
    setState(() => _busyProfileIds.add(p.id));
    try {
      await _apiClient.stopProfile(p.id);
      if (!mounted) return;
      _showSnack('Stopped "${p.name}".');
      await _syncFromControlPlane();
    } on PrismApiException catch (e) {
      _showSnack('Stop failed (HTTP ${e.statusCode}): ${e.message}', isError: true);
    } catch (e) {
      _showSnack('Stop failed: prismd unreachable ($e)', isError: true);
    } finally {
      if (mounted) {
        setState(() => _busyProfileIds.remove(p.id));
      }
    }
  }

  Future<void> _deleteProfile(FleetProfile p) async {
    if (_busyProfileIds.contains(p.id)) return;
    setState(() => _busyProfileIds.add(p.id));
    try {
      await _apiClient.deleteProfile(p.id);
      if (!mounted) return;
      _selectedIds.remove(p.id);
      _boundCaptureIds.remove(p.id);
      _showSnack('Deleted "${p.name}".');
      await _syncFromControlPlane();
    } on PrismApiException catch (e) {
      _showSnack('Delete failed (HTTP ${e.statusCode}): ${e.message}', isError: true);
    } catch (e) {
      _showSnack('Delete failed: prismd unreachable ($e)', isError: true);
    } finally {
      if (mounted) {
        setState(() => _busyProfileIds.remove(p.id));
      }
    }
  }

  Future<void> _deleteSelected() async {
    final List<FleetProfile> targets =
        _profiles.where((FleetProfile x) => _selectedIds.contains(x.id)).toList();
    for (final FleetProfile p in targets) {
      await _deleteProfile(p);
    }
  }

  Future<void> _editFingerprint(FleetProfile p) async {
    final FingerprintSurfaceConfig? updated = await showFingerprintEditorDrawer(
      context: context,
      profileName: p.name,
      initialConfig: p.fingerprint,
    );
    if (updated == null || !mounted) return;
    setState(() {
      _profiles = _profiles
          .map((FleetProfile x) => x.id == p.id ? x.copyWith(fingerprint: updated) : x)
          .toList();
    });
  }

  Future<void> _showProxyRelayDialog(FleetProfile p) async {
    final ProxyRelayInfo? existing = _activeRelays[p.id];
    String scheme = existing?.upstreamScheme == 'socks5' ? 'socks5' : 'http';
    final TextEditingController hostCtrl = TextEditingController(text: '127.0.0.1');
    final TextEditingController portCtrl = TextEditingController(text: '8080');
    final TextEditingController userCtrl = TextEditingController();
    final TextEditingController passCtrl = TextEditingController();

    final String? action = await showDialog<String>(
      context: context,
      builder: (BuildContext ctx) {
        return StatefulBuilder(
          builder: (BuildContext ctx, void Function(void Function()) setDialogState) {
            return AlertDialog(
              title: Text('Loopback Proxy Relay · ${p.name}'),
              content: SizedBox(
                width: 460,
                child: SingleChildScrollView(
                  child: Column(
                    mainAxisSize: MainAxisSize.min,
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: <Widget>[
                      if (existing != null) ...<Widget>[
                        Card(
                          color: const Color(0xFF16A34A).withOpacity(0.12),
                          margin: EdgeInsets.zero,
                          child: ListTile(
                            dense: true,
                            leading: const Icon(Icons.router_outlined, color: Color(0xFF15803D)),
                            title: Text('Active Relay: ${existing.endpointLabel}'),
                            subtitle: Text(
                              existing.authenticated
                                  ? 'Upstream credentials injected by prismd (never exposed to renderer)'
                                  : 'Unauthenticated upstream tunnel',
                            ),
                          ),
                        ),
                        const SizedBox(height: 14),
                      ],
                      const Text(
                        'Start a per-profile C++20 loopback HTTP/SOCKS5 relay via '
                        'POST /api/v1/proxies/start.',
                      ),
                      const SizedBox(height: 12),
                      DropdownButtonFormField<String>(
                        value: scheme,
                        decoration: const InputDecoration(
                          labelText: 'Upstream Protocol',
                          border: OutlineInputBorder(),
                          isDense: true,
                        ),
                        items: const <DropdownMenuItem<String>>[
                          DropdownMenuItem<String>(value: 'http', child: Text('HTTP CONNECT')),
                          DropdownMenuItem<String>(
                            value: 'socks5',
                            child: Text('SOCKS5 (RFC 1928 / RFC 1929)'),
                          ),
                        ],
                        onChanged: (String? v) {
                          if (v != null) {
                            setDialogState(() => scheme = v);
                          }
                        },
                      ),
                      const SizedBox(height: 10),
                      Row(
                        children: <Widget>[
                          Expanded(
                            flex: 3,
                            child: TextField(
                              controller: hostCtrl,
                              decoration: const InputDecoration(
                                labelText: 'Upstream Host',
                                hintText: 'proxy.example.net',
                                border: OutlineInputBorder(),
                                isDense: true,
                              ),
                            ),
                          ),
                          const SizedBox(width: 10),
                          Expanded(
                            flex: 1,
                            child: TextField(
                              controller: portCtrl,
                              keyboardType: TextInputType.number,
                              decoration: const InputDecoration(
                                labelText: 'Port',
                                hintText: '1080',
                                border: OutlineInputBorder(),
                                isDense: true,
                              ),
                            ),
                          ),
                        ],
                      ),
                      const SizedBox(height: 10),
                      TextField(
                        controller: userCtrl,
                        decoration: const InputDecoration(
                          labelText: 'Username (optional)',
                          border: OutlineInputBorder(),
                          isDense: true,
                        ),
                      ),
                      const SizedBox(height: 10),
                      TextField(
                        controller: passCtrl,
                        obscureText: true,
                        decoration: const InputDecoration(
                          labelText: 'Password (optional)',
                          border: OutlineInputBorder(),
                          isDense: true,
                        ),
                      ),
                    ],
                  ),
                ),
              ),
              actions: <Widget>[
                TextButton(
                  onPressed: () => Navigator.of(ctx).pop(),
                  child: const Text('Cancel'),
                ),
                if (existing != null)
                  OutlinedButton(
                    onPressed: () => Navigator.of(ctx).pop('stop'),
                    child: const Text('Stop Relay'),
                  ),
                FilledButton(
                  onPressed: () => Navigator.of(ctx).pop('start'),
                  child: const Text('Start Loopback Relay'),
                ),
              ],
            );
          },
        );
      },
    );

    final String upstreamHost = hostCtrl.text.trim();
    final int? upstreamPort = int.tryParse(portCtrl.text.trim());
    final String username = userCtrl.text.trim();
    final String password = passCtrl.text;
    hostCtrl.dispose();
    portCtrl.dispose();
    userCtrl.dispose();
    passCtrl.dispose();

    if (!mounted || action == null) return;

    setState(() => _busyProfileIds.add(p.id));
    try {
      if (action == 'stop') {
        await _apiClient.stopProxyRelay(p.id);
        if (!mounted) return;
        _showSnack('Stopped loopback proxy relay for "${p.name}".');
        await _syncFromControlPlane();
      } else if (action == 'start') {
        if (upstreamHost.isEmpty ||
            upstreamPort == null ||
            upstreamPort < 1 ||
            upstreamPort > 65535) {
          _showSnack('Enter a valid upstream host and port (1–65535).', isError: true);
          return;
        }
        final Map<String, dynamic> resp = await _apiClient.startProxyRelay(
          profileId: p.id,
          upstreamScheme: scheme,
          upstreamHost: upstreamHost,
          upstreamPort: upstreamPort,
          username: username,
          password: password,
        );
        if (!mounted) return;
        final dynamic localPort = resp['local_port'];
        _showSnack(
          'Started ${scheme.toUpperCase()} loopback relay on 127.0.0.1:$localPort for "${p.name}".',
        );
        await _syncFromControlPlane();
      }
    } on PrismApiException catch (e) {
      _showSnack('Proxy relay error (HTTP ${e.statusCode}): ${e.message}', isError: true);
    } catch (e) {
      _showSnack('Proxy relay error: prismd unreachable ($e)', isError: true);
    } finally {
      if (mounted) {
        setState(() => _busyProfileIds.remove(p.id));
      }
    }
  }

  Future<void> _showBindCaptureDialog(FleetProfile p) async {
    String? selectedCaptureId = _boundCaptureIds[p.id];
    final TextEditingController manualCtrl =
        TextEditingController(text: selectedCaptureId ?? '');

    final String? result = await showDialog<String>(
      context: context,
      builder: (BuildContext ctx) {
        return StatefulBuilder(
          builder: (BuildContext ctx, void Function(void Function()) setDialogState) {
            return AlertDialog(
              title: Text('Bind Real-Device Capture · ${p.name}'),
              content: SizedBox(
                width: 480,
                child: Column(
                  mainAxisSize: MainAxisSize.min,
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    const Text(
                      'Select a stored real-device capture from GET /api/v1/captures to pass as '
                      '`capture_id` when launching this profile.',
                    ),
                    const SizedBox(height: 12),
                    if (_captures.isNotEmpty) ...<Widget>[
                      DropdownButtonFormField<String>(
                        value: _captures.any((DeviceCaptureInfo c) => c.captureId == selectedCaptureId)
                            ? selectedCaptureId
                            : null,
                        isExpanded: true,
                        decoration: const InputDecoration(
                          labelText: 'Stored Device Captures',
                          border: OutlineInputBorder(),
                          isDense: true,
                        ),
                        items: _captures
                            .map(
                              (DeviceCaptureInfo c) => DropdownMenuItem<String>(
                                value: c.captureId,
                                child: Text(
                                  '${c.captureId} (${c.osFamily} · ${c.gpuRenderer})',
                                  overflow: TextOverflow.ellipsis,
                                ),
                              ),
                            )
                            .toList(),
                        onChanged: (String? v) {
                          setDialogState(() {
                            selectedCaptureId = v;
                            manualCtrl.text = v ?? '';
                          });
                        },
                      ),
                      const SizedBox(height: 10),
                    ] else ...<Widget>[
                      const Text(
                        'No captures currently stored in prismd (/api/v1/captures). '
                        'You can still enter a capture ID below or import one via /api/v1/captures/import.',
                        style: TextStyle(fontSize: 12),
                      ),
                      const SizedBox(height: 10),
                    ],
                    TextField(
                      controller: manualCtrl,
                      decoration: const InputDecoration(
                        labelText: 'Capture ID',
                        hintText: 'cap-win11-rtx3060-01',
                        border: OutlineInputBorder(),
                        isDense: true,
                      ),
                    ),
                  ],
                ),
              ),
              actions: <Widget>[
                TextButton(
                  onPressed: () => Navigator.of(ctx).pop('__cancel__'),
                  child: const Text('Cancel'),
                ),
                if (_boundCaptureIds.containsKey(p.id))
                  OutlinedButton(
                    onPressed: () => Navigator.of(ctx).pop(''),
                    child: const Text('Unbind'),
                  ),
                FilledButton(
                  onPressed: () => Navigator.of(ctx).pop(manualCtrl.text.trim()),
                  child: const Text('Bind Capture'),
                ),
              ],
            );
          },
        );
      },
    );

    manualCtrl.dispose();
    if (!mounted || result == null || result == '__cancel__') return;

    setState(() {
      if (result.isEmpty) {
        _boundCaptureIds.remove(p.id);
      } else {
        _boundCaptureIds[p.id] = result;
      }
      _profiles = _profiles
          .map(
            (FleetProfile x) => x.id == p.id
                ? x.copyWith(
                    boundCaptureId: result.isEmpty ? null : result,
                    clearBoundCapture: result.isEmpty,
                  )
                : x,
          )
          .toList();
    });
    widget.store?.bindCaptureToProfile(p.id, result.isEmpty ? null : result);
    _showSnack(
      result.isEmpty
          ? 'Unbound device capture from "${p.name}".'
          : 'Bound real-device capture "$result" to "${p.name}".',
    );
  }

  Future<void> _showCreateProfileDialog() async {
    if (_connectionState != _ControlPlaneConnectionState.connected) {
      _showSnack(
        'prismd Control Plane offline — start the C++20 prismd daemon on ${_apiClient.baseUrl}.',
        isError: true,
      );
      return;
    }

    final TextEditingController nameCtrl =
        TextEditingController(text: 'Prism Profile #${_profiles.length + 1}');
    final TextEditingController tagsCtrl = TextEditingController();
    String selectedAnchorId = HardwareAnchorSummary.builtInAnchors.first.anchorId;
    String selectedEngine = 'chromium';

    final bool? confirmed = await showDialog<bool>(
      context: context,
      builder: (BuildContext ctx) {
        return StatefulBuilder(
          builder: (BuildContext ctx, void Function(void Function()) setDialogState) {
            return AlertDialog(
              title: const Text('Create Live Profile'),
              content: SizedBox(
                width: 460,
                child: Column(
                  mainAxisSize: MainAxisSize.min,
                  children: <Widget>[
                    TextField(
                      controller: nameCtrl,
                      decoration: const InputDecoration(
                        labelText: 'Profile Name',
                        border: OutlineInputBorder(),
                      ),
                    ),
                    const SizedBox(height: 12),
                    DropdownButtonFormField<String>(
                      value: selectedAnchorId,
                      isExpanded: true,
                      decoration: const InputDecoration(
                        labelText: 'Hardware Anchor',
                        border: OutlineInputBorder(),
                      ),
                      items: HardwareAnchorSummary.builtInAnchors
                          .map(
                            (HardwareAnchorSummary a) => DropdownMenuItem<String>(
                              value: a.anchorId,
                              child: Text(a.label, overflow: TextOverflow.ellipsis),
                            ),
                          )
                          .toList(),
                      onChanged: (String? v) {
                        if (v != null) {
                          setDialogState(() => selectedAnchorId = v);
                        }
                      },
                    ),
                    const SizedBox(height: 12),
                    DropdownButtonFormField<String>(
                      value: selectedEngine,
                      decoration: const InputDecoration(
                        labelText: 'Engine Flavor',
                        border: OutlineInputBorder(),
                      ),
                      items: const <DropdownMenuItem<String>>[
                        DropdownMenuItem<String>(
                          value: 'chromium',
                          child: Text('Chromium (Native C++)'),
                        ),
                        DropdownMenuItem<String>(
                          value: 'gecko',
                          child: Text('Gecko / Firefox (Native C++)'),
                        ),
                      ],
                      onChanged: (String? v) {
                        if (v != null) {
                          setDialogState(() => selectedEngine = v);
                        }
                      },
                    ),
                    const SizedBox(height: 12),
                    TextField(
                      controller: tagsCtrl,
                      decoration: const InputDecoration(
                        labelText: 'Tags (comma-separated)',
                        hintText: 'prod, eu, ramfs',
                        border: OutlineInputBorder(),
                      ),
                    ),
                  ],
                ),
              ),
              actions: <Widget>[
                TextButton(
                  onPressed: () => Navigator.of(ctx).pop(false),
                  child: const Text('Cancel'),
                ),
                FilledButton(
                  onPressed: () => Navigator.of(ctx).pop(true),
                  child: const Text('Create'),
                ),
              ],
            );
          },
        );
      },
    );

    final String name = nameCtrl.text.trim();
    final List<String> tags = tagsCtrl.text
        .split(',')
        .map((String s) => s.trim())
        .where((String s) => s.isNotEmpty)
        .toList();
    nameCtrl.dispose();
    tagsCtrl.dispose();

    if (confirmed != true || !mounted) return;
    if (name.isEmpty) {
      _showSnack('Profile name cannot be empty.', isError: true);
      return;
    }

    try {
      await _apiClient.createProfile(
        name: name,
        anchorId: selectedAnchorId,
        engineFlavor: selectedEngine,
        tags: tags,
      );
      if (!mounted) return;
      _showSnack('Created profile "$name".');
      await _syncFromControlPlane();
    } on PrismApiException catch (e) {
      _showSnack('Create failed (HTTP ${e.statusCode}): ${e.message}', isError: true);
    } catch (e) {
      _showSnack('Create failed: prismd unreachable ($e)', isError: true);
    }
  }

  Widget _buildConnectionBanner(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final bool isConnected = _connectionState == _ControlPlaneConnectionState.connected;
    final bool isConnecting = _connectionState == _ControlPlaneConnectionState.connecting;

    final Color bgColor = isConnected
        ? const Color(0xFF16A34A).withOpacity(0.12)
        : isConnecting
            ? cs.surfaceContainerHighest
            : cs.errorContainer;
    final Color fgColor = isConnected
        ? const Color(0xFF15803D)
        : isConnecting
            ? cs.onSurfaceVariant
            : cs.onErrorContainer;

    final String title = isConnected
        ? 'Connected to C++20 prismd Control Plane'
        : isConnecting
            ? 'Connecting to prismd (${_apiClient.baseUrl})…'
            : 'prismd Control Plane offline';

    final String subtitle = isConnected
        ? '${_apiClient.baseUrl}'
            '${_health != null && _health!.version.isNotEmpty ? ' • v${_health!.version}' : ''}'
            ' • ${_runningProcesses.length} running'
            ' • ${_activeRelays.length} relays'
            ' • ${_captures.length} captures'
        : isConnecting
            ? 'Querying /api/v1/health, /profiles, /processes, /proxies, and /captures'
            : (_connectionError ?? 'Unable to reach ${_apiClient.baseUrl}');

    return Card(
      color: bgColor,
      elevation: 0,
      margin: EdgeInsets.zero,
      child: Padding(
        padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 10),
        child: Row(
          children: <Widget>[
            if (isConnecting)
              const SizedBox(
                width: 18,
                height: 18,
                child: CircularProgressIndicator(strokeWidth: 2),
              )
            else
              Icon(
                isConnected ? Icons.cloud_done_outlined : Icons.cloud_off_outlined,
                color: fgColor,
                size: 20,
              ),
            const SizedBox(width: 12),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: <Widget>[
                  Text(
                    title,
                    style: Theme.of(context)
                        .textTheme
                        .titleSmall
                        ?.copyWith(color: fgColor, fontWeight: FontWeight.w700),
                  ),
                  Text(
                    subtitle,
                    maxLines: 2,
                    overflow: TextOverflow.ellipsis,
                    style: Theme.of(context).textTheme.bodySmall?.copyWith(color: fgColor),
                  ),
                ],
              ),
            ),
            const SizedBox(width: 8),
            TextButton.icon(
              onPressed: _isRefreshing
                  ? null
                  : () => _syncFromControlPlane(showLoadingBanner: !isConnected),
              icon: const Icon(Icons.refresh, size: 18),
              label: Text(isConnected ? 'Refresh' : 'Retry'),
            ),
          ],
        ),
      ),
    );
  }

  Widget _buildEmptyState(BuildContext context) {
    final bool isOffline = _connectionState == _ControlPlaneConnectionState.offline;
    return Center(
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: 460),
        child: Column(
          mainAxisSize: MainAxisSize.min,
          children: <Widget>[
            Icon(
              isOffline ? Icons.dns_outlined : Icons.layers_clear_outlined,
              size: 44,
              color: Theme.of(context).colorScheme.onSurfaceVariant,
            ),
            const SizedBox(height: 12),
            Text(
              isOffline
                  ? 'Local C++20 prismd is offline'
                  : 'No profiles match the current view',
              style: Theme.of(context)
                  .textTheme
                  .titleMedium
                  ?.copyWith(fontWeight: FontWeight.w700),
            ),
            const SizedBox(height: 6),
            Text(
              isOffline
                  ? 'Start the native C++20 `prismd` daemon on ${_apiClient.baseUrl} '
                      'and click Retry to load live profiles, processes, relays, and captures.'
                  : 'Create a new profile or clear your search filter to inspect profiles.',
              textAlign: TextAlign.center,
              style: Theme.of(context).textTheme.bodySmall,
            ),
          ],
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final List<FleetProfile> visible = _visibleProfiles;
    final int runningCount = _runningProcesses.length;

    return LayoutBuilder(
      builder: (BuildContext context, BoxConstraints constraints) {
        final bool isDesktop = constraints.maxWidth >= _desktopBreakpoint;
        return Padding(
          padding: EdgeInsets.all(isDesktop ? 24 : 14),
          child: Column(
            crossAxisAlignment: CrossAxisAlignment.stretch,
            children: <Widget>[
              _buildConnectionBanner(context),
              const SizedBox(height: 12),
              Wrap(
                spacing: 12,
                runSpacing: 8,
                alignment: WrapAlignment.spaceBetween,
                crossAxisAlignment: WrapCrossAlignment.center,
                children: <Widget>[
                  Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: <Widget>[
                      Text(
                        'Profile Fleet (${_profiles.length})',
                        style: Theme.of(context)
                            .textTheme
                            .headlineSmall
                            ?.copyWith(fontWeight: FontWeight.w700),
                      ),
                      Text(
                        '$runningCount running • ${_activeRelays.length} loopback relays • '
                        '${_captures.length} captures • ${_apiClient.baseUrl}',
                        style: Theme.of(context).textTheme.bodySmall,
                      ),
                    ],
                  ),
                  Wrap(
                    spacing: 8,
                    runSpacing: 8,
                    crossAxisAlignment: WrapCrossAlignment.center,
                    children: <Widget>[
                      FilterChip(
                        label: const Text('RAMFS Only'),
                        selected: _ramfsOnly,
                        onSelected: (bool v) => setState(() => _ramfsOnly = v),
                      ),
                      FilledButton.icon(
                        onPressed: _showCreateProfileDialog,
                        icon: const Icon(Icons.add),
                        label: const Text('New Profile'),
                      ),
                    ],
                  ),
                ],
              ),
              const SizedBox(height: 12),
              TextField(
                controller: _searchController,
                decoration: InputDecoration(
                  prefixIcon: const Icon(Icons.search),
                  hintText: 'Filter: os:win11 tag:prod status:running group:default',
                  border: const OutlineInputBorder(),
                  suffixIcon: _searchController.text.isEmpty
                      ? null
                      : IconButton(
                          onPressed: _searchController.clear,
                          icon: const Icon(Icons.close),
                        ),
                ),
              ),
              if (_selectedIds.isNotEmpty) ...<Widget>[
                const SizedBox(height: 10),
                Card(
                  color: Theme.of(context).colorScheme.secondaryContainer,
                  child: Padding(
                    padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 8),
                    child: Wrap(
                      spacing: 8,
                      crossAxisAlignment: WrapCrossAlignment.center,
                      children: <Widget>[
                        Text('${_selectedIds.length} selected'),
                        FilledButton.tonal(
                          onPressed: () async {
                            for (final FleetProfile p in _profiles
                                .where((FleetProfile x) => _selectedIds.contains(x.id))
                                .toList()) {
                              await _launchProfile(p);
                            }
                          },
                          child: const Text('Bulk Launch'),
                        ),
                        FilledButton.tonal(
                          onPressed: () async {
                            for (final FleetProfile p in _profiles
                                .where((FleetProfile x) => _selectedIds.contains(x.id))
                                .toList()) {
                              await _stopProfile(p);
                            }
                          },
                          child: const Text('Bulk Stop'),
                        ),
                        TextButton(
                          onPressed: _deleteSelected,
                          child: const Text('Delete Selected'),
                        ),
                      ],
                    ),
                  ),
                ),
              ],
              const SizedBox(height: 12),
              Expanded(
                child: visible.isEmpty
                    ? _buildEmptyState(context)
                    : isDesktop
                        ? SingleChildScrollView(
                            child: DataTable(
                              columns: const <DataColumn>[
                                DataColumn(label: Text('Profile')),
                                DataColumn(label: Text('Anchor / Capture')),
                                DataColumn(label: Text('Engine / Loopback Relay')),
                                DataColumn(label: Text('Status / Live PID')),
                                DataColumn(label: Text('Actions')),
                              ],
                              rows: visible.map((FleetProfile p) {
                                final int score = CoherenceEngine.evaluate(p.fingerprint).score;
                                final RunningProcessInfo? proc = _runningProcesses[p.id];
                                final bool running =
                                    (proc != null && proc.pid > 0) ||
                                        p.status == FleetProfileStatus.running;
                                final int? livePid = proc?.pid ?? p.pid;
                                final bool busy = _busyProfileIds.contains(p.id);
                                return DataRow(
                                  selected: _selectedIds.contains(p.id),
                                  onSelectChanged: (bool? sel) => setState(() {
                                    if (sel == true) {
                                      _selectedIds.add(p.id);
                                    } else {
                                      _selectedIds.remove(p.id);
                                    }
                                  }),
                                  cells: <DataCell>[
                                    DataCell(Column(
                                      crossAxisAlignment: CrossAxisAlignment.start,
                                      mainAxisAlignment: MainAxisAlignment.center,
                                      children: <Widget>[
                                        Text(
                                          p.name,
                                          style: const TextStyle(fontWeight: FontWeight.w600),
                                        ),
                                        Text(
                                          '${p.group}${p.tags.isEmpty ? '' : ' • ${p.tags.join(", ")}'}',
                                          style: Theme.of(context).textTheme.bodySmall,
                                        ),
                                      ],
                                    )),
                                    DataCell(Column(
                                      crossAxisAlignment: CrossAxisAlignment.start,
                                      mainAxisAlignment: MainAxisAlignment.center,
                                      children: <Widget>[
                                        Text('${p.anchorId} ($score/100)'),
                                        if (p.boundCaptureId != null &&
                                            p.boundCaptureId!.isNotEmpty)
                                          Text(
                                            'Capture: ${p.boundCaptureId}',
                                            style: Theme.of(context).textTheme.bodySmall,
                                          ),
                                      ],
                                    )),
                                    DataCell(Text(
                                      '${p.engineFlavor} • ${p.proxy.summaryLabel}',
                                    )),
                                    DataCell(Text(
                                      running ? 'RUNNING (PID ${livePid ?? "-"})' : 'STOPPED',
                                      style: TextStyle(
                                        color: running ? const Color(0xFF16A34A) : null,
                                        fontWeight: FontWeight.w600,
                                      ),
                                    )),
                                    DataCell(Row(
                                      mainAxisSize: MainAxisSize.min,
                                      children: <Widget>[
                                        IconButton(
                                          tooltip: running ? 'Stop Profile' : 'Launch Profile',
                                          onPressed: busy
                                              ? null
                                              : () => running
                                                  ? _stopProfile(p)
                                                  : _launchProfile(p),
                                          icon: Icon(
                                            running ? Icons.stop_circle : Icons.play_arrow,
                                          ),
                                        ),
                                        IconButton(
                                          tooltip: 'Configure Loopback HTTP/SOCKS5 Relay',
                                          onPressed:
                                              busy ? null : () => _showProxyRelayDialog(p),
                                          icon: Icon(
                                            _activeRelays.containsKey(p.id)
                                                ? Icons.router
                                                : Icons.router_outlined,
                                          ),
                                        ),
                                        IconButton(
                                          tooltip: 'Bind Real-Device Capture ID',
                                          onPressed:
                                              busy ? null : () => _showBindCaptureDialog(p),
                                          icon: Icon(
                                            p.boundCaptureId != null
                                                ? Icons.devices_other
                                                : Icons.devices_other_outlined,
                                          ),
                                        ),
                                        IconButton(
                                          tooltip: 'Edit 15-Surface Fingerprint',
                                          onPressed: () => _editFingerprint(p),
                                          icon: const Icon(Icons.fingerprint),
                                        ),
                                        IconButton(
                                          tooltip: 'Delete Profile',
                                          onPressed: busy ? null : () => _deleteProfile(p),
                                          icon: const Icon(Icons.delete_outline),
                                        ),
                                      ],
                                    )),
                                  ],
                                );
                              }).toList(),
                            ),
                          )
                        : ListView.builder(
                            itemCount: visible.length,
                            itemBuilder: (BuildContext ctx, int i) {
                              final FleetProfile p = visible[i];
                              final RunningProcessInfo? proc = _runningProcesses[p.id];
                              final bool running =
                                  (proc != null && proc.pid > 0) ||
                                      p.status == FleetProfileStatus.running;
                              final int? livePid = proc?.pid ?? p.pid;
                              final bool busy = _busyProfileIds.contains(p.id);
                              final int score = CoherenceEngine.evaluate(p.fingerprint).score;
                              final String capPart =
                                  (p.boundCaptureId != null && p.boundCaptureId!.isNotEmpty)
                                      ? ' • Capture ${p.boundCaptureId}'
                                      : '';
                              return Card(
                                margin: const EdgeInsets.only(bottom: 10),
                                child: ListTile(
                                  title: Text(p.name),
                                  subtitle: Text(
                                    '${p.anchorId} • ${p.engineFlavor} • ${p.proxy.summaryLabel} • '
                                    'Coherence $score/100$capPart • '
                                    '${running ? 'RUNNING (PID ${livePid ?? "-"})' : 'STOPPED'}',
                                  ),
                                  trailing: Wrap(
                                    spacing: 2,
                                    children: <Widget>[
                                      IconButton(
                                        tooltip: running ? 'Stop Profile' : 'Launch Profile',
                                        onPressed: busy
                                            ? null
                                            : () => running
                                                ? _stopProfile(p)
                                                : _launchProfile(p),
                                        icon: Icon(
                                          running ? Icons.stop_circle : Icons.play_arrow,
                                        ),
                                      ),
                                      IconButton(
                                        tooltip: 'Loopback Proxy Relay',
                                        onPressed:
                                            busy ? null : () => _showProxyRelayDialog(p),
                                        icon: Icon(
                                          _activeRelays.containsKey(p.id)
                                              ? Icons.router
                                              : Icons.router_outlined,
                                        ),
                                      ),
                                      IconButton(
                                        tooltip: 'Bind Real-Device Capture',
                                        onPressed:
                                            busy ? null : () => _showBindCaptureDialog(p),
                                        icon: const Icon(Icons.devices_other_outlined),
                                      ),
                                      IconButton(
                                        tooltip: 'Delete Profile',
                                        onPressed: busy ? null : () => _deleteProfile(p),
                                        icon: const Icon(Icons.delete_outline),
                                      ),
                                    ],
                                  ),
                                ),
                              );
                            },
                          ),
              ),
            ],
          ),
        );
      },
    );
  }
}
