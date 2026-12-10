// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.8 — Visual [eN] Macro Recorder & Enterprise Security Studio (C++20 prismd)
// Zero third-party Dart dependencies (Flutter SDK + dart:convert + dart:math + PrismApiClient).
// Strict architectural invariant: native C++20 engine isolation with zero JS injection.

import 'dart:convert';
import 'dart:math';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../core/api/prism_api_client.dart';

enum MacroActionType {
  navigate('Navigate', Icons.public_rounded, false),
  click('Click', Icons.ads_click_rounded, true),
  fill('Fill', Icons.keyboard_alt_rounded, true),
  press('Key Press', Icons.keyboard_return_rounded, true),
  waitFor('Wait For', Icons.hourglass_top_rounded, true),
  extract('Extract Text', Icons.data_object_rounded, true);

  const MacroActionType(this.label, this.icon, this.requiresElementRef);
  final String label;
  final IconData icon;
  final bool requiresElementRef;
}

enum ExportFormat {
  patchrightTs('Patchright TS', 'ts'),
  playwrightTs('Playwright TS', 'ts'),
  macroJson('Macro JSON', 'json');

  const ExportFormat(this.label, this.extension);
  final String label;
  final String extension;
}

@immutable
class MacroStep {
  const MacroStep({
    required this.id,
    required this.action,
    required this.elementRef,
    required this.targetLabel,
    required this.fallbackSelector,
    this.value = '',
    this.humanDelayMs = 240,
  });

  final String id;
  final MacroActionType action;
  final String elementRef;
  final String targetLabel;
  final String fallbackSelector;
  final String value;
  final int humanDelayMs;

  Map<String, Object?> toJson(int order) => {
        'order': order,
        'id': id,
        'action': action.name,
        'elementRef': action.requiresElementRef ? elementRef : null,
        'targetLabel': targetLabel,
        'fallbackSelector': action.requiresElementRef ? fallbackSelector : null,
        'value': value.isEmpty ? null : value,
        'humanDelayMs': humanDelayMs,
      };
}

class MacroCodeExporter {
  const MacroCodeExporter._();

  static String export({
    required ExportFormat format,
    required List<MacroStep> steps,
    required bool humanizeTiming,
    required bool nativeCpp20Isolation,
    required String macroName,
    String cdpEndpoint = 'ws://127.0.0.1:9222/devtools/browser/prism-profile',
  }) {
    return switch (format) {
      ExportFormat.patchrightTs => _toTypeScriptCdp(
          packageName: 'patchright',
          steps: steps,
          humanizeTiming: humanizeTiming,
          nativeCpp20Isolation: nativeCpp20Isolation,
          macroName: macroName,
          cdpEndpoint: cdpEndpoint,
        ),
      ExportFormat.playwrightTs => _toTypeScriptCdp(
          packageName: 'playwright-core',
          steps: steps,
          humanizeTiming: humanizeTiming,
          nativeCpp20Isolation: nativeCpp20Isolation,
          macroName: macroName,
          cdpEndpoint: cdpEndpoint,
        ),
      ExportFormat.macroJson => const JsonEncoder.withIndent('  ').convert({
          'schemaVersion': 'prism.macro.v0.1.0-alpha.8',
          'name': macroName,
          'cdpEndpoint': cdpEndpoint,
          'humanizeTiming': humanizeTiming,
          'engineIsolation': nativeCpp20Isolation
              ? 'native_cpp20_zero_js_injection'
              : 'standard',
          'steps': [
            for (var i = 0; i < steps.length; i++) steps[i].toJson(i + 1),
          ],
        }),
    };
  }

