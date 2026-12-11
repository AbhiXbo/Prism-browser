// SPDX-License-Identifier: MIT OR Apache-2.0
// app/lib/screens/studio_navigation_hub.dart
// Prism Browser v0.1.0-alpha.90 — Unified Material 3 Studio Navigation Hub (C++20 prismd)
// Zero third-party Dart dependencies (Flutter SDK & Dart core only).

import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../core/api/prism_api_client.dart';

enum StudioWorkspace {
  dashboardFleet(
    id: 'dashboard_fleet',
    title: 'Dashboard & Fleet',
    shortLabel: 'Fleet',
    subtitle: 'Cluster telemetry, node inventory, and live browser sessions',
    icon: Icons.dashboard_outlined,
    selectedIcon: Icons.dashboard_rounded,
  ),
  tunnelsRamfs(
    id: 'tunnels_ramfs',
    title: 'Tunnels & RAMFS',
    shortLabel: 'Tunnels',
    subtitle: 'Per-profile Xray/WireGuard tunnels and volatile RAMFS mounts',
    icon: Icons.hub_outlined,
    selectedIcon: Icons.hub_rounded,
  ),
  actionRecorderSso(
    id: 'action_recorder_sso',
    title: 'Action Recorder & SSO',
    shortLabel: 'Recorder',
    subtitle: 'Visual [eN] recorder, Playwright/Patchright export, and OIDC SSO',
    icon: Icons.radio_button_checked_outlined,
    selectedIcon: Icons.radio_button_checked_rounded,
  ),
  autoscalerProxyReputation(
    id: 'autoscaler_proxy_reputation',
    title: 'Fleet Autoscaler & Proxy Reputation',
    shortLabel: 'Autoscaler',
    subtitle: 'Consistent-hash worker scaling, ASN trust gauge, and leak checks',
    icon: Icons.auto_graph_outlined,
    selectedIcon: Icons.auto_graph_rounded,
  ),
  siemCdpShield(
    id: 'siem_cdp_shield',
    title: 'SIEM Audit & CDP Shield',
    shortLabel: 'SIEM',
    subtitle: 'SHA-256 hash-chained audit ledger and Zero-Runtime.enable CDP shield',
    icon: Icons.shield_outlined,
    selectedIcon: Icons.shield_rounded,
  ),
  qaFixturesCollision(
    id: 'qa_fixtures_collision',
    title: 'QA Fixtures & Collision Resolver',
    shortLabel: 'Collisions',
    subtitle: 'Fleet fingerprint collision detector, diversification, and QA seeding',
    icon: Icons.fingerprint_outlined,
    selectedIcon: Icons.fingerprint_rounded,
  );

  const StudioWorkspace({
    required this.id,
    required this.title,
    required this.shortLabel,
    required this.subtitle,
    required this.icon,
    required this.selectedIcon,
  });

  final String id;
  final String title;
  final String shortLabel;
  final String subtitle;
  final IconData icon;
  final IconData selectedIcon;
}

class StudioNavigationHub extends StatefulWidget {
  const StudioNavigationHub({
    super.key,
    this.initialWorkspace = StudioWorkspace.dashboardFleet,
    this.workspaceBuilders,
    this.apiClient,
    this.healthPollInterval = const Duration(seconds: 5),
  });

  final StudioWorkspace initialWorkspace;
  final Map<StudioWorkspace, WidgetBuilder>? workspaceBuilders;
  final PrismApiClient? apiClient;
  final Duration healthPollInterval;

  @override
  State<StudioNavigationHub> createState() => _StudioNavigationHubState();
}

class _StudioNavigationHubState extends State<StudioNavigationHub> {
  static const String _releaseVersion = 'v0.1.0-alpha.90';

  late StudioWorkspace _current;
  late final PrismApiClient _apiClient;
  bool _railExpanded = true;
  bool? _controlPlaneOnline;
  int? _latencyMs;
  String? _reportedVersion;
  String? _healthError;
  bool _isPollingHealth = false;
  Timer? _healthTimer;

