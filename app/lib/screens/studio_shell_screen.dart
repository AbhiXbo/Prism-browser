// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.90 — Adaptive Flutter Studio Navigation Shell (C++20 prismd)
// Zero third-party Dart packages (Flutter SDK + dart:async + PrismApiClient).

import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../core/api/prism_api_client.dart';
import '../core/i18n/prism_l10n.dart';
import '../widgets/command_palette_dialog.dart';
import 'automation_and_agent_screen.dart';
import 'backups_and_sync_screen.dart';
import 'diagnostics_screen.dart';
import 'migrator_and_pool_screen.dart';
import 'profiles_screen.dart';
import 'security_vault_screen.dart';

class _OpenPaletteIntent extends Intent {
  const _OpenPaletteIntent();
}

/// Adaptive 5-Platform Prism Studio Navigation Shell (v0.1.0-alpha.90, C++20 prismd).
/// Switches between Desktop NavigationRail and Mobile NavigationBar,
/// polls live C++20 `prismd` status via `PrismApiClient.getHealth()`,
/// and supports 6-language switching (en/hi/de/ja/es/zh) plus Cmd/Ctrl+K Command Palette.
class StudioShellScreen extends StatefulWidget {
  const StudioShellScreen({
    super.key,
    this.apiClient,
    this.healthPollInterval = const Duration(seconds: 5),
  });

  final PrismApiClient? apiClient;
  final Duration healthPollInterval;

  @override
  State<StudioShellScreen> createState() => _StudioShellScreenState();
}

class _StudioShellScreenState extends State<StudioShellScreen> {
  static const String _releaseVersion = 'v0.1.0-alpha.90';

  int _selectedIndex = 0;
  String _localeCode = 'en';

  late final PrismApiClient _apiClient;
  bool? _controlPlaneOnline;
  int? _latencyMs;
  String? _reportedVersion;
  String? _healthError;
  bool _isPollingHealth = false;
  Timer? _healthTimer;

  static final List<Widget> _screens = <Widget>[
    const ProfilesScreen(),
    const MigratorAndPoolScreen(),
    const AutomationAndAgentScreen(),
    const BackupsAndSyncScreen(),
    const SecurityVaultScreen(),
    const DiagnosticsScreen(),
  ];

