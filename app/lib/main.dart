// SPDX-License-Identifier: MIT OR Apache-2.0
// app/lib/main.dart
// Prism Browser v0.1.0-alpha.90 — Flutter Studio Desktop & Mobile Companion Shell
// Targets: Desktop (Windows, Linux, macOS) + Mobile Companion (Android, iOS).
// Zero third-party Dart dependencies (Flutter SDK & Dart core only).

import 'dart:async';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import 'core/api/prism_api_client.dart';
import 'screens/automation_and_agent_screen.dart';
import 'screens/backups_and_sync_screen.dart';
import 'screens/diagnostics_screen.dart';
import 'screens/fleet_and_reputation_screen.dart';
import 'screens/migrator_and_pool_screen.dart';
import 'screens/native_engine_screen.dart';
import 'screens/policy_and_mesh_screen.dart';
import 'screens/profiles_screen.dart';
import 'screens/recorder_and_sso_screen.dart';
import 'screens/security_vault_screen.dart';
import 'screens/siem_and_cdp_screen.dart';
import 'screens/tunnels_and_ramfs_screen.dart';
import 'theme/prism_theme.dart';
import 'widgets/command_palette_dialog.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  runApp(const PrismStudioApp());
}

abstract final class PrismStudioTheme {
  static const Color seedColor = PrismThemeTokens.seedColor;
  static const String releaseLabel = PrismThemeTokens.releaseLabel;

  static ThemeData build(Brightness brightness) {
    return buildPrismTheme(brightness);
  }
}

class PrismStudioApp extends StatefulWidget {
  const PrismStudioApp({super.key, this.initialThemeMode = ThemeMode.system});
  final ThemeMode initialThemeMode;

  @override
  State<PrismStudioApp> createState() => _PrismStudioAppState();
}

class _PrismStudioAppState extends State<PrismStudioApp> {
  late ThemeMode _themeMode = widget.initialThemeMode;

  void _cycleThemeMode() {
    setState(() {
      _themeMode = switch (_themeMode) {
        ThemeMode.system => ThemeMode.dark,
        ThemeMode.dark => ThemeMode.light,
        ThemeMode.light => ThemeMode.system,
      };
    });
  }

  void _setThemeMode(ThemeMode mode) {
    if (_themeMode == mode) return;
    setState(() => _themeMode = mode);
  }

  @override
  Widget build(BuildContext context) {
    return MaterialApp(
      title: 'Prism Browser — Studio (${PrismStudioTheme.releaseLabel})',
      debugShowCheckedModeBanner: false,
      themeMode: _themeMode,
      theme: PrismStudioTheme.build(Brightness.light),
      darkTheme: PrismStudioTheme.build(Brightness.dark),
      home: StudioNavigationHub(
        themeMode: _themeMode,
        onCycleThemeMode: _cycleThemeMode,
        onSelectThemeMode: _setThemeMode,
      ),
    );
  }
}

enum _DaemonHealthStatus { checking, online, offline }

final class _StudioDestination {
  const _StudioDestination({
    required this.title,
    required this.subtitle,
    required this.shortLabel,
    required this.icon,
    required this.selectedIcon,
    required this.digit,
    required this.key,
  });

  final String title;
  final String subtitle;
  final String shortLabel;
  final IconData icon;
  final IconData selectedIcon;
  final int digit;
  final LogicalKeyboardKey key;
}

final class _EnterpriseWorkspace {
  const _EnterpriseWorkspace({
    required this.id,
    required this.title,
    required this.subtitle,
    required this.icon,
    required this.builder,
  });

  final String id;
  final String title;
  final String subtitle;
  final IconData icon;
  final WidgetBuilder builder;
}

final class _SelectStudioTabIntent extends Intent {
  const _SelectStudioTabIntent(this.index);
  final int index;
}

class StudioNavigationHub extends StatefulWidget {
  const StudioNavigationHub({
    super.key,
    required this.themeMode,
    required this.onCycleThemeMode,
    required this.onSelectThemeMode,
    this.initialIndex = 0,
  }) : assert(initialIndex >= 0 && initialIndex < 5);