  @override
  void initState() {
    super.initState();
    _current = widget.initialWorkspace;
    _apiClient = widget.apiClient ?? PrismApiClient();
    unawaited(_pollHealth());
    _healthTimer = Timer.periodic(widget.healthPollInterval, (_) {
      unawaited(_pollHealth());
    });
  }

  @override
  void dispose() {
    _healthTimer?.cancel();
    super.dispose();
  }

  Future<void> _pollHealth() async {
    if (_isPollingHealth || !mounted) return;
    _isPollingHealth = true;
    final Stopwatch stopwatch = Stopwatch()..start();
    try {
      final Map<String, dynamic> health = await _apiClient.getHealth();
      stopwatch.stop();
      if (!mounted) return;
      final String status = (health['status'] ?? '').toString().toLowerCase();
      final bool isHealthy = status == 'ok' || status == 'healthy';
      final String rawVersion = (health['version'] ?? '').toString().trim();
      setState(() {
        _controlPlaneOnline = isHealthy;
        _latencyMs = isHealthy ? stopwatch.elapsedMilliseconds : null;
        _reportedVersion = rawVersion.isNotEmpty ? rawVersion : null;
        _healthError = isHealthy ? null : 'Unexpected status: ${status.isEmpty ? 'unknown' : status}';
      });
    } catch (err) {
      stopwatch.stop();
      if (!mounted) return;
      setState(() {
        _controlPlaneOnline = false;
        _latencyMs = null;
        _reportedVersion = null;
        _healthError = err.toString();
      });
    } finally {
      _isPollingHealth = false;
    }
  }

  String _healthBadgeLabel() {
    if (_controlPlaneOnline == null) {
      return 'C++20 prismd · Checking…';
    }
    if (_controlPlaneOnline == true) {
      final String latency = _latencyMs != null ? ' · ${_latencyMs}ms' : '';
      return 'C++20 prismd Online$latency';
    }
    return 'C++20 prismd Offline';
  }

  String _healthTooltipMessage() {
    if (_controlPlaneOnline == null) {
      return 'Checking C++20 prismd at ${_apiClient.baseUrl}/api/v1/health';
    }
    if (_controlPlaneOnline == true) {
      final String versionNote = _reportedVersion != null ? ' ($_reportedVersion)' : '';
      return 'C++20 prismd connected at ${_apiClient.baseUrl}$versionNote — tap to refresh';
    }
    final String detail = _healthError != null ? '\n$_healthError' : '';
    return 'C++20 prismd unreachable at ${_apiClient.baseUrl} — tap to retry$detail';
  }

  void _openCommandPalette() {
    showDialog<void>(
      context: context,
      builder: (BuildContext ctx) {
        return AlertDialog(
          title: const Text('Prism Studio Command Palette ($_releaseVersion)'),
          content: SizedBox(
            width: 420,
            child: ListView(
              shrinkWrap: true,
              children: StudioWorkspace.values
                  .map(
                    (StudioWorkspace ws) => ListTile(
                      leading: Icon(ws.selectedIcon),
                      title: Text(ws.title),
                      subtitle: Text(ws.subtitle),
                      onTap: () {
                        Navigator.of(ctx).pop();
                        setState(() => _current = ws);
                      },
                    ),
                  )
                  .toList(),
            ),
          ),
        );
      },
    );
  }

