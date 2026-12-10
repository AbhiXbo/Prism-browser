// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.8 — Live Profile Migrator & Native Loopback Proxy Relay Pool (C++20 prismd)
// Zero third-party Dart dependencies (Flutter SDK + dart:convert + PrismApiClient).

import 'dart:convert';

import 'package:flutter/material.dart';

import '../core/api/prism_api_client.dart';

enum _DaemonConnectionState { checking, online, offline }

/// Combined screen mounted in StudioShellScreen for profile JSON migration
/// (`POST /api/v1/profiles`) and C++20 loopback HTTP/SOCKS5 RFC 1929 proxy relay
/// management (`/api/v1/proxies`, `/api/v1/proxies/start`, `/api/v1/proxies/stop`).
class MigratorAndPoolScreen extends StatefulWidget {
  const MigratorAndPoolScreen({super.key, this.apiClient});

  final PrismApiClient? apiClient;

  @override
  State<MigratorAndPoolScreen> createState() => _MigratorAndPoolScreenState();
}

class _MigratorAndPoolScreenState extends State<MigratorAndPoolScreen> {
  late final PrismApiClient _client;
  _DaemonConnectionState _connState = _DaemonConnectionState.checking;
  String? _connError;
  int _profileCount = 0;
  List<Map<String, dynamic>> _relays = const <Map<String, dynamic>>[];

  @override
  void initState() {
    super.initState();
    _client = widget.apiClient ?? PrismApiClient();
    _refreshControlPlane();
  }

  static List<Map<String, dynamic>> _extractRelays(Map<String, dynamic> res) {
    final dynamic raw = res['relays'] ?? res['proxies'];
    return raw is List
        ? raw.whereType<Map<String, dynamic>>().toList()
        : <Map<String, dynamic>>[];
  }

  Future<void> _refreshControlPlane() async {
    setState(() {
      _connState = _DaemonConnectionState.checking;
      _connError = null;
    });
    try {
      final List<Map<String, dynamic>> results =
          await Future.wait<Map<String, dynamic>>([
        _client.listProfiles(),
        _client.listProxies(),
      ]);
      final dynamic profilesRaw = results[0]['profiles'];
      final List<Map<String, dynamic>> parsedRelays = _extractRelays(results[1]);
      if (!mounted) return;
      setState(() {
        _connState = _DaemonConnectionState.online;
        _profileCount = profilesRaw is List ? profilesRaw.length : 0;
        _relays = parsedRelays;
        _connError = null;
      });
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _connState = _DaemonConnectionState.offline;
        _connError = e.toString();
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    final ColorScheme scheme = Theme.of(context).colorScheme;
    final bool isOnline = _connState == _DaemonConnectionState.online;
    final bool isChecking = _connState == _DaemonConnectionState.checking;

    final Color statusColor = isOnline
        ? const Color(0xFF16A34A)
        : (isChecking ? scheme.primary : scheme.error);
    final String statusLabel = isOnline
        ? 'C++20 prismd Online (${_client.baseUrl}) • $_profileCount profiles • ${_relays.length} relays'
        : isChecking
            ? 'Checking C++20 prismd (${_client.baseUrl})...'
            : 'C++20 prismd Offline (${_client.baseUrl})';

    return ListView(
      padding: const EdgeInsets.all(20),
      children: [
        Card(
          child: Padding(
            padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 12),
            child: Row(
              children: [
                Icon(
                  isOnline
                      ? Icons.cloud_done_outlined
                      : (isChecking ? Icons.sync : Icons.cloud_off_outlined),
                  color: statusColor,
                ),
                const SizedBox(width: 12),
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      Text(
                        statusLabel,
                        style: Theme.of(context).textTheme.titleSmall?.copyWith(
                              color: statusColor,
                              fontWeight: FontWeight.w600,
                            ),
                      ),
                      if (_connError != null)
                        Padding(
                          padding: const EdgeInsets.only(top: 2),
                          child: Text(
                            _connError!,
                            maxLines: 2,
                            overflow: TextOverflow.ellipsis,
                            style: Theme.of(context)
                                .textTheme
                                .bodySmall
                                ?.copyWith(color: scheme.error),
                          ),
                        ),
                    ],
                  ),
                ),
                const SizedBox(width: 8),
                OutlinedButton.icon(
                  onPressed: isChecking ? null : _refreshControlPlane,
                  icon: const Icon(Icons.refresh, size: 18),
                  label: const Text('Refresh'),
                ),
              ],
            ),
          ),
        ),
        const SizedBox(height: 16),
        ProfileMigratorPanel(
          apiClient: _client,
          onImported: _refreshControlPlane,
        ),
        const SizedBox(height: 16),
        GeoProxyPoolPanel(
          apiClient: _client,
          initialProxies: _relays,
          onPoolUpdated: _refreshControlPlane,
        ),
      ],
    );
  }
}

