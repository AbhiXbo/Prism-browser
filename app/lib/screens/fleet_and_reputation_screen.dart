// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.6 — Live Fleet, Profile Coherence & Engine Status Screen
// Zero third-party Dart packages (Flutter SDK + dart:async only).

import 'dart:async';

import 'package:flutter/material.dart';

import '../core/api/prism_api_client.dart';

enum _ControlPlaneStatus { connecting, online, offline }

class _RunningProcessRecord {
  const _RunningProcessRecord({
    required this.profileId,
    required this.pid,
    required this.proxyPort,
  });

  final String profileId;
  final int pid;
  final int proxyPort;

  factory _RunningProcessRecord.fromJson(Map<String, dynamic> json) {
    return _RunningProcessRecord(
      profileId: _parseString(json['profile_id']),
      pid: _parseInt(json['pid']),
      proxyPort: _parseInt(json['proxy_port']),
    );
  }
}

class _FleetProfile {
  const _FleetProfile({
    required this.id,
    required this.name,
    required this.engineFlavor,
    required this.anchorId,
    required this.createdAt,
    this.groupName = 'Default',
    this.status = 'stopped',
    this.proxyId,
    this.pid,
    this.proxyPort,
    this.locale,
    this.timezone,
    this.webrtcPolicy,
    this.tlsJa4Profile,
    this.tags = const <String>[],
  });

  final String id;
  final String name;
  final String engineFlavor;
  final String anchorId;
  final String createdAt;
  final String groupName;
  final String status;
  final String? proxyId;
  final int? pid;
  final int? proxyPort;
  final String? locale;
  final String? timezone;
  final String? webrtcPolicy;
  final String? tlsJa4Profile;
  final List<String> tags;

  bool get hasProxy =>
      (proxyId != null && proxyId!.isNotEmpty) ||
      (proxyPort != null && proxyPort! > 0);
  bool get isRunning => status.toLowerCase() == 'running' || (pid != null && pid! > 0);

  _FleetProfile withProcess(_RunningProcessRecord? proc) {
    if (proc == null) return this;
    return _FleetProfile(
      id: id,
      name: name,
      engineFlavor: engineFlavor,
      anchorId: anchorId,
      createdAt: createdAt,
      groupName: groupName,
      status: 'running',
      proxyId: proxyId,
      pid: proc.pid,
      proxyPort: proc.proxyPort > 0 ? proc.proxyPort : proxyPort,
      locale: locale,
      timezone: timezone,
      webrtcPolicy: webrtcPolicy,
      tlsJa4Profile: tlsJa4Profile,
      tags: tags,
    );
  }

  factory _FleetProfile.fromJson(Map<String, dynamic> json) {
    final Map<String, dynamic> fp = json['fingerprint'] is Map
        ? Map<String, dynamic>.from(json['fingerprint'] as Map)
        : const <String, dynamic>{};
    final List<String> parsedTags = json['tags'] is List
        ? (json['tags'] as List<dynamic>).map((dynamic e) => e.toString()).toList()
        : const <String>[];

    return _FleetProfile(
      id: _parseString(json['id']),
      name: _parseString(json['name'], fallback: 'Unnamed Profile'),
      engineFlavor: _parseString(
        json['engine_flavor'] ?? json['engine'],
        fallback: 'chromium',
      ),
      anchorId: _parseString(json['anchor_id'], fallback: 'unassigned'),
      createdAt: _parseString(json['created_at']),
      groupName: _parseString(json['group_name'] ?? json['group'], fallback: 'Default'),
      status: _parseString(json['status'], fallback: 'stopped'),
      proxyId: _parseNullableString(json['proxy_id']),
      pid: _parseNullableInt(json['pid']),
      proxyPort: _parseNullableInt(json['proxy_port']),
      locale: _parseNullableString(fp['locale']),
      timezone: _parseNullableString(fp['timezone']),
      webrtcPolicy: _parseNullableString(fp['webrtc_policy']),
      tlsJa4Profile: _parseNullableString(fp['tls_ja4_profile']),
      tags: parsedTags,
    );
  }
}

class _InstalledEngineRecord {
  const _InstalledEngineRecord({
    required this.engine,
    required this.version,
    required this.integrityValid,
    this.sha256,
    this.binaryPath,
    this.cppModules,
    this.errors = const <String>[],
  });