  Widget _buildActiveView(StudioWorkspace ws) {
    final WidgetBuilder? custom = widget.workspaceBuilders?[ws];
    if (custom != null) return Builder(builder: custom);
    final ColorScheme cs = Theme.of(context).colorScheme;
    return Center(
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: 640),
        child: Card(
          margin: const EdgeInsets.all(24),
          child: Padding(
            padding: const EdgeInsets.all(24),
            child: Column(
              mainAxisSize: MainAxisSize.min,
              crossAxisAlignment: CrossAxisAlignment.start,
              children: <Widget>[
                Row(
                  children: <Widget>[
                    Icon(ws.selectedIcon, size: 32),
                    const SizedBox(width: 12),
                    Expanded(
                      child: Text(ws.title, style: Theme.of(context).textTheme.headlineSmall),
                    ),
                  ],
                ),
                const SizedBox(height: 12),
                Text(ws.subtitle),
                const SizedBox(height: 16),
                Wrap(
                  spacing: 8,
                  runSpacing: 8,
                  children: <Widget>[
                    const Chip(label: Text('Prism Browser $_releaseVersion')),
                    const Chip(label: Text('C++20 prismd + Native Engine')),
                    Chip(
                      avatar: Icon(
                        _controlPlaneOnline == true
                            ? Icons.check_circle
                            : _controlPlaneOnline == false
                                ? Icons.cloud_off
                                : Icons.sync,
                        size: 16,
                        color: _controlPlaneOnline == true
                            ? cs.primary
                            : _controlPlaneOnline == false
                                ? cs.error
                                : cs.outline,
                      ),
                      label: Text(_healthBadgeLabel()),
                    ),
                  ],
                ),
              ],
            ),
          ),
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final IconData statusIcon = _controlPlaneOnline == true
        ? Icons.check_circle
        : _controlPlaneOnline == false
            ? Icons.cloud_off
            : Icons.sync;
    final Color statusColor = _controlPlaneOnline == true
        ? cs.primary
        : _controlPlaneOnline == false
            ? cs.error
            : cs.outline;

    return CallbackShortcuts(
      bindings: <ShortcutActivator, VoidCallback>{
        const SingleActivator(LogicalKeyboardKey.keyK, control: true): _openCommandPalette,
        const SingleActivator(LogicalKeyboardKey.keyK, meta: true): _openCommandPalette,
      },
      child: LayoutBuilder(
        builder: (BuildContext context, BoxConstraints constraints) {
          final bool useRail = constraints.maxWidth >= 680;
          final bool isDesktop = constraints.maxWidth >= 1200;
          return Scaffold(
            appBar: AppBar(
              title: Text(_current.title),
              actions: <Widget>[
                Tooltip(
                  message: _healthTooltipMessage(),
                  child: ActionChip(
                    avatar: Icon(statusIcon, size: 18, color: statusColor),
                    label: Text(_healthBadgeLabel()),
                    onPressed: _pollHealth,
                  ),
                ),
                const SizedBox(width: 8),
                FilledButton.tonalIcon(
                  onPressed: _openCommandPalette,
                  icon: const Icon(Icons.search_rounded, size: 18),
                  label: const Text('Ctrl+K'),
                ),
                const SizedBox(width: 12),
              ],
            ),
            body: useRail
                ? Row(
                    children: <Widget>[
                      NavigationRail(
                        extended: isDesktop && _railExpanded,
                        selectedIndex: _current.index,
                        onDestinationSelected: (int i) =>
                            setState(() => _current = StudioWorkspace.values[i]),
                        leading: isDesktop
                            ? IconButton(
                                icon: Icon(_railExpanded ? Icons.menu_open : Icons.menu),
                                onPressed: () => setState(() => _railExpanded = !_railExpanded),
                              )
                            : null,
                        destinations: StudioWorkspace.values
                            .map(
                              (StudioWorkspace ws) => NavigationRailDestination(
                                icon: Icon(ws.icon),
                                selectedIcon: Icon(ws.selectedIcon),
                                label: Text(ws.shortLabel),
                              ),
                            )
                            .toList(),
                      ),
                      const VerticalDivider(width: 1, thickness: 1),
                      Expanded(
                        child: IndexedStack(
                          index: _current.index,
                          children: StudioWorkspace.values.map(_buildActiveView).toList(),
                        ),
                      ),
                    ],
                  )
                : IndexedStack(
                    index: _current.index,
                    children: StudioWorkspace.values.map(_buildActiveView).toList(),
                  ),
            bottomNavigationBar: useRail
                ? null
                : NavigationBar(
                    selectedIndex: _current.index,
                    onDestinationSelected: (int i) =>
                        setState(() => _current = StudioWorkspace.values[i]),
                    destinations: StudioWorkspace.values
                        .map(
                          (StudioWorkspace ws) => NavigationDestination(
                            icon: Icon(ws.icon),
                            selectedIcon: Icon(ws.selectedIcon),
                            label: ws.shortLabel,
                          ),
                        )
                        .toList(),
                  ),
          );
        },
      ),
    );
  }
}
