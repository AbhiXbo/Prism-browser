// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.6 — Tamper-Evident SHA-256 Audit Ledger & Process Telemetry Screen
// Zero third-party Dart packages (dart:* and package:flutter/* only).

import 'dart:async';
import 'dart:convert';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../core/api/prism_api_client.dart';

enum _ControlPlaneLink { connecting, online, offline }

enum SiemExportFormat {
  cef(label: 'CEF'),
  rfc5424(label: 'RFC 5424'),
  jsonl(label: 'JSONL'),
  splunkHec(label: 'Splunk HEC');

  const SiemExportFormat({required this.label});
  final String label;
}

@immutable
final class AuditLedgerEntry {
  const AuditLedgerEntry({
    required this.sequence,
    required this.timestampUtc,
    required this.event,
    required this.detail,
    required this.hash,
  });

  final int sequence;
  final String timestampUtc;
  final String event;
  final String detail;
  final String hash;

  factory AuditLedgerEntry.fromJson(Map<String, dynamic> json) {
    return AuditLedgerEntry(
      sequence: json['seq'] is num ? (json['seq'] as num).toInt() : 0,
      timestampUtc: (json['timestamp_utc'] ?? '').toString(),
      event: (json['event'] ?? 'unknown').toString(),
      detail: (json['detail'] ?? '').toString(),
      hash: (json['hash'] ?? '').toString(),
    );
  }
}

@immutable
final class ActiveProcessEntry {
  const ActiveProcessEntry({
    required this.profileId,
    required this.pid,
    required this.proxyPort,
    this.profileName,
    this.engineFlavor,
    this.anchorId,
  });

  final String profileId;
  final int pid;
  final int proxyPort;
  final String? profileName;
  final String? engineFlavor;
  final String? anchorId;

  factory ActiveProcessEntry.fromJson(
    Map<String, dynamic> json,
    Map<String, Map<String, dynamic>> profilesById,
  ) {
    final String pidKey = (json['profile_id'] ?? '').toString();
    final Map<String, dynamic>? prof = profilesById[pidKey];
    return ActiveProcessEntry(
      profileId: pidKey,
      pid: json['pid'] is num ? (json['pid'] as num).toInt() : 0,
      proxyPort: json['proxy_port'] is num ? (json['proxy_port'] as num).toInt() : 0,
      profileName: prof?['name']?.toString(),
      engineFlavor: (prof?['engine_flavor'] ?? prof?['engine'])?.toString(),
      anchorId: prof?['anchor_id']?.toString(),
    );
  }
}

class SiemAndCdpScreen extends StatefulWidget {
  const SiemAndCdpScreen({super.key, this.apiClient});

  final PrismApiClient? apiClient;

  @override
  State<SiemAndCdpScreen> createState() => _SiemAndCdpScreenState();
}