  static String _esc(String s) =>
      s.replaceAll(r'\', r'\\').replaceAll("'", r"\'");

  static String _toTypeScriptCdp({
    required String packageName,
    required List<MacroStep> steps,
    required bool humanizeTiming,
    required bool nativeCpp20Isolation,
    required String macroName,
    required String cdpEndpoint,
  }) {
    final StringBuffer buf = StringBuffer()
      ..writeln(
        '// Prism Browser v0.1.0-alpha.8 — Native C++20 CDP Export ($macroName)',
      )
      ..writeln(
        '// Architectural invariant: zero JS injection; isolation is enforced in C++20 engine.',
      )
      ..writeln("import { chromium } from '$packageName';")
      ..writeln()
      ..writeln('const sleep = (ms: number): Promise<void> =>')
      ..writeln('  new Promise((resolve) => setTimeout(resolve, ms));')
      ..writeln()
      ..writeln('export async function runMacro(): Promise<void> {')
      ..writeln(
        "  const browser = await chromium.connectOverCDP('${_esc(cdpEndpoint)}');",
      )
      ..writeln(
        '  const context = browser.contexts()[0] ?? (await browser.newContext());',
      )
      ..writeln(
        '  const page = context.pages()[0] ?? (await context.newPage());',
      );
    if (nativeCpp20Isolation) {
      buf.writeln(
        '  // Hardware-anchored identity is applied natively by C++20 prismd.',
      );
    }
    for (final MacroStep s in steps) {
      final String sel = _esc(s.fallbackSelector);
      final String val = _esc(s.value);
      switch (s.action) {
        case MacroActionType.navigate:
          buf.writeln(
            "  await page.goto('$val', { waitUntil: 'domcontentloaded' });",
          );
        case MacroActionType.click:
          buf.writeln("  await page.locator('$sel').first().click();");
        case MacroActionType.fill:
          buf.writeln(
            "  await page.locator('$sel').first().pressSequentially('$val', { delay: 50 });",
          );
        case MacroActionType.press:
          buf.writeln(
            "  await page.locator('$sel').first().press('${val.isEmpty ? 'Enter' : val}');",
          );
        case MacroActionType.waitFor:
          buf.writeln(
            "  await page.locator('$sel').first().waitFor({ state: '${val.isEmpty ? 'visible' : val}' });",
          );
        case MacroActionType.extract:
          buf.writeln("  await page.locator('$sel').first().innerText();");
      }
      if (humanizeTiming && s.humanDelayMs > 0) {
        buf.writeln(
          '  await sleep(Math.round(${s.humanDelayMs} * (0.82 + Math.random() * 0.42)));',
        );
      }
    }
    buf
      ..writeln('  await browser.close();')
      ..writeln('}');
    return buf.toString();
  }
}

enum ApiKeyRole {
  viewer('Viewer', 'vw'),
  operator('Operator', 'op'),
  admin('Admin', 'adm'),
  superAdmin('Super Admin', 'sa');

  const ApiKeyRole(this.label, this.slug);
  final String label;
  final String slug;
}

enum ApiKeyTtl {
  oneDay('24h', Duration(hours: 24)),
  sevenDays('7d', Duration(days: 7)),
  thirtyDays('30d', Duration(days: 30)),
  ninetyDays('90d', Duration(days: 90));

  const ApiKeyTtl(this.label, this.duration);
  final String label;
  final Duration duration;
}

@immutable
class ScopedApiKey {
  const ScopedApiKey({
    required this.id,
    required this.name,
    required this.maskedToken,
    required this.role,
    required this.ttl,
    required this.expiresAt,
    this.revoked = false,
  });

  final String id;
  final String name;
  final String maskedToken;
  final ApiKeyRole role;
  final ApiKeyTtl ttl;
  final DateTime expiresAt;
  final bool revoked;

  ScopedApiKey revoke() => ScopedApiKey(
        id: id,
        name: name,
        maskedToken: maskedToken,
        role: role,
        ttl: ttl,
        expiresAt: expiresAt,
        revoked: true,
      );
}

class RecorderAndSsoScreen extends StatefulWidget {
  const RecorderAndSsoScreen({super.key, this.apiClient});

  final PrismApiClient? apiClient;

  @override
  State<RecorderAndSsoScreen> createState() => _RecorderAndSsoScreenState();
}

class _RecorderAndSsoScreenState extends State<RecorderAndSsoScreen>
    with SingleTickerProviderStateMixin {
  late final TabController _tabController;
  late final PrismApiClient _client;

  @override
  void initState() {
    super.initState();
    _tabController = TabController(length: 2, vsync: this);
    _client = widget.apiClient ?? PrismApiClient();
  }

  @override
  void dispose() {
    _tabController.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: const Text('Prism Studio · Recorder & Enterprise SSO (prismd)'),
        bottom: TabBar(
          controller: _tabController,
          tabs: const [
            Tab(
              icon: Icon(Icons.fiber_smart_record_rounded),
              text: 'Visual [eN] Recorder',
            ),
            Tab(
              icon: Icon(Icons.verified_user_rounded),
              text: 'Enterprise SSO & Audit Vault',
            ),
          ],
        ),
      ),
      body: TabBarView(
        controller: _tabController,
        children: [
          _MacroRecorderTab(client: _client),
          _EnterpriseSsoTab(client: _client),
        ],
      ),
    );
  }
}