  final ThemeMode themeMode;
  final VoidCallback onCycleThemeMode;
  final ValueChanged<ThemeMode> onSelectThemeMode;
  final int initialIndex;

  @override
  State<StudioNavigationHub> createState() => _StudioNavigationHubState();
}

class _StudioNavigationHubState extends State<StudioNavigationHub> {
  static const List<_StudioDestination> _destinations = <_StudioDestination>[
    _StudioDestination(
      title: 'Browser Profiles',
      subtitle: 'Hardware-anchored isolated profiles & real-device captures',
      shortLabel: 'Profiles',
      icon: Icons.public_outlined,
      selectedIcon: Icons.public,
      digit: 1,
      key: LogicalKeyboardKey.digit1,
    ),
    _StudioDestination(
      title: 'Native C++20 Engine',
      subtitle: 'Chromium M159 & Gecko 159 overlay modules and C-ABI surface',
      shortLabel: 'Engine',
      icon: Icons.memory_outlined,
      selectedIcon: Icons.memory,
      digit: 2,
      key: LogicalKeyboardKey.digit2,
    ),
    _StudioDestination(
      title: 'Proxies & Tunnels',
      subtitle: 'Loopback HTTP/SOCKS5 relays, routing, and RAMFS mounts',
      shortLabel: 'Tunnels',
      icon: Icons.route_outlined,
      selectedIcon: Icons.route,
      digit: 3,
      key: LogicalKeyboardKey.digit3,
    ),
    _StudioDestination(
      title: 'Security Vault & TOTP',
      subtitle: 'AES-256-GCM zero-knowledge vault, TOTP, and key hygiene',
      shortLabel: 'Vault',
      icon: Icons.lock_outlined,
      selectedIcon: Icons.lock,
      digit: 4,
      key: LogicalKeyboardKey.digit4,
    ),
    _StudioDestination(
      title: 'Diagnostics',
      subtitle: 'Live prismd loopback health, telemetry, and self-test',
      shortLabel: 'Health',
      icon: Icons.health_and_safety_outlined,
      selectedIcon: Icons.health_and_safety,
      digit: 5,
      key: LogicalKeyboardKey.digit5,
    ),
  ];

  static const List<Widget> _screens = <Widget>[
    ProfilesScreen(key: PageStorageKey<String>('profiles_screen')),
    NativeEngineScreen(key: PageStorageKey<String>('native_engine_screen')),
    TunnelsAndRamfsScreen(key: PageStorageKey<String>('tunnels_and_ramfs')),
    SecurityVaultScreen(key: PageStorageKey<String>('security_vault')),
    DiagnosticsScreen(key: PageStorageKey<String>('diagnostics_screen')),
  ];

  static final List<_EnterpriseWorkspace> _extraWorkspaces =
      <_EnterpriseWorkspace>[
    _EnterpriseWorkspace(
      id: 'fleet',
      title: 'Fleet & Reputation',
      subtitle: 'Autoscaler, proxy trust gauge, and collision matrix',
      icon: Icons.auto_graph_rounded,
      builder: (_) => const FleetAndReputationScreen(),
    ),
    _EnterpriseWorkspace(
      id: 'automation',
      title: 'Automation & Agents',
      subtitle: 'BiDi/CDP driver controls and zero-JS automation',
      icon: Icons.smart_toy_outlined,
      builder: (_) => const AutomationAndAgentScreen(),
    ),
    _EnterpriseWorkspace(
      id: 'backups',
      title: 'Backups & Sync',
      subtitle: 'Encrypted portable vault snapshots and Drive sync',
      icon: Icons.cloud_sync_outlined,
      builder: (_) => const BackupsAndSyncScreen(),
    ),
    _EnterpriseWorkspace(
      id: 'migrator',
      title: 'Migrator & Pool',
      subtitle: 'Profile import/migration and warm worker pool',
      icon: Icons.swap_horiz_rounded,
      builder: (_) => const MigratorAndPoolScreen(),
    ),
    _EnterpriseWorkspace(
      id: 'policy',
      title: 'Policy & Mesh',
      subtitle: 'Enterprise RBAC policies and hardware anchor mesh',
      icon: Icons.policy_outlined,
      builder: (_) => const PolicyAndMeshScreen(),
    ),
    _EnterpriseWorkspace(
      id: 'recorder',
      title: 'Recorder & SSO',
      subtitle: 'Action macro recorder and OIDC/SAML enterprise SSO',
      icon: Icons.radio_button_checked_rounded,
      builder: (_) => const RecorderAndSsoScreen(),
    ),
    _EnterpriseWorkspace(
      id: 'siem',
      title: 'SIEM & CDP',
      subtitle: 'SHA-256 hash-chained audit ledger and CDP shield',
      icon: Icons.shield_outlined,
      builder: (_) => const SiemAndCdpScreen(),
    ),
  ];