class ProfileMigratorPanel extends StatefulWidget {
  const ProfileMigratorPanel({
    super.key,
    this.apiClient,
    this.onMigrate,
    this.onImported,
  });

  final PrismApiClient? apiClient;
  final Future<Map<String, dynamic>> Function(String rawJson)? onMigrate;
  final VoidCallback? onImported;

  @override
  State<ProfileMigratorPanel> createState() => _ProfileMigratorPanelState();
}

class _ProfileMigratorPanelState extends State<ProfileMigratorPanel> {
  late final PrismApiClient _client;
  final TextEditingController _jsonCtrl = TextEditingController();

  _DaemonConnectionState _connState = _DaemonConnectionState.checking;
  int? _persistedProfileCount;
  bool _busy = false;
  String? _statusMessage;
  bool _statusIsError = false;

  Map<String, int> _detectedSources = const <String, int>{};
  int? _previewTotal;
  int? _remediationsCount;
  int? _importedCount;
  List<Map<String, dynamic>> _previewItems = const <Map<String, dynamic>>[];

  @override
  void initState() {
    super.initState();
    _client = widget.apiClient ?? PrismApiClient();
    _probeProfilesEndpoint();
  }

  @override
  void dispose() {
    _jsonCtrl.dispose();
    super.dispose();
  }

  Future<void> _probeProfilesEndpoint() async {
    setState(() => _connState = _DaemonConnectionState.checking);
    try {
      final Map<String, dynamic> res = await _client.listProfiles();
      final dynamic profiles = res['profiles'];
      if (!mounted) return;
      setState(() {
        _connState = _DaemonConnectionState.online;
        _persistedProfileCount = profiles is List ? profiles.length : 0;
      });
    } catch (_) {
      if (!mounted) return;
      setState(() {
        _connState = _DaemonConnectionState.offline;
      });
    }
  }

  dynamic _parseInputJson() {
    final String text = _jsonCtrl.text.trim();
    if (text.isEmpty) {
      setState(() {
        _statusIsError = true;
        _statusMessage = 'Paste a profile JSON export first.';
      });
      return null;
    }
    try {
      return jsonDecode(text);
    } catch (e) {
      setState(() {
        _statusIsError = true;
        _statusMessage = 'Invalid JSON syntax: $e';
      });
      return null;
    }
  }

  String _detectSourceFormat(Map<String, dynamic> raw) {
    if (raw.containsKey('user_id') && raw.containsKey('fingerprint_config')) {
      return 'adspower';
    }
    if (raw.containsKey('webGLMetadata') || raw.containsKey('navigator')) {
      return 'gologin';
    }
    if (raw.containsKey('uuid') && raw.containsKey('fingerprint')) {
      return 'octo';
    }
    if (raw.containsKey('anchor_id') || raw.containsKey('engine_flavor')) {
      return 'prism';
    }
    return 'generic';
  }

