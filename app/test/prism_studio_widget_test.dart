// SPDX-License-Identifier: MIT OR Apache-2.0
// flutter_studio/test/prism_studio_widget_test.dart
// Prism Browser v0.0.1-alpha-b06 — Widget Tests for PrismStudioApp & StudioNavigationHub
// Zero third-party Dart dependencies (Flutter SDK & flutter_test only).

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';

import 'package:prism_studio/main.dart';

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

  group('PrismStudioTheme', () {
    test('builds Material 3 light and dark themes with expected brightness', () {
      final ThemeData lightTheme = PrismStudioTheme.build(Brightness.light);
      final ThemeData darkTheme = PrismStudioTheme.build(Brightness.dark);

      expect(PrismStudioTheme.releaseLabel, isNotEmpty);
      expect(lightTheme.useMaterial3, isTrue);
      expect(lightTheme.colorScheme.brightness, equals(Brightness.light));
      expect(darkTheme.useMaterial3, isTrue);
      expect(darkTheme.colorScheme.brightness, equals(Brightness.dark));
    });
  });

  group('PrismStudioApp & StudioNavigationHub — Adaptive 5-Tab Navigation', () {
    testWidgets(
      'desktop viewport (>= 840px) renders NavigationRail with 5 primary tabs and switches cleanly',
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
        expect(find.byType(AppBar), findsNothing);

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
          tester.widget<IndexedStack>(find.byKey(const ValueKey<String>('studio_tab_stack'))).index,
          equals(0),
        );
      },
    );

    testWidgets(
      'mobile viewport (< 840px) renders NavigationBar + AppBar with 5 primary tabs and updates titles',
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

  group('PrismStudioApp — Theme Cycling', () {
    testWidgets(
      'cycles ThemeMode through system -> dark -> light -> system via NavigationRail button',
      (WidgetTester tester) async {
        _configureViewport(tester, const Size(1280, 800));

        await tester.pumpWidget(const PrismStudioApp());
        await tester.pump();

        expect(
          tester.widget<MaterialApp>(find.byType(MaterialApp)).themeMode,
          equals(ThemeMode.system),
        );
        expect(
          find.descendant(
            of: find.byType(NavigationRail),
            matching: find.byIcon(Icons.brightness_auto_outlined),
          ),
          findsOneWidget,
        );

        await tester.tap(
          find.descendant(
            of: find.byType(NavigationRail),
            matching: find.byIcon(Icons.brightness_auto_outlined),
          ),
        );
        await tester.pump();
        expect(
          tester.widget<MaterialApp>(find.byType(MaterialApp)).themeMode,
          equals(ThemeMode.dark),
        );
        expect(
          find.descendant(
            of: find.byType(NavigationRail),
            matching: find.byIcon(Icons.dark_mode_outlined),
          ),
          findsOneWidget,
        );

        await tester.tap(
          find.descendant(
            of: find.byType(NavigationRail),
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
            of: find.byType(NavigationRail),
            matching: find.byIcon(Icons.light_mode_outlined),
          ),
          findsOneWidget,
        );

        await tester.tap(
          find.descendant(
            of: find.byType(NavigationRail),
            matching: find.byIcon(Icons.light_mode_outlined),
          ),
        );
        await tester.pump();
        expect(
          tester.widget<MaterialApp>(find.byType(MaterialApp)).themeMode,
          equals(ThemeMode.system),
        );
        expect(
          find.descendant(
            of: find.byType(NavigationRail),
            matching: find.byIcon(Icons.brightness_auto_outlined),
          ),
          findsOneWidget,
        );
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
          tester.widget<IndexedStack>(find.byKey(const ValueKey<String>('studio_tab_stack'))).index,
          equals(3),
        );

        await tester.tap(
          find.descendant(
            of: find.byType(NavigationRail),
            matching: find.byIcon(Icons.light_mode_outlined),
          ),
        );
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