  final PrismApiClient _healthClient = PrismApiClient(
    timeout: const Duration(seconds: 2),
  );
  late final Map<ShortcutActivator, Intent> _shortcuts = _buildShortcutMap();
  late final FocusNode _hubFocusNode =
      FocusNode(debugLabel: 'StudioNavigationHub');
  late int _selectedIndex = widget.initialIndex;

  _DaemonHealthStatus _daemonStatus = _DaemonHealthStatus.checking;
  int? _daemonLatencyMs;
  String? _daemonVersion;
  bool _isCheckingHealth = false;

  static Map<ShortcutActivator, Intent> _buildShortcutMap() {
    final Map<ShortcutActivator, Intent> bindings =
        <ShortcutActivator, Intent>{};
    for (int i = 0; i < _destinations.length; i++) {
      final LogicalKeyboardKey digitKey = _destinations[i].key;
      final _SelectStudioTabIntent intent = _SelectStudioTabIntent(i);
      bindings[SingleActivator(digitKey, control: true, includeRepeats: false)] =
          intent;
      bindings[SingleActivator(digitKey, meta: true, includeRepeats: false)] =
          intent;
    }
    return bindings;
  }

  @override
  void initState() {
    super.initState();
    unawaited(_refreshDaemonHealth());
  }

  @override
  void dispose() {
    _hubFocusNode.dispose();
    super.dispose();
  }

  Future<void> _refreshDaemonHealth() async {
    if (_isCheckingHealth) return;
    _isCheckingHealth = true;
    if (mounted) {
      setState(() => _daemonStatus = _DaemonHealthStatus.checking);
    }
    final Stopwatch watch = Stopwatch()..start();
    try {
      final Map<String, dynamic> payload = await _healthClient.getHealth();
      watch.stop();
      if (!mounted) return;
      final Object? rawVersion = payload['version'];
      setState(() {
        _daemonStatus = _DaemonHealthStatus.online;
        _daemonLatencyMs = watch.elapsedMilliseconds;
        _daemonVersion = rawVersion is String && rawVersion.isNotEmpty
            ? rawVersion
            : null;
      });
    } catch (_) {
      watch.stop();
      if (!mounted) return;
      setState(() {
        _daemonStatus = _DaemonHealthStatus.offline;
        _daemonLatencyMs = null;
        _daemonVersion = null;
      });
    } finally {
      _isCheckingHealth = false;
    }
  }

  void _selectTab(int index) {
    if (index < 0 || index >= _screens.length || index == _selectedIndex) return;
    setState(() => _selectedIndex = index);
  }

  void _pushEnterpriseWorkspace(
    BuildContext context,
    _EnterpriseWorkspace ws,
  ) {
    Navigator.of(context).push(
      MaterialPageRoute<void>(
        builder: (BuildContext routeCtx) => Scaffold(
          appBar: AppBar(title: Text(ws.title)),
          body: ws.builder(routeCtx),
        ),
      ),
    );
  }

  void _openEnterpriseWorkspaceById(BuildContext context, String id) {
    for (final _EnterpriseWorkspace ws in _extraWorkspaces) {
      if (ws.id == id) {
        _pushEnterpriseWorkspace(context, ws);
        return;
      }
    }
  }

