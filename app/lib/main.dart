// app/lib/main.dart
// Prism Browser v0.1.0-alpha.8 — Flutter Profile Manager & Native C++20 Bridge
// Targets: Desktop (Windows, Linux, macOS) + Mobile Companion (Android, iOS).
// Zero third-party Dart dependencies (Flutter SDK & Dart core only).

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import 'screens/diagnostics_screen.dart';
import 'screens/native_engine_screen.dart';
import 'screens/profiles_screen.dart';
import 'screens/security_vault_screen.dart';
import 'screens/tunnels_and_ramfs_screen.dart';

void main() {
  WidgetsFlutterBinding.ensureInitialized();
  runApp(const PrismStudioApp());
}

abstract final class PrismStudioTheme {
  static const Color seedColor = Color(0xFF2F5BFF);
  static const String releaseLabel = 'v0.1.0-alpha.8';

  static ThemeData build(Brightness brightness) {
    final ColorScheme colorScheme = ColorScheme.fromSeed(
      seedColor: seedColor,
      brightness: brightness,
    );

    return ThemeData(
      useMaterial3: true,
      colorScheme: colorScheme,
      scaffoldBackgroundColor: colorScheme.surface,
      appBarTheme: AppBarTheme(
        backgroundColor: colorScheme.surface,
        foregroundColor: colorScheme.onSurface,
        elevation: 0,
        scrolledUnderElevation: 1,
        centerTitle: false,
      ),
      cardTheme: CardThemeData(
        color: colorScheme.surfaceContainerLow,
        elevation: 0,
        shape: RoundedRectangleBorder(
          borderRadius: BorderRadius.circular(14),
          side: BorderSide(color: colorScheme.outlineVariant),
        ),
        margin: EdgeInsets.zero,
      ),
    );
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
      title: 'Prism Browser — Profile Manager (${PrismStudioTheme.releaseLabel})',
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

final class _StudioDestination {
  const _StudioDestination({
    required this.title,
    required this.shortLabel,
    required this.icon,
    required this.selectedIcon,
    required this.digit,
    required this.key,
  });

  final String title;
  final String shortLabel;
  final IconData icon;
  final IconData selectedIcon;
  final int digit;
  final LogicalKeyboardKey key;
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
      shortLabel: 'Profiles',
      icon: Icons.public_outlined,
      selectedIcon: Icons.public,
      digit: 1,
      key: LogicalKeyboardKey.digit1,
    ),
    _StudioDestination(
      title: 'Native C++20 Engine',
      shortLabel: 'Engine',
      icon: Icons.memory_outlined,
      selectedIcon: Icons.memory,
      digit: 2,
      key: LogicalKeyboardKey.digit2,
    ),
    _StudioDestination(
      title: 'Proxies & Tunnels',
      shortLabel: 'Tunnels',
      icon: Icons.route_outlined,
      selectedIcon: Icons.route,
      digit: 3,
      key: LogicalKeyboardKey.digit3,
    ),
    _StudioDestination(
      title: 'Security Vault & TOTP',
      shortLabel: 'Vault',
      icon: Icons.lock_outlined,
      selectedIcon: Icons.lock,
      digit: 4,
      key: LogicalKeyboardKey.digit4,
    ),
    _StudioDestination(
      title: 'Diagnostics',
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

  late final Map<ShortcutActivator, Intent> _shortcuts = _buildShortcutMap();
  late final FocusNode _hubFocusNode = FocusNode(debugLabel: 'StudioNavigationHub');
  late int _selectedIndex = widget.initialIndex;

  static Map<ShortcutActivator, Intent> _buildShortcutMap() {
    final Map<ShortcutActivator, Intent> bindings = <ShortcutActivator, Intent>{};
    for (int i = 0; i < _destinations.length; i++) {
      final LogicalKeyboardKey digitKey = _destinations[i].key;
      final _SelectStudioTabIntent intent = _SelectStudioTabIntent(i);
      bindings[SingleActivator(digitKey, control: true, includeRepeats: false)] = intent;
      bindings[SingleActivator(digitKey, meta: true, includeRepeats: false)] = intent;
    }
    return bindings;
  }

  @override
  void dispose() {
    _hubFocusNode.dispose();
    super.dispose();
  }

  void _selectTab(int index) {
    if (index < 0 || index >= _screens.length || index == _selectedIndex) return;
    setState(() => _selectedIndex = index);
  }

  IconData _themeIcon(ThemeMode mode) => switch (mode) {
    ThemeMode.system => Icons.brightness_auto_outlined,
    ThemeMode.light => Icons.light_mode_outlined,
    ThemeMode.dark => Icons.dark_mode_outlined,
  };

  @override
  Widget build(BuildContext context) {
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
        child: Focus(
          focusNode: _hubFocusNode,
          autofocus: true,
          child: LayoutBuilder(
            builder: (BuildContext context, BoxConstraints constraints) {
              final bool useRail = constraints.maxWidth >= 840;
              return Scaffold(
                appBar: useRail
                    ? null
                    : AppBar(
                        title: Text(_destinations[_selectedIndex].title),
                        actions: <Widget>[
                          IconButton(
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
                          selectedIndex: _selectedIndex,
                          onDestinationSelected: _selectTab,
                          labelType: NavigationRailLabelType.all,
                          trailing: IconButton(
                            onPressed: widget.onCycleThemeMode,
                            icon: Icon(_themeIcon(widget.themeMode)),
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
                        child: IndexedStack(
                          key: const ValueKey<String>('studio_tab_stack'),
                          index: _selectedIndex,
                          children: _screens,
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
    );
  }
}
