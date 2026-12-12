// SPDX-License-Identifier: MIT OR Apache-2.0
// app/test/golden_screenshots_test.dart
// Prism Browser — Milestone M1 Automated Desktop (1440x900) & Mobile (420x860)
// Golden UI Screenshot Capture for Visual QA in GitHub Actions.
//
// Run in CI with:
//   flutter test --update-goldens test/golden_screenshots_test.dart
// Uploads app/test/goldens/*.png as the `prism-flutter-ui-screenshots` artifact.
// Zero third-party Dart dependencies (Flutter SDK & flutter_test only).

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';

import 'package:prism_studio/main.dart';
import 'package:prism_studio/screens/studio_shell_screen.dart';
import 'package:prism_studio/widgets/command_palette_dialog.dart';

void _configureViewport(WidgetTester tester, Size size) {
  tester.view.physicalSize = size;
  tester.view.devicePixelRatio = 1.0;
  addTearDown(tester.view.resetPhysicalSize);
  addTearDown(tester.view.resetDevicePixelRatio);
}

Future<void> _pumpFrame(WidgetTester tester) async {
  await tester.pump();
  await tester.pump(const Duration(milliseconds: 250));
}

void main() {
  const Size desktopSize = Size(1440, 900);
  const Size mobileSize = Size(420, 860);

  group('Milestone M1 — Automated Prism Studio UI Golden Screenshots', () {
    testWidgets('01_profiles_obsidian_dark (1440x900)', (WidgetTester tester) async {
      _configureViewport(tester, desktopSize);

      await tester.pumpWidget(
        const PrismStudioApp(initialThemeMode: ThemeMode.dark),
      );
      await _pumpFrame(tester);

      await expectLater(
        find.byType(MaterialApp),
        matchesGoldenFile('goldens/01_profiles_obsidian_dark.png'),
      );
    });

    testWidgets('02_profiles_crisp_light (1440x900)', (WidgetTester tester) async {
      _configureViewport(tester, desktopSize);

      await tester.pumpWidget(
        const PrismStudioApp(initialThemeMode: ThemeMode.light),
      );
      await _pumpFrame(tester);

      await expectLater(
        find.byType(MaterialApp),
        matchesGoldenFile('goldens/02_profiles_crisp_light.png'),
      );
    });

    testWidgets('03_06_primary_studio_tabs_obsidian_dark (1440x900)', (WidgetTester tester) async {
      _configureViewport(tester, desktopSize);

      await tester.pumpWidget(
        const PrismStudioApp(initialThemeMode: ThemeMode.dark),
      );
      await _pumpFrame(tester);

      final List<(String, String)> tabCaptures = <(String, String)>[
        ('Engine', 'goldens/03_native_engine_dark.png'),
        ('Tunnels', 'goldens/04_tunnels_dark.png'),
        ('Vault', 'goldens/05_security_vault_dark.png'),
        ('Health', 'goldens/06_diagnostics_dark.png'),
      ];

      for (final (String shortLabel, String goldenPath) in tabCaptures) {
        await tester.tap(
          find.descendant(
            of: find.byType(NavigationRail),
            matching: find.text(shortLabel),
          ),
        );
        await _pumpFrame(tester);

        await expectLater(
          find.byType(MaterialApp),
          matchesGoldenFile(goldenPath),
        );
      }
    });

    testWidgets('07_enterprise_workspaces_sheet_dark (1440x900)', (WidgetTester tester) async {
      _configureViewport(tester, desktopSize);

      await tester.pumpWidget(
        const PrismStudioApp(initialThemeMode: ThemeMode.dark),
      );
      await _pumpFrame(tester);

      await tester.tap(find.byIcon(Icons.apps_rounded));
      await _pumpFrame(tester);

      await expectLater(
        find.byType(MaterialApp),
        matchesGoldenFile('goldens/07_enterprise_workspaces_sheet_dark.png'),
      );
    });

    testWidgets('08_command_palette_dark (1440x900)', (WidgetTester tester) async {
      _configureViewport(tester, desktopSize);

      await tester.pumpWidget(
        MaterialApp(
          debugShowCheckedModeBanner: false,
          theme: PrismStudioTheme.build(Brightness.dark),
          home: const StudioShellScreen(),
        ),
      );
      await _pumpFrame(tester);

      await tester.tap(find.byIcon(Icons.search).first);
      await _pumpFrame(tester);
      expect(find.byType(CommandPaletteDialog), findsOneWidget);

      await expectLater(
        find.byType(MaterialApp),
        matchesGoldenFile('goldens/08_command_palette_dark.png'),
      );
    });

    testWidgets('09_mobile_companion_dark (420x860)', (WidgetTester tester) async {
      _configureViewport(tester, mobileSize);

      await tester.pumpWidget(
        const PrismStudioApp(initialThemeMode: ThemeMode.dark),
      );
      await _pumpFrame(tester);

      await expectLater(
        find.byType(MaterialApp),
        matchesGoldenFile('goldens/09_mobile_companion_dark.png'),
      );
    });
  });
}