  List<Map<String, dynamic>> _normalizeEntries(dynamic decoded) {
    final List<Map<String, dynamic>> rawEntries = <Map<String, dynamic>>[];
    if (decoded is List) {
      rawEntries.addAll(decoded.whereType<Map<String, dynamic>>());
    } else if (decoded is Map<String, dynamic>) {
      if (decoded['profiles'] is List) {
        rawEntries.addAll(
          (decoded['profiles'] as List).whereType<Map<String, dynamic>>(),
        );
      } else {
        rawEntries.add(decoded);
      }
    }

    final List<Map<String, dynamic>> normalized = <Map<String, dynamic>>[];
    for (int i = 0; i < rawEntries.length; i++) {
      final Map<String, dynamic> entry = rawEntries[i];
      final String sourceFormat = _detectSourceFormat(entry);
      final List<String> remediations = <String>[];

      final String name = (entry['name'] ??
              entry['title'] ??
              entry['profile_name'] ??
              'Migrated Profile #${i + 1}')
          .toString()
          .trim();

      String anchorId = (entry['anchor_id'] ?? '').toString().trim();
      if (anchorId.isEmpty) {
        anchorId = 'desktop-win11-rtx3060';
        remediations.add('assigned_default_hardware_anchor');
      }

      String engineFlavor = (entry['engine_flavor'] ??
              entry['engine'] ??
              entry['browser_type'] ??
              'chromium')
          .toString()
          .toLowerCase();
      if (engineFlavor != 'chromium' && engineFlavor != 'gecko') {
        engineFlavor = engineFlavor.contains('firefox') ||
                engineFlavor.contains('gecko')
            ? 'gecko'
            : 'chromium';
        remediations.add('normalized_engine_flavor');
      }

      final List<String> tags = <String>[];
      if (entry['tags'] is List) {
        for (final dynamic t in (entry['tags'] as List)) {
          final String s = t.toString().trim();
          if (s.isNotEmpty) tags.add(s);
        }
      }
      if (!tags.contains('migrated')) {
        tags.add('migrated');
      }

      final String? groupName =
          entry['group_name']?.toString() ?? entry['group']?.toString();
      final String? notes = entry['notes']?.toString();
      final String? proxyId = entry['proxy_id']?.toString();

      Map<String, dynamic>? fingerprint;
      if (entry['fingerprint'] is Map<String, dynamic>) {
        fingerprint = Map<String, dynamic>.from(
          entry['fingerprint'] as Map<String, dynamic>,
        );
      } else if (entry['webGLMetadata'] is Map<String, dynamic>) {
        fingerprint = <String, dynamic>{
          'webgl': Map<String, dynamic>.from(
            entry['webGLMetadata'] as Map<String, dynamic>,
          ),
        };
        remediations.add('mapped_webgl_metadata_to_native_fingerprint');
      }

      if (entry.containsKey('init_scripts') || entry.containsKey('js_hooks')) {
        remediations.add('stripped_js_injection_fields_native_cpp20_only');
      }

      normalized.add(<String, dynamic>{
        'name': name.isEmpty ? 'Migrated Profile #${i + 1}' : name,
        'anchor_id': anchorId,
        'engine_flavor': engineFlavor,
        'tags': tags,
        'group_name': groupName,
        'notes': notes,
        'proxy_id': proxyId,
        'fingerprint': fingerprint,
        'source_format': sourceFormat,
        'remediations': remediations,
      });
    }
    return normalized;
  }

  Map<String, dynamic> _buildLocalSummary(List<Map<String, dynamic>> items) {
    final Map<String, int> sources = <String, int>{};
    int totalRemediations = 0;
    for (final Map<String, dynamic> item in items) {
      final String src = (item['source_format'] ?? 'generic').toString();
      sources[src] = (sources[src] ?? 0) + 1;
      if (item['remediations'] is List) {
        totalRemediations += (item['remediations'] as List).length;
      }
    }
    return <String, dynamic>{
      'sources': sources,
      'total': items.length,
      'total_remediations': totalRemediations,
      'items': items,
    };
  }

