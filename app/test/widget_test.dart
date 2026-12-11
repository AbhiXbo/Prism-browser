// SPDX-License-Identifier: MIT OR Apache-2.0
// app/test/widget_test.dart
// Prism Browser v0.1.0-alpha.90 — Baseline PrismStudioApp smoke test.
//
// This file is tracked deliberately: `flutter create --platforms=... .` writes
// a default `test/widget_test.dart` that references the template `MyApp` class
// whenever the file is missing, which then fails `flutter analyze` because this
// project's root widget is `PrismStudioApp`.

import 'package:flutter/material.dart';
import 'package:flutter_test/flutter_test.dart';

import 'package:prism_studio/main.dart';

void main() {
  testWidgets('PrismStudioApp boots into a Material 3 MaterialApp',
      (WidgetTester tester) async {
    tester.view.physicalSize = const Size(1280, 800);
    tester.view.devicePixelRatio = 1.0;
    addTearDown(tester.view.resetPhysicalSize);
    addTearDown(tester.view.resetDevicePixelRatio);

    await tester.pumpWidget(const PrismStudioApp());
    await tester.pump();

    final MaterialApp app = tester.widget<MaterialApp>(find.byType(MaterialApp));
    expect(app.debugShowCheckedModeBanner, isFalse);
    expect(app.theme?.useMaterial3, isTrue);
    expect(app.darkTheme?.useMaterial3, isTrue);
    expect(find.byType(StudioNavigationHub), findsOneWidget);
  });
}
