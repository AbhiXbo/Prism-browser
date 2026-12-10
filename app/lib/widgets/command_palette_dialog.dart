// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.7 — Command Palette Dialog (C++20 prismd)
// Matches the 5-tab workspace (Profiles, Engine, Tunnels, Vault, Health).
// Zero third-party Dart dependencies (Flutter SDK & Dart core only).

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../core/state/prism_store.dart';

class _WorkspaceTabItem {
  const _WorkspaceTabItem({
    required this.index,
    required this.shortLabel,
    required this.title,
    required this.subtitle,
    required this.shortcutLabel,
    required this.icon,
  });

  final int index;
  final String shortLabel;
  final String title;
  final String subtitle;
  final String shortcutLabel;
  final IconData icon;
}

class CommandPaletteShortcut extends StatelessWidget {
  const CommandPaletteShortcut({
    super.key,
    required this.child,
    this.store,
    this.onCreateProfile,
    this.onSelectTab,
    this.currentTabIndex,
  });

  final PrismStore? store;
  final Widget child;
  final VoidCallback? onCreateProfile;
  final ValueChanged<int>? onSelectTab;
  final int? currentTabIndex;

  @override
  Widget build(BuildContext context) {
    void openPalette() {
      CommandPaletteDialog.show(
        context,
        store: store,
        onCreateProfile: onCreateProfile,
        onSelectTab: onSelectTab,
        currentTabIndex: currentTabIndex,
      );
    }

    return CallbackShortcuts(
      bindings: <ShortcutActivator, VoidCallback>{
        const SingleActivator(LogicalKeyboardKey.keyK, control: true):
            openPalette,
        const SingleActivator(LogicalKeyboardKey.keyK, meta: true): openPalette,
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
    this.currentTabIndex,
  });

  static const String releaseLabel = 'v0.1.0-alpha.7';

  final PrismStore? store;
  final VoidCallback? onCreateProfile;
  final ValueChanged<int>? onSelectTab;
  final int? currentTabIndex;

  static Future<int?> show(
    BuildContext context, {
    PrismStore? store,
    VoidCallback? onCreateProfile,
    ValueChanged<int>? onSelectTab,
    int? currentTabIndex,
  }) {
    return showDialog<int>(
      context: context,
      barrierColor: Colors.black.withValues(alpha: 0.65),
      builder: (_) => CommandPaletteDialog(
        store: store,
        onCreateProfile: onCreateProfile,
        onSelectTab: onSelectTab,
        currentTabIndex: currentTabIndex,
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
      subtitle: 'Create, audit, launch, and manage isolated browser profiles',
      shortcutLabel: 'Ctrl/Cmd+1',
      icon: Icons.public_outlined,
    ),
    _WorkspaceTabItem(
      index: 1,
      shortLabel: 'Engine',
      title: 'Native C++20 Engine',
      subtitle: 'Inspect patched Chromium/Gecko binaries and native FFI status',
      shortcutLabel: 'Ctrl/Cmd+2',
      icon: Icons.memory_outlined,
    ),
    _WorkspaceTabItem(
      index: 2,
      shortLabel: 'Tunnels',
      title: 'Proxies & Tunnels',
      subtitle: 'Manage proxy bindings, tunnel routes, and RAM-FS storage',
      shortcutLabel: 'Ctrl/Cmd+3',
      icon: Icons.route_outlined,
    ),
    _WorkspaceTabItem(
      index: 3,
      shortLabel: 'Vault',
      title: 'Security Vault & TOTP',
      subtitle: 'Run live profile audits, encrypted sync, and TOTP verification',
      shortcutLabel: 'Ctrl/Cmd+4',
      icon: Icons.lock_outlined,
    ),
    _WorkspaceTabItem(
      index: 4,
      shortLabel: 'Health',
      title: 'Diagnostics',
      subtitle: 'Check live FFI probes and C++20 prismd /api/v1/health status',
      shortcutLabel: 'Ctrl/Cmd+5',
      icon: Icons.health_and_safety_outlined,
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

  List<_PaletteEntry> _buildWorkspaceEntries(String query) {
    final String q = query.trim().toLowerCase();
    final List<_PaletteEntry> entries = <_PaletteEntry>[];
    for (final _WorkspaceTabItem tab in _workspaceTabs) {
      final bool matches = q.isEmpty ||
          tab.shortLabel.toLowerCase().contains(q) ||
          tab.title.toLowerCase().contains(q) ||
          tab.subtitle.toLowerCase().contains(q);
      if (!matches) continue;
      final bool isCurrent = widget.currentTabIndex == tab.index;
      entries.add(
        _PaletteEntry(
          '${tab.shortLabel} — ${tab.title}',
          '${tab.subtitle} • ${tab.shortcutLabel}${isCurrent ? ' • Active' : ''}',
          tab.icon,
          () => _selectWorkspaceTab(tab.index),
        ),
      );
    }
    return entries;
  }

  List<_PaletteEntry> _buildEntries() {
    final String raw = _controller.text.trim();
    final PrismStore? store = widget.store;

    if (raw.startsWith('>')) {
      final String q = raw.substring(1).trim().toLowerCase();
      final List<_PaletteEntry> commands = <_PaletteEntry>[
        ..._buildWorkspaceEntries(q),
        if (store != null)
          _PaletteEntry(
            'Refresh Profiles',
            'Sync latest profile state from local C++20 prismd Control Plane',
            Icons.refresh,
            () {
              store.fetchProfiles();
              Navigator.of(context).pop();
            },
          ),
        if (widget.onCreateProfile != null)
          _PaletteEntry(
            'Create Profile',
            'Open new isolated browser profile editor',
            Icons.add_box_outlined,
            () {
              Navigator.of(context).pop();
              widget.onCreateProfile!();
            },
          ),
        if (store != null)
          _PaletteEntry(
            'Clear Active Filter',
            'Reset profile search filter and show all profiles',
            Icons.filter_alt_off_outlined,
            () {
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
                c.subtitle.toLowerCase().contains(q),
          )
          .toList();
    }

    final List<_PaletteEntry> entries = <_PaletteEntry>[
      ..._buildWorkspaceEntries(raw),
    ];

    if (widget.onCreateProfile != null &&
        (raw.isEmpty || 'create profile'.contains(raw.toLowerCase()))) {
      entries.add(
        _PaletteEntry(
          'Create Profile',
          'Open new isolated browser profile editor',
          Icons.add_box_outlined,
          () {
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
          raw.isEmpty
              ? 'Show all profiles (${matches.length})'
              : 'Apply filter "$raw" (${matches.length} matches)',
          'Supports tag:work os:macos status:ready group:default',
          Icons.search,
          () {
            store.setFilterQuery(raw);
            Navigator.of(context).pop();
          },
        ),
      );
      for (final PrismProfile p in matches.take(12)) {
        entries.add(
          _PaletteEntry(
            p.name,
            '${p.os} • ${p.group} • ${p.status.label}',
            p.status == ProfileStatus.running
                ? Icons.play_circle_filled
                : Icons.web_asset,
            () {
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
    final ColorScheme cs = Theme.of(context).colorScheme;
    final List<_PaletteEntry> entries = _buildEntries();
    if (_selectedIndex >= entries.length) {
      _selectedIndex = entries.isEmpty ? 0 : entries.length - 1;
    }

    return Dialog(
      backgroundColor: cs.surface,
      shape: RoundedRectangleBorder(
        borderRadius: BorderRadius.circular(14),
        side: BorderSide(color: cs.outlineVariant),
      ),
      child: ConstrainedBox(
        constraints: const BoxConstraints(maxWidth: 620, maxHeight: 480),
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
                padding: const EdgeInsets.fromLTRB(16, 12, 16, 4),
                child: Row(
                  children: <Widget>[
                    Text(
                      'Prism Browser Command Palette',
                      style: Theme.of(context)
                          .textTheme
                          .labelLarge
                          ?.copyWith(fontWeight: FontWeight.w700),
                    ),
                    const Spacer(),
                    Text(
                      CommandPaletteDialog.releaseLabel,
                      style: Theme.of(context)
                          .textTheme
                          .labelSmall
                          ?.copyWith(color: cs.onSurfaceVariant),
                    ),
                  ],
                ),
              ),
              Padding(
                padding: const EdgeInsets.fromLTRB(14, 4, 14, 10),
                child: TextField(
                  controller: _controller,
                  focusNode: _inputFocusNode,
                  autofocus: true,
                  decoration: InputDecoration(
                    prefixIcon: Icon(Icons.terminal, color: cs.primary),
                    hintText:
                        'Jump to Profiles, Engine, Tunnels, Vault, Health or >command…',
                    border: InputBorder.none,
                  ),
                  onChanged: (_) => setState(() => _selectedIndex = 0),
                ),
              ),
              Divider(height: 1, color: cs.outlineVariant),
              if (entries.isEmpty)
                Padding(
                  padding: const EdgeInsets.all(24),
                  child: Text(
                    'No matching workspace tabs or commands.',
                    style: Theme.of(context)
                        .textTheme
                        .bodyMedium
                        ?.copyWith(color: cs.onSurfaceVariant),
                  ),
                )
              else
                Flexible(
                  child: ListView.builder(
                    shrinkWrap: true,
                    itemCount: entries.length,
                    itemBuilder: (_, int idx) {
                      final _PaletteEntry e = entries[idx];
                      final bool active = idx == _selectedIndex;
                      return ListTile(
                        selected: active,
                        selectedTileColor: cs.secondaryContainer.withValues(
                          alpha: 0.45,
                        ),
                        leading: Icon(
                          e.icon,
                          color: active ? cs.primary : cs.onSurfaceVariant,
                          size: 20,
                        ),
                        title: Text(
                          e.title,
                          style: const TextStyle(fontSize: 14),
                        ),
                        subtitle: Text(
                          e.subtitle,
                          style: TextStyle(
                            color: cs.onSurfaceVariant,
                            fontSize: 12,
                          ),
                        ),
                        onTap: e.onTap,
                      );
                    },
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
  const _PaletteEntry(this.title, this.subtitle, this.icon, this.onTap);

  final String title;
  final String subtitle;
  final IconData icon;
  final VoidCallback onTap;
}