  void _applySummary(Map<String, dynamic> summary) {
    final Map<String, int> sources = <String, int>{};
    final dynamic rawSources = summary['sources'];
    if (rawSources is Map) {
      for (final MapEntry<dynamic, dynamic> entry in rawSources.entries) {
        final int count =
            (entry.value is num) ? (entry.value as num).toInt() : 0;
        sources[entry.key.toString()] = count;
      }
    }
    final dynamic rawItems = summary['items'];
    final List<Map<String, dynamic>> items = rawItems is List
        ? rawItems.whereType<Map<String, dynamic>>().toList()
        : <Map<String, dynamic>>[];

    _detectedSources = sources;
    _previewTotal = (summary['total'] as num?)?.toInt() ?? items.length;
    _remediationsCount = (summary['total_remediations'] as num?)?.toInt() ?? 0;
    _previewItems = items;
  }

  Future<void> _runPreview() async {
    final dynamic decoded = _parseInputJson();
    if (decoded == null) return;

    final List<Map<String, dynamic>> normalized = _normalizeEntries(decoded);
    if (normalized.isEmpty) {
      setState(() {
        _statusIsError = true;
        _statusMessage =
            'No profile objects found. Provide a JSON object, array, or {"profiles": [...]}.';
      });
      return;
    }

    final Map<String, dynamic> summary = _buildLocalSummary(normalized);
    setState(() {
      _applySummary(summary);
      _importedCount = null;
      _statusIsError = false;
      _statusMessage =
          'Preview complete: ${_previewTotal ?? 0} profile(s) normalized for POST /api/v1/profiles (${_remediationsCount ?? 0} remediation(s)).';
    });
  }

  Future<void> _runImport() async {
    final dynamic decoded = _parseInputJson();
    if (decoded == null) return;

    final List<Map<String, dynamic>> normalized = _normalizeEntries(decoded);
    if (normalized.isEmpty) {
      setState(() {
        _statusIsError = true;
        _statusMessage =
            'No profile objects found. Provide a JSON object, array, or {"profiles": [...]}.';
      });
      return;
    }

    setState(() {
      _busy = true;
      _statusIsError = false;
      _statusMessage =
          'Persisting ${normalized.length} profile(s) via POST /api/v1/profiles...';
    });

    try {
      int imported = 0;
      Map<String, dynamic> summary = _buildLocalSummary(normalized);

      if (widget.onMigrate != null) {
        final Map<String, dynamic> res =
            await widget.onMigrate!(_jsonCtrl.text.trim());
        if (res['summary'] is Map<String, dynamic>) {
          summary = res['summary'] as Map<String, dynamic>;
        }
        imported = (res['imported'] as num?)?.toInt() ??
            (res['profiles'] is List
                ? (res['profiles'] as List).length
                : normalized.length);
      } else {
        for (final Map<String, dynamic> item in normalized) {
          await _client.createProfile(
            name: item['name'].toString(),
            anchorId: item['anchor_id'].toString(),
            engineFlavor: item['engine_flavor'].toString(),
            tags: (item['tags'] as List).map((e) => e.toString()).toList(),
            groupName: item['group_name']?.toString(),
            notes: item['notes']?.toString(),
            proxyId: item['proxy_id']?.toString(),
            fingerprint: item['fingerprint'] as Map<String, dynamic>?,
          );
          imported++;
        }
      }

      int? updatedTotalProfiles;
      try {
        final Map<String, dynamic> listRes = await _client.listProfiles();
        if (listRes['profiles'] is List) {
          updatedTotalProfiles = (listRes['profiles'] as List).length;
        }
      } catch (_) {
        // Non-fatal; keep existing count if follow-up probe fails
      }

      if (!mounted) return;
      setState(() {
        _connState = _DaemonConnectionState.online;
        _applySummary(summary);
        _importedCount = imported;
        if (updatedTotalProfiles != null) {
          _persistedProfileCount = updatedTotalProfiles;
        }
        _statusIsError = false;
        _statusMessage =
            'Persisted $imported profile(s) into C++20 prismd${updatedTotalProfiles != null ? ' ($updatedTotalProfiles total persisted)' : ''}.';
      });
      widget.onImported?.call();
    } catch (e) {
      if (!mounted) return;
      setState(() {
        if (e is! PrismApiException) {
          _connState = _DaemonConnectionState.offline;
        }
        _statusIsError = true;
        _statusMessage =
            'Import failed (${_client.baseUrl}/api/v1/profiles): $e';
      });
    } finally {
      if (mounted) {
        setState(() => _busy = false);
      }
    }
  }

