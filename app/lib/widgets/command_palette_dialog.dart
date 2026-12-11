// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.90 — Command Palette Dialog (C++20 prismd)
// Wired to all 12 Studio workspaces (5 primary tabs + 7 enterprise workspaces),
// theme switching, live prismd health refresh, and profile quick-actions.
// Zero third-party Dart dependencies (Flutter SDK & Dart core only).

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../core/state/prism_store.dart';
import '../theme/prism_theme.dart';

class _WorkspaceTabItem {
  const _WorkspaceTabItem({
    required this.index,
    required this.shortLabel,
    required this.title,
    required this.subtitle,
    required this.shortcutLabel,
    required this.icon,
    required this.keywords,
  });

  final int index;
  final String shortLabel;
  final String title;
  final String subtitle;
  final String shortcutLabel;
  final IconData icon;
  final String keywords;
}

class _EnterpriseWorkspaceItem {
  const _EnterpriseWorkspaceItem({
    required this.id,
    required this.title,
    required this.subtitle,
    required this.icon,
    required this.keywords,
  });

  final String id;
  final String title;
  final String subtitle;
  final IconData icon;
  final String keywords;
}

class CommandPaletteShortcut extends StatelessWidget {
  const CommandPaletteShortcut({
    super.key,
    required this.child,
    this.store,
    this.onCreateProfile,
    this.onSelectTab,
    this.onOpenWorkspace,
    this.onCycleThemeMode,
    this.onSelectThemeMode,
    this.onRefreshDaemonHealth,
    this.currentTabIndex,
    this.themeMode,
    this.daemonOnline,
    this.daemonStatusLabel,
  });

  final PrismStore? store;
  final Widget child;
  final VoidCallback? onCreateProfile;
  final ValueChanged<int>? onSelectTab;
  final ValueChanged<String>? onOpenWorkspace;
  final VoidCallback? onCycleThemeMode;
  final ValueChanged<ThemeMode>? onSelectThemeMode;
  final VoidCallback? onRefreshDaemonHealth;
  final int? currentTabIndex;
  final ThemeMode? themeMode;
  final bool? daemonOnline;
  final String? daemonStatusLabel;

  @override
  Widget build(BuildContext context) {
    void openPalette() {
      CommandPaletteDialog.show(
        context,
        store: store,
        onCreateProfile: onCreateProfile,
        onSelectTab: onSelectTab,
        onOpenWorkspace: onOpenWorkspace,
        onCycleThemeMode: onCycleThemeMode,
        onSelectThemeMode: onSelectThemeMode,
        onRefreshDaemonHealth: onRefreshDaemonHealth,
        currentTabIndex: currentTabIndex,
        themeMode: themeMode,
        daemonOnline: daemonOnline,
        daemonStatusLabel: daemonStatusLabel,
      );
    }

    return CallbackShortcuts(
      bindings: <ShortcutActivator, VoidCallback>{
        const SingleActivator(
          LogicalKeyboardKey.keyK,
          control: true,
          includeRepeats: false,
        ): openPalette,
        const SingleActivator(
          LogicalKeyboardKey.keyK,
          meta: true,
          includeRepeats: false,
        ): openPalette,
      },
      child: child,
    );
  }
}

class CommandPaletteDialog extends StatefulWidget {
  const CommandPaletteDialog({
    super.key,
    this.store,
    this.onCreateProfile,
    this.onSelectTab,
    this.onOpenWorkspace,
    this.onCycleThemeMode,
    this.onSelectThemeMode,
    this.onRefreshDaemonHealth,
    this.currentTabIndex,
    this.themeMode,
    this.daemonOnline,
    this.daemonStatusLabel,
  });

  static const String releaseLabel = PrismThemeTokens.releaseLabel;

  final PrismStore? store;
  final VoidCallback? onCreateProfile;
  final ValueChanged<int>? onSelectTab;
  final ValueChanged<String>? onOpenWorkspace;
  final VoidCallback? onCycleThemeMode;
  final ValueChanged<ThemeMode>? onSelectThemeMode;
  final VoidCallback? onRefreshDaemonHealth;
  final int? currentTabIndex;
  final ThemeMode? themeMode;
  final bool? daemonOnline;
  final String? daemonStatusLabel;

