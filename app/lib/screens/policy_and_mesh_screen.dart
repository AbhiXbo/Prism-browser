// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.6 — Governance Policy, Live Process Mesh & Dual-Engine Console
// Zero third-party Dart packages (Flutter SDK + dart:async only).

import 'dart:async';

import 'package:flutter/material.dart';

import '../core/api/prism_api_client.dart';

enum _DaemonLinkState { connecting, online, offline }

enum PolicyDecision {
  allow('ALLOW', Icons.verified_user_outlined),
  requireApproval('REQUIRE_APPROVAL', Icons.gavel_outlined),
  deny('DENY', Icons.block_outlined);

  const PolicyDecision(this.label, this.icon);
  final String label;
  final IconData icon;
}

enum BrowserEngineType {
  prismChromium('Prism Chromium', 'Native C++20 Overlay · M144–M159'),
  prismGecko('Prism Gecko', 'Native C++20 Overlay · Firefox 159');

  const BrowserEngineType(this.displayName, this.subtitle);
  final String displayName;
  final String subtitle;
}

@immutable
final class HardwareAnchorItem {
  const HardwareAnchorItem({
    required this.anchorId,
    required this.platform,
    required this.backend,
    required this.gpuVendor,
  });

  final String anchorId;
  final String platform;
  final String backend;
  final String gpuVendor;
}