  final String engine;
  final String version;
  final bool integrityValid;
  final String? sha256;
  final String? binaryPath;
  final int? cppModules;
  final List<String> errors;

  factory _InstalledEngineRecord.fromJson(Map<String, dynamic> json) {
    final List<String> parsedErrors = json['errors'] is List
        ? (json['errors'] as List<dynamic>).map((dynamic e) => e.toString()).toList()
        : const <String>[];
    final bool valid = json['integrity_valid'] == true || json['verified'] == true;
    return _InstalledEngineRecord(
      engine: _parseString(json['engine'], fallback: 'unknown'),
      version: _parseString(json['version'], fallback: 'unknown'),
      integrityValid: valid,
      sha256: _parseNullableString(json['sha256']),
      binaryPath: _parseNullableString(json['binary_path']),
      cppModules: _parseNullableInt(json['cpp_modules']),
      errors: parsedErrors,
    );
  }
}

class _EnginesStatusSnapshot {
  const _EnginesStatusSnapshot({
    required this.stockChromeFaking,
    required this.installedCount,
    required this.engines,
  });

  final bool stockChromeFaking;
  final int installedCount;
  final List<_InstalledEngineRecord> engines;

  int get verifiedCount =>
      engines.where((_InstalledEngineRecord e) => e.integrityValid).length;

  int get maxCppModules {
    int maxModules = 0;
    for (final _InstalledEngineRecord e in engines) {
      if ((e.cppModules ?? 0) > maxModules) {
        maxModules = e.cppModules!;
      }
    }
    return maxModules;
  }

  factory _EnginesStatusSnapshot.fromJson(Map<String, dynamic> json) {
    final dynamic rawList = json['engines'] ?? json['installed'];
    final List<dynamic> list = rawList is List ? rawList : <dynamic>[];
    final List<_InstalledEngineRecord> records = list
        .whereType<Map<String, dynamic>>()
        .map(_InstalledEngineRecord.fromJson)
        .toList();
    return _EnginesStatusSnapshot(
      stockChromeFaking: json['stock_chrome_faking'] == true,
      installedCount: _parseInt(json['installed_count'], fallback: records.length),
      engines: records,
    );
  }
}

int _parseInt(dynamic value, {int fallback = 0}) {
  if (value is int) return value;
  if (value is num) return value.toInt();
  return int.tryParse(value?.toString() ?? '') ?? fallback;
}

int? _parseNullableInt(dynamic value) {
  if (value == null) return null;
  if (value is int) return value;
  if (value is num) return value.toInt();
  return int.tryParse(value.toString());
}

String _parseString(dynamic value, {String fallback = ''}) {
  if (value == null) return fallback;
  final String text = value.toString().trim();
  return text.isEmpty ? fallback : text;
}

String? _parseNullableString(dynamic value) {
  if (value == null) return null;
  final String text = value.toString().trim();
  return text.isEmpty ? null : text;
}

class FleetAndReputationScreen extends StatefulWidget {
  const FleetAndReputationScreen({super.key, this.apiClient});

  final PrismApiClient? apiClient;

  @override
  State<FleetAndReputationScreen> createState() => _FleetAndReputationScreenState();
}