  static Future<int?> show(
    BuildContext context, {
    PrismStore? store,
    VoidCallback? onCreateProfile,
    ValueChanged<int>? onSelectTab,
    ValueChanged<String>? onOpenWorkspace,
    VoidCallback? onCycleThemeMode,
    ValueChanged<ThemeMode>? onSelectThemeMode,
    VoidCallback? onRefreshDaemonHealth,
    int? currentTabIndex,
    ThemeMode? themeMode,
    bool? daemonOnline,
    String? daemonStatusLabel,
  }) {
    return showDialog<int>(
      context: context,
      barrierColor: Colors.black.withValues(alpha: 0.65),
      builder: (_) => CommandPaletteDialog(
        store: store,
        onCreateProfile: onCreateProfile,
        onSelectTab: onSelectTab,
        onOpenWorkspace: onOpenWorkspace,
        onCycleThemeMode: onCycleThemeMode,
        onSelectThemeMode: onSelectThemeMode,
        onRefreshDaemonHealth: onRefreshDaemonHealth,
        currentTabIndex: currentTabIndex,
        themeMode: themeMode,
        daemonOnline: daemonOnline,
        daemonStatusLabel: daemonStatusLabel,
      ),
    );
  }

  @override
  State<CommandPaletteDialog> createState() => _CommandPaletteDialogState();
}

class _CommandPaletteDialogState extends State<CommandPaletteDialog> {
  static const List<_WorkspaceTabItem> _workspaceTabs = <_WorkspaceTabItem>[
    _WorkspaceTabItem(
      index: 0,
      shortLabel: 'Profiles',
      title: 'Browser Profiles',
      subtitle: 'Hardware-anchored isolated profiles & real-device captures',
      shortcutLabel: 'Ctrl/Cmd+1',
      icon: Icons.public_outlined,
      keywords: 'profiles browser launch isolation device capture',
    ),
    _WorkspaceTabItem(
      index: 1,
      shortLabel: 'Engine',
      title: 'Native C++20 Engine',
      subtitle: 'Chromium M159 & Gecko 159 overlay modules and C-ABI surface',
      shortcutLabel: 'Ctrl/Cmd+2',
      icon: Icons.memory_outlined,
      keywords: 'engine native cpp chromium gecko ffi abi overlay',
    ),
    _WorkspaceTabItem(
      index: 2,
      shortLabel: 'Tunnels',
      title: 'Proxies & Tunnels',
      subtitle: 'Loopback HTTP/SOCKS5 relays, routing, and RAMFS mounts',
      shortcutLabel: 'Ctrl/Cmd+3',
      icon: Icons.route_outlined,
      keywords: 'tunnels proxies socks5 http relay ramfs network',
    ),
    _WorkspaceTabItem(
      index: 3,
      shortLabel: 'Vault',
      title: 'Security Vault & TOTP',
      subtitle: 'AES-256-GCM zero-knowledge vault, TOTP, and key hygiene',
      shortcutLabel: 'Ctrl/Cmd+4',
      icon: Icons.lock_outlined,
      keywords: 'security vault totp aes encryption keys credentials',
    ),
    _WorkspaceTabItem(
      index: 4,
      shortLabel: 'Health',
      title: 'Diagnostics',
      subtitle: 'Live prismd loopback health, FFI probes, and self-test',
      shortcutLabel: 'Ctrl/Cmd+5',
      icon: Icons.health_and_safety_outlined,
      keywords: 'diagnostics health prismd telemetry selftest ffi',
    ),
  ];

  static const List<_EnterpriseWorkspaceItem> _enterpriseWorkspaces =
      <_EnterpriseWorkspaceItem>[
    _EnterpriseWorkspaceItem(
      id: 'fleet',
      title: 'Fleet & Reputation',
      subtitle: 'Autoscaler, proxy trust gauge, and collision matrix',
      icon: Icons.auto_graph_rounded,
      keywords: 'fleet reputation autoscaler trust collision matrix',
    ),
    _EnterpriseWorkspaceItem(
      id: 'automation',
      title: 'Automation & Agents',
      subtitle: 'BiDi/CDP driver controls and zero-JS automation',
      icon: Icons.smart_toy_outlined,
      keywords: 'automation agents bidi cdp driver zero-js workflow',
    ),
    _EnterpriseWorkspaceItem(
      id: 'backups',
      title: 'Backups & Sync',
      subtitle: 'Encrypted portable vault snapshots and Drive sync',
      icon: Icons.cloud_sync_outlined,
      keywords: 'backups sync snapshots portable vault drive restore',
    ),
    _EnterpriseWorkspaceItem(
      id: 'migrator',
      title: 'Migrator & Pool',
      subtitle: 'Profile import/migration and warm worker pool',
      icon: Icons.swap_horiz_rounded,
      keywords: 'migrator pool import migration warm worker',
    ),
    _EnterpriseWorkspaceItem(
      id: 'policy',
      title: 'Policy & Mesh',
      subtitle: 'Enterprise RBAC policies and hardware anchor mesh',
      icon: Icons.policy_outlined,
      keywords: 'policy mesh rbac governance enterprise anchor',
    ),
    _EnterpriseWorkspaceItem(
      id: 'recorder',
      title: 'Recorder & SSO',
      subtitle: 'Action macro recorder and OIDC/SAML enterprise SSO',
      icon: Icons.radio_button_checked_rounded,
      keywords: 'recorder sso macro oidc saml identity login',
    ),
    _EnterpriseWorkspaceItem(
      id: 'siem',
      title: 'SIEM & CDP',
      subtitle: 'SHA-256 hash-chained audit ledger and CDP shield',
      icon: Icons.shield_outlined,
      keywords: 'siem cdp shield audit ledger hash chain security',
    ),
  ];

