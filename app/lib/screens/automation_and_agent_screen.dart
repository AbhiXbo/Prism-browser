// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.8 — Live Automation, CDP & Native Engine Studio (C++20 prismd)
// Zero third-party Dart dependencies (Flutter SDK + dart:convert + PrismApiClient).
// Strict architectural invariant: native C++20 engine isolation with zero JS injection.

import 'dart:convert';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../core/api/prism_api_client.dart';

enum AutomationFramework {
  patchrightTs('Patchright (TS)'),
  playwrightTs('Playwright (TS)'),
  puppeteerTs('Puppeteer (TS)'),
  prismdCurl('prismd REST (cURL)');

  const AutomationFramework(this.label);
  final String label;
}

enum _ControlPlaneStatus { checking, online, offline }

/// Live Automation Snippet Generator, C++20 `prismd` Control Plane Agent Configs,
/// and Profile / Process / Native Engine Inspector.
/// Contains zero JS-injection toggles or script-injection controls.
class AutomationAndAgentScreen extends StatefulWidget {
  const AutomationAndAgentScreen({super.key, this.apiClient});

  final PrismApiClient? apiClient;

  @override
  State<AutomationAndAgentScreen> createState() =>
      _AutomationAndAgentScreenState();
}

class _AutomationAndAgentScreenState extends State<AutomationAndAgentScreen>
    with SingleTickerProviderStateMixin {
  late final TabController _tabs;
  late final PrismApiClient _client;

  AutomationFramework _framework = AutomationFramework.patchrightTs;
  _ControlPlaneStatus _status = _ControlPlaneStatus.checking;
  String? _connectionError;

  Map<String, dynamic>? _health;
  String _selectedClientTemplate = 'claude_desktop';

  List<Map<String, dynamic>> _profiles = const <Map<String, dynamic>>[];
  List<Map<String, dynamic>> _processes = const <Map<String, dynamic>>[];
  String? _selectedProfileId;

  Map<String, dynamic>? _enginesStatus;

  static const List<Map<String, String>> _prismdControlPlaneEndpoints =
      <Map<String, String>>[
    {
      'name': 'GET /api/v1/health',
      'description': 'Inspect C++20 prismd liveness, version, and runtime status.',
    },
    {
      'name': 'GET /api/v1/profiles',
      'description': 'List persisted hardware-anchored Prism Browser profiles.',
    },
    {
      'name': 'POST /api/v1/profiles',
      'description': 'Create a new hardware-anchored profile in C++20 prismd.',
    },
    {
      'name': 'POST /api/v1/profiles/{id}/launch',
      'description': 'Launch a SHA-256 verified native C++20 engine instance for a profile.',
    },
    {
      'name': 'GET /api/v1/processes',
      'description': 'List active native browser processes managed by prismd.',
    },
    {
      'name': 'GET /api/v1/proxies',
      'description': 'List active C++20 loopback HTTP/SOCKS5 RFC 1929 proxy relays.',
    },
    {
      'name': 'GET /api/v1/engines/status',
      'description': 'Inspect registered SHA-256 verified native Chromium & Gecko binaries.',
    },
  ];

  @override
  void initState() {
    super.initState();
    _tabs = TabController(length: 3, vsync: this);
    _client = widget.apiClient ?? PrismApiClient();
    _refreshLiveState();
  }

  @override
  void dispose() {
    _tabs.dispose();
    super.dispose();
  }

  Future<void> _refreshLiveState() async {
    setState(() {
      _status = _ControlPlaneStatus.checking;
      _connectionError = null;
    });

    try {
      final List<Map<String, dynamic>> results =
          await Future.wait<Map<String, dynamic>>([
        _client.getHealth(),
        _client.listProfiles(),
        _client.listProcesses(),
      ]);

      final Map<String, dynamic> health = results[0];
      final dynamic rawProfiles = results[1]['profiles'];
      final List<Map<String, dynamic>> parsedProfiles = rawProfiles is List
          ? rawProfiles.whereType<Map<String, dynamic>>().toList()
          : <Map<String, dynamic>>[];

      final dynamic rawProcesses = results[2]['processes'];
      final List<Map<String, dynamic>> parsedProcesses = rawProcesses is List
          ? rawProcesses.whereType<Map<String, dynamic>>().toList()
          : <Map<String, dynamic>>[];

      Map<String, dynamic>? engines;
      try {
        engines = await _client.getEnginesStatus();
      } catch (_) {
        engines = null;
      }

      if (!mounted) return;
      setState(() {
        _status = _ControlPlaneStatus.online;
        _health = health;
        _profiles = parsedProfiles;
        _processes = parsedProcesses;
        final bool selectedStillExists = _selectedProfileId != null &&
            parsedProfiles.any((p) => p['id']?.toString() == _selectedProfileId);
        if (!selectedStillExists) {
          _selectedProfileId = parsedProfiles.isNotEmpty
              ? parsedProfiles.first['id']?.toString()
              : null;
        }
        _enginesStatus = engines;
        _connectionError = null;
      });
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _status = _ControlPlaneStatus.offline;
        _connectionError = e.toString();
      });
    }
  }

  Map<String, dynamic>? get _selectedProfile {
    if (_selectedProfileId == null) return null;
    for (final Map<String, dynamic> p in _profiles) {
      if (p['id']?.toString() == _selectedProfileId) return p;
    }
    return null;
  }

  Map<String, dynamic>? _runningProcessFor(String? profileId) {
    if (profileId == null) return null;
    for (final Map<String, dynamic> proc in _processes) {
      if (proc['profile_id']?.toString() == profileId) return proc;
    }
    return null;
  }

  String _profileEngineLabel(Map<String, dynamic> profile) {
    return (profile['engine_flavor'] ?? profile['engine'] ?? 'chromium')
        .toString();
  }

  String _buildSnippet() {
    final Map<String, dynamic>? prof = _selectedProfile;
    final String profileId = prof?['id']?.toString() ?? '<profile_id>';
    final int debugPort = (prof?['debug_port'] as num?)?.toInt() ?? 9222;
    final String ws =
        'ws://127.0.0.1:$debugPort/devtools/browser/prism-$profileId';
    final String encodedId = Uri.encodeComponent(profileId);

    return switch (_framework) {
      AutomationFramework.patchrightTs =>
        "// Prism Browser v0.1.0-alpha.8 — Native C++20 Engine Isolation (Zero JS Injection)\n"
        "import { chromium } from 'patchright';\n"
        "const browser = await chromium.connectOverCDP('$ws');\n"
        "const page = browser.contexts()[0].pages()[0];\n"
        "await page.goto('https://example.com');",
      AutomationFramework.playwrightTs =>
        "// Prism Browser v0.1.0-alpha.8 — Native C++20 Engine Isolation (Zero JS Injection)\n"
        "import { chromium } from 'playwright-core';\n"
        "const browser = await chromium.connectOverCDP('$ws');\n"
        "const page = await browser.contexts()[0].newPage();\n"
        "await page.goto('https://example.com');",
      AutomationFramework.puppeteerTs =>
        "// Prism Browser v0.1.0-alpha.8 — Native C++20 Engine Isolation (Zero JS Injection)\n"
        "import puppeteer from 'puppeteer-core';\n"
        "const browser = await puppeteer.connect({ browserWSEndpoint: '$ws', defaultViewport: null });\n"
        "const page = await browser.newPage();\n"
        "await page.goto('https://example.com');",
      AutomationFramework.prismdCurl =>
        "# Prism Browser v0.1.0-alpha.8 — C++20 prismd Control Plane REST\n"
        "curl -sS -X POST '${_client.baseUrl}/api/v1/profiles/$encodedId/launch' \\\n"
        "  -H 'Content-Type: application/json' \\\n"
        "  -H 'Sec-Fetch-Site: same-origin' \\\n"
        "  -d '{}'\n\n"
        "# Inspect running native processes:\n"
        "curl -sS '${_client.baseUrl}/api/v1/processes' -H 'Sec-Fetch-Site: same-origin'",
    };
  }

  Map<String, Map<String, dynamic>> _buildAgentTemplates() {
    final String baseUrl = _client.baseUrl;
    final String version =
        _health?['version']?.toString() ?? 'v0.1.0-alpha.8';
    return <String, Map<String, dynamic>>{
      'claude_desktop': <String, dynamic>{
        'prismdControlPlane': <String, dynamic>{
          'baseUrl': baseUrl,
          'version': version,
          'transport': 'http-loopback',
          'requiredHeader': <String, String>{
            'Sec-Fetch-Site': 'same-origin',
          },
          'endpoints': <String, String>{
            'health': '$baseUrl/api/v1/health',
            'profiles': '$baseUrl/api/v1/profiles',
            'processes': '$baseUrl/api/v1/processes',
            'proxies': '$baseUrl/api/v1/proxies',
            'engines': '$baseUrl/api/v1/engines/status',
          },
        },
      },
      'cursor_agent': <String, dynamic>{
        'name': 'prismd-native-cpp20',
        'version': version,
        'env': <String, String>{
          'PRISM_CONTROL_PLANE_URL': baseUrl,
          'PRISM_ENGINE_ISOLATION': 'native-cpp20-zero-js-injection',
        },
        'healthCheck': '$baseUrl/api/v1/health',
      },
      'direct_rest': <String, dynamic>{
        'daemon': 'prismd (C++20)',
        'version': version,
        'baseUrl': baseUrl,
        'headers': <String, String>{
          'Accept': 'application/json',
          'Content-Type': 'application/json',
          'Sec-Fetch-Site': 'same-origin',
        },
        'activeProcesses': _processes.length,
        'persistedProfiles': _profiles.length,
      },
    };
  }

  String _formatJson(dynamic value) {
    if (value is String) return value;
    try {
      return const JsonEncoder.withIndent('  ').convert(value);
    } catch (_) {
      return value.toString();
    }
  }

  void _copyText(String text, String label) {
    Clipboard.setData(ClipboardData(text: text));
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(content: Text('Copied $label to clipboard.')),
    );
  }

  @override
  Widget build(BuildContext context) {
    final ColorScheme scheme = Theme.of(context).colorScheme;
    final bool isOnline = _status == _ControlPlaneStatus.online;
    final bool isChecking = _status == _ControlPlaneStatus.checking;
    final Color statusColor = isOnline
        ? const Color(0xFF16A34A)
        : (isChecking ? scheme.primary : scheme.error);

    final String snippet = _buildSnippet();
    final String daemonVersion =
        _health?['version']?.toString() ?? 'v0.1.0-alpha.8';

    return Column(
      children: [
        Padding(
          padding: const EdgeInsets.fromLTRB(20, 16, 20, 8),
          child: Row(
            children: [
              const Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: [
                    Text(
                      'Automation, CDP & Engine Studio',
                      style:
                          TextStyle(fontSize: 20, fontWeight: FontWeight.w700),
                    ),
                    Text(
                      'Live C++20 prismd (/api/v1/profiles, /api/v1/processes, /api/v1/engines/status) • Native Isolation (Zero JS Injection)',
                    ),
                  ],
                ),
              ),
              const SizedBox(width: 12),
              Chip(
                avatar: Icon(
                  isOnline
                      ? Icons.check_circle_outline
                      : (isChecking ? Icons.sync : Icons.cloud_off_outlined),
                  size: 16,
                  color: statusColor,
                ),
                label: Text(
                  isOnline
                      ? 'prismd $daemonVersion • ${_profiles.length} profiles • ${_processes.length} active'
                      : (isChecking ? 'Connecting...' : 'Offline'),
                  style: TextStyle(
                    color: statusColor,
                    fontWeight: FontWeight.w600,
                  ),
                ),
              ),
              const SizedBox(width: 8),
              IconButton(
                tooltip: 'Refresh live C++20 prismd state',
                onPressed: isChecking ? null : _refreshLiveState,
                icon: const Icon(Icons.refresh),
              ),
            ],
          ),
        ),
        if (_connectionError != null)
          Padding(
            padding: const EdgeInsets.fromLTRB(20, 0, 20, 8),
            child: Card(
              color: scheme.errorContainer,
              child: Padding(
                padding:
                    const EdgeInsets.symmetric(horizontal: 14, vertical: 10),
                child: Row(
                  children: [
                    Icon(Icons.error_outline, color: scheme.onErrorContainer),
                    const SizedBox(width: 10),
                    Expanded(
                      child: Text(
                        'C++20 prismd unreachable at ${_client.baseUrl}: $_connectionError',
                        style: TextStyle(color: scheme.onErrorContainer),
                      ),
                    ),
                    TextButton(
                      onPressed: _refreshLiveState,
                      child: const Text('Retry'),
                    ),
                  ],
                ),
              ),
            ),
          ),
        TabBar(
          controller: _tabs,
          tabs: const [
            Tab(icon: Icon(Icons.code), text: 'Automation Snippets'),
            Tab(icon: Icon(Icons.smart_toy_outlined), text: 'Agent & prismd API'),
            Tab(icon: Icon(Icons.memory), text: 'Profiles & Engines'),
          ],
        ),
        Expanded(
          child: TabBarView(
            controller: _tabs,
            children: [
              _buildSnippetsTab(context, snippet),
              _buildAgentConfigTab(context),
              _buildProfilesAndEnginesTab(context),
            ],
          ),
        ),
      ],
    );
  }

  Widget _buildSnippetsTab(BuildContext context, String snippet) {
    final Map<String, dynamic>? prof = _selectedProfile;
    final Map<String, dynamic>? runningProc =
        _runningProcessFor(prof?['id']?.toString());

    return ListView(
      padding: const EdgeInsets.all(20),
      children: [
        Card(
          child: Padding(
            padding: const EdgeInsets.all(14),
            child: Row(
              children: [
                const Icon(Icons.layers_outlined),
                const SizedBox(width: 12),
                Expanded(
                  child: _profiles.isEmpty
                      ? Text(
                          _status == _ControlPlaneStatus.online
                              ? 'No persisted profiles found in /api/v1/profiles. Create or import a profile to bind a live CDP endpoint.'
                              : 'C++20 prismd offline — connect to bind a real profile from /api/v1/profiles.',
                        )
                      : DropdownButton<String>(
                          isExpanded: true,
                          value: _selectedProfileId,
                          items: _profiles
                              .map(
                                (p) => DropdownMenuItem<String>(
                                  value: p['id']?.toString(),
                                  child: Text(
                                    '${p['name'] ?? p['id']} (${_profileEngineLabel(p)} • ${_runningProcessFor(p['id']?.toString()) != null ? 'running' : (p['status'] ?? 'stopped')})',
                                  ),
                                ),
                              )
                              .toList(),
                          onChanged: (v) =>
                              setState(() => _selectedProfileId = v),
                        ),
                ),
                if (prof != null) ...[
                  const SizedBox(width: 12),
                  Chip(
                    label: Text(
                      runningProc != null
                          ? 'PID ${runningProc['pid'] ?? 'n/a'}'
                          : (prof['debug_port'] != null
                              ? 'CDP :${prof['debug_port']}'
                              : 'Stopped'),
                    ),
                  ),
                ],
              ],
            ),
          ),
        ),
        const SizedBox(height: 14),
        SegmentedButton<AutomationFramework>(
          segments: AutomationFramework.values
              .map((f) => ButtonSegment(value: f, label: Text(f.label)))
              .toList(),
          selected: {_framework},
          onSelectionChanged: (s) => setState(() => _framework = s.first),
        ),
        const SizedBox(height: 14),
        Card(
          child: Padding(
            padding: const EdgeInsets.all(16),
            child: SelectableText(
              snippet,
              style: const TextStyle(fontFamily: 'monospace', fontSize: 13),
            ),
          ),
        ),
        const SizedBox(height: 12),
        Align(
          alignment: Alignment.centerLeft,
          child: FilledButton.icon(
            onPressed: () =>
                _copyText(snippet, '${_framework.label} snippet'),
            icon: const Icon(Icons.copy),
            label: const Text('Copy Automation Snippet'),
          ),
        ),
      ],
    );
  }

  Widget _buildAgentConfigTab(BuildContext context) {
    final Map<String, Map<String, dynamic>> templates = _buildAgentTemplates();
    final List<String> keys = templates.keys.toList();
    final String activeKey = templates.containsKey(_selectedClientTemplate)
        ? _selectedClientTemplate
        : keys.first;
    final String formattedConfig = _formatJson(templates[activeKey]);

    return ListView(
      padding: const EdgeInsets.all(20),
      children: [
        Card(
          child: Padding(
            padding: const EdgeInsets.all(16),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  'C++20 prismd Agent Client Templates (${_client.baseUrl})',
                  style: Theme.of(context).textTheme.titleMedium,
                ),
                const SizedBox(height: 8),
                Wrap(
                  spacing: 8,
                  runSpacing: 8,
                  children: [
                    for (final String key in keys)
                      ChoiceChip(
                        label: Text(key),
                        selected: key == activeKey,
                        onSelected: (_) =>
                            setState(() => _selectedClientTemplate = key),
                      ),
                  ],
                ),
                const SizedBox(height: 12),
                Container(
                  width: double.infinity,
                  padding: const EdgeInsets.all(14),
                  decoration: BoxDecoration(
                    color: Theme.of(context).colorScheme.surfaceContainerHighest,
                    borderRadius: BorderRadius.circular(8),
                  ),
                  child: SelectableText(
                    formattedConfig,
                    style:
                        const TextStyle(fontFamily: 'monospace', fontSize: 12.5),
                  ),
                ),
                const SizedBox(height: 10),
                FilledButton.icon(
                  onPressed: () =>
                      _copyText(formattedConfig, '$activeKey prismd config'),
                  icon: const Icon(Icons.copy),
                  label: Text('Copy $activeKey Config'),
                ),
              ],
            ),
          ),
        ),
        const SizedBox(height: 14),
        Text(
          'Live C++20 prismd Control Plane Endpoints (/api/v1/*)',
          style: Theme.of(context).textTheme.titleMedium,
        ),
        const SizedBox(height: 8),
        for (final Map<String, String> endpoint in _prismdControlPlaneEndpoints)
          Card(
            child: ListTile(
              leading: const Icon(Icons.terminal),
              title: Text(endpoint['name'] ?? ''),
              subtitle: Text(endpoint['description'] ?? ''),
              trailing: Chip(
                label: Text(
                  _status == _ControlPlaneStatus.online ? 'READY' : 'OFFLINE',
                ),
              ),
            ),
          ),
      ],
    );
  }

  Widget _buildProfilesAndEnginesTab(BuildContext context) {
    final dynamic installedRaw =
        _enginesStatus?['installed'] ?? _enginesStatus?['engines'];
    final List<dynamic> installedEngines =
        installedRaw is List ? installedRaw : const <dynamic>[];
    final int? requiredModules =
        (_enginesStatus?['required_cpp20_modules'] as num?)?.toInt();

    return ListView(
      padding: const EdgeInsets.all(20),
      children: [
        Text(
          'Native C++20 Engine Registry (/api/v1/engines/status)',
          style: Theme.of(context).textTheme.titleMedium,
        ),
        const SizedBox(height: 8),
        if (_enginesStatus == null)
          Card(
            child: ListTile(
              leading: const Icon(Icons.cloud_off_outlined),
              title: const Text('Engine status unavailable'),
              subtitle: Text(
                _status == _ControlPlaneStatus.offline
                    ? 'C++20 prismd offline at ${_client.baseUrl}.'
                    : 'No response from /api/v1/engines/status.',
              ),
            ),
          )
        else ...[
          Card(
            child: ListTile(
              leading: const Icon(Icons.verified_user_outlined),
              title: const Text('Native C++20 Engine Enforcement'),
              subtitle: Text(
                'Native C++ only: ${_enginesStatus!['native_cpp_only'] == false ? 'NO' : 'YES'}'
                '${requiredModules != null ? ' • Required C++20 modules: $requiredModules' : ''}',
              ),
              trailing: Chip(
                label: Text('${installedEngines.length} installed'),
              ),
            ),
          ),
          if (installedEngines.isEmpty)
            const Card(
              child: ListTile(
                leading: Icon(Icons.info_outline),
                title: Text('No SHA-256 verified native browser binaries registered'),
                subtitle: Text(
                  'Register a SHA-256 verified native C++20 Chromium or Gecko build via POST /api/v1/engines/register.',
                ),
              ),
            )
          else
            for (final dynamic eng in installedEngines)
              Card(
                child: ListTile(
                  leading: const Icon(Icons.layers),
                  title: Text(
                    eng is Map
                        ? (eng['name'] ?? eng['engine'] ?? eng).toString()
                        : eng.toString(),
                  ),
                  subtitle: eng is Map &&
                          (eng['binary_path'] ?? eng['path']) != null
                      ? Text((eng['binary_path'] ?? eng['path']).toString())
                      : null,
                  trailing: const Chip(label: Text('VERIFIED')),
                ),
              ),
        ],
        const SizedBox(height: 16),
        Text(
          'Active Native Processes (/api/v1/processes • ${_processes.length})',
          style: Theme.of(context).textTheme.titleMedium,
        ),
        const SizedBox(height: 8),
        if (_processes.isEmpty)
          const Card(
            child: ListTile(
              leading: Icon(Icons.memory_outlined),
              title: Text('No running browser processes'),
              subtitle: Text(
                'Launch a profile via POST /api/v1/profiles/{id}/launch to inspect live process telemetry.',
              ),
            ),
          )
        else
          for (final Map<String, dynamic> proc in _processes)
            Card(
              child: ListTile(
                leading: const Icon(Icons.play_circle_outline),
                title: Text('Profile: ${proc['profile_id'] ?? 'n/a'}'),
                subtitle: Text(
                  'PID: ${proc['pid'] ?? 'n/a'}'
                  '${proc['proxy_port'] != null ? ' • Loopback Relay :${proc['proxy_port']}' : ''}',
                ),
                trailing: const Chip(label: Text('RUNNING')),
              ),
            ),
        const SizedBox(height: 16),
        Text(
          'Persisted Profiles (/api/v1/profiles • ${_profiles.length})',
          style: Theme.of(context).textTheme.titleMedium,
        ),
        const SizedBox(height: 8),
        if (_profiles.isEmpty)
          Card(
            child: ListTile(
              leading: const Icon(Icons.inbox_outlined),
              title: Text(
                _status == _ControlPlaneStatus.online
                    ? 'No profiles persisted yet'
                    : 'C++20 prismd offline',
              ),
              subtitle: Text(
                _status == _ControlPlaneStatus.online
                    ? 'Create a profile or import one via the Profile Migrator.'
                    : 'Start C++20 prismd at ${_client.baseUrl} to view profiles.',
              ),
            ),
          )
        else
          for (final Map<String, dynamic> p in _profiles)
            Card(
              child: ListTile(
                leading: Icon(
                  (_runningProcessFor(p['id']?.toString()) != null ||
                          p['status'] == 'running')
                      ? Icons.play_circle_outline
                      : Icons.stop_circle_outlined,
                ),
                title: Text(
                  p['name']?.toString() ?? p['id']?.toString() ?? 'Unnamed',
                ),
                subtitle: Text(
                  'ID: ${p['id'] ?? 'n/a'} • Anchor: ${p['anchor_id'] ?? 'default'} • Engine: ${_profileEngineLabel(p)}'
                  '${p['debug_port'] != null ? ' • CDP :${p['debug_port']}' : ''}',
                ),
                trailing: Chip(
                  label: Text(
                    (_runningProcessFor(p['id']?.toString()) != null
                            ? 'running'
                            : (p['status']?.toString() ?? 'stopped'))
                        .toUpperCase(),
                  ),
                ),
              ),
            ),
      ],
    );
  }
}