@immutable
final class _RegisteredEngine {
  const _RegisteredEngine({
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

  factory _RegisteredEngine.fromJson(Map<String, dynamic> json) {
    return _RegisteredEngine(
      engine: (json['engine'] ?? 'unknown').toString(),
      version: (json['version'] ?? 'unknown').toString(),
      sha256: (json['sha256'] ?? '').toString(),
      cppModules: json['cpp_modules'] is num ? (json['cpp_modules'] as num).toInt() : 0,
      integrityValid: json['integrity_valid'] == true || json['verified'] == true,
    );
  }
}

@immutable
final class _LiveProcess {
  const _LiveProcess({
    required this.profileId,
    required this.pid,
    required this.proxyPort,
  });

  final String profileId;
  final int pid;
  final int proxyPort;

  factory _LiveProcess.fromJson(Map<String, dynamic> json) {
    return _LiveProcess(
      profileId: (json['profile_id'] ?? '').toString(),
      pid: json['pid'] is num ? (json['pid'] as num).toInt() : 0,
      proxyPort: json['proxy_port'] is num ? (json['proxy_port'] as num).toInt() : 0,
    );
  }
}

@immutable
final class _ProfileSummary {
  const _ProfileSummary({
    required this.id,
    required this.name,
    required this.anchorId,
    required this.engineFlavor,
  });

  final String id;
  final String name;
  final String anchorId;
  final String engineFlavor;

  factory _ProfileSummary.fromJson(Map<String, dynamic> json) {
    return _ProfileSummary(
      id: (json['id'] ?? '').toString(),
      name: (json['name'] ?? 'Unnamed Profile').toString(),
      anchorId: (json['anchor_id'] ?? 'unassigned').toString(),
      engineFlavor: (json['engine_flavor'] ?? json['engine'] ?? 'chromium').toString(),
    );
  }
}

class PolicyAndMeshScreen extends StatefulWidget {
  const PolicyAndMeshScreen({super.key, this.apiClient});

  final PrismApiClient? apiClient;

  @override
  State<PolicyAndMeshScreen> createState() => _PolicyAndMeshScreenState();
}

class _PolicyAndMeshScreenState extends State<PolicyAndMeshScreen>
    with SingleTickerProviderStateMixin {
  late final PrismApiClient _apiClient = widget.apiClient ?? PrismApiClient();
  late final TabController _tabs;

  _DaemonLinkState _linkState = _DaemonLinkState.connecting;
  bool _isRefreshing = false;
  String? _errorMessage;
  DateTime? _lastSyncedAt;

  bool _sandboxEnabled = true;
  bool _requireVerifiedEngine = true;
  bool _requireValidAuditChain = true;
  int _sessionTtlHours = 4;
  BrowserEngineType _engine = BrowserEngineType.prismChromium;
  String _selectedAnchor = 'windows-d3d11-nvidia';

  List<_RegisteredEngine> _engines = const <_RegisteredEngine>[];
  List<_LiveProcess> _processes = const <_LiveProcess>[];
  List<_ProfileSummary> _profiles = const <_ProfileSummary>[];
  bool _auditChainValid = false;
  String _auditPlatform = 'unknown';

  static const List<HardwareAnchorItem> _anchors = <HardwareAnchorItem>[
    HardwareAnchorItem(
      anchorId: 'windows-d3d11-nvidia',
      platform: 'Windows',
      backend: 'ANGLE/D3D11',
      gpuVendor: 'NVIDIA',
    ),
    HardwareAnchorItem(
      anchorId: 'windows-d3d11-intel',
      platform: 'Windows',
      backend: 'ANGLE/D3D11',
      gpuVendor: 'Intel',
    ),
    HardwareAnchorItem(
      anchorId: 'windows-d3d11-qualcomm',
      platform: 'Windows ARM64',
      backend: 'ANGLE/D3D11',
      gpuVendor: 'Qualcomm',
    ),
    HardwareAnchorItem(
      anchorId: 'macos-metal-apple',
      platform: 'macOS ARM64',
      backend: 'ANGLE/Metal',
      gpuVendor: 'Apple Silicon',
    ),
    HardwareAnchorItem(
      anchorId: 'linux-vulkan-nvidia',
      platform: 'Linux',
      backend: 'ANGLE/Vulkan',
      gpuVendor: 'NVIDIA',
    ),
    HardwareAnchorItem(
      anchorId: 'linux-mesa-amd',
      platform: 'Linux',
      backend: 'Mesa RADV',
      gpuVendor: 'AMD',
    ),
  ];

  @override
  void initState() {
    super.initState();
    _tabs = TabController(length: 3, vsync: this);
    unawaited(_refreshLiveState(showConnecting: true));
  }

  @override
  void dispose() {
    _tabs.dispose();
    super.dispose();
  }

  Future<Map<String, dynamic>> _safeVerifyAuditLogs() async {
    try {
      return await _apiClient.verifyAuditLogs();
    } on PrismApiException catch (e) {
      if (e.statusCode == 409 && e.details != null) {
        return e.details!;
      }
      rethrow;
    }
  }

  Future<void> _refreshLiveState({bool showConnecting = false}) async {
    if (_isRefreshing) return;
    setState(() {
      _isRefreshing = true;
      if (showConnecting || _linkState != _DaemonLinkState.online) {
        _linkState = _DaemonLinkState.connecting;
      }
    });

    try {
      final List<Map<String, dynamic>> results =
          await Future.wait<Map<String, dynamic>>(<Future<Map<String, dynamic>>>[
        _apiClient.getEnginesStatus(),
        _apiClient.listProfiles(),
        _apiClient.listProcesses(),
        _safeVerifyAuditLogs(),
      ]);

      final dynamic rawEngines = results[0]['engines'] ?? results[0]['installed'];
      final List<_RegisteredEngine> engines = rawEngines is List
          ? rawEngines
              .whereType<Map<String, dynamic>>()
              .map(_RegisteredEngine.fromJson)
              .toList()
          : const <_RegisteredEngine>[];

      final List<_ProfileSummary> profiles = results[1]['profiles'] is List
          ? (results[1]['profiles'] as List<dynamic>)
              .whereType<Map<String, dynamic>>()
              .map(_ProfileSummary.fromJson)
              .toList()
          : const <_ProfileSummary>[];

      final List<_LiveProcess> processes = results[2]['processes'] is List
          ? (results[2]['processes'] as List<dynamic>)
              .whereType<Map<String, dynamic>>()
              .map(_LiveProcess.fromJson)
              .toList()
          : const <_LiveProcess>[];

      final bool chainValid = results[3]['chain_valid'] == true;
      final String platform = (results[3]['platform'] ?? 'unknown').toString();

      if (!mounted) return;
      setState(() {
        _engines = engines;
        _profiles = profiles;
        _processes = processes;
        _auditChainValid = chainValid;
        _auditPlatform = platform;
        _linkState = _DaemonLinkState.online;
        _errorMessage = null;
        _lastSyncedAt = DateTime.now();
        _isRefreshing = false;
      });
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _engines = const <_RegisteredEngine>[];
        _profiles = const <_ProfileSummary>[];
        _processes = const <_LiveProcess>[];
        _auditChainValid = false;
        _auditPlatform = 'unknown';
        _linkState = _DaemonLinkState.offline;
        _errorMessage = e.toString();
        _isRefreshing = false;
      });
    }
  }