  final TextEditingController _controller = TextEditingController();
  final FocusNode _inputFocusNode = FocusNode();
  final FocusNode _keyboardFocusNode = FocusNode();
  int _selectedIndex = 0;

  @override
  void initState() {
    super.initState();
    final PrismStore? store = widget.store;
    if (store != null) {
      _controller.text = store.rawFilterQuery;
    }
  }

  @override
  void dispose() {
    _controller.dispose();
    _inputFocusNode.dispose();
    _keyboardFocusNode.dispose();
    super.dispose();
  }

  void _selectWorkspaceTab(int index) {
    Navigator.of(context).pop(index);
    widget.onSelectTab?.call(index);
  }

  void _openEnterpriseWorkspace(String id) {
    Navigator.of(context).pop();
    widget.onOpenWorkspace?.call(id);
  }

  bool _matchesQuery(String query, List<String> fields) {
    if (query.isEmpty) return true;
    for (final String field in fields) {
      if (field.toLowerCase().contains(query)) return true;
    }
    return false;
  }

  String _themeLabel(ThemeMode mode) => switch (mode) {
        ThemeMode.system => 'System',
        ThemeMode.dark => 'Obsidian Dark',
        ThemeMode.light => 'Crisp Light',
      };

  List<_PaletteEntry> _buildWorkspaceEntries(String query) {
    final String q = query.trim().toLowerCase();
    final List<_PaletteEntry> entries = <_PaletteEntry>[];

    for (final _WorkspaceTabItem tab in _workspaceTabs) {
      if (!_matchesQuery(
        q,
        <String>[tab.shortLabel, tab.title, tab.subtitle, tab.keywords],
      )) {
        continue;
      }
      final bool isCurrent = widget.currentTabIndex == tab.index;
      entries.add(
        _PaletteEntry(
          title: '${tab.shortLabel} — ${tab.title}',
          subtitle: isCurrent ? '${tab.subtitle} • Active' : tab.subtitle,
          icon: tab.icon,
          badge: tab.shortcutLabel,
          category: 'Tab',
          onTap: () => _selectWorkspaceTab(tab.index),
        ),
      );
    }

    if (widget.onOpenWorkspace != null) {
      for (final _EnterpriseWorkspaceItem ws in _enterpriseWorkspaces) {
        if (!_matchesQuery(
          q,
          <String>[ws.id, ws.title, ws.subtitle, ws.keywords],
        )) {
          continue;
        }
        entries.add(
          _PaletteEntry(
            title: ws.title,
            subtitle: ws.subtitle,
            icon: ws.icon,
            badge: 'Workspace',
            category: 'Enterprise',
            onTap: () => _openEnterpriseWorkspace(ws.id),
          ),
        );
      }
    }

    return entries;
  }