class _MacroRecorderTab extends StatefulWidget {
  const _MacroRecorderTab({required this.client});

  final PrismApiClient client;

  @override
  State<_MacroRecorderTab> createState() => _MacroRecorderTabState();
}

class _MacroRecorderTabState extends State<_MacroRecorderTab> {
  ExportFormat _format = ExportFormat.patchrightTs;
  bool _humanizeTiming = true;
  bool _nativeCpp20Isolation = true;
  int _counter = 4;

  List<Map<String, dynamic>> _profiles = const <Map<String, dynamic>>[];
  String? _selectedProfileId;

  final List<MacroStep> _steps = [
    const MacroStep(
      id: 'step-1',
      action: MacroActionType.navigate,
      elementRef: '',
      targetLabel: 'Portal Login',
      fallbackSelector: '',
      value: 'https://portal.acme.corp/login',
    ),
    const MacroStep(
      id: 'step-2',
      action: MacroActionType.fill,
      elementRef: '[e4]',
      targetLabel: 'Email Field',
      fallbackSelector: 'input[type="email"]',
      value: 'ops@acme.corp',
    ),
    const MacroStep(
      id: 'step-3',
      action: MacroActionType.click,
      elementRef: '[e7]',
      targetLabel: 'Sign In Button',
      fallbackSelector: 'button[type="submit"]',
    ),
  ];

  @override
  void initState() {
    super.initState();
    _loadProfiles();
  }

  Future<void> _loadProfiles() async {
    try {
      final Map<String, dynamic> res = await widget.client.listProfiles();
      final dynamic raw = res['profiles'];
      final List<Map<String, dynamic>> parsed = raw is List
          ? raw.whereType<Map<String, dynamic>>().toList()
          : <Map<String, dynamic>>[];
      if (!mounted) return;
      setState(() {
        _profiles = parsed;
        if (_selectedProfileId == null && parsed.isNotEmpty) {
          _selectedProfileId = parsed.first['id']?.toString();
        }
      });
    } catch (_) {
      // Offline mode still allows local macro authoring and export.
    }
  }

  String get _activeCdpEndpoint {
    for (final Map<String, dynamic> p in _profiles) {
      if (p['id']?.toString() == _selectedProfileId) {
        final String id = p['id']?.toString() ?? 'profile';
        final int port = (p['debug_port'] as num?)?.toInt() ?? 9222;
        return 'ws://127.0.0.1:$port/devtools/browser/prism-$id';
      }
    }
    return 'ws://127.0.0.1:9222/devtools/browser/prism-profile';
  }

  String get _exported => MacroCodeExporter.export(
        format: _format,
        steps: _steps,
        humanizeTiming: _humanizeTiming,
        nativeCpp20Isolation: _nativeCpp20Isolation,
        macroName: 'prism_enterprise_macro',
        cdpEndpoint: _activeCdpEndpoint,
      );