  void _openCommandPalette(BuildContext context) {
    CommandPaletteDialog.show(
      context,
      currentTabIndex: _selectedIndex,
      onSelectTab: _selectTab,
      onOpenWorkspace: (String id) => _openEnterpriseWorkspaceById(context, id),
      onCycleThemeMode: widget.onCycleThemeMode,
      onSelectThemeMode: widget.onSelectThemeMode,
      onRefreshDaemonHealth: _refreshDaemonHealth,
      themeMode: widget.themeMode,
      daemonOnline: _daemonStatus == _DaemonHealthStatus.online,
      daemonStatusLabel: _daemonBadgeLabel,
    );
  }

  IconData _themeIcon(ThemeMode mode) => switch (mode) {
        ThemeMode.system => Icons.brightness_auto_outlined,
        ThemeMode.light => Icons.light_mode_outlined,
        ThemeMode.dark => Icons.dark_mode_outlined,
      };

  String _themeLabel(ThemeMode mode) => switch (mode) {
        ThemeMode.system => 'System',
        ThemeMode.light => 'Light',
        ThemeMode.dark => 'Dark',
      };

  String get _daemonBadgeLabel => switch (_daemonStatus) {
        _DaemonHealthStatus.online =>
          _daemonLatencyMs != null ? 'prismd ${_daemonLatencyMs}ms' : 'prismd Online',
        _DaemonHealthStatus.checking => 'Checking prismd…',
        _DaemonHealthStatus.offline => 'prismd Offline',
      };

  String get _daemonTooltip => switch (_daemonStatus) {
        _DaemonHealthStatus.online =>
          'prismd connected on 127.0.0.1:17777${_daemonVersion != null ? ' ($_daemonVersion)' : ''} • Click to refresh',
        _DaemonHealthStatus.checking =>
          'Probing C++20 prismd on 127.0.0.1:17777…',
        _DaemonHealthStatus.offline =>
          'prismd unreachable on 127.0.0.1:17777 • Click to retry',
      };

  void _openWorkspacesSheet(BuildContext context) {
    final ThemeData theme = Theme.of(context);
    final bool isDark = theme.brightness == Brightness.dark;
    final PrismColors palette =
        theme.extension<PrismColors>() ??
            (isDark ? PrismColors.dark : PrismColors.light);
    showModalBottomSheet<void>(
      context: context,
      isScrollControlled: true,
      backgroundColor: palette.card,
      shape: const RoundedRectangleBorder(
        borderRadius: BorderRadius.vertical(top: Radius.circular(20)),
      ),
      builder: (BuildContext sheetContext) {
        return SafeArea(
          child: Padding(
            padding: const EdgeInsets.fromLTRB(24, 16, 24, 24),
            child: Column(
              mainAxisSize: MainAxisSize.min,
              crossAxisAlignment: CrossAxisAlignment.start,
              children: <Widget>[
                Row(
                  children: <Widget>[
                    Icon(Icons.apps_rounded, color: theme.colorScheme.primary),
                    const SizedBox(width: 10),
                    Text(
                      'Enterprise Workspaces',
                      style: theme.textTheme.titleMedium
                          ?.copyWith(fontWeight: FontWeight.w700),
                    ),
                    const Spacer(),
                    IconButton(
                      onPressed: () => Navigator.of(sheetContext).pop(),
                      icon: const Icon(Icons.close_rounded),
                    ),
                  ],
                ),
                const SizedBox(height: 12),
                Flexible(
                  child: ListView.separated(
                    shrinkWrap: true,
                    itemCount: _extraWorkspaces.length,
                    separatorBuilder: (_, __) => const SizedBox(height: 8),
                    itemBuilder: (_, int i) {
                      final _EnterpriseWorkspace ws = _extraWorkspaces[i];
                      return Material(
                        color: palette.sidebar,
                        borderRadius: BorderRadius.circular(12),
                        child: ListTile(
                          shape: RoundedRectangleBorder(
                            borderRadius: BorderRadius.circular(12),
                            side: BorderSide(color: palette.border),
                          ),
                          leading: Icon(ws.icon, color: theme.colorScheme.primary),
                          title: Text(
                            ws.title,
                            style: const TextStyle(fontWeight: FontWeight.w600),
                          ),
                          subtitle: Text(ws.subtitle),
                          trailing: const Icon(
                            Icons.arrow_forward_ios_rounded,
                            size: 15,
                          ),
                          onTap: () {
                            Navigator.of(sheetContext).pop();
                            _pushEnterpriseWorkspace(context, ws);
                          },
                        ),
                      );
                    },
                  ),
                ),
              ],
            ),
          ),
        );
      },
    );
  }