  List<_PaletteEntry> _buildSystemCommandEntries(String query) {
    final String q = query.trim().toLowerCase();
    final List<_PaletteEntry> commands = <_PaletteEntry>[];

    if (widget.onRefreshDaemonHealth != null) {
      final String statusSuffix = widget.daemonStatusLabel != null
          ? 'Current: ${widget.daemonStatusLabel}'
          : 'Probe http://127.0.0.1:17777/api/v1/health';
      if (_matchesQuery(q, <String>[
        'refresh prismd health',
        'daemon status check ping diagnostics',
        statusSuffix,
      ])) {
        commands.add(
          _PaletteEntry(
            title: 'Refresh prismd Health',
            subtitle: statusSuffix,
            icon: Icons.monitor_heart_outlined,
            badge: 'Daemon',
            category: 'Action',
            onTap: () {
              Navigator.of(context).pop();
              widget.onRefreshDaemonHealth!();
            },
          ),
        );
      }
    }

    if (widget.onCycleThemeMode != null) {
      final String current = widget.themeMode != null
          ? 'Current: ${_themeLabel(widget.themeMode!)}'
          : 'Cycle System → Dark → Light';
      if (_matchesQuery(q, <String>[
        'cycle theme mode',
        'appearance dark light system',
        current,
      ])) {
        commands.add(
          _PaletteEntry(
            title: 'Cycle Theme Mode',
            subtitle: current,
            icon: Icons.contrast_rounded,
            badge: 'Theme',
            category: 'Action',
            onTap: () {
              Navigator.of(context).pop();
              widget.onCycleThemeMode!();
            },
          ),
        );
      }
    }

    if (widget.onSelectThemeMode != null) {
      final List<(ThemeMode, String, String, IconData)> themeChoices =
          <(ThemeMode, String, String, IconData)>[
        (
          ThemeMode.dark,
          'Theme: Obsidian Dark',
          'Switch Studio UI to Obsidian Dark (#0B0D12)',
          Icons.dark_mode_outlined,
        ),
        (
          ThemeMode.light,
          'Theme: Crisp Light',
          'Switch Studio UI to Crisp Light (#F8FAFC)',
          Icons.light_mode_outlined,
        ),
        (
          ThemeMode.system,
          'Theme: Follow System',
          'Match operating system light/dark preference',
          Icons.brightness_auto_outlined,
        ),
      ];
      for (final (ThemeMode mode, String title, String subtitle, IconData icon)
          in themeChoices) {
        if (!_matchesQuery(q, <String>[title, subtitle, 'theme appearance'])) {
          continue;
        }
        final bool active = widget.themeMode == mode;
        commands.add(
          _PaletteEntry(
            title: title,
            subtitle: active ? '$subtitle • Active' : subtitle,
            icon: icon,
            badge: active ? 'Active' : 'Theme',
            category: 'Theme',
            onTap: () {
              Navigator.of(context).pop();
              widget.onSelectThemeMode!(mode);
            },
          ),
        );
      }
    }

    return commands;
  }

  List<_PaletteEntry> _buildEntries() {
    final String raw = _controller.text.trim();
    final PrismStore? store = widget.store;

    if (raw.startsWith('>')) {
      final String q = raw.substring(1).trim().toLowerCase();
      final List<_PaletteEntry> commands = <_PaletteEntry>[
        ..._buildSystemCommandEntries(q),
        ..._buildWorkspaceEntries(q),
        if (store != null)
          _PaletteEntry(
            title: 'Refresh Profiles',
            subtitle:
                'Sync latest profile state from local C++20 prismd Control Plane',
            icon: Icons.refresh,
            badge: 'Sync',
            category: 'Action',
            onTap: () {
              store.fetchProfiles();
              Navigator.of(context).pop();
            },
          ),
        if (widget.onCreateProfile != null)
          _PaletteEntry(
            title: 'Create Profile',
            subtitle: 'Open new isolated browser profile editor',
            icon: Icons.add_box_outlined,
            badge: 'New',
            category: 'Action',
            onTap: () {
              Navigator.of(context).pop();
              widget.onCreateProfile!();
            },
          ),
        if (store != null)
          _PaletteEntry(
            title: 'Clear Active Filter',
            subtitle: 'Reset profile search filter and show all profiles',
            icon: Icons.filter_alt_off_outlined,
            badge: 'Filter',
            category: 'Action',
            onTap: () {
              store.setFilterQuery('');
              Navigator.of(context).pop();
            },
          ),
      ];
      if (q.isEmpty) return commands;
      return commands
          .where(
            (_PaletteEntry c) =>
                c.title.toLowerCase().contains(q) ||
                c.subtitle.toLowerCase().contains(q) ||
                c.badge.toLowerCase().contains(q),
          )
          .toList();
    }

    final List<_PaletteEntry> entries = <_PaletteEntry>[
      ..._buildWorkspaceEntries(raw),
      ..._buildSystemCommandEntries(raw),
    ];

    if (widget.onCreateProfile != null &&
        (raw.isEmpty || 'create profile'.contains(raw.toLowerCase()))) {
      entries.add(
        _PaletteEntry(
          title: 'Create Profile',
          subtitle: 'Open new isolated browser profile editor',
          icon: Icons.add_box_outlined,
          badge: 'New',
          category: 'Action',
          onTap: () {
            Navigator.of(context).pop();
            widget.onCreateProfile!();
          },
        ),
      );
    }

    if (store != null) {
      final PrismQueryFilter filter = PrismQueryFilter.parse(raw);
      final List<PrismProfile> matches =
          store.profiles.where(filter.matches).toList();
      entries.add(
        _PaletteEntry(
          title: raw.isEmpty
              ? 'Show all profiles (${matches.length})'
              : 'Apply filter "$raw" (${matches.length} matches)',
          subtitle: 'Supports tag:work os:macos status:ready group:default',
          icon: Icons.search,
          badge: 'Filter',
          category: 'Profiles',
          onTap: () {
            store.setFilterQuery(raw);
            Navigator.of(context).pop();
          },
        ),
      );
      for (final PrismProfile p in matches.take(12)) {
        entries.add(
          _PaletteEntry(
            title: p.name,
            subtitle: '${p.os} • ${p.group} • ${p.status.label}',
            icon: p.status == ProfileStatus.running
                ? Icons.play_circle_filled
                : Icons.web_asset,
            badge: p.status.label,
            category: 'Profile',
            onTap: () {
              store.toggleSelection(p.id);
              Navigator.of(context).pop();
            },
          ),
        );
      }
    }

    return entries;
  }

