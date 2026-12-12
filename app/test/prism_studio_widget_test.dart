// SPDX-License-Identifier: MIT OR Apache-2.0
// app/test/prism_studio_widget_test.dart
// Prism Browser v0.1.0-alpha.90 — Widget Tests for PrismStudioApp, StudioNavigationHub,
// Obsidian Dark/Light Theme, Command Palette, Live prismd Health Badge, and 12 Workspaces.
// Zero third-party Dart dependencies (Flutter SDK & flutter_test only).

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';

import 'package:prism_studio/main.dart';
import 'package:prism_studio/screens/studio_shell_screen.dart';
import 'package:prism_studio/theme/prism_theme.dart';
import 'package:prism_studio/widgets/command_palette_dialog.dart';

Future<void> _sendCtrlDigit(
  WidgetTester tester,
  LogicalKeyboardKey digitKey,
) async {
  await tester.sendKeyDownEvent(LogicalKeyboardKey.controlLeft);
  await tester.sendKeyDownEvent(digitKey);
  await tester.sendKeyUpEvent(digitKey);
  await tester.sendKeyUpEvent(LogicalKeyboardKey.controlLeft);
  await tester.pump();
}

void _configureViewport(WidgetTester tester, Size size) {
  tester.view.physicalSize = size;
  tester.view.devicePixelRatio = 1.0;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

void main() {
  const List<String> expectedShortLabels = <String>[
    'Profiles',
    'Engine',
    'Tunnels',
    'Vault',
    'Health',
  ];

  const List<String> expectedAppBarTitles = <String>[
    'Browser Profiles',
    'Native C++20 Engine',
    'Proxies & Tunnels',
    'Security Vault & TOTP',
    'Diagnostics',
  ];

  const List<String> expectedScreenKeys = <String>[
    'profiles_screen',
    'native_engine_screen',
    'tunnels_and_ramfs',
    'security_vault',
    'diagnostics_screen',
  ];

  const List<String> expectedEnterpriseWorkspaces = <String>[
    'Fleet & Reputation',
    'Automation & Agents',
    'Backups & Sync',
    'Migrator & Pool',
    'Policy & Mesh',
    'Recorder & SSO',
    'SIEM Audit & CDP Shield',
  ];

  group('PrismStudioTheme — Obsidian Dark/Light Tokens', () {
    test('builds Material 3 Obsidian dark and light themes with PrismColors tokens', () {
      final ThemeData lightTheme = PrismStudioTheme.build(Brightness.light);
      final ThemeData darkTheme = PrismStudioTheme.build(Brightness.dark);

      expect(PrismStudioTheme.releaseLabel, isNotEmpty);
      expect(lightTheme.useMaterial3, isTrue);
      expect(lightTheme.colorScheme.brightness, equals(Brightness.light));
      expect(darkTheme.useMaterial3, isTrue);
      expect(darkTheme.colorScheme.brightness, equals(Brightness.dark));

      final PrismColors? lightColors = lightTheme.extension<PrismColors>();
      final PrismColors? darkColors = darkTheme.extension<PrismColors>();
      expect(lightColors, isNotNull);
      expect(darkColors, isNotNull);
      expect(darkColors!.canvas, equals(PrismColors.dark.canvas));
      expect(darkColors.sidebar, equals(PrismColors.dark.sidebar));
      expect(darkColors.card, equals(PrismColors.dark.card));
      expect(darkColors.border, equals(PrismColors.dark.border));
      expect(lightColors!.canvas, equals(PrismColors.light.canvas));
      expect(lightColors.sidebar, equals(PrismColors.light.sidebar));
      expect(lightColors.card, equals(PrismColors.light.card));
      expect(lightColors.border, equals(PrismColors.light.border));
    });
  });

  group('PrismStudioApp & StudioNavigationHub — Adaptive Shell & 12 Workspaces', () {
    testWidgets(
      'desktop viewport (>= 840px) renders custom Studio Header Bar without AppBar, 5 primary tabs, and switches cleanly',
      (WidgetTester tester) async {
        _configureViewport(tester, const Size(1280, 800));

        await tester.pumpWidget(const PrismStudioApp());
        await tester.pump();

        final MaterialApp app = tester.widget<MaterialApp>(
          find.byType(MaterialApp),
        );
        expect(app.debugShowCheckedModeBanner, isFalse);
        expect(app.title, contains('Prism Browser'));
        expect(app.title, contains(PrismStudioTheme.releaseLabel));
        expect(app.themeMode, equals(ThemeMode.system));

        expect(find.byType(StudioNavigationHub), findsOneWidget);
        expect(find.byType(NavigationRail), findsOneWidget);
        expect(find.byType(NavigationBar), findsNothing);
        // Custom Studio Header Bar replaces Material AppBar on desktop.
        expect(find.byType(AppBar), findsNothing);
        expect(find.text(expectedAppBarTitles[0]), findsAtLeastNWidgets(1));

        final NavigationRail initialRail = tester.widget<NavigationRail>(
          find.byType(NavigationRail),
        );
        expect(initialRail.destinations.length, equals(5));
        expect(initialRail.selectedIndex, equals(0));

        final IndexedStack initialStack = tester.widget<IndexedStack>(
          find.byKey(const ValueKey<String>('studio_tab_stack')),
        );
        expect(initialStack.index, equals(0));
        expect(initialStack.children.length, equals(5));
        for (int i = 0; i < expectedScreenKeys.length; i++) {
          expect(
            initialStack.children[i].key,
            equals(PageStorageKey<String>(expectedScreenKeys[i])),
          );
        }

        for (final String label in expectedShortLabels) {
          expect(
            find.descendant(
              of: find.byType(NavigationRail),
              matching: find.text(label),
            ),
            findsOneWidget,
          );
        }

        for (int i = 1; i < expectedShortLabels.length; i++) {
          await tester.tap(
            find.descendant(
              of: find.byType(NavigationRail),
              matching: find.text(expectedShortLabels[i]),
            ),
          );
          await tester.pump();

          final NavigationRail rail = tester.widget<NavigationRail>(
            find.byType(NavigationRail),
          );
          final IndexedStack stack = tester.widget<IndexedStack>(
            find.byKey(const ValueKey<String>('studio_tab_stack')),
          );
          expect(rail.selectedIndex, equals(i));
          expect(stack.index, equals(i));
          expect(find.text(expectedAppBarTitles[i]), findsAtLeastNWidgets(1));
        }

        await tester.tap(
          find.descendant(
            of: find.byType(NavigationRail),
            matching: find.text(expectedShortLabels[0]),
          ),
        );
        await tester.pump();

        expect(
          tester.widget<NavigationRail>(find.byType(NavigationRail)).selectedIndex,
          equals(0),
        );
        expect(
          tester
              .widget<IndexedStack>(
                find.byKey(const ValueKey<String>('studio_tab_stack')),
              )
              .index,
          equals(0),
        );
      },
    );

    testWidgets(
      'desktop Studio Header Bar exposes All 12 Workspaces sheet with all 7 enterprise workspaces reachable',
      (WidgetTester tester) async {
        _configureViewport(tester, const Size(1280, 800));

        await tester.pumpWidget(const PrismStudioApp());
        await tester.pump();

        expect(find.byIcon(Icons.apps_rounded), findsOneWidget);
        await tester.tap(find.byIcon(Icons.apps_rounded));
        await tester.pump();
        await tester.pump(const Duration(milliseconds: 300));

        expect(find.text('Enterprise Workspaces'), findsOneWidget);
        expect(
          expectedShortLabels.length + expectedEnterpriseWorkspaces.length,
          equals(12),
        );

        for (final String workspaceTitle in expectedEnterpriseWorkspaces) {
          final Finder itemFinder = find.text(workspaceTitle);
          if (itemFinder.evaluate().isEmpty) {
            await tester.scrollUntilVisible(
              itemFinder,
              120.0,
              scrollable: find.byType(Scrollable).last,
            );
          }
          expect(itemFinder, findsOneWidget);
        }
      },
    );

    testWidgets(
      'mobile viewport (< 840px) renders NavigationBar + AppBar with 5 primary tabs, updates titles, and exposes Enterprise Workspaces',
      (WidgetTester tester) async {
        _configureViewport(tester, const Size(420, 860));

        await tester.pumpWidget(const PrismStudioApp());
        await tester.pump();

        expect(find.byType(NavigationBar), findsOneWidget);
        expect(find.byType(NavigationRail), findsNothing);
        expect(find.byType(AppBar), findsOneWidget);
        expect(
          find.descendant(
            of: find.byType(AppBar),
            matching: find.byIcon(Icons.apps_rounded),
          ),
          findsOneWidget,
        );
        expect(
          find.descendant(
            of: find.byType(AppBar),
            matching: find.text(expectedAppBarTitles[0]),
          ),
          findsOneWidget,
        );

        final NavigationBar initialBar = tester.widget<NavigationBar>(
          find.byType(NavigationBar),
        );
        expect(initialBar.destinations.length, equals(5));
        expect(initialBar.selectedIndex, equals(0));

        for (final String label in expectedShortLabels) {
          expect(
            find.descendant(
              of: find.byType(NavigationBar),
              matching: find.text(label),
            ),
            findsOneWidget,
          );
        }

        for (int i = 1; i < expectedShortLabels.length; i++) {
          await tester.tap(
            find.descendant(
              of: find.byType(NavigationBar),
              matching: find.text(expectedShortLabels[i]),
            ),
          );
          await tester.pump();

          final NavigationBar bar = tester.widget<NavigationBar>(
            find.byType(NavigationBar),
          );
          final IndexedStack stack = tester.widget<IndexedStack>(
            find.byKey(const ValueKey<String>('studio_tab_stack')),
          );
          expect(bar.selectedIndex, equals(i));
          expect(stack.index, equals(i));
          expect(
            find.descendant(
              of: find.byType(AppBar),
              matching: find.text(expectedAppBarTitles[i]),
            ),
            findsOneWidget,
          );
        }
      },
    );
  });

  group('StudioNavigationHub — Keyboard Shortcuts (Ctrl+1..5)', () {
    testWidgets(
      'Ctrl+1 through Ctrl+5 switch directly between all 5 primary tabs',
      (WidgetTester tester) async {
        _configureViewport(tester, const Size(1280, 800));

        await tester.pumpWidget(const PrismStudioApp());
        await tester.pump();

        final List<(LogicalKeyboardKey, int)> shortcutCases =
            <(LogicalKeyboardKey, int)>[
          (LogicalKeyboardKey.digit2, 1),
          (LogicalKeyboardKey.digit3, 2),
          (LogicalKeyboardKey.digit4, 3),
          (LogicalKeyboardKey.digit5, 4),
          (LogicalKeyboardKey.digit1, 0),
        ];

        for (final (LogicalKeyboardKey key, int expectedIndex) in shortcutCases) {
          await _sendCtrlDigit(tester, key);

          final NavigationRail rail = tester.widget<NavigationRail>(
            find.byType(NavigationRail),
          );
          final IndexedStack stack = tester.widget<IndexedStack>(
            find.byKey(const ValueKey<String>('studio_tab_stack')),
          );
          expect(rail.selectedIndex, equals(expectedIndex));
          expect(stack.index, equals(expectedIndex));
        }
      },
    );
  });

  group('Command Palette Dialog & Live prismd Health Badge', () {
    testWidgets(
      'CommandPaletteDialog lists workspace tabs, filters queries, and selects target tab',
      (WidgetTester tester) async {
        _configureViewport(tester, const Size(1280, 800));
        int? selectedTab;

        await tester.pumpWidget(
          MaterialApp(
            theme: PrismStudioTheme.build(Brightness.dark),
            home: Scaffold(
              body: Builder(
                builder: (BuildContext context) => Center(
                  child: FilledButton(
                    onPressed: () {
                      CommandPaletteDialog.show(
                        context,
                        currentTabIndex: 0,
                        onSelectTab: (int index) => selectedTab = index,
                      );
                    },
                    child: const Text('Open Command Palette'),
                  ),
                ),
              ),
            ),
          ),
        );
        await tester.pump();

        await tester.tap(find.text('Open Command Palette'));
        await tester.pump();
        await tester.pump(const Duration(milliseconds: 200));

        expect(find.byType(CommandPaletteDialog), findsOneWidget);
        expect(find.text('Prism Studio Command Palette'), findsOneWidget);
        expect(find.text('Profiles — Browser Profiles'), findsOneWidget);
        expect(find.text('Health — Diagnostics'), findsOneWidget);

        await tester.enterText(find.byType(TextField), 'Vault');
        await tester.pump();
        expect(find.text('Vault — Security Vault & TOTP'), findsOneWidget);

        await tester.tap(find.text('Vault — Security Vault & TOTP'));
        await tester.pump();
        await tester.pump(const Duration(milliseconds: 200));

        expect(selectedTab, equals(3));
        expect(find.byType(CommandPaletteDialog), findsNothing);
      },
    );

    testWidgets(
      'StudioShellScreen displays live prismd health badge and opens CommandPaletteDialog from search button',
      (WidgetTester tester) async {
        _configureViewport(tester, const Size(1280, 800));

        await tester.pumpWidget(
          MaterialApp(
            theme: PrismStudioTheme.build(Brightness.dark),
            home: const StudioShellScreen(),
          ),
        );
        await tester.pump();

        expect(find.byType(StudioShellScreen), findsOneWidget);
        expect(find.byType(ActionChip), findsOneWidget);
        expect(
          find.byWidgetPredicate(
            (Widget w) =>
                w is Tooltip &&
                (w.message?.contains('prismd') ?? false),
          ),
          findsOneWidget,
        );

        await tester.tap(find.byIcon(Icons.search).first);
        await tester.pump();
        await tester.pump(const Duration(milliseconds: 200));

        expect(find.byType(CommandPaletteDialog), findsOneWidget);
      },
    );
  });

  group('PrismStudioApp — Theme Cycling', () {
    testWidgets(
      'cycles ThemeMode through system -> dark -> light -> system on desktop',
      (WidgetTester tester) async {
        _configureViewport(tester, const Size(1280, 800));

        await tester.pumpWidget(const PrismStudioApp());
        await tester.pump();

        expect(
          tester.widget<MaterialApp>(find.byType(MaterialApp)).themeMode,
          equals(ThemeMode.system),
        );
        expect(find.byIcon(Icons.brightness_auto_outlined), findsOneWidget);

        await tester.tap(find.byIcon(Icons.brightness_auto_outlined));
        await tester.pump();
        expect(
          tester.widget<MaterialApp>(find.byType(MaterialApp)).themeMode,
          equals(ThemeMode.dark),
        );
        expect(find.byIcon(Icons.dark_mode_outlined), findsOneWidget);

        await tester.tap(find.byIcon(Icons.dark_mode_outlined));
        await tester.pump();
        expect(
          tester.widget<MaterialApp>(find.byType(MaterialApp)).themeMode,
          equals(ThemeMode.light),
        );
        expect(find.byIcon(Icons.light_mode_outlined), findsOneWidget);

        await tester.tap(find.byIcon(Icons.light_mode_outlined));
        await tester.pump();
        expect(
          tester.widget<MaterialApp>(find.byType(MaterialApp)).themeMode,
          equals(ThemeMode.system),
        );
        expect(find.byIcon(Icons.brightness_auto_outlined), findsOneWidget);
      },
    );

    testWidgets(
      'respects initialThemeMode and cycles via mobile AppBar action button',
      (WidgetTester tester) async {
        _configureViewport(tester, const Size(420, 860));

        await tester.pumpWidget(
          const PrismStudioApp(initialThemeMode: ThemeMode.dark),
        );
        await tester.pump();

        expect(
          tester.widget<MaterialApp>(find.byType(MaterialApp)).themeMode,
          equals(ThemeMode.dark),
        );
        expect(
          find.descendant(
            of: find.byType(AppBar),
            matching: find.byIcon(Icons.dark_mode_outlined),
          ),
          findsOneWidget,
        );

        await tester.tap(
          find.descendant(
            of: find.byType(AppBar),
            matching: find.byIcon(Icons.dark_mode_outlined),
          ),
        );
        await tester.pump();
        expect(
          tester.widget<MaterialApp>(find.byType(MaterialApp)).themeMode,
          equals(ThemeMode.light),
        );
        expect(
          find.descendant(
            of: find.byType(AppBar),
            matching: find.byIcon(Icons.light_mode_outlined),
          ),
          findsOneWidget,
        );
      },
    );

    testWidgets(
      'StudioNavigationHub honors initialIndex and invokes onCycleThemeMode callback',
      (WidgetTester tester) async {
        _configureViewport(tester, const Size(1280, 800));
        int cycleCount = 0;

        await tester.pumpWidget(
          MaterialApp(
            theme: PrismStudioTheme.build(Brightness.light),
            home: StudioNavigationHub(
              themeMode: ThemeMode.light,
              initialIndex: 3,
              onCycleThemeMode: () => cycleCount++,
              onSelectThemeMode: (_) {},
            ),
          ),
        );
        await tester.pump();

        expect(
          tester.widget<NavigationRail>(find.byType(NavigationRail)).selectedIndex,
          equals(3),
        );
        expect(
          tester
              .widget<IndexedStack>(
                find.byKey(const ValueKey<String>('studio_tab_stack')),
              )
              .index,
          equals(3),
        );

        await tester.tap(find.byIcon(Icons.light_mode_outlined));
        await tester.pump();
        expect(cycleCount, equals(1));
      },
    );

    test('StudioNavigationHub enforces 0..4 initialIndex bounds', () {
      expect(
        () => StudioNavigationHub(
          themeMode: ThemeMode.system,
          initialIndex: -1,
          onCycleThemeMode: () {},
          onSelectThemeMode: (_) {},
        ),
        throwsAssertionError,
      );
      expect(
        () => StudioNavigationHub(
          themeMode: ThemeMode.system,
          initialIndex: 5,
          onCycleThemeMode: () {},
          onSelectThemeMode: (_) {},
        ),
        throwsAssertionError,
      );
    });
  });
}