  @override
  Widget build(BuildContext context) {
    final ColorScheme colors = Theme.of(context).colorScheme;
    return Padding(
      padding: const EdgeInsets.all(16),
      child: Row(
        children: [
          Expanded(
            flex: 5,
            child: Card(
              child: Column(
                children: [
                  ListTile(
                    title: const Text('Recorded [eN] Steps'),
                    trailing: FilledButton.icon(
                      onPressed: () {
                        setState(() {
                          final int idx = _counter++;
                          _steps.add(MacroStep(
                            id: 'step-$idx',
                            action: MacroActionType.click,
                            elementRef: '[e${idx * 3}]',
                            targetLabel: 'Element #$idx',
                            fallbackSelector: '[data-prism-ref="e${idx * 3}"]',
                          ));
                        });
                      },
                      icon: const Icon(Icons.add),
                      label: const Text('Add Step'),
                    ),
                  ),
                  const Divider(height: 1),
                  Expanded(
                    child: ReorderableListView.builder(
                      itemCount: _steps.length,
                      onReorder: (oldIndex, newIndex) {
                        setState(() {
                          if (newIndex > oldIndex) newIndex -= 1;
                          final MacroStep item = _steps.removeAt(oldIndex);
                          _steps.insert(newIndex, item);
                        });
                      },
                      itemBuilder: (context, index) {
                        final MacroStep s = _steps[index];
                        return ListTile(
                          key: ValueKey(s.id),
                          leading: Icon(s.action.icon, color: colors.primary),
                          title: Text(
                            '${s.action.label} ${s.elementRef} · ${s.targetLabel}',
                          ),
                          subtitle: Text(
                            s.value.isNotEmpty ? s.value : s.fallbackSelector,
                          ),
                          trailing: IconButton(
                            icon: const Icon(Icons.delete_outline),
                            onPressed: () =>
                                setState(() => _steps.removeAt(index)),
                          ),
                        );
                      },
                    ),
                  ),
                ],
              ),
            ),
          ),
          const SizedBox(width: 16),
          Expanded(
            flex: 6,
            child: Card(
              child: Padding(
                padding: const EdgeInsets.all(16),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: [
                    if (_profiles.isNotEmpty) ...[
                      DropdownButton<String>(
                        isExpanded: true,
                        value: _selectedProfileId,
                        items: _profiles
                            .map(
                              (p) => DropdownMenuItem<String>(
                                value: p['id']?.toString(),
                                child: Text(
                                  'Target Profile: ${p['name'] ?? p['id']} (${p['engine_flavor'] ?? 'chromium'})',
                                ),
                              ),
                            )
                            .toList(),
                        onChanged: (v) =>
                            setState(() => _selectedProfileId = v),
                      ),
                      const SizedBox(height: 8),
                    ],
                    Row(
                      children: [
                        SegmentedButton<ExportFormat>(
                          segments: [
                            for (final ExportFormat f in ExportFormat.values)
                              ButtonSegment(value: f, label: Text(f.label)),
                          ],
                          selected: {_format},
                          onSelectionChanged: (sel) =>
                              setState(() => _format = sel.first),
                        ),
                        const Spacer(),
                        FilledButton.tonalIcon(
                          onPressed: () {
                            Clipboard.setData(ClipboardData(text: _exported));
                            ScaffoldMessenger.of(context).showSnackBar(
                              SnackBar(
                                content: Text('Copied ${_format.label} export'),
                              ),
                            );
                          },
                          icon: const Icon(Icons.copy_rounded),
                          label: const Text('Copy'),
                        ),
                      ],
                    ),
                    const SizedBox(height: 12),
                    Wrap(
                      spacing: 12,
                      children: [
                        FilterChip(
                          label: const Text('Humanized Fitts Timing'),
                          selected: _humanizeTiming,
                          onSelected: (v) =>
                              setState(() => _humanizeTiming = v),
                        ),
                        FilterChip(
                          label: const Text('Native C++20 Isolation (Zero JS)'),
                          selected: _nativeCpp20Isolation,
                          onSelected: (v) =>
                              setState(() => _nativeCpp20Isolation = v),
                        ),
                      ],
                    ),
                    const SizedBox(height: 12),
                    Expanded(
                      child: Container(
                        padding: const EdgeInsets.all(12),
                        decoration: BoxDecoration(
                          color: colors.surfaceContainerHighest,
                          borderRadius: BorderRadius.circular(12),
                        ),
                        child: SingleChildScrollView(
                          child: SelectableText(
                            _exported,
                            style: const TextStyle(
                              fontFamily: 'monospace',
                              fontSize: 12.5,
                            ),
                          ),
                        ),
                      ),
                    ),
                  ],
                ),
              ),
            ),
          ),
        ],
      ),
    );
  }
}

class _EnterpriseSsoTab extends StatefulWidget {
  const _EnterpriseSsoTab({required this.client});

  final PrismApiClient client;

  @override
  State<_EnterpriseSsoTab> createState() => _EnterpriseSsoTabState();
}