  Widget _buildBrandHeader(
    BuildContext context,
    bool isWide,
    PrismColors palette,
  ) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    return Padding(
      padding: EdgeInsets.fromLTRB(isWide ? 16 : 8, 16, isWide ? 16 : 8, 12),
      child: Row(
        mainAxisSize: MainAxisSize.min,
        children: <Widget>[
          Container(
            width: 36,
            height: 36,
            decoration: BoxDecoration(
              gradient: LinearGradient(
                colors: <Color>[cs.primary, cs.tertiary],
                begin: Alignment.topLeft,
                end: Alignment.bottomRight,
              ),
              borderRadius: BorderRadius.circular(10),
            ),
            child: const Icon(
              Icons.change_history_rounded,
              color: Colors.white,
              size: 20,
            ),
          ),
          if (isWide) ...<Widget>[
            const SizedBox(width: 12),
            Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              mainAxisSize: MainAxisSize.min,
              children: <Widget>[
                const Text(
                  'Prism Studio',
                  style: TextStyle(
                    fontSize: 15,
                    fontWeight: FontWeight.w700,
                    letterSpacing: -0.2,
                  ),
                ),
                Text(
                  PrismStudioTheme.releaseLabel,
                  style: TextStyle(
                    fontSize: 11,
                    color: palette.idle,
                    fontWeight: FontWeight.w500,
                  ),
                ),
              ],
            ),
          ],
        ],
      ),
    );
  }

  Widget _buildDaemonHealthBadge(BuildContext context, PrismColors palette) {
    final ThemeData theme = Theme.of(context);
    final Color statusColor = switch (_daemonStatus) {
      _DaemonHealthStatus.online => palette.running,
      _DaemonHealthStatus.checking => palette.warning,
      _DaemonHealthStatus.offline => palette.danger,
    };

    return Tooltip(
      message: _daemonTooltip,
      child: Material(
        color: palette.card,
        borderRadius: BorderRadius.circular(999),
        child: InkWell(
          onTap: _refreshDaemonHealth,
          borderRadius: BorderRadius.circular(999),
          child: Container(
            padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 7),
            decoration: BoxDecoration(
              borderRadius: BorderRadius.circular(999),
              border: Border.all(color: palette.border),
            ),
            child: Row(
              mainAxisSize: MainAxisSize.min,
              children: <Widget>[
                Container(
                  width: 8,
                  height: 8,
                  decoration: BoxDecoration(
                    shape: BoxShape.circle,
                    color: statusColor,
                  ),
                ),
                const SizedBox(width: 8),
                Text(
                  _daemonBadgeLabel,
                  style: theme.textTheme.labelSmall?.copyWith(
                    fontWeight: FontWeight.w600,
                    color: theme.colorScheme.onSurface,
                  ),
                ),
                const SizedBox(width: 6),
                Icon(
                  Icons.refresh_rounded,
                  size: 14,
                  color: palette.idle,
                ),
              ],
            ),
          ),
        ),
      ),
    );
  }

  Widget _buildCommandPaletteButton(BuildContext context, PrismColors palette) {
    final ThemeData theme = Theme.of(context);
    return Tooltip(
      message: 'Open Command Palette (Ctrl/Cmd+K)',
      child: Material(
        color: palette.card,
        borderRadius: BorderRadius.circular(PrismThemeTokens.controlBorderRadius),
        child: InkWell(
          onTap: () => _openCommandPalette(context),
          borderRadius:
              BorderRadius.circular(PrismThemeTokens.controlBorderRadius),
          child: Container(
            padding: const EdgeInsets.symmetric(horizontal: 12, vertical: 7),
            decoration: BoxDecoration(
              borderRadius:
                  BorderRadius.circular(PrismThemeTokens.controlBorderRadius),
              border: Border.all(color: palette.border),
            ),
            child: Row(
              mainAxisSize: MainAxisSize.min,
              children: <Widget>[
                Icon(
                  Icons.search_rounded,
                  size: 16,
                  color: palette.idle,
                ),
                const SizedBox(width: 8),
                Text(
                  'Command Palette',
                  style: theme.textTheme.labelMedium?.copyWith(
                    color: palette.idle,
                    fontWeight: FontWeight.w500,
                  ),
                ),
                const SizedBox(width: 10),
                Container(
                  padding: const EdgeInsets.symmetric(
                    horizontal: 6,
                    vertical: 2,
                  ),
                  decoration: BoxDecoration(
                    color: palette.sidebar,
                    borderRadius: BorderRadius.circular(5),
                    border: Border.all(color: palette.border),
                  ),
                  child: Text(
                    '⌘K',
                    style: theme.textTheme.labelSmall?.copyWith(
                      fontSize: 10.5,
                      color: palette.idle,
                      fontWeight: FontWeight.w700,
                    ),
                  ),
                ),
              ],
            ),
          ),
        ),
      ),
    );
  }

  Widget _buildDesktopHeaderBar(BuildContext context, PrismColors palette) {
    final ThemeData theme = Theme.of(context);
    final _StudioDestination active = _destinations[_selectedIndex];
    return Container(
      height: PrismThemeTokens.studioHeaderHeight,
      padding: const EdgeInsets.symmetric(horizontal: 20),
      decoration: BoxDecoration(
        color: palette.sidebar,
        border: Border(bottom: BorderSide(color: palette.border)),
      ),
      child: Row(
        children: <Widget>[
          Icon(active.selectedIcon, size: 20, color: theme.colorScheme.primary),
          const SizedBox(width: 10),
          Expanded(
            child: Column(
              mainAxisAlignment: MainAxisAlignment.center,
              crossAxisAlignment: CrossAxisAlignment.start,
              children: <Widget>[
                Text(
                  active.title,
                  style: theme.textTheme.titleSmall?.copyWith(
                    fontWeight: FontWeight.w700,
                    fontSize: 15,
                  ),
                  overflow: TextOverflow.ellipsis,
                ),
                Text(
                  active.subtitle,
                  style: theme.textTheme.bodySmall?.copyWith(
                    color: palette.idle,
                    fontSize: 12,
                  ),
                  overflow: TextOverflow.ellipsis,
                ),
              ],
            ),
          ),
          const SizedBox(width: 12),
          _buildDaemonHealthBadge(context, palette),
          const SizedBox(width: 10),
          _buildCommandPaletteButton(context, palette),
          const SizedBox(width: 10),
          OutlinedButton.icon(
            onPressed: () => _openWorkspacesSheet(context),
            icon: const Icon(Icons.apps_rounded, size: 17),
            label: const Text('All 12 Workspaces'),
            style: OutlinedButton.styleFrom(
              padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 10),
              side: BorderSide(color: palette.border),
              shape: RoundedRectangleBorder(
                borderRadius: BorderRadius.circular(
                  PrismThemeTokens.controlBorderRadius,
                ),
              ),
            ),
          ),
        ],
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final ThemeData theme = Theme.of(context);
    final bool isDark = theme.brightness == Brightness.dark;
    final PrismColors palette =
        theme.extension<PrismColors>() ??
            (isDark ? PrismColors.dark : PrismColors.light);

    return Shortcuts(
      shortcuts: _shortcuts,
      child: Actions(
        actions: <Type, Action<Intent>>{
          _SelectStudioTabIntent: CallbackAction<_SelectStudioTabIntent>(
            onInvoke: (_SelectStudioTabIntent intent) {
              _selectTab(intent.index);
              return null;
            },
          ),
        },
        child: CommandPaletteShortcut(
          currentTabIndex: _selectedIndex,
          onSelectTab: _selectTab,
          onOpenWorkspace: (String id) =>
              _openEnterpriseWorkspaceById(context, id),
          onCycleThemeMode: widget.onCycleThemeMode,
          onSelectThemeMode: widget.onSelectThemeMode,
          onRefreshDaemonHealth: _refreshDaemonHealth,
          themeMode: widget.themeMode,
          daemonOnline: _daemonStatus == _DaemonHealthStatus.online,
          daemonStatusLabel: _daemonBadgeLabel,
          child: Focus(
            focusNode: _hubFocusNode,
            autofocus: true,
            child: LayoutBuilder(
              builder: (BuildContext context, BoxConstraints constraints) {
                final bool useRail = constraints.maxWidth >= 840;
                final bool isWide = constraints.maxWidth >= 1120;
                return Scaffold(
                  appBar: useRail
                      ? null
                      : AppBar(
                          title: Text(_destinations[_selectedIndex].title),
                          actions: <Widget>[
                            IconButton(
                              tooltip: 'Command Palette (Ctrl/Cmd+K)',
                              onPressed: () => _openCommandPalette(context),
                              icon: const Icon(Icons.terminal_rounded),
                            ),
                            IconButton(
                              tooltip: 'Enterprise Workspaces',
                              onPressed: () => _openWorkspacesSheet(context),
                              icon: const Icon(Icons.apps_rounded),
                            ),
                            IconButton(
                              tooltip: 'Theme: ${_themeLabel(widget.themeMode)}',
                              onPressed: widget.onCycleThemeMode,
                              icon: Icon(_themeIcon(widget.themeMode)),
                            ),
                          ],
                        ),
                  body: SafeArea(
                    child: Row(
                      children: <Widget>[
                        if (useRail) ...<Widget>[
                          NavigationRail(
                            extended: isWide,
                            minExtendedWidth: PrismThemeTokens.sidebarWidth,
                            backgroundColor: palette.sidebar,
                            selectedIndex: _selectedIndex,
                            onDestinationSelected: _selectTab,
                            labelType: isWide
                                ? NavigationRailLabelType.none
                                : NavigationRailLabelType.all,
                            leading: _buildBrandHeader(context, isWide, palette),
                            trailing: Expanded(
                              child: Align(
                                alignment: Alignment.bottomCenter,
                                child: Padding(
                                  padding: const EdgeInsets.only(bottom: 16),
                                  child: IconButton(
                                    tooltip:
                                        'Theme: ${_themeLabel(widget.themeMode)}',
                                    onPressed: widget.onCycleThemeMode,
                                    icon: Icon(_themeIcon(widget.themeMode)),
                                  ),
                                ),
                              ),
                            ),
                            destinations: <NavigationRailDestination>[
                              for (final _StudioDestination d in _destinations)
                                NavigationRailDestination(
                                  icon: Icon(d.icon),
                                  selectedIcon: Icon(d.selectedIcon),
                                  label: Text(d.shortLabel),
                                ),
                            ],
                          ),
                          const VerticalDivider(width: 1),
                        ],
                        Expanded(
                          child: Column(
                            children: <Widget>[
                              if (useRail)
                                _buildDesktopHeaderBar(context, palette),
                              Expanded(
                                child: IndexedStack(
                                  key: const ValueKey<String>(
                                    'studio_tab_stack',
                                  ),
                                  index: _selectedIndex,
                                  children: _screens,
                                ),
                              ),
                            ],
                          ),
                        ),
                      ],
                    ),
                  ),
                  bottomNavigationBar: useRail
                      ? null
                      : NavigationBar(
                          selectedIndex: _selectedIndex,
                          onDestinationSelected: _selectTab,
                          destinations: <NavigationDestination>[
                            for (final _StudioDestination d in _destinations)
                              NavigationDestination(
                                icon: Icon(d.icon),
                                selectedIcon: Icon(d.selectedIcon),
                                label: d.shortLabel,
                              ),
                          ],
                        ),
                );
              },
            ),
          ),
        ),
      ),
    );
  }
}