  @override
  Widget build(BuildContext context) {
    final ColorScheme scheme = Theme.of(context).colorScheme;
    final bool isOnline = _connState == _DaemonConnectionState.online;

    return Card(
      child: Padding(
        padding: const EdgeInsets.all(20),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                Expanded(
                  child: Text(
                    '1-Click Profile Migrator',
                    style: Theme.of(context).textTheme.titleLarge,
                  ),
                ),
                Chip(
                  avatar: Icon(
                    isOnline ? Icons.check_circle_outline : Icons.wifi_off,
                    size: 16,
                    color: isOnline ? const Color(0xFF16A34A) : scheme.error,
                  ),
                  label: Text(
                    isOnline
                        ? 'Online${_persistedProfileCount != null ? ' • $_persistedProfileCount profiles' : ''}'
                        : (_connState == _DaemonConnectionState.checking
                            ? 'Connecting...'
                            : 'Offline'),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 6),
            Text(
              'Paste JSON exported from AdsPower, GoLogin, Octo, Multilogin, or Prism profiles. Profiles are normalized for native C++20 isolation (zero JS injection) and persisted live via POST /api/v1/profiles.',
              style: Theme.of(context)
                  .textTheme
                  .bodySmall
                  ?.copyWith(color: scheme.onSurfaceVariant),
            ),
            const SizedBox(height: 12),
            Wrap(
              spacing: 8,
              runSpacing: 8,
              children: [
                if (_detectedSources.isEmpty)
                  const Chip(
                    avatar: Icon(Icons.auto_fix_high, size: 16),
                    label: Text('Client-side normalize → POST /api/v1/profiles'),
                  )
                else
                  for (final MapEntry<String, int> entry
                      in _detectedSources.entries)
                    Chip(
                      avatar: const Icon(Icons.auto_fix_high, size: 16),
                      label: Text('${entry.key}: ${entry.value}'),
                    ),
                if (_remediationsCount != null)
                  Chip(
                    avatar: const Icon(Icons.verified_outlined, size: 16),
                    label: Text('Remediations: $_remediationsCount'),
                  ),
                if (_importedCount != null)
                  Chip(
                    backgroundColor:
                        const Color(0xFF16A34A).withValues(alpha: 0.15),
                    label: Text('Persisted: $_importedCount profile(s)'),
                  ),
              ],
            ),
            const SizedBox(height: 12),
            TextField(
              controller: _jsonCtrl,
              maxLines: 8,
              decoration: const InputDecoration(
                border: OutlineInputBorder(),
                hintText:
                    '{"name": "EU Finance Ops", "anchor_id": "desktop-win11-rtx3060", "engine_flavor": "chromium"}',
              ),
            ),
            const SizedBox(height: 12),
            Wrap(
              spacing: 12,
              runSpacing: 8,
              crossAxisAlignment: WrapCrossAlignment.center,
              children: [
                OutlinedButton.icon(
                  onPressed: _busy ? null : _runPreview,
                  icon: const Icon(Icons.preview_outlined),
                  label: const Text('Preview Migration'),
                ),
                FilledButton.icon(
                  onPressed: _busy ? null : _runImport,
                  icon: const Icon(Icons.download_done),
                  label: const Text('Import & Persist'),
                ),
                if (_busy)
                  const SizedBox(
                    width: 18,
                    height: 18,
                    child: CircularProgressIndicator(strokeWidth: 2),
                  ),
              ],
            ),
            if (_statusMessage != null) ...[
              const SizedBox(height: 10),
              Text(
                _statusMessage!,
                style: Theme.of(context).textTheme.bodySmall?.copyWith(
                      color: _statusIsError ? scheme.error : scheme.onSurface,
                    ),
              ),
            ],
            if (_previewItems.isNotEmpty) ...[
              const SizedBox(height: 14),
              Text(
                'Normalized Profiles (${_previewItems.length})',
                style: Theme.of(context).textTheme.titleSmall,
              ),
              const SizedBox(height: 6),
              for (final Map<String, dynamic> item in _previewItems.take(8))
                ListTile(
                  dense: true,
                  contentPadding: EdgeInsets.zero,
                  leading: const Icon(Icons.badge_outlined, size: 20),
                  title: Text(item['name']?.toString() ?? 'Unnamed'),
                  subtitle: Text(
                    'Source: ${item['source_format'] ?? 'generic'} • Anchor: ${item['anchor_id'] ?? 'default'} • Engine: ${item['engine_flavor'] ?? 'chromium'}',
                  ),
                  trailing: Text(
                    '${(item['remediations'] is List) ? (item['remediations'] as List).length : 0} fixes',
                    style: Theme.of(context).textTheme.labelSmall,
                  ),
                ),
            ],
          ],
        ),
      ),
    );
  }
}