  @override
  Widget build(BuildContext context) {
    final ThemeData theme = Theme.of(context);
    final ColorScheme cs = theme.colorScheme;
    final bool isDark = theme.brightness == Brightness.dark;
    final PrismColors palette =
        theme.extension<PrismColors>() ??
            (isDark ? PrismColors.dark : PrismColors.light);
    final List<_PaletteEntry> entries = _buildEntries();
    if (_selectedIndex >= entries.length) {
      _selectedIndex = entries.isEmpty ? 0 : entries.length - 1;
    }

    return Dialog(
      backgroundColor: palette.card,
      surfaceTintColor: Colors.transparent,
      shape: RoundedRectangleBorder(
        borderRadius: BorderRadius.circular(PrismThemeTokens.cardBorderRadius),
        side: BorderSide(color: palette.border),
      ),
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: 660, maxHeight: 540),
        child: KeyboardListener(
          focusNode: _keyboardFocusNode,
          onKeyEvent: (KeyEvent ev) {
            if (ev is! KeyDownEvent) return;
            if (ev.logicalKey == LogicalKeyboardKey.arrowDown &&
                entries.isNotEmpty) {
              setState(
                () => _selectedIndex = (_selectedIndex + 1) % entries.length,
              );
            } else if (ev.logicalKey == LogicalKeyboardKey.arrowUp &&
                entries.isNotEmpty) {
              setState(
                () => _selectedIndex =
                    (_selectedIndex - 1 + entries.length) % entries.length,
              );
            } else if (ev.logicalKey == LogicalKeyboardKey.enter &&
                entries.isNotEmpty) {
              entries[_selectedIndex].onTap();
            } else if (ev.logicalKey == LogicalKeyboardKey.escape) {
              Navigator.of(context).pop();
            }
          },
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: <Widget>[
              Padding(
                padding: const EdgeInsets.fromLTRB(16, 14, 16, 6),
                child: Row(
                  children: <Widget>[
                    Icon(Icons.terminal_rounded, size: 18, color: cs.primary),
                    const SizedBox(width: 8),
                    Text(
                      'Prism Studio Command Palette',
                      style: theme.textTheme.labelLarge?.copyWith(
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                    const Spacer(),
                    if (widget.daemonStatusLabel != null) ...<Widget>[
                      Container(
                        padding: const EdgeInsets.symmetric(
                          horizontal: 8,
                          vertical: 3,
                        ),
                        decoration: BoxDecoration(
                          color: palette.sidebar,
                          borderRadius: BorderRadius.circular(999),
                          border: Border.all(color: palette.border),
                        ),
                        child: Row(
                          mainAxisSize: MainAxisSize.min,
                          children: <Widget>[
                            Container(
                              width: 7,
                              height: 7,
                              decoration: BoxDecoration(
                                shape: BoxShape.circle,
                                color: widget.daemonOnline == true
                                    ? palette.running
                                    : palette.warning,
                              ),
                            ),
                            const SizedBox(width: 6),
                            Text(
                              widget.daemonStatusLabel!,
                              style: theme.textTheme.labelSmall?.copyWith(
                                color: palette.idle,
                                fontWeight: FontWeight.w600,
                              ),
                            ),
                          ],
                        ),
                      ),
                      const SizedBox(width: 8),
                    ],
                    Text(
                      CommandPaletteDialog.releaseLabel,
                      style: theme.textTheme.labelSmall?.copyWith(
                        color: palette.idle,
                        fontWeight: FontWeight.w600,
                      ),
                    ),
                  ],
                ),
              ),
              Padding(
                padding: const EdgeInsets.fromLTRB(14, 4, 14, 12),
                child: TextField(
                  controller: _controller,
                  focusNode: _inputFocusNode,
                  autofocus: true,
                  decoration: InputDecoration(
                    prefixIcon: Icon(Icons.search_rounded, color: cs.primary),
                    hintText:
                        'Jump to any of 12 workspaces, switch theme, or type >command…',
                    filled: true,
                    fillColor: palette.sidebar,
                    contentPadding: const EdgeInsets.symmetric(
                      horizontal: 12,
                      vertical: 12,
                    ),
                  ),
                  onChanged: (_) => setState(() => _selectedIndex = 0),
                ),
              ),
              Divider(height: 1, color: palette.border),
              if (entries.isEmpty)
                Padding(
                  padding: const EdgeInsets.all(28),
                  child: Text(
                    'No matching workspaces, themes, or commands.',
                    style: theme.textTheme.bodyMedium?.copyWith(
                      color: palette.idle,
                    ),
                  ),
                )
              else
                Flexible(
                  child: ListView.builder(
                    shrinkWrap: true,
                    padding: const EdgeInsets.symmetric(vertical: 6),
                    itemCount: entries.length,
                    itemBuilder: (_, int idx) {
                      final _PaletteEntry e = entries[idx];
                      final bool active = idx == _selectedIndex;
                      return Padding(
                        padding: const EdgeInsets.symmetric(
                          horizontal: 8,
                          vertical: 2,
                        ),
                        child: ListTile(
                          dense: true,
                          shape: RoundedRectangleBorder(
                            borderRadius: BorderRadius.circular(10),
                          ),
                          selected: active,
                          selectedTileColor: cs.primary.withValues(
                            alpha: isDark ? 0.18 : 0.10,
                          ),
                          leading: Icon(
                            e.icon,
                            color: active ? cs.primary : palette.idle,
                            size: 20,
                          ),
                          title: Text(
                            e.title,
                            style: TextStyle(
                              fontSize: 13.5,
                              fontWeight:
                                  active ? FontWeight.w700 : FontWeight.w500,
                              color: cs.onSurface,
                            ),
                          ),
                          subtitle: Text(
                            e.subtitle,
                            style: TextStyle(
                              color: palette.idle,
                              fontSize: 12,
                            ),
                            maxLines: 1,
                            overflow: TextOverflow.ellipsis,
                          ),
                          trailing: Container(
                            padding: const EdgeInsets.symmetric(
                              horizontal: 8,
                              vertical: 3,
                            ),
                            decoration: BoxDecoration(
                              color: palette.sidebar,
                              borderRadius: BorderRadius.circular(6),
                              border: Border.all(
                                color: active
                                    ? cs.primary.withValues(alpha: 0.45)
                                    : palette.border,
                              ),
                            ),
                            child: Text(
                              e.badge,
                              style: TextStyle(
                                fontSize: 11,
                                fontWeight: FontWeight.w600,
                                color: active ? cs.primary : palette.idle,
                              ),
                            ),
                          ),
                          onTap: e.onTap,
                        ),
                      );
                    },
                  ),
                ),
              Divider(height: 1, color: palette.border),
              Padding(
                padding: const EdgeInsets.symmetric(
                  horizontal: 16,
                  vertical: 9,
                ),
                child: Row(
                  children: <Widget>[
                    Text(
                      '↑↓ Navigate  •  ↵ Open  •  Esc Close',
                      style: theme.textTheme.labelSmall?.copyWith(
                        color: palette.idle,
                      ),
                    ),
                    const Spacer(),
                    Text(
                      '${entries.length} items',
                      style: theme.textTheme.labelSmall?.copyWith(
                        color: palette.idle,
                        fontWeight: FontWeight.w600,
                      ),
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
}

class _PaletteEntry {
  const _PaletteEntry({
    required this.title,
    required this.subtitle,
    required this.icon,
    required this.badge,
    required this.category,
    required this.onTap,
  });

  final String title;
  final String subtitle;
  final IconData icon;
  final String badge;
  final String category;
  final VoidCallback onTap;
}