class _SiemAndCdpScreenState extends State<SiemAndCdpScreen>
    with SingleTickerProviderStateMixin {
  late final PrismApiClient _apiClient = widget.apiClient ?? PrismApiClient();
  late final TabController _tabController;

  _ControlPlaneLink _link = _ControlPlaneLink.connecting;
  bool _isRefreshing = false;
  bool _isVerifying = false;
  String? _errorMessage;
  DateTime? _lastSyncedAt;

  List<AuditLedgerEntry> _ledger = const <AuditLedgerEntry>[];
  List<ActiveProcessEntry> _processes = const <ActiveProcessEntry>[];
  int _totalProfiles = 0;
  bool _chainValid = false;
  String _platform = 'unknown';
  SiemExportFormat _format = SiemExportFormat.cef;

  @override
  void initState() {
    super.initState();
    _tabController = TabController(length: 2, vsync: this);
    unawaited(_refreshAll(showConnecting: true));
  }

  @override
  void dispose() {
    _tabController.dispose();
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

  Future<void> _refreshAll({bool showConnecting = false}) async {
    if (_isRefreshing) return;
    setState(() {
      _isRefreshing = true;
      if (showConnecting || _link != _ControlPlaneLink.online) {
        _link = _ControlPlaneLink.connecting;
      }
    });

    try {
      final List<Map<String, dynamic>> results =
          await Future.wait<Map<String, dynamic>>(<Future<Map<String, dynamic>>>[
        _apiClient.auditLogs(),
        _safeVerifyAuditLogs(),
        _apiClient.listProcesses(),
        _apiClient.listProfiles(),
      ]);

      final List<AuditLedgerEntry> entries = results[0]['entries'] is List
          ? (results[0]['entries'] as List<dynamic>)
              .whereType<Map<String, dynamic>>()
              .map(AuditLedgerEntry.fromJson)
              .toList()
          : const <AuditLedgerEntry>[];

      final bool logsChainValid = results[0]['chain_valid'] == true;
      final bool verifyChainValid = results[1]['chain_valid'] == true;
      final String platform = (results[1]['platform'] ?? 'unknown').toString();

      final List<Map<String, dynamic>> rawProfiles = results[3]['profiles'] is List
          ? (results[3]['profiles'] as List<dynamic>).whereType<Map<String, dynamic>>().toList()
          : const <Map<String, dynamic>>[];
      final Map<String, Map<String, dynamic>> profilesById = <String, Map<String, dynamic>>{
        for (final Map<String, dynamic> p in rawProfiles)
          if (p['id'] != null) p['id'].toString(): p,
      };

      final List<ActiveProcessEntry> processes = results[2]['processes'] is List
          ? (results[2]['processes'] as List<dynamic>)
              .whereType<Map<String, dynamic>>()
              .map((Map<String, dynamic> m) => ActiveProcessEntry.fromJson(m, profilesById))
              .toList()
          : const <ActiveProcessEntry>[];

      if (!mounted) return;
      setState(() {
        _ledger = entries;
        _chainValid = logsChainValid && verifyChainValid;
        _platform = platform;
        _processes = processes;
        _totalProfiles = rawProfiles.length;
        _link = _ControlPlaneLink.online;
        _errorMessage = null;
        _lastSyncedAt = DateTime.now();
        _isRefreshing = false;
      });
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _ledger = const <AuditLedgerEntry>[];
        _processes = const <ActiveProcessEntry>[];
        _totalProfiles = 0;
        _chainValid = false;
        _platform = 'unknown';
        _link = _ControlPlaneLink.offline;
        _errorMessage = e.toString();
        _isRefreshing = false;
      });
    }
  }

  Future<void> _verifyChainNow() async {
    if (_link != _ControlPlaneLink.online || _isVerifying) return;
    setState(() => _isVerifying = true);
    try {
      final Map<String, dynamic> res = await _safeVerifyAuditLogs();
      final bool valid = res['chain_valid'] == true;
      final String platform = (res['platform'] ?? _platform).toString();
      if (!mounted) return;
      setState(() {
        _chainValid = valid;
        _platform = platform;
        _isVerifying = false;
      });
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(
          content: Text(
            valid
                ? 'SHA-256 audit chain verified on $platform.'
                : 'Tamper or hash mismatch detected on $platform.',
          ),
          backgroundColor: valid ? null : Theme.of(context).colorScheme.error,
        ),
      );
    } catch (e) {
      if (!mounted) return;
      setState(() => _isVerifying = false);
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(
          content: Text('Verification request failed: $e'),
          backgroundColor: Theme.of(context).colorScheme.error,
        ),
      );
    }
  }

  String _exportPayload() {
    if (_ledger.isEmpty) {
      return '// No audit entries returned by GET /api/v1/audit-logs';
    }
    switch (_format) {
      case SiemExportFormat.cef:
        return _ledger
            .map(
              (AuditLedgerEntry e) =>
                  'CEF:0|Prism|PrismBrowser|0.1.0-alpha.6|SEQ-${e.sequence}|${e.event}|3|msg=${e.detail} cs1=${e.hash}',
            )
            .join('\n');
      case SiemExportFormat.rfc5424:
        return _ledger
            .map(
              (AuditLedgerEntry e) =>
                  '<86>1 ${e.timestampUtc} prism-studio prismd ${e.sequence} ${e.event} [prism@53247 sha256="${e.hash}"] ${e.detail}',
            )
            .join('\n');
      case SiemExportFormat.jsonl:
        return _ledger
            .map(
              (AuditLedgerEntry e) => jsonEncode(<String, Object?>{
                'seq': e.sequence,
                'timestamp_utc': e.timestampUtc,
                'event': e.event,
                'detail': e.detail,
                'sha256': e.hash,
              }),
            )
            .join('\n');
      case SiemExportFormat.splunkHec:
        return _ledger
            .map(
              (AuditLedgerEntry e) => jsonEncode(<String, Object?>{
                'sourcetype': 'prism:audit:ledger',
                'event': <String, Object?>{
                  'seq': e.sequence,
                  'timestamp_utc': e.timestampUtc,
                  'event': e.event,
                  'detail': e.detail,
                  'sha256': e.hash,
                },
              }),
            )
            .join('\n');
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
    final bool isOnline = _link == _ControlPlaneLink.online;
    final bool isConnecting = _link == _ControlPlaneLink.connecting;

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
        ? 'Live data from /api/v1/audit-logs, /api/v1/audit-logs/verify, and /api/v1/processes'
            '${_lastSyncedAt != null ? ' · synced ${_formatSyncTime(_lastSyncedAt!)}' : ''}'
        : isConnecting
            ? 'Connecting to native C++20 prismd at ${_apiClient.baseUrl}…'
            : 'Start native C++20 `prismd` to inspect live audit logs and processes. '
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
                          ? 'prismd Audit & Telemetry Online · ${_apiClient.baseUrl}'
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
                    : () => _refreshAll(showConnecting: !isOnline),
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
    final String headPreview = _ledger.isEmpty
        ? 'none'
        : (_ledger.last.hash.length > 16
            ? '${_ledger.last.hash.substring(0, 16)}…'
            : _ledger.last.hash);
    final int proxiedCount =
        _processes.where((ActiveProcessEntry p) => p.proxyPort > 0).length;

    return Scaffold(
      appBar: AppBar(
        title: const Text('SIEM Audit Ledger & Live Process Telemetry'),
        actions: <Widget>[
          IconButton(
            tooltip: 'Refresh live audit and process data',
            onPressed: _isRefreshing ? null : () => _refreshAll(),
            icon: const Icon(Icons.refresh),
          ),
        ],
        bottom: TabBar(
          controller: _tabController,
          tabs: const <Widget>[
            Tab(icon: Icon(Icons.verified_user_outlined), text: 'Audit Ledger & SIEM'),
            Tab(icon: Icon(Icons.shield_outlined), text: 'Active Processes'),
          ],
        ),
      ),
      body: Column(
        children: <Widget>[
          _buildStatusBanner(context),
          Expanded(
            child: TabBarView(
              controller: _tabController,
              children: <Widget>[
                // Tab 1: Live SHA-256 Audit Ledger & SIEM Export
                ListView(
                  padding: const EdgeInsets.all(16),
                  children: <Widget>[
                    Card(
                      child: ListTile(
                        leading: Icon(
                          _link != _ControlPlaneLink.online
                              ? Icons.cloud_off_outlined
                              : _chainValid
                                  ? Icons.verified_rounded
                                  : Icons.gpp_bad_rounded,
                          color: _link != _ControlPlaneLink.online
                              ? cs.onSurfaceVariant
                              : _chainValid
                                  ? cs.primary
                                  : cs.error,
                        ),
                        title: Text(
                          _link != _ControlPlaneLink.online
                              ? 'Audit Chain Status Unavailable (Offline)'
                              : _chainValid
                                  ? 'Hash Chain Verified (SHA-256 · $_platform)'
                                  : 'Chain Integrity Mismatch Detected ($_platform)',
                        ),
                        subtitle: Text('Entries: ${_ledger.length} · Head: $headPreview'),
                        trailing: FilledButton.tonalIcon(
                          onPressed: _link == _ControlPlaneLink.online && !_isVerifying
                              ? _verifyChainNow
                              : null,
                          icon: _isVerifying
                              ? const SizedBox(
                                  width: 14,
                                  height: 14,
                                  child: CircularProgressIndicator(strokeWidth: 2),
                                )
                              : const Icon(Icons.verified_user_outlined, size: 16),
                          label: const Text('Verify'),
                        ),
                      ),
                    ),
                    const SizedBox(height: 12),
                    SegmentedButton<SiemExportFormat>(
                      segments: SiemExportFormat.values
                          .map(
                            (SiemExportFormat f) => ButtonSegment<SiemExportFormat>(
                              value: f,
                              label: Text(f.label),
                            ),
                          )
                          .toList(),
                      selected: <SiemExportFormat>{_format},
                      onSelectionChanged: (Set<SiemExportFormat> s) =>
                          setState(() => _format = s.first),
                    ),
                    const SizedBox(height: 12),
                    Card(
                      child: Padding(
                        padding: const EdgeInsets.all(12),
                        child: Column(
                          crossAxisAlignment: CrossAxisAlignment.stretch,
                          children: <Widget>[
                            Row(
                              mainAxisAlignment: MainAxisAlignment.spaceBetween,
                              children: <Widget>[
                                Text(
                                  'SIEM Export Preview (${_format.label})',
                                  style: Theme.of(context).textTheme.titleSmall,
                                ),
                                FilledButton.tonalIcon(
                                  onPressed: _ledger.isEmpty
                                      ? null
                                      : () {
                                          Clipboard.setData(
                                            ClipboardData(text: _exportPayload()),
                                          );
                                          ScaffoldMessenger.of(context).showSnackBar(
                                            SnackBar(
                                              content: Text(
                                                'Copied ${_format.label} payload to clipboard',
                                              ),
                                            ),
                                          );
                                        },
                                  icon: const Icon(Icons.copy_rounded, size: 16),
                                  label: const Text('Copy'),
                                ),
                              ],
                            ),
                            const SizedBox(height: 8),
                            SelectableText(
                              _exportPayload(),
                              style: const TextStyle(fontFamily: 'monospace', fontSize: 12),
                            ),
                          ],
                        ),
                      ),
                    ),
                    if (_ledger.isNotEmpty) ...<Widget>[
                      const SizedBox(height: 12),
                      for (final AuditLedgerEntry entry in _ledger.reversed)
                        Card(
                          child: ListTile(
                            leading: Chip(label: Text('#${entry.sequence}')),
                            title: Text(entry.event),
                            subtitle: Text(
                              '${entry.timestampUtc}\n${entry.detail}\nSHA-256: ${entry.hash}',
                              style: const TextStyle(fontFamily: 'monospace', fontSize: 11),
                            ),
                            isThreeLine: true,
                          ),
                        ),
                    ],
                  ],
                ),
                // Tab 2: Live Processes from /api/v1/processes
                ListView(
                  padding: const EdgeInsets.all(16),
                  children: <Widget>[
                    Wrap(
                      spacing: 12,
                      runSpacing: 12,
                      children: <Widget>[
                        Chip(
                          avatar: const Icon(Icons.play_circle_outline, size: 18),
                          label: Text('Running Processes: ${_processes.length}'),
                        ),
                        Chip(
                          avatar: const Icon(Icons.badge_outlined, size: 18),
                          label: Text('Total Profiles: $_totalProfiles'),
                        ),
                        Chip(
                          avatar: const Icon(Icons.vpn_lock_outlined, size: 18),
                          label: Text('Loopback Proxy Relays: $proxiedCount'),
                        ),
                      ],
                    ),
                    const SizedBox(height: 16),
                    if (_link == _ControlPlaneLink.offline)
                      const Card(
                        child: ListTile(
                          leading: Icon(Icons.cloud_off_outlined),
                          title: Text('Process telemetry unavailable while prismd is offline'),
                          subtitle: Text(
                            'Start native C++20 `prismd` and tap Retry to query /api/v1/processes.',
                          ),
                        ),
                      )
                    else if (_processes.isEmpty)
                      const Card(
                        child: ListTile(
                          leading: Icon(Icons.info_outline),
                          title: Text('No active browser processes'),
                          subtitle: Text(
                            'GET /api/v1/processes returned 0 running instances. Launch a profile to inspect live PID and proxy relay bindings.',
                          ),
                        ),
                      )
                    else
                      for (final ActiveProcessEntry proc in _processes)
                        Card(
                          child: ListTile(
                            leading: const Icon(Icons.web_asset_rounded),
                            title: Text(
                              '${proc.profileName ?? proc.profileId} (PID ${proc.pid})',
                            ),
                            subtitle: Text(
                              'Profile ID: ${proc.profileId}\n'
                              'Engine: ${proc.engineFlavor ?? 'unknown'} · Anchor: ${proc.anchorId ?? 'unassigned'} · '
                              '${proc.proxyPort > 0 ? 'Proxy 127.0.0.1:${proc.proxyPort}' : 'Direct'}',
                            ),
                            isThreeLine: true,
                          ),
                        ),
                  ],
                ),
              ],
            ),
          ),
        ],
      ),
    );
  }
}