class _EnterpriseSsoTabState extends State<_EnterpriseSsoTab> {
  final TextEditingController _issuerCtrl =
      TextEditingController(text: 'https://acme.okta.com/oauth2/default');
  final TextEditingController _clientIdCtrl =
      TextEditingController(text: 'prism-enterprise-studio');
  final TextEditingController _keyNameCtrl =
      TextEditingController(text: 'ci-automation-runner');
  final TextEditingController _vaultPassCtrl = TextEditingController();

  ApiKeyRole _selectedRole = ApiKeyRole.operator;
  ApiKeyTtl _selectedTtl = ApiKeyTtl.thirtyDays;
  final Random _rng = Random.secure();

  bool _daemonOnline = false;
  bool? _auditChainValid;
  String? _vaultSealStatus;
  bool _sealing = false;

  final List<ScopedApiKey> _keys = [
    ScopedApiKey(
      id: 'key-01',
      name: 'prod-fleet-operator',
      maskedToken: 'prism_sk_op_••••••••7f2a',
      role: ApiKeyRole.operator,
      ttl: ApiKeyTtl.thirtyDays,
      expiresAt: DateTime.now().add(const Duration(days: 30)),
    ),
  ];

  @override
  void initState() {
    super.initState();
    _checkDaemonAndAudit();
  }

  @override
  void dispose() {
    _issuerCtrl.dispose();
    _clientIdCtrl.dispose();
    _keyNameCtrl.dispose();
    _vaultPassCtrl.dispose();
    super.dispose();
  }

  Future<void> _checkDaemonAndAudit() async {
    try {
      await widget.client.getHealth();
      final Map<String, dynamic> audit = await widget.client.verifyAuditLogs();
      if (!mounted) return;
      setState(() {
        _daemonOnline = true;
        _auditChainValid = audit['valid'] == true || audit['ok'] == true;
      });
    } catch (_) {
      if (!mounted) return;
      setState(() {
        _daemonOnline = false;
        _auditChainValid = null;
      });
    }
  }

  Future<void> _sealOidcConfigToVault() async {
    final String passphrase = _vaultPassCtrl.text.trim();
    if (passphrase.isEmpty) {
      setState(() {
        _vaultSealStatus = 'Enter a vault passphrase to seal OIDC config.';
      });
      return;
    }
    setState(() {
      _sealing = true;
      _vaultSealStatus = 'Encrypting via OpenSSL AES-256-GCM (/api/v1/vault/encrypt)...';
    });
    try {
      final String payload = jsonEncode(<String, String>{
        'issuer': _issuerCtrl.text.trim(),
        'client_id': _clientIdCtrl.text.trim(),
        'pkce': 'S256',
      });
      final Map<String, dynamic> sealed = await widget.client.vaultEncrypt(
        plaintext: payload,
        passphrase: passphrase,
      );
      if (!mounted) return;
      setState(() {
        _daemonOnline = true;
        _vaultSealStatus =
            'Sealed via C++20 OpenSSL AES-256-GCM (IV: ${sealed['iv_hex'] ?? 'ok'}).';
      });
    } catch (e) {
      if (!mounted) return;
      setState(() {
        _vaultSealStatus = 'Vault seal failed: $e';
      });
    } finally {
      if (mounted) {
        setState(() => _sealing = false);
      }
    }
  }

  void _issueKey() {
    final String suffix =
        List.generate(4, (_) => _rng.nextInt(16).toRadixString(16)).join();
    setState(() {
      _keys.insert(
        0,
        ScopedApiKey(
          id: 'key-${DateTime.now().millisecondsSinceEpoch}',
          name: _keyNameCtrl.text.trim().isEmpty
              ? 'scoped-key'
              : _keyNameCtrl.text.trim(),
          maskedToken: 'prism_sk_${_selectedRole.slug}_••••••••$suffix',
          role: _selectedRole,
          ttl: _selectedTtl,
          expiresAt: DateTime.now().add(_selectedTtl.duration),
        ),
      );
    });
  }