  @override
  void initState() {
    super.initState();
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
        _healthError = isHealthy
            ? null
            : 'Unexpected status: ${status.isEmpty ? 'unknown' : status}';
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

  String _healthShortLabel() {
    if (_controlPlaneOnline == null) {
      return 'Checking…';
    }
    if (_controlPlaneOnline == true) {
      final String latency = _latencyMs != null ? ' · ${_latencyMs}ms' : '';
      return 'Online$latency';
    }
    return 'Offline';
  }

  String _healthTooltipMessage() {
    if (_controlPlaneOnline == null) {
      return 'Checking C++20 prismd at ${_apiClient.baseUrl}/api/v1/health';
    }
    if (_controlPlaneOnline == true) {
      final String versionNote =
          _reportedVersion != null ? ' ($_reportedVersion)' : '';
      return 'C++20 prismd connected at ${_apiClient.baseUrl}$versionNote — tap to refresh';
    }
    final String detail = _healthError != null ? '\n$_healthError' : '';
    return 'C++20 prismd unreachable at ${_apiClient.baseUrl} — tap to retry$detail';
  }

  Color _healthStatusColor(ColorScheme colorScheme) {
    if (_controlPlaneOnline == true) return Colors.green;
    if (_controlPlaneOnline == false) return colorScheme.error;
    return colorScheme.outline;
  }

  IconData _healthStatusIcon() {
    if (_controlPlaneOnline == true) return Icons.check_circle_outline;
    if (_controlPlaneOnline == false) return Icons.cloud_off_outlined;
    return Icons.sync;
  }

  Widget _buildHealthBadge(BuildContext context, {required bool compact}) {
    final ColorScheme colorScheme = Theme.of(context).colorScheme;
    final Color statusColor = _healthStatusColor(colorScheme);
    final Widget badge = compact
        ? IconButton(
            onPressed: () => unawaited(_pollHealth()),
            icon: Icon(_healthStatusIcon(), color: statusColor, size: 20),
          )
        : ActionChip(
            avatar: Icon(_healthStatusIcon(), color: statusColor, size: 16),
            label: Text(
              _healthShortLabel(),
              overflow: TextOverflow.ellipsis,
            ),
            onPressed: () => unawaited(_pollHealth()),
            visualDensity: VisualDensity.compact,
          );

    return Tooltip(
      message: _healthTooltipMessage(),
      child: badge,
    );
  }

  void _openCommandPalette() {
    showDialog<void>(
      context: context,
      builder: (_) => const CommandPaletteDialog(),
    );
  }

  @override
  Widget build(BuildContext context) {
    final PrismL10n l10n = PrismL10n(_localeCode);
    final List<(IconData, String)> destinations = <(IconData, String)>[
      (Icons.layers_outlined, l10n.t('nav_profiles')),
      (Icons.public_outlined, l10n.t('nav_proxies')),
      (Icons.smart_toy_outlined, l10n.t('nav_automation')),
      (Icons.cloud_sync_outlined, l10n.t('nav_backups')),
      (Icons.shield_outlined, l10n.t('nav_security')),
      (Icons.analytics_outlined, l10n.t('nav_diagnostics')),
    ];

    return Shortcuts(
      shortcuts: const <ShortcutActivator, Intent>{
        SingleActivator(LogicalKeyboardKey.keyK, control: true):
            _OpenPaletteIntent(),
        SingleActivator(LogicalKeyboardKey.keyK, meta: true):
            _OpenPaletteIntent(),
      },
      child: Actions(
        actions: <Type, Action<Intent>>{
          _OpenPaletteIntent: CallbackAction<_OpenPaletteIntent>(
            onInvoke: (_) {
              _openCommandPalette();
              return null;
            },
          ),
        },
        child: Focus(
          autofocus: true,
          child: LayoutBuilder(
            builder: (BuildContext context, BoxConstraints constraints) {
              final bool isDesktop = constraints.maxWidth >= 840;
              final bool isExtended = constraints.maxWidth >= 1200;
              if (isDesktop) {
                return Scaffold(
                  body: Row(
                    children: <Widget>[
                      NavigationRail(
                        extended: isExtended,
                        selectedIndex: _selectedIndex,
                        onDestinationSelected: (int i) =>
                            setState(() => _selectedIndex = i),
                        leading: Padding(
                          padding: const EdgeInsets.symmetric(vertical: 12),
                          child: Column(
                            children: <Widget>[
                              const Icon(Icons.auto_awesome_mosaic, size: 28),
                              const SizedBox(height: 4),
                              Text(
                                isExtended
                                    ? 'Prism Studio $_releaseVersion'
                                    : _releaseVersion,
                                style: Theme.of(context).textTheme.labelSmall,
                                textAlign: TextAlign.center,
                              ),
                              const SizedBox(height: 6),
                              IconButton(
                                tooltip: l10n.t('cmd_palette_hint'),
                                onPressed: _openCommandPalette,
                                icon: const Icon(Icons.search),
                              ),
                            ],
                          ),
                        ),
                        trailing: Padding(
                          padding: const EdgeInsets.only(bottom: 12),
                          child: Column(
                            mainAxisSize: MainAxisSize.min,
                            children: <Widget>[
                              _buildHealthBadge(context, compact: !isExtended),
                              const SizedBox(height: 4),
                              PopupMenuButton<String>(
                                tooltip: 'Language',
                                icon: const Icon(Icons.translate),
                                onSelected: (String code) =>
                                    setState(() => _localeCode = code),
                                itemBuilder: (_) => PrismL10n.supportedCodes
                                    .map(
                                      (String c) => PopupMenuItem<String>(
                                        value: c,
                                        child: Text(
                                          '${PrismL10n.languageNames[c]} ($c)',
                                        ),
                                      ),
                                    )
                                    .toList(),
                              ),
                            ],
                          ),
                        ),
                        destinations: destinations
                            .map(
                              ((IconData, String) d) =>
                                  NavigationRailDestination(
                                icon: Icon(d.$1),
                                label: Text(d.$2),
                              ),
                            )
                            .toList(),
                      ),
                      const VerticalDivider(width: 1),
                      Expanded(child: _screens[_selectedIndex]),
                    ],
                  ),
                );
              }

              return Scaffold(
                appBar: AppBar(
                  title: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    mainAxisSize: MainAxisSize.min,
                    children: <Widget>[
                      Text(l10n.t('app_title')),
                      Text(
                        _releaseVersion,
                        style: Theme.of(context).textTheme.labelSmall,
                      ),
                    ],
                  ),
                  actions: <Widget>[
                    _buildHealthBadge(context, compact: true),
                    IconButton(
                      tooltip: l10n.t('cmd_palette_hint'),
                      onPressed: _openCommandPalette,
                      icon: const Icon(Icons.search),
                    ),
                    PopupMenuButton<String>(
                      tooltip: 'Language',
                      icon: const Icon(Icons.translate),
                      onSelected: (String code) =>
                          setState(() => _localeCode = code),
                      itemBuilder: (_) => PrismL10n.supportedCodes
                          .map(
                            (String c) => PopupMenuItem<String>(
                              value: c,
                              child: Text('${PrismL10n.languageNames[c]} ($c)'),
                            ),
                          )
                          .toList(),
                    ),
                  ],
                ),
                body: _screens[_selectedIndex],
                bottomNavigationBar: NavigationBar(
                  selectedIndex: _selectedIndex,
                  onDestinationSelected: (int i) =>
                      setState(() => _selectedIndex = i),
                  destinations: destinations
                      .map(
                        ((IconData, String) d) => NavigationDestination(
                          icon: Icon(d.$1),
                          label: d.$2,
                        ),
                      )
                      .toList(),
                ),
              );
            },
          ),
        ),
      ),
    );
  }
}
