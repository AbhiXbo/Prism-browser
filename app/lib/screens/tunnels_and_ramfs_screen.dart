// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser — Tunnels, Loopback Proxy Relays & RAMFS Screen
// Wired to live C++20 `prismd` via PrismApiClient (listProxies, startProxyRelay, stopProxyRelay).
// Zero third-party dependencies (Flutter SDK & Dart core only).

import 'dart:async';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../core/api/prism_api_client.dart';

enum _DaemonConnectionStatus { connecting, connected, offline }

class _ProxyRelayRecord {
  const _ProxyRelayRecord({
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

  String get localEndpoint => '$localHost:$localPort';

  factory _ProxyRelayRecord.fromJson(Map<String, dynamic> json) {
    final dynamic rawPort = json['local_port'];
    final int parsedPort = rawPort is int
        ? rawPort
        : int.tryParse(rawPort?.toString() ?? '') ?? 0;
    return _ProxyRelayRecord(
      profileId: (json['profile_id'] ?? '').toString(),
      localHost: (json['local_host'] ?? '127.0.0.1').toString(),
      localPort: parsedPort,
      upstreamScheme: (json['upstream_scheme'] ?? 'http').toString(),
      authenticated: json['authenticated'] == true,
    );
  }
}

class _ProfileChoice {
  const _ProfileChoice({
    required this.id,
    required this.name,
  });

  final String id;
  final String name;

  factory _ProfileChoice.fromJson(Map<String, dynamic> json) {
    return _ProfileChoice(
      id: (json['id'] ?? '').toString(),
      name: (json['name'] ?? 'Unnamed Profile').toString(),
    );
  }
}

/// Material 3 UI for live C++20 `prismd` loopback proxy relays
/// (`listProxies`, `startProxyRelay`, `stopProxyRelay`), local URI validation,
/// Auto-QUIC/UDP launch flag preview, and RAMFS cap preferences.
class TunnelsAndRamfsScreen extends StatefulWidget {
  const TunnelsAndRamfsScreen({super.key, this.apiClient});

  final PrismApiClient? apiClient;

  @override
  State<TunnelsAndRamfsScreen> createState() => _TunnelsAndRamfsScreenState();
}

class _TunnelsAndRamfsScreenState extends State<TunnelsAndRamfsScreen> {
  late final PrismApiClient _apiClient = widget.apiClient ?? PrismApiClient();

  final TextEditingController _profileIdController = TextEditingController();
  final TextEditingController _upstreamHostController = TextEditingController();
  final TextEditingController _upstreamPortController =
      TextEditingController(text: '1080');
  final TextEditingController _usernameController = TextEditingController();
  final TextEditingController _passwordController = TextEditingController();
  final TextEditingController _uriController = TextEditingController(
    text:
        'vless://11111111-2222-3333-4444-555555555555@edge.prism.local:443?security=reality&sni=www.cloudflare.com&pbk=demoKey#DE-Node',
  );

  _DaemonConnectionStatus _connectionStatus = _DaemonConnectionStatus.connecting;
  bool _isRefreshing = false;
  bool _isStartingRelay = false;
  bool _obscurePassword = true;
  final Set<String> _stoppingProfileIds = <String>{};

  String _upstreamScheme = 'socks5';
  String? _daemonName;
  String? _serverVersion;
  String? _engineVersion;
  bool _nativeCppOnly = false;
  int _cpp20Modules = 0;
  int _runningProfiles = 0;
  int _activeRelaysCount = 0;
  String? _connectionError;
  String? _relayFormError;

  List<_ProxyRelayRecord> _relays = <_ProxyRelayRecord>[];
  List<_ProfileChoice> _profiles = <_ProfileChoice>[];

  double _ramfsCapMib = 512;
  bool _scrubDpapi = true;
  bool _udpSupported = true;
  String _parseSummary =
      'Enter a vless://, vmess://, trojan://, ss://, or WireGuard .conf payload to validate syntax.';

  @override
  void initState() {
    super.initState();
    unawaited(_syncFromDaemon());
  }

  @override
  void dispose() {
    _profileIdController.dispose();
    _upstreamHostController.dispose();
    _upstreamPortController.dispose();
    _usernameController.dispose();
    _passwordController.dispose();
    _uriController.dispose();
    super.dispose();
  }

  int _asInt(dynamic value, {int fallback = 0}) {
    if (value is int) return value;
    if (value is num) return value.toInt();
    return int.tryParse(value?.toString() ?? '') ?? fallback;
  }

  Future<void> _syncFromDaemon({bool showLoading = false}) async {
    if (_isRefreshing) return;
    setState(() {
      _isRefreshing = true;
      if (showLoading || _connectionStatus != _DaemonConnectionStatus.connected) {
        _connectionStatus = _DaemonConnectionStatus.connecting;
      }
    });

    try {
      final List<Map<String, dynamic>> responses =
          await Future.wait<Map<String, dynamic>>(
        <Future<Map<String, dynamic>>>[
          _apiClient.getHealth(),
          _apiClient.listProxies(),
          _apiClient.listProfiles(),
        ],
      );

      final Map<String, dynamic> health = responses[0];
      final Map<String, dynamic> proxiesResp = responses[1];
      final Map<String, dynamic> profilesResp = responses[2];

      final List<dynamic> rawRelays = proxiesResp['relays'] is List
          ? proxiesResp['relays'] as List<dynamic>
          : <dynamic>[];
      final List<_ProxyRelayRecord> fetchedRelays = rawRelays
          .whereType<Map<String, dynamic>>()
          .map(_ProxyRelayRecord.fromJson)
          .where((_ProxyRelayRecord r) => r.profileId.isNotEmpty)
          .toList();

      final List<dynamic> rawProfiles = profilesResp['profiles'] is List
          ? profilesResp['profiles'] as List<dynamic>
          : <dynamic>[];
      final List<_ProfileChoice> fetchedProfiles = rawProfiles
          .whereType<Map<String, dynamic>>()
          .map(_ProfileChoice.fromJson)
          .where((_ProfileChoice p) => p.id.isNotEmpty)
          .toList();

      if (!mounted) return;
      setState(() {
        _daemonName = health['daemon']?.toString();
        _serverVersion = health['version']?.toString();
        _engineVersion = health['engine_version']?.toString();
        _nativeCppOnly = health['native_cpp_only'] == true;
        _cpp20Modules = _asInt(health['cpp20_modules']);
        _runningProfiles = _asInt(health['running_profiles']);
        _activeRelaysCount = _asInt(
          health['active_relays'],
          fallback: fetchedRelays.length,
        );
        _relays = fetchedRelays;
        _profiles = fetchedProfiles;
        if (_profileIdController.text.trim().isEmpty &&
            fetchedProfiles.isNotEmpty) {
          _profileIdController.text = fetchedProfiles.first.id;
        }
        _connectionError = null;
        _connectionStatus = _DaemonConnectionStatus.connected;
        _isRefreshing = false;
      });
    } catch (err) {
      if (!mounted) return;
      setState(() {
        _connectionStatus = _DaemonConnectionStatus.offline;
        _connectionError = err.toString();
        _isRefreshing = false;
      });
    }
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

  Future<void> _startProxyRelay() async {
    if (_connectionStatus != _DaemonConnectionStatus.connected) {
      _showSnack(
        'prismd is offline — start the C++20 daemon on ${_apiClient.baseUrl} first.',
        isError: true,
      );
      return;
    }

    final String profileId = _profileIdController.text.trim();
    final String upstreamHost = _upstreamHostController.text.trim();
    final int? upstreamPort = int.tryParse(_upstreamPortController.text.trim());
    final String username = _usernameController.text.trim();
    final String password = _passwordController.text;

    if (profileId.isEmpty) {
      setState(() => _relayFormError = 'Enter or select a target profile ID.');
      return;
    }
    if (upstreamHost.isEmpty) {
      setState(() => _relayFormError = 'Enter an upstream proxy host or IP.');
      return;
    }
    if (upstreamPort == null || upstreamPort < 1 || upstreamPort > 65535) {
      setState(() => _relayFormError = 'Enter a valid upstream port (1–65535).');
      return;
    }

    setState(() {
      _isStartingRelay = true;
      _relayFormError = null;
    });

    try {
      final Map<String, dynamic> created = await _apiClient.startProxyRelay(
        profileId: profileId,
        upstreamScheme: _upstreamScheme,
        upstreamHost: upstreamHost,
        upstreamPort: upstreamPort,
        username: username,
        password: password,
      );

      final _ProxyRelayRecord relay = _ProxyRelayRecord.fromJson(created);
      if (!mounted) return;
      setState(() {
        _isStartingRelay = false;
      });
      _showSnack(
        'Started ${relay.upstreamScheme.toUpperCase()} relay for ${relay.profileId} on ${relay.localEndpoint}.',
      );
      await _syncFromDaemon();
    } on PrismApiException catch (err) {
      if (!mounted) return;
      setState(() {
        _relayFormError = 'HTTP ${err.statusCode}: ${err.message}';
        _isStartingRelay = false;
      });
      _showSnack('Failed to start proxy relay: ${err.message}', isError: true);
    } catch (err) {
      if (!mounted) return;
      setState(() {
        _relayFormError = err.toString();
        _connectionStatus = _DaemonConnectionStatus.offline;
        _connectionError = err.toString();
        _isStartingRelay = false;
      });
      _showSnack('prismd unreachable while starting relay.', isError: true);
    }
  }

  Future<void> _stopProxyRelay(_ProxyRelayRecord relay) async {
    if (_stoppingProfileIds.contains(relay.profileId)) return;
    setState(() => _stoppingProfileIds.add(relay.profileId));

    try {
      await _apiClient.stopProxyRelay(relay.profileId);
      if (!mounted) return;
      _showSnack(
        'Stopped loopback relay ${relay.localEndpoint} for ${relay.profileId}.',
      );
      await _syncFromDaemon();
    } on PrismApiException catch (err) {
      if (!mounted) return;
      _showSnack(
        'Failed to stop relay (${err.statusCode}): ${err.message}',
        isError: true,
      );
    } catch (err) {
      if (!mounted) return;
      setState(() {
        _connectionStatus = _DaemonConnectionStatus.offline;
        _connectionError = err.toString();
      });
      _showSnack('prismd unreachable while stopping relay.', isError: true);
    } finally {
      if (mounted) {
        setState(() => _stoppingProfileIds.remove(relay.profileId));
      }
    }
  }

  Future<void> _copyEndpoint(String endpoint) async {
    await Clipboard.setData(ClipboardData(text: endpoint));
    _showSnack('Copied $endpoint to clipboard.');
  }

  void _testParse() {
    final String raw = _uriController.text.trim();
    final String text = raw.toLowerCase();
    final String proto = text.startsWith('vless://')
        ? 'VLESS + REALITY'
        : text.startsWith('vmess://')
            ? 'VMess'
            : text.startsWith('trojan://')
                ? 'Trojan'
                : text.startsWith('ss://')
                    ? 'Shadowsocks'
                    : text.contains('[interface]')
                        ? 'WireGuard'
                        : 'Unknown';

    String detail;
    if (proto == 'Unknown') {
      detail =
          'Unsupported URI format — enter vless://, vmess://, trojan://, ss://, or WireGuard .conf';
    } else if (proto == 'WireGuard') {
      final bool hasPeer = text.contains('[peer]');
      detail = hasPeer
          ? 'Valid WireGuard config structure ([Interface] + [Peer] sections detected).'
          : 'WireGuard [Interface] found, but [Peer] section is missing.';
    } else {
      final Uri? parsed = Uri.tryParse(raw);
      final String hostInfo = (parsed != null && parsed.host.isNotEmpty)
          ? '${parsed.host}${parsed.hasPort ? ':${parsed.port}' : ''}'
          : 'opaque payload';
      detail =
          'Syntax valid ($proto -> $hostInfo). Local validation only; bind HTTP/SOCKS5 upstream relays above.';
    }

    setState(() => _parseSummary = detail);
  }

  Widget _buildConnectionBanner(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final bool isConnected =
        _connectionStatus == _DaemonConnectionStatus.connected;
    final bool isConnecting =
        _connectionStatus == _DaemonConnectionStatus.connecting;

    final Color bgColor = isConnected
        ? const Color(0x1F16A34A)
        : isConnecting
            ? cs.surfaceContainerHighest
            : cs.errorContainer;
    final Color fgColor = isConnected
        ? const Color(0xFF15803D)
        : isConnecting
            ? cs.onSurfaceVariant
            : cs.onErrorContainer;

    final String title = isConnected
        ? 'C++20 prismd Online${_daemonName != null ? ' ($_daemonName)' : ''}'
        : isConnecting
            ? 'Connecting to C++20 prismd (${_apiClient.baseUrl})…'
            : 'C++20 prismd Offline (${_apiClient.baseUrl})';

    final String subtitle = isConnected
        ? '${_apiClient.baseUrl}'
            '${_serverVersion != null ? ' • v$_serverVersion' : ''}'
            '${_engineVersion != null && _engineVersion!.isNotEmpty ? ' • Engine $_engineVersion' : ''}'
            '${_nativeCppOnly ? ' • Native C++20 ($_cpp20Modules modules)' : ''}'
            ' • $_activeRelaysCount active relay${_activeRelaysCount == 1 ? '' : 's'}'
            ' • $_runningProfiles running profile${_runningProfiles == 1 ? '' : 's'}'
        : isConnecting
            ? 'Querying /api/v1/health, /api/v1/proxies, and /api/v1/profiles'
            : (_connectionError != null && _connectionError!.isNotEmpty
                ? 'Start the native C++20 prismd daemon on ${_apiClient.baseUrl} and click Retry. Last error: $_connectionError'
                : 'Start the native C++20 prismd daemon on ${_apiClient.baseUrl} and click Retry.');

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
                isConnected
                    ? Icons.cloud_done_outlined
                    : Icons.cloud_off_outlined,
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
                    maxLines: 3,
                    overflow: TextOverflow.ellipsis,
                    style: Theme.of(context)
                        .textTheme
                        .bodySmall
                        ?.copyWith(color: fgColor),
                  ),
                ],
              ),
            ),
            const SizedBox(width: 8),
            TextButton.icon(
              onPressed: _isRefreshing
                  ? null
                  : () => _syncFromDaemon(showLoading: !isConnected),
              icon: const Icon(Icons.refresh, size: 18),
              label: Text(isConnected ? 'Refresh' : 'Retry'),
            ),
          ],
        ),
      ),
    );
  }

  Widget _buildStartRelayCard(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final bool isConnected =
        _connectionStatus == _DaemonConnectionStatus.connected;

    return Card(
      child: Padding(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: <Widget>[
            const Text(
              '1. Start Native C++20 Loopback Proxy Relay',
              style: TextStyle(fontWeight: FontWeight.w600, fontSize: 15),
            ),
            const SizedBox(height: 2),
            Text(
              'Calls POST /api/v1/proxies/start on prismd to bind a per-profile 127.0.0.1 relay forwarding to an HTTP or SOCKS5 (RFC 1929) upstream.',
              style: Theme.of(context)
                  .textTheme
                  .bodySmall
                  ?.copyWith(color: cs.onSurfaceVariant),
            ),
            const SizedBox(height: 12),
            if (_profiles.isNotEmpty) ...<Widget>[
              DropdownButtonFormField<String>(
                value: _profiles
                        .any((_ProfileChoice p) => p.id == _profileIdController.text.trim())
                    ? _profileIdController.text.trim()
                    : null,
                decoration: const InputDecoration(
                  labelText: 'Quick-Select Existing Profile',
                  border: OutlineInputBorder(),
                ),
                items: _profiles
                    .map(
                      (_ProfileChoice p) => DropdownMenuItem<String>(
                        value: p.id,
                        child: Text('${p.name} (${p.id})'),
                      ),
                    )
                    .toList(),
                onChanged: isConnected && !_isStartingRelay
                    ? (String? value) {
                        if (value != null) {
                          setState(() => _profileIdController.text = value);
                        }
                      }
                    : null,
              ),
              const SizedBox(height: 10),
            ],
            Row(
              children: <Widget>[
                Expanded(
                  flex: 2,
                  child: TextField(
                    controller: _profileIdController,
                    enabled: isConnected && !_isStartingRelay,
                    decoration: const InputDecoration(
                      labelText: 'Profile ID',
                      hintText: 'prof_12345',
                      border: OutlineInputBorder(),
                    ),
                  ),
                ),
                const SizedBox(width: 10),
                Expanded(
                  child: DropdownButtonFormField<String>(
                    value: _upstreamScheme,
                    isExpanded: true,
                    decoration: const InputDecoration(
                      labelText: 'Upstream Scheme',
                      border: OutlineInputBorder(),
                    ),
                    items: const <DropdownMenuItem<String>>[
                      DropdownMenuItem<String>(
                        value: 'socks5',
                        child: Text('SOCKS5 (RFC 1929)'),
                      ),
                      DropdownMenuItem<String>(
                        value: 'http',
                        child: Text('HTTP CONNECT'),
                      ),
                    ],
                    onChanged: isConnected && !_isStartingRelay
                        ? (String? value) {
                            if (value != null) {
                              setState(() => _upstreamScheme = value);
                            }
                          }
                        : null,
                  ),
                ),
              ],
            ),
            const SizedBox(height: 10),
            Row(
              children: <Widget>[
                Expanded(
                  flex: 3,
                  child: TextField(
                    controller: _upstreamHostController,
                    enabled: isConnected && !_isStartingRelay,
                    decoration: const InputDecoration(
                      labelText: 'Upstream Host / IP',
                      hintText: '203.0.113.10',
                      border: OutlineInputBorder(),
                    ),
                  ),
                ),
                const SizedBox(width: 10),
                Expanded(
                  child: TextField(
                    controller: _upstreamPortController,
                    enabled: isConnected && !_isStartingRelay,
                    keyboardType: TextInputType.number,
                    decoration: const InputDecoration(
                      labelText: 'Port',
                      hintText: '1080',
                      border: OutlineInputBorder(),
                    ),
                  ),
                ),
              ],
            ),
            const SizedBox(height: 10),
            Row(
              children: <Widget>[
                Expanded(
                  child: TextField(
                    controller: _usernameController,
                    enabled: isConnected && !_isStartingRelay,
                    decoration: const InputDecoration(
                      labelText: 'Upstream Username (optional)',
                      border: OutlineInputBorder(),
                    ),
                  ),
                ),
                const SizedBox(width: 10),
                Expanded(
                  child: TextField(
                    controller: _passwordController,
                    enabled: isConnected && !_isStartingRelay,
                    obscureText: _obscurePassword,
                    decoration: InputDecoration(
                      labelText: 'Upstream Password (optional)',
                      border: const OutlineInputBorder(),
                      suffixIcon: IconButton(
                        tooltip:
                            _obscurePassword ? 'Show password' : 'Hide password',
                        onPressed: () => setState(
                          () => _obscurePassword = !_obscurePassword,
                        ),
                        icon: Icon(
                          _obscurePassword
                              ? Icons.visibility_outlined
                              : Icons.visibility_off_outlined,
                        ),
                      ),
                    ),
                  ),
                ),
              ],
            ),
            if (_relayFormError != null) ...<Widget>[
              const SizedBox(height: 10),
              Text(
                _relayFormError!,
                style: TextStyle(color: cs.error, fontWeight: FontWeight.w600),
              ),
            ],
            const SizedBox(height: 12),
            FilledButton.icon(
              onPressed: (isConnected && !_isStartingRelay)
                  ? _startProxyRelay
                  : null,
              icon: _isStartingRelay
                  ? const SizedBox(
                      width: 16,
                      height: 16,
                      child: CircularProgressIndicator(strokeWidth: 2),
                    )
                  : const Icon(Icons.play_arrow_outlined, size: 18),
              label: const Text('Start Loopback Relay'),
            ),
          ],
        ),
      ),
    );
  }

  Widget _buildActiveRelaysCard(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final bool isConnected =
        _connectionStatus == _DaemonConnectionStatus.connected;

    return Card(
      child: Padding(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: <Widget>[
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
                      '2. Active Loopback Relays (${_relays.length})',
                      style: const TextStyle(
                        fontWeight: FontWeight.w600,
                        fontSize: 15,
                      ),
                    ),
                    Text(
                      'Backed by GET /api/v1/proxies and POST /api/v1/proxies/stop',
                      style: Theme.of(context)
                          .textTheme
                          .bodySmall
                          ?.copyWith(color: cs.onSurfaceVariant),
                    ),
                  ],
                ),
                OutlinedButton.icon(
                  onPressed: _isRefreshing ? null : () => _syncFromDaemon(),
                  icon: const Icon(Icons.refresh, size: 18),
                  label: const Text('Refresh Relays'),
                ),
              ],
            ),
            const SizedBox(height: 12),
            if (!isConnected)
              Padding(
                padding: const EdgeInsets.symmetric(vertical: 12),
                child: Text(
                  _connectionStatus == _DaemonConnectionStatus.connecting
                      ? 'Loading active proxy relays from prismd…'
                      : 'Proxy relays unavailable while C++20 prismd is offline. Start prismd and click Retry.',
                  style: Theme.of(context)
                      .textTheme
                      .bodyMedium
                      ?.copyWith(color: cs.onSurfaceVariant),
                ),
              )
            else if (_relays.isEmpty)
              Padding(
                padding: const EdgeInsets.symmetric(vertical: 12),
                child: Text(
                  'No active loopback proxy relays in prismd yet. Use the form above to start an HTTP or SOCKS5 relay for a profile.',
                  style: Theme.of(context)
                      .textTheme
                      .bodyMedium
                      ?.copyWith(color: cs.onSurfaceVariant),
                ),
              )
            else
              Column(
                children: _relays.map((_ProxyRelayRecord relay) {
                  final bool isStopping =
                      _stoppingProfileIds.contains(relay.profileId);
                  return Container(
                    margin: const EdgeInsets.only(bottom: 8),
                    decoration: BoxDecoration(
                      border: Border.all(color: cs.outlineVariant),
                      borderRadius: BorderRadius.circular(10),
                    ),
                    child: ListTile(
                      dense: true,
                      leading: Icon(
                        relay.upstreamScheme.toLowerCase() == 'socks5'
                            ? Icons.vpn_lock_outlined
                            : Icons.hub_outlined,
                        color: cs.primary,
                      ),
                      title: Text(
                        '${relay.localEndpoint}  (${relay.upstreamScheme.toUpperCase()})',
                        style: const TextStyle(
                          fontFamily: 'monospace',
                          fontWeight: FontWeight.w600,
                        ),
                      ),
                      subtitle: Text(
                        'Profile: ${relay.profileId} • Auth: ${relay.authenticated ? 'Credentials Configured' : 'None'}',
                      ),
                      trailing: Wrap(
                        spacing: 4,
                        children: <Widget>[
                          IconButton(
                            tooltip: 'Copy local bind address',
                            onPressed: () => _copyEndpoint(relay.localEndpoint),
                            icon: const Icon(Icons.copy, size: 18),
                          ),
                          IconButton(
                            tooltip: 'Stop relay',
                            onPressed: isStopping
                                ? null
                                : () => _stopProxyRelay(relay),
                            icon: isStopping
                                ? const SizedBox(
                                    width: 16,
                                    height: 16,
                                    child: CircularProgressIndicator(
                                      strokeWidth: 2,
                                    ),
                                  )
                                : const Icon(Icons.stop_circle_outlined),
                          ),
                        ],
                      ),
                    ),
                  );
                }).toList(),
              ),
          ],
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final String quicFlags = _udpSupported
        ? '--enable-quic --force-webrtc-ip-handling-policy=default_public_interface_only'
        : '--disable-quic --force-webrtc-ip-handling-policy=disable_non_proxied_udp';

    return ListView(
      padding: const EdgeInsets.all(20),
      children: <Widget>[
        Text(
          'Proxy Relays, Tunnels & RAMFS',
          style: Theme.of(context)
              .textTheme
              .headlineSmall
              ?.copyWith(fontWeight: FontWeight.w700),
        ),
        const SizedBox(height: 12),
        _buildConnectionBanner(context),
        const SizedBox(height: 14),
        _buildStartRelayCard(context),
        const SizedBox(height: 12),
        _buildActiveRelaysCard(context),
        const SizedBox(height: 12),
        Card(
          child: Padding(
            padding: const EdgeInsets.all(16),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: <Widget>[
                const Text(
                  '3. Tunnel URI / WireGuard .conf Syntax Validator (Local)',
                  style: TextStyle(fontWeight: FontWeight.w600),
                ),
                const SizedBox(height: 8),
                TextField(
                  controller: _uriController,
                  maxLines: 3,
                  style: const TextStyle(fontFamily: 'monospace', fontSize: 12),
                  decoration: const InputDecoration(border: OutlineInputBorder()),
                ),
                const SizedBox(height: 10),
                Row(
                  children: <Widget>[
                    FilledButton.icon(
                      onPressed: _testParse,
                      icon: const Icon(Icons.bolt),
                      label: const Text('Validate URI'),
                    ),
                    const SizedBox(width: 12),
                    Expanded(
                      child: Text(
                        _parseSummary,
                        style: Theme.of(context).textTheme.bodySmall,
                      ),
                    ),
                  ],
                ),
              ],
            ),
          ),
        ),
        const SizedBox(height: 12),
        Card(
          child: SwitchListTile(
            title: const Text('4. Auto-QUIC / UDP_ASSOCIATE Launch Flag Preview'),
            subtitle: Text('Computed Chromium flags: $quicFlags'),
            value: _udpSupported,
            onChanged: (bool v) => setState(() => _udpSupported = v),
          ),
        ),
        const SizedBox(height: 12),
        Card(
          child: Padding(
            padding: const EdgeInsets.all(16),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: <Widget>[
                Text(
                  '5. In-Memory RAMFS Cap Preference: ${_ramfsCapMib.round()} MiB (256–2048 MiB)',
                  style: const TextStyle(fontWeight: FontWeight.w600),
                ),
                Slider(
                  min: 256,
                  max: 2048,
                  divisions: 7,
                  value: _ramfsCapMib,
                  label: '${_ramfsCapMib.round()} MiB',
                  onChanged: (double v) => setState(() => _ramfsCapMib = v),
                ),
                SwitchListTile(
                  contentPadding: EdgeInsets.zero,
                  title: const Text(
                    'Scrub Windows DPAPI os_crypt on seed & zero-trace wipe on exit',
                  ),
                  value: _scrubDpapi,
                  onChanged: (bool v) => setState(() => _scrubDpapi = v),
                ),
              ],
            ),
          ),
        ),
      ],
    );
  }
}