  @override
  Widget build(BuildContext context) {
    return ListView(
      padding: const EdgeInsets.all(16),
      children: [
        Card(
          child: Padding(
            padding: const EdgeInsets.all(16),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Row(
                  children: [
                    Text(
                      'OIDC / SSO Provider (PKCE S256 Active)',
                      style: Theme.of(context).textTheme.titleMedium,
                    ),
                    const Spacer(),
                    Chip(
                      avatar: Icon(
                        _daemonOnline
                            ? Icons.verified_user_rounded
                            : Icons.cloud_off_outlined,
                        size: 16,
                      ),
                      label: Text(
                        _daemonOnline
                            ? (_auditChainValid == true
                                ? 'prismd Audit SHA-256 Verified'
                                : 'prismd Connected')
                            : 'prismd Offline',
                      ),
                    ),
                    const SizedBox(width: 8),
                    IconButton(
                      tooltip: 'Verify C++20 prismd & SHA-256 Audit Ledger',
                      onPressed: _checkDaemonAndAudit,
                      icon: const Icon(Icons.refresh),
                    ),
                  ],
                ),
                const SizedBox(height: 12),
                TextField(
                  controller: _issuerCtrl,
                  decoration: const InputDecoration(
                    labelText: 'OIDC Issuer URL',
                    border: OutlineInputBorder(),
                  ),
                ),
                const SizedBox(height: 12),
                TextField(
                  controller: _clientIdCtrl,
                  decoration: const InputDecoration(
                    labelText: 'Client ID',
                    border: OutlineInputBorder(),
                  ),
                ),
                const SizedBox(height: 12),
                Row(
                  children: [
                    Expanded(
                      child: TextField(
                        controller: _vaultPassCtrl,
                        obscureText: true,
                        decoration: const InputDecoration(
                          labelText: 'OpenSSL AES-256-GCM Vault Passphrase',
                          border: OutlineInputBorder(),
                        ),
                      ),
                    ),
                    const SizedBox(width: 12),
                    FilledButton.icon(
                      onPressed: _sealing ? null : _sealOidcConfigToVault,
                      icon: const Icon(Icons.lock_rounded),
                      label: const Text('Seal to prismd Vault'),
                    ),
                  ],
                ),
                if (_vaultSealStatus != null) ...[
                  const SizedBox(height: 8),
                  Text(
                    _vaultSealStatus!,
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                ],
              ],
            ),
          ),
        ),
        const SizedBox(height: 16),
        Card(
          child: Padding(
            padding: const EdgeInsets.all(16),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  'Scoped API Keys (prism_sk_)',
                  style: Theme.of(context).textTheme.titleMedium,
                ),
                const SizedBox(height: 12),
                TextField(
                  controller: _keyNameCtrl,
                  decoration: const InputDecoration(
                    labelText: 'Key Label',
                    border: OutlineInputBorder(),
                  ),
                ),
                const SizedBox(height: 12),
                Wrap(
                  spacing: 8,
                  children: [
                    for (final ApiKeyRole r in ApiKeyRole.values)
                      ChoiceChip(
                        label: Text(r.label),
                        selected: _selectedRole == r,
                        onSelected: (_) => setState(() => _selectedRole = r),
                      ),
                  ],
                ),
                const SizedBox(height: 8),
                Wrap(
                  spacing: 8,
                  children: [
                    for (final ApiKeyTtl t in ApiKeyTtl.values)
                      ChoiceChip(
                        label: Text('TTL ${t.label}'),
                        selected: _selectedTtl == t,
                        onSelected: (_) => setState(() => _selectedTtl = t),
                      ),
                  ],
                ),
                const SizedBox(height: 12),
                FilledButton.icon(
                  onPressed: _issueKey,
                  icon: const Icon(Icons.key_rounded),
                  label: const Text('Generate Scoped API Key'),
                ),
                const Divider(height: 24),
                for (var i = 0; i < _keys.length; i++)
                  ListTile(
                    leading: Icon(
                      _keys[i].revoked ? Icons.block : Icons.vpn_key_rounded,
                    ),
                    title: Text('${_keys[i].name} (${_keys[i].role.label})'),
                    subtitle: Text(
                      '${_keys[i].maskedToken} · TTL ${_keys[i].ttl.label}',
                    ),
                    trailing: _keys[i].revoked
                        ? const Chip(label: Text('Revoked'))
                        : TextButton(
                            onPressed: () =>
                                setState(() => _keys[i] = _keys[i].revoke()),
                            child: const Text('Revoke'),
                          ),
                  ),
              ],
            ),
          ),
        ),
      ],
    );
  }
}