class GeoProxyPoolPanel extends StatefulWidget {
  const GeoProxyPoolPanel({
    super.key,
    this.apiClient,
    this.initialProxies,
    this.onBulkImport,
    this.onPoolUpdated,
  });

  final PrismApiClient? apiClient;
  final List<Map<String, dynamic>>? initialProxies;
  final Future<void> Function(String rawList, String country)? onBulkImport;
  final VoidCallback? onPoolUpdated;

  @override
  State<GeoProxyPoolPanel> createState() => _GeoProxyPoolPanelState();
}

class _GeoProxyPoolPanelState extends State<GeoProxyPoolPanel> {
  late final PrismApiClient _client;
  final TextEditingController _bulkCtrl = TextEditingController();
  String _selectedCountry = 'US';

  _DaemonConnectionState _connState = _DaemonConnectionState.checking;
  bool _busy = false;
  String? _statusMessage;
  bool _statusIsError = false;
  List<Map<String, dynamic>> _relays = const <Map<String, dynamic>>[];

  @override
  void initState() {
    super.initState();
    _client = widget.apiClient ?? PrismApiClient();
    if (widget.initialProxies != null) {
      _relays = widget.initialProxies!;
    }
    _loadRelays();
  }

  @override
  void didUpdateWidget(covariant GeoProxyPoolPanel oldWidget) {
    super.didUpdateWidget(oldWidget);
    if (widget.initialProxies != null &&
        widget.initialProxies != oldWidget.initialProxies) {
      _relays = widget.initialProxies!;
    }
  }

  @override
  void dispose() {
    _bulkCtrl.dispose();
    super.dispose();
  }