  int get _verifiedEngineCount =>
      _engines.where((_RegisteredEngine e) => e.integrityValid).length;

  PolicyDecision get _decision {
    if (!_sandboxEnabled) return PolicyDecision.deny;
    if (_linkState == _DaemonLinkState.online) {
      if (_requireValidAuditChain && !_auditChainValid) return PolicyDecision.deny;
      if (_requireVerifiedEngine && _verifiedEngineCount == 0) return PolicyDecision.deny;
    }
    if (_sessionTtlHours > 8) return PolicyDecision.requireApproval;
    return PolicyDecision.allow;
  }

  String get _remediationHint {
    if (!_sandboxEnabled) {
      return 'Enable Chromium/Gecko OS sandbox before launching profiles.';
    }
    if (_linkState == _DaemonLinkState.online) {
      if (_requireValidAuditChain && !_auditChainValid) {
        return 'SHA-256 audit ledger verification failed on $_auditPlatform; inspect /api/v1/audit-logs.';
      }
      if (_requireVerifiedEngine && _verifiedEngineCount == 0) {
        return 'Register at least one SHA-256 verified custom engine via /api/v1/engines/register.';
      }
    }
    if (_sessionTtlHours > 8) {
      return 'Reduce session TTL to <= 8h or require operator approval.';
    }
    if (_linkState != _DaemonLinkState.online) {
      return 'Local policy gates passed; connect to native C++20 prismd for live engine and audit checks.';
    }
    return 'All Policy-as-Code, engine SHA-256, and audit-ledger checks passed.';
  }

  String _formatTime(DateTime ts) {
    final String hh = ts.hour.toString().padLeft(2, '0');
    final String mm = ts.minute.toString().padLeft(2, '0');
    final String ss = ts.second.toString().padLeft(2, '0');
    return '$hh:$mm:$ss';
  }