class _FleetAndReputationScreenState extends State<FleetAndReputationScreen>
    with SingleTickerProviderStateMixin {
  late final PrismApiClient _apiClient = widget.apiClient ?? PrismApiClient();
  late final TabController _tabs;

  _ControlPlaneStatus _status = _ControlPlaneStatus.connecting;
  bool _isRefreshing = false;
  bool _isVerifyingAudit = false;
  String? _errorMessage;
  DateTime? _lastSyncedAt;

  List<_FleetProfile> _profiles = const <_FleetProfile>[];
  List<_RunningProcessRecord> _processes = const <_RunningProcessRecord>[];
  _EnginesStatusSnapshot? _enginesStatus;
  bool? _auditChainValid;
  String? _auditPlatform;

  @override
  void initState() {
    super.initState();
    _tabs = TabController(length: 2, vsync: this);
    unawaited(_refreshLiveData(showConnecting: true));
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

  Future<void> _refreshLiveData({bool showConnecting = false}) async {
    if (_isRefreshing) return;
    setState(() {
      _isRefreshing = true;
      if (showConnecting || _status != _ControlPlaneStatus.online) {
        _status = _ControlPlaneStatus.connecting;
      }
    });

    try {
      final List<Map<String, dynamic>> results =
          await Future.wait<Map<String, dynamic>>(<Future<Map<String, dynamic>>>[
        _apiClient.listProfiles(),
        _apiClient.listProcesses(),
        _apiClient.getEnginesStatus(),
        _safeVerifyAuditLogs(),
      ]);

      final List<dynamic> rawProfiles =
          results[0]['profiles'] is List ? results[0]['profiles'] as List<dynamic> : <dynamic>[];
      final List<dynamic> rawProcesses =
          results[1]['processes'] is List ? results[1]['processes'] as List<dynamic> : <dynamic>[];

      final List<_RunningProcessRecord> processes = rawProcesses
          .whereType<Map<String, dynamic>>()
          .map(_RunningProcessRecord.fromJson)
          .toList();
      final Map<String, _RunningProcessRecord> procByProfile = <String, _RunningProcessRecord>{
        for (final _RunningProcessRecord p in processes) p.profileId: p,
      };

      final List<_FleetProfile> profiles = rawProfiles
          .whereType<Map<String, dynamic>>()
          .map(_FleetProfile.fromJson)
          .map((_FleetProfile p) => p.withProcess(procByProfile[p.id]))
          .toList();

      final _EnginesStatusSnapshot engines = _EnginesStatusSnapshot.fromJson(results[2]);
      final bool chainValid = results[3]['chain_valid'] == true;
      final String? platform = _parseNullableString(results[3]['platform']);

      if (!mounted) return;
      setState(() {
        _profiles = profiles;
        _processes = processes;
        _enginesStatus = engines;
        _auditChainValid = chainValid;
        _auditPlatform = platform;
        _status = _ControlPlaneStatus.online;
        _errorMessage = null;
        _lastSyncedAt = DateTime.now();
        _isRefreshing = false;
      });
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _profiles = const <_FleetProfile>[];
        _processes = const <_RunningProcessRecord>[];
        _enginesStatus = null;
        _auditChainValid = null;
        _auditPlatform = null;
        _status = _ControlPlaneStatus.offline;
        _errorMessage = e.toString();
        _isRefreshing = false;
      });
    }
  }

  Future<void> _verifyAuditLedger() async {
    if (_status != _ControlPlaneStatus.online || _isVerifyingAudit) return;
    setState(() => _isVerifyingAudit = true);
    try {
      final Map<String, dynamic> result = await _safeVerifyAuditLogs();
      final bool valid = result['chain_valid'] == true;
      final String? platform = _parseNullableString(result['platform']);
      if (!mounted) return;
      setState(() {
        _auditChainValid = valid;
        _auditPlatform = platform;
        _isVerifyingAudit = false;
      });
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(
          content: Text(
            valid
                ? 'Audit ledger SHA-256 chain verified${platform != null ? ' ($platform)' : ''}.'
                : 'Audit ledger verification reported a hash chain mismatch.',
          ),
          backgroundColor: valid ? null : Theme.of(context).colorScheme.error,
        ),
      );
    } catch (e) {
      if (!mounted) return;
      setState(() => _isVerifyingAudit = false);
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(
          content: Text('Audit verification failed: $e'),
          backgroundColor: Theme.of(context).colorScheme.error,
        ),
      );
    }
  }

  String _formatSyncTime(DateTime ts) {
    final String hh = ts.hour.toString().padLeft(2, '0');
    final String mm = ts.minute.toString().padLeft(2, '0');
    final String ss = ts.second.toString().padLeft(2, '0');
    return '$hh:$mm:$ss';
  }

  Widget _buildStatusBanner(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final bool isOnline = _status == _ControlPlaneStatus.online;
    final bool isConnecting = _status == _ControlPlaneStatus.connecting;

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

    final String title = isOnline
        ? 'Native C++20 prismd Online · ${_apiClient.baseUrl}'
        : isConnecting
            ? 'Connecting to prismd · ${_apiClient.baseUrl}'
            : 'Native C++20 prismd Offline · ${_apiClient.baseUrl}';

    final String subtitle = isOnline
        ? 'Live data from /api/v1/profiles, /api/v1/processes, /api/v1/engines/status, and /api/v1/audit-logs/verify'
            '${_lastSyncedAt != null ? ' · synced ${_formatSyncTime(_lastSyncedAt!)}' : ''}'
        : isConnecting
            ? 'Querying /api/v1/profiles, /api/v1/processes, and /api/v1/engines/status…'
            : 'Start the native C++20 `prismd` daemon to inspect live fleet telemetry. '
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
                      title,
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
              const SizedBox(width: 8),
              if (isOnline)
                TextButton.icon(
                  onPressed: _isVerifyingAudit ? null : _verifyAuditLedger,
                  icon: _isVerifyingAudit
                      ? const SizedBox(
                          width: 14,
                          height: 14,
                          child: CircularProgressIndicator(strokeWidth: 2),
                        )
                      : Icon(
                          _auditChainValid == false
                              ? Icons.gpp_bad_outlined
                              : Icons.verified_user_outlined,
                          size: 18,
                        ),
                  label: Text(
                    _auditChainValid == null
                        ? 'Verify Chain'
                        : _auditChainValid!
                            ? 'Chain OK'
                            : 'Chain Fault',
                  ),
                ),
              const SizedBox(width: 4),
              TextButton.icon(
                onPressed: _isRefreshing
                    ? null
                    : () => _refreshLiveData(showConnecting: !isOnline),
                icon: const Icon(Icons.refresh, size: 18),
                label: Text(isOnline ? 'Refresh' : 'Retry'),
              ),
            ],
          ),
        ),
      ),
    );
  }

  Widget _buildOfflineNotice(BuildContext context, String sectionName) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(20),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: <Widget>[
            Row(
              children: <Widget>[
                Icon(Icons.portable_wifi_off_rounded, color: cs.error),
                const SizedBox(width: 10),
                Text(
                  '$sectionName unavailable while offline',
                  style: Theme.of(context).textTheme.titleMedium,
                ),
              ],
            ),
            const SizedBox(height: 8),
            Text(
              'No cached or synthetic metrics are shown. Start the native C++20 Control Plane '
              '(`prismd`) and tap Retry to load live state from ${_apiClient.baseUrl}.',
              style: Theme.of(context).textTheme.bodyMedium?.copyWith(color: cs.onSurfaceVariant),
            ),
          ],
        ),
      ),
    );
  }

  Widget _buildMetricTile(BuildContext context, String label, String value, IconData icon) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    return Expanded(
      child: Card(
        child: Padding(
          padding: const EdgeInsets.all(14),
          child: Row(
            children: <Widget>[
              Icon(icon, color: cs.primary),
              const SizedBox(width: 10),
              Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    Text(
                      value,
                      style: Theme.of(context)
                          .textTheme
                          .titleLarge
                          ?.copyWith(fontWeight: FontWeight.w700),
                    ),
                    Text(
                      label,
                      overflow: TextOverflow.ellipsis,
                      style: Theme.of(context)
                          .textTheme
                          .bodySmall
                          ?.copyWith(color: cs.onSurfaceVariant),
                    ),
                  ],
                ),
              ),
            ],
          ),
        ),
      ),
    );
  }

  Widget _buildProfilesAndCoherenceTab(BuildContext context) {
    if (_status == _ControlPlaneStatus.connecting && _enginesStatus == null) {
      return const Center(child: CircularProgressIndicator());
    }
    if (_status == _ControlPlaneStatus.offline) {
      return ListView(
        padding: const EdgeInsets.all(16),
        children: <Widget>[
          _buildOfflineNotice(context, 'Profile & Process Coherence'),
        ],
      );
    }

    final int runningCount = _processes.length;
    final int proxiedProcesses =
        _processes.where((_RunningProcessRecord p) => p.proxyPort > 0).length;
    final String chainLabel = _auditChainValid == null
        ? 'UNKNOWN'
        : _auditChainValid!
            ? 'VERIFIED'
            : 'MISMATCH';

    return ListView(
      padding: const EdgeInsets.all(16),
      children: <Widget>[
        Row(
          children: <Widget>[
            _buildMetricTile(
              context,
              'Total Profiles',
              '${_profiles.length}',
              Icons.badge_outlined,
            ),
            const SizedBox(width: 8),
            _buildMetricTile(
              context,
              'Running Processes',
              '$runningCount',
              Icons.play_circle_outline,
            ),
            const SizedBox(width: 8),
            _buildMetricTile(
              context,
              'Active Proxy Relays',
              '$proxiedProcesses',
              Icons.vpn_lock_outlined,
            ),
            const SizedBox(width: 8),
            _buildMetricTile(
              context,
              'Audit Chain${_auditPlatform != null ? ' ($_auditPlatform)' : ''}',
              chainLabel,
              Icons.verified_user_outlined,
            ),
          ],
        ),
        const SizedBox(height: 12),
        if (_profiles.isEmpty)
          const Card(
            child: ListTile(
              leading: Icon(Icons.info_outline),
              title: Text('No profiles returned by /api/v1/profiles'),
              subtitle: Text(
                'Create a profile in Prism Studio to inspect live process binding and hardware anchor coherence.',
              ),
            ),
          )
        else
          for (final _FleetProfile profile in _profiles)
            Card(
              child: Padding(
                padding: const EdgeInsets.all(14),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    Row(
                      children: <Widget>[
                        Icon(
                          profile.isRunning
                              ? Icons.check_circle_outline
                              : Icons.stop_circle_outlined,
                          color: profile.isRunning
                              ? const Color(0xFF15803D)
                              : Theme.of(context).colorScheme.onSurfaceVariant,
                        ),
                        const SizedBox(width: 10),
                        Expanded(
                          child: Text(
                            profile.name,
                            style: Theme.of(context)
                                .textTheme
                                .titleMedium
                                ?.copyWith(fontWeight: FontWeight.w600),
                          ),
                        ),
                        Chip(label: Text(profile.status.toUpperCase())),
                      ],
                    ),
                    const SizedBox(height: 8),
                    Wrap(
                      spacing: 8,
                      runSpacing: 6,
                      children: <Widget>[
                        Chip(label: Text('ID: ${profile.id}')),
                        Chip(label: Text('Engine: ${profile.engineFlavor}')),
                        Chip(label: Text('Anchor: ${profile.anchorId}')),
                        if (profile.createdAt.isNotEmpty)
                          Chip(label: Text('Created: ${profile.createdAt}')),
                        if (profile.pid != null)
                          Chip(label: Text('PID: ${profile.pid}')),
                        if (profile.proxyPort != null && profile.proxyPort! > 0)
                          Chip(label: Text('Loopback Proxy: 127.0.0.1:${profile.proxyPort}')),
                        if (profile.proxyId != null)
                          Chip(label: Text('Proxy: ${profile.proxyId}')),
                        if (profile.timezone != null)
                          Chip(label: Text('TZ: ${profile.timezone}')),
                        if (profile.locale != null)
                          Chip(label: Text('Locale: ${profile.locale}')),
                        if (profile.webrtcPolicy != null)
                          Chip(label: Text('WebRTC: ${profile.webrtcPolicy}')),
                        if (profile.tlsJa4Profile != null)
                          Chip(label: Text('JA4: ${profile.tlsJa4Profile}')),
                      ],
                    ),
                  ],
                ),
              ),
            ),
      ],
    );
  }

  Widget _buildEnginesAndFleetTab(BuildContext context) {
    if (_status == _ControlPlaneStatus.connecting && _enginesStatus == null) {
      return const Center(child: CircularProgressIndicator());
    }
    if (_status == _ControlPlaneStatus.offline || _enginesStatus == null) {
      return ListView(
        padding: const EdgeInsets.all(16),
        children: <Widget>[
          _buildOfflineNotice(context, 'Native Engine Registry & Fleet Status'),
        ],
      );
    }

    final _EnginesStatusSnapshot engines = _enginesStatus!;

    return ListView(
      padding: const EdgeInsets.all(16),
      children: <Widget>[
        Row(
          children: <Widget>[
            _buildMetricTile(
              context,
              'Native C++20 Enforcement',
              engines.stockChromeFaking ? 'DISABLED' : 'ENFORCED',
              Icons.memory_rounded,
            ),
            const SizedBox(width: 8),
            _buildMetricTile(
              context,
              'C++20 Modules',
              engines.maxCppModules > 0 ? '${engines.maxCppModules}' : '—',
              Icons.extension_outlined,
            ),
            const SizedBox(width: 8),
            _buildMetricTile(
              context,
              'Registered Binaries',
              '${engines.installedCount}',
              Icons.inventory_2_outlined,
            ),
            const SizedBox(width: 8),
            _buildMetricTile(
              context,
              'SHA-256 Verified',
              '${engines.verifiedCount}/${engines.engines.length}',
              Icons.verified_outlined,
            ),
          ],
        ),
        const SizedBox(height: 12),
        if (engines.engines.isEmpty)
          const Card(
            child: ListTile(
              leading: Icon(Icons.warning_amber_rounded),
              title: Text('No custom native browser binaries registered'),
              subtitle: Text(
                'GET /api/v1/engines/status returned an empty engines list. '
                'Register a SHA-256 verified Chromium or Gecko binary via /api/v1/engines/register before launching profiles.',
              ),
            ),
          )
        else
          for (final _InstalledEngineRecord rec in engines.engines)
            Card(
              child: Padding(
                padding: const EdgeInsets.all(14),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    Row(
                      children: <Widget>[
                        Icon(
                          rec.integrityValid
                              ? Icons.verified_rounded
                              : Icons.error_outline_rounded,
                          color: rec.integrityValid
                              ? const Color(0xFF15803D)
                              : Theme.of(context).colorScheme.error,
                        ),
                        const SizedBox(width: 10),
                        Expanded(
                          child: Text(
                            '${rec.engine} · ${rec.version}',
                            style: Theme.of(context)
                                .textTheme
                                .titleMedium
                                ?.copyWith(fontWeight: FontWeight.w600),
                          ),
                        ),
                        Chip(
                          label: Text(rec.integrityValid ? 'SHA-256 VERIFIED' : 'INTEGRITY MISMATCH'),
                        ),
                      ],
                    ),
                    const SizedBox(height: 8),
                    if (rec.sha256 != null)
                      Text(
                        'SHA-256: ${rec.sha256}',
                        style: const TextStyle(fontFamily: 'monospace', fontSize: 12),
                      ),
                    if (rec.binaryPath != null)
                      Padding(
                        padding: const EdgeInsets.only(top: 4),
                        child: Text(
                          'Binary: ${rec.binaryPath}',
                          style: const TextStyle(fontFamily: 'monospace', fontSize: 12),
                        ),
                      ),
                    if (rec.cppModules != null)
                      Padding(
                        padding: const EdgeInsets.only(top: 4),
                        child: Text('C++20 Modules Reported: ${rec.cppModules}'),
                      ),
                    if (rec.errors.isNotEmpty)
                      Padding(
                        padding: const EdgeInsets.only(top: 6),
                        child: Text(
                          'Integrity errors: ${rec.errors.join(', ')}',
                          style: TextStyle(color: Theme.of(context).colorScheme.error),
                        ),
                      ),
                  ],
                ),
              ),
            ),
      ],
    );
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text('Prism Studio · Fleet & Coherence Inspector'),
        actions: <Widget>[
          IconButton(
            tooltip: 'Refresh live telemetry',
            onPressed: _isRefreshing ? null : () => _refreshLiveData(),
            icon: const Icon(Icons.refresh),
          ),
        ],
        bottom: TabBar(
          controller: _tabs,
          tabs: const <Widget>[
            Tab(
              icon: Icon(Icons.verified_user_outlined),
              text: 'Profiles & Coherence',
            ),
            Tab(
              icon: Icon(Icons.hub_outlined),
              text: 'Engines & Fleet Status',
            ),
          ],
        ),
      ),
      body: Column(
        children: <Widget>[
          _buildStatusBanner(context),
          Expanded(
            child: TabBarView(
              controller: _tabs,
              children: <Widget>[
                _buildProfilesAndCoherenceTab(context),
                _buildEnginesAndFleetTab(context),
              ],
            ),
          ),
        ],
      ),
    );
  }
}