  Future<void> _loadRelays() async {
    setState(() => _connState = _DaemonConnectionState.checking);
    try {
      final Map<String, dynamic> res = await _client.listProxies();
      final dynamic raw = res['relays'] ?? res['proxies'];
      final List<Map<String, dynamic>> parsed = raw is List
          ? raw.whereType<Map<String, dynamic>>().toList()
          : <Map<String, dynamic>>[];
      if (!mounted) return;
      setState(() {
        _connState = _DaemonConnectionState.online;
        _relays = parsed;
      });
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _connState = _DaemonConnectionState.offline;
        _statusIsError = true;
        _statusMessage =
            'Proxy relay pool offline (${_client.baseUrl}/api/v1/proxies): $e';
      });
    }
  }

  Future<void> _startRelaysFromList() async {
    final String rawText = _bulkCtrl.text.trim();
    if (rawText.isEmpty) {
      setState(() {
        _statusIsError = true;
        _statusMessage = 'Paste one or more proxy URIs first.';
      });
      return;
    }

    setState(() {
      _busy = true;
      _statusIsError = false;
      _statusMessage =
          'Starting C++20 loopback relays via POST /api/v1/proxies/start...';
    });

    try {
      if (widget.onBulkImport != null) {
        await widget.onBulkImport!(rawText, _selectedCountry);
      } else {
        final List<String> lines = rawText
            .split(RegExp(r'\r?\n'))
            .map((l) => l.trim())
            .where((l) => l.isNotEmpty)
            .toList();

        int started = 0;
        int failed = 0;
        final int stamp = DateTime.now().millisecondsSinceEpoch;

        for (int i = 0; i < lines.length; i++) {
          final Uri? parsed = Uri.tryParse(lines[i]);
          if (parsed == null ||
              parsed.scheme.isEmpty ||
              parsed.host.isEmpty ||
              !parsed.hasPort) {
            failed++;
            continue;
          }

          String username = '';
          String password = '';
          if (parsed.userInfo.isNotEmpty) {
            final int sep = parsed.userInfo.indexOf(':');
            if (sep >= 0) {
              username = Uri.decodeComponent(parsed.userInfo.substring(0, sep));
              password = Uri.decodeComponent(parsed.userInfo.substring(sep + 1));
            } else {
              username = Uri.decodeComponent(parsed.userInfo);
            }
          }

          final String relayProfileId =
              'pool-${_selectedCountry.toLowerCase()}-$stamp-$i';
          await _client.startProxyRelay(
            profileId: relayProfileId,
            upstreamScheme: parsed.scheme.toLowerCase(),
            upstreamHost: parsed.host,
            upstreamPort: parsed.port,
            username: username,
            password: password,
          );
          started++;
        }

        if (!mounted) return;
        setState(() {
          _statusIsError = started == 0 && failed > 0;
          _statusMessage =
              'Started $started C++20 loopback relay(s) ($failed invalid URI line(s) skipped).';
        });
      }
      _bulkCtrl.clear();
      await _loadRelays();
      widget.onPoolUpdated?.call();
    } catch (e) {
      if (!mounted) return;
      setState(() {
        if (e is! PrismApiException) {
          _connState = _DaemonConnectionState.offline;
        }
        _statusIsError = true;
        _statusMessage = 'Start proxy relay failed: $e';
      });
    } finally {
      if (mounted) {
        setState(() => _busy = false);
      }
    }
  }

  Future<void> _stopRelay(String profileId) async {
    try {
      await _client.stopProxyRelay(profileId);
      await _loadRelays();
      widget.onPoolUpdated?.call();
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _statusIsError = true;
        _statusMessage = 'Stop proxy relay failed: $e';
      });
    }
  }

  Map<String, int> _schemeCounts() {
    final Map<String, int> counts = <String, int>{};
    for (final Map<String, dynamic> px in _relays) {
      final String scheme =
          (px['upstream_scheme'] ?? px['scheme'] ?? 'unknown')
              .toString()
              .toUpperCase();
      counts[scheme] = (counts[scheme] ?? 0) + 1;
    }
    return counts;
  }

  @override
  Widget build(BuildContext context) {
    final ColorScheme scheme = Theme.of(context).colorScheme;
    final bool isOnline = _connState == _DaemonConnectionState.online;
    final Map<String, int> counts = _schemeCounts();

    return Card(
      child: Padding(
        padding: const EdgeInsets.all(20),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: [
            Row(
              children: [
                Expanded(
                  child: Text(
                    'Native C++20 Loopback Proxy Relays (HTTP / SOCKS5 RFC 1929)',
                    style: Theme.of(context).textTheme.titleLarge,
                  ),
                ),
                Chip(
                  avatar: Icon(
                    isOnline ? Icons.public : Icons.cloud_off,
                    size: 16,
                    color: isOnline ? const Color(0xFF16A34A) : scheme.error,
                  ),
                  label: Text(
                    isOnline
                        ? '${_relays.length} active'
                        : (_connState == _DaemonConnectionState.checking
                            ? 'Loading...'
                            : 'Offline'),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 12),
            if (counts.isEmpty)
              Text(
                isOnline
                    ? 'No active loopback proxy relays. Paste upstream proxy URIs below to start relays via POST /api/v1/proxies/start.'
                    : 'Connect to C++20 prismd to manage active loopback proxy relays.',
                style: Theme.of(context)
                    .textTheme
                    .bodySmall
                    ?.copyWith(color: scheme.onSurfaceVariant),
              )
            else
              Wrap(
                spacing: 10,
                runSpacing: 10,
                children: [
                  for (final MapEntry<String, int> entry in counts.entries)
                    Chip(
                      avatar: const Icon(Icons.lan_outlined, size: 16),
                      label: Text('${entry.key}: ${entry.value}'),
                    ),
                ],
              ),
            const SizedBox(height: 16),
            Row(
              children: [
                DropdownButton<String>(
                  value: _selectedCountry,
                  items: const ['US', 'DE', 'GB', 'JP', 'IN', 'SG']
                      .map((c) => DropdownMenuItem(value: c, child: Text('Geo: $c')))
                      .toList(),
                  onChanged: (v) {
                    if (v != null) setState(() => _selectedCountry = v);
                  },
                ),
                const SizedBox(width: 12),
                FilledButton.icon(
                  onPressed: _busy ? null : _startRelaysFromList,
                  icon: const Icon(Icons.play_arrow_rounded),
                  label: const Text('Start Loopback Relays'),
                ),
              ],
            ),
            const SizedBox(height: 12),
            TextField(
              controller: _bulkCtrl,
              maxLines: 5,
              decoration: const InputDecoration(
                border: OutlineInputBorder(),
                hintText: 'socks5://user:pass@1.2.3.4:1080\nhttp://host:8080',
              ),
            ),
            if (_statusMessage != null) ...[
              const SizedBox(height: 10),
              Text(
                _statusMessage!,
                style: Theme.of(context).textTheme.bodySmall?.copyWith(
                      color: _statusIsError ? scheme.error : scheme.onSurface,
                    ),
              ),
            ],
            if (_relays.isNotEmpty) ...[
              const SizedBox(height: 12),
              for (final Map<String, dynamic> px in _relays.take(10))
                ListTile(
                  dense: true,
                  contentPadding: EdgeInsets.zero,
                  leading: const Icon(Icons.dns_outlined, size: 20),
                  title: Text(
                    '${px['local_host'] ?? '127.0.0.1'}:${px['local_port'] ?? px['port'] ?? 'n/a'} → ${(px['upstream_scheme'] ?? px['scheme'] ?? 'http').toString().toUpperCase()}',
                  ),
                  subtitle: Text(
                    'Profile: ${px['profile_id'] ?? px['id'] ?? 'n/a'} • Auth: ${px['authenticated'] == true ? 'YES' : 'NO'}',
                  ),
                  trailing: IconButton(
                    tooltip: 'Stop Proxy Relay',
                    icon: const Icon(Icons.stop_circle_outlined, size: 18),
                    onPressed: (px['profile_id'] ?? px['id']) == null
                        ? null
                        : () => _stopRelay(
                              (px['profile_id'] ?? px['id']).toString(),
                            ),
                  ),
                ),
            ],
          ],
        ),
      ),
    );
  }
}