  Widget _buildStatusHeader(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final bool isOnline = _linkState == _DaemonLinkState.online;
    final bool isConnecting = _linkState == _DaemonLinkState.connecting;
    final Color bgColor = isOnline
        ? const Color(0x1F16A34A)
        : isConnecting
            ? cs.surfaceContainerHighest
            : cs.errorContainer;
    final Color fgColor = isOnline
        ? const Color(0xFF15803D)
        : isConnecting
            ? cs.onSurfaceVariant
            : cs.onErrorContainer;

    final String subtitle = isOnline
        ? 'Engines: ${_engines.length} · Profiles: ${_profiles.length} · Running: ${_processes.length}'
            '${_lastSyncedAt != null ? ' · synced ${_formatTime(_lastSyncedAt!)}' : ''}'
        : isConnecting
            ? 'Querying prismd at ${_apiClient.baseUrl}…'
            : 'Start native C++20 `prismd` to sync live policy and engine state. '
                '${_errorMessage ?? 'Connection refused.'}';

    return Padding(
      padding: const EdgeInsets.fromLTRB(16, 12, 16, 4),
      child: Card(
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
                  isOnline ? Icons.cloud_done_outlined : Icons.cloud_off_outlined,
                  color: fgColor,
                  size: 20,
                ),
              const SizedBox(width: 12),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    Text(
                      isOnline
                          ? 'prismd Connected · ${_apiClient.baseUrl}'
                          : isConnecting
                              ? 'Connecting to prismd…'
                              : 'prismd Offline · ${_apiClient.baseUrl}',
                      style: Theme.of(context)
                          .textTheme
                          .titleSmall
                          ?.copyWith(color: fgColor, fontWeight: FontWeight.w700),
                    ),
                    const SizedBox(height: 2),
                    Text(
                      subtitle,
                      maxLines: 2,
                      overflow: TextOverflow.ellipsis,
                      style: Theme.of(context).textTheme.bodySmall?.copyWith(color: fgColor),
                    ),
                  ],
                ),
              ),
              TextButton.icon(
                onPressed: _isRefreshing
                    ? null
                    : () => _refreshLiveState(showConnecting: !isOnline),
                icon: const Icon(Icons.refresh, size: 18),
                label: Text(isOnline ? 'Refresh' : 'Retry'),
              ),
            ],
          ),
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final PolicyDecision dec = _decision;
    final Color badgeColor = switch (dec) {
      PolicyDecision.allow => cs.primaryContainer,
      PolicyDecision.requireApproval => cs.tertiaryContainer,
      PolicyDecision.deny => cs.errorContainer,
    };

    final Map<String, _ProfileSummary> profileById = <String, _ProfileSummary>{
      for (final _ProfileSummary p in _profiles) p.id: p,
    };

    return Column(
      children: <Widget>[
        _buildStatusHeader(context),
        TabBar(
          controller: _tabs,
          tabs: const <Widget>[
            Tab(icon: Icon(Icons.policy_outlined), text: 'Policy-as-Code'),
            Tab(icon: Icon(Icons.hub_outlined), text: 'Active Fleet'),
            Tab(icon: Icon(Icons.memory_outlined), text: 'Dual-Engine & Anchors'),
          ],
        ),
        Expanded(
          child: TabBarView(
            controller: _tabs,
            children: <Widget>[
              // Tab 1: Policy-as-Code Evaluator
              ListView(
                padding: const EdgeInsets.all(16),
                children: <Widget>[
                  Card(
                    color: badgeColor,
                    child: ListTile(
                      leading: Icon(dec.icon),
                      title: Text('Decision: ${dec.label}'),
                      subtitle: Text(_remediationHint),
                    ),
                  ),
                  const SizedBox(height: 12),
                  SwitchListTile(
                    title: const Text('OS Sandbox Enabled'),
                    subtitle: const Text('Enforce native Chromium/Gecko OS process sandboxing'),
                    value: _sandboxEnabled,
                    onChanged: (bool v) => setState(() => _sandboxEnabled = v),
                  ),
                  SwitchListTile(
                    title: const Text('Require SHA-256 Verified Engine'),
                    subtitle: Text(
                      _linkState == _DaemonLinkState.online
                          ? '$_verifiedEngineCount/${_engines.length} registered binaries verified'
                          : 'Waiting for /api/v1/engines/status',
                    ),
                    value: _requireVerifiedEngine,
                    onChanged: (bool v) => setState(() => _requireVerifiedEngine = v),
                  ),
                  SwitchListTile(
                    title: const Text('Require Valid SHA-256 Audit Chain'),
                    subtitle: Text(
                      _linkState == _DaemonLinkState.online
                          ? (_auditChainValid
                              ? 'Audit chain valid on $_auditPlatform'
                              : 'Audit chain integrity mismatch on $_auditPlatform')
                          : 'Waiting for /api/v1/audit-logs/verify',
                    ),
                    value: _requireValidAuditChain,
                    onChanged: (bool v) => setState(() => _requireValidAuditChain = v),
                  ),
                  ListTile(
                    title: Text('Session TTL: ${_sessionTtlHours}h'),
                    subtitle: Slider(
                      min: 1,
                      max: 24,
                      divisions: 23,
                      value: _sessionTtlHours.toDouble(),
                      onChanged: (double v) => setState(() => _sessionTtlHours = v.round()),
                    ),
                  ),
                ],
              ),
              // Tab 2: Live Process Fleet from /api/v1/processes & /api/v1/profiles
              ListView(
                padding: const EdgeInsets.all(16),
                children: <Widget>[
                  if (_linkState == _DaemonLinkState.offline)
                    const Card(
                      child: ListTile(
                        leading: Icon(Icons.cloud_off_outlined),
                        title: Text('Live process fleet unavailable while prismd is offline'),
                        subtitle: Text(
                          'Start native C++20 `prismd` and tap Retry to inspect /api/v1/processes.',
                        ),
                      ),
                    )
                  else if (_processes.isEmpty)
                    Card(
                      child: ListTile(
                        leading: const Icon(Icons.info_outline),
                        title: const Text('No active browser processes'),
                        subtitle: Text(
                          '${_profiles.length} profile(s) registered in /api/v1/profiles; '
                          '0 currently running in /api/v1/processes.',
                        ),
                      ),
                    )
                  else
                    for (final _LiveProcess proc in _processes)
                      Card(
                        child: ListTile(
                          leading: const Icon(Icons.play_circle_outline),
                          title: Text(
                            profileById[proc.profileId]?.name ?? proc.profileId,
                          ),
                          subtitle: Text(
                            'Profile: ${proc.profileId} · PID: ${proc.pid}'
                            '${proc.proxyPort > 0 ? ' · Proxy 127.0.0.1:${proc.proxyPort}' : ' · Direct'}',
                          ),
                          trailing: Chip(
                            label: Text(
                              (profileById[proc.profileId]?.engineFlavor ?? 'running')
                                  .toUpperCase(),
                            ),
                          ),
                        ),
                      ),
                ],
              ),
              // Tab 3: Dual-Engine Registry & Hardware Anchor Corpus
              ListView(
                padding: const EdgeInsets.all(16),
                children: <Widget>[
                  SegmentedButton<BrowserEngineType>(
                    segments: BrowserEngineType.values
                        .map(
                          (BrowserEngineType e) => ButtonSegment<BrowserEngineType>(
                            value: e,
                            label: Text(e.displayName),
                          ),
                        )
                        .toList(),
                    selected: <BrowserEngineType>{_engine},
                    onSelectionChanged: (Set<BrowserEngineType> s) =>
                        setState(() => _engine = s.first),
                  ),
                  const SizedBox(height: 12),
                  if (_engines.isNotEmpty) ...<Widget>[
                    Text(
                      'Registered Native Engines (/api/v1/engines/status)',
                      style: Theme.of(context).textTheme.titleSmall,
                    ),
                    const SizedBox(height: 8),
                    for (final _RegisteredEngine eng in _engines)
                      Card(
                        child: ListTile(
                          leading: Icon(
                            eng.integrityValid
                                ? Icons.verified_rounded
                                : Icons.error_outline_rounded,
                          ),
                          title: Text('${eng.engine} · ${eng.version}'),
                          subtitle: Text(
                            'C++20 Modules: ${eng.cppModules}'
                            '${eng.sha256.isNotEmpty ? ' · SHA-256: ${eng.sha256.length > 16 ? eng.sha256.substring(0, 16) : eng.sha256}…' : ''}',
                          ),
                          trailing: Chip(
                            label: Text(eng.integrityValid ? 'VERIFIED' : 'UNVERIFIED'),
                          ),
                        ),
                      ),
                    const SizedBox(height: 12),
                  ],
                  Text(
                    'Hardware Anchor Corpus',
                    style: Theme.of(context).textTheme.titleSmall,
                  ),
                  const SizedBox(height: 4),
                  for (final HardwareAnchorItem a in _anchors)
                    RadioListTile<String>(
                      value: a.anchorId,
                      groupValue: _selectedAnchor,
                      onChanged: (String? v) =>
                          setState(() => _selectedAnchor = v ?? _selectedAnchor),
                      title: Text(a.anchorId),
                      subtitle: Text(
                        '${a.platform} · ${a.backend} · ${a.gpuVendor} · '
                        '${_profiles.where((_ProfileSummary p) => p.anchorId == a.anchorId).length} profile(s)',
                      ),
                    ),
                ],
              ),
            ],
          ),
        ),
      ],
    );
  }
}
