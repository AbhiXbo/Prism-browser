// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.90 — Material 3 Theme & Design Tokens
// Zero third-party Dart packages (Flutter SDK Material library only).

import 'package:flutter/material.dart';

/// Canonical Material 3 design tokens for Prism Browser v0.1.0-alpha.90.
abstract final class PrismThemeTokens {
  static const String releaseLabel = 'v0.1.0-alpha.90';
  static const Color seedColor = Color(0xFF2F5BFF);
  static const double cardBorderRadius = 14.0;
  static const double controlBorderRadius = 10.0;
  static const double compactSpacing = 8.0;
  static const double standardSpacing = 16.0;
  static const double sidebarWidth = 232.0;
  static const double railCompactWidth = 76.0;
  static const double studioHeaderHeight = 60.0;
}

/// Semantic surface and runtime-status color tokens exposed via `ThemeExtension`.
@immutable
class PrismColors extends ThemeExtension<PrismColors> {
  final Color canvas;
  final Color sidebar;
  final Color card;
  final Color border;
  final Color running;
  final Color warning;
  final Color danger;
  final Color idle;

  const PrismColors({
    required this.canvas,
    required this.sidebar,
    required this.card,
    required this.border,
    required this.running,
    required this.warning,
    required this.danger,
    required this.idle,
  });

  /// Obsidian Dark Studio palette (`#0B0D12` canvas).
  static const PrismColors dark = PrismColors(
    canvas: Color(0xFF0B0D12),
    sidebar: Color(0xFF11151E),
    card: Color(0xFF171C28),
    border: Color(0xFF252D3F),
    running: Color(0xFF22C55E),
    warning: Color(0xFFF59E0B),
    danger: Color(0xFFEF4444),
    idle: Color(0xFF8B99B0),
  );

  /// Crisp Light Studio palette (`#F8FAFC` canvas).
  static const PrismColors light = PrismColors(
    canvas: Color(0xFFF8FAFC),
    sidebar: Color(0xFFF1F5F9),
    card: Color(0xFFFFFFFF),
    border: Color(0xFFCBD5E1),
    running: Color(0xFF16A34A),
    warning: Color(0xFFD97706),
    danger: Color(0xFFDC2626),
    idle: Color(0xFF64748B),
  );

  @override
  PrismColors copyWith({
    Color? canvas,
    Color? sidebar,
    Color? card,
    Color? border,
    Color? running,
    Color? warning,
    Color? danger,
    Color? idle,
  }) =>
      PrismColors(
        canvas: canvas ?? this.canvas,
        sidebar: sidebar ?? this.sidebar,
        card: card ?? this.card,
        border: border ?? this.border,
        running: running ?? this.running,
        warning: warning ?? this.warning,
        danger: danger ?? this.danger,
        idle: idle ?? this.idle,
      );

  @override
  PrismColors lerp(ThemeExtension<PrismColors>? other, double t) {
    if (other is! PrismColors) return this;
    return PrismColors(
      canvas: Color.lerp(canvas, other.canvas, t)!,
      sidebar: Color.lerp(sidebar, other.sidebar, t)!,
      card: Color.lerp(card, other.card, t)!,
      border: Color.lerp(border, other.border, t)!,
      running: Color.lerp(running, other.running, t)!,
      warning: Color.lerp(warning, other.warning, t)!,
      danger: Color.lerp(danger, other.danger, t)!,
      idle: Color.lerp(idle, other.idle, t)!,
    );
  }
}

/// Builds the Material 3 [ThemeData] for the requested [brightness].
ThemeData buildPrismTheme(Brightness brightness) {
  final bool isDark = brightness == Brightness.dark;
  final PrismColors palette = isDark ? PrismColors.dark : PrismColors.light;
  final ColorScheme baseScheme = ColorScheme.fromSeed(
    seedColor: PrismThemeTokens.seedColor,
    brightness: brightness,
  );
  final ColorScheme colorScheme = baseScheme.copyWith(
    surface: palette.card,
    surfaceContainerLowest: palette.canvas,
    surfaceContainerLow: palette.sidebar,
    surfaceContainer: palette.card,
    outlineVariant: palette.border,
  );
  final Color navIndicatorColor =
      colorScheme.primary.withAlpha(isDark ? 48 : 30);
  final RoundedRectangleBorder navIndicatorShape = RoundedRectangleBorder(
    borderRadius: BorderRadius.circular(PrismThemeTokens.controlBorderRadius),
  );

  return ThemeData(
    useMaterial3: true,
    brightness: brightness,
    colorScheme: colorScheme,
    scaffoldBackgroundColor: palette.canvas,
    canvasColor: palette.canvas,
    appBarTheme: AppBarTheme(
      backgroundColor: palette.sidebar,
      foregroundColor: colorScheme.onSurface,
      surfaceTintColor: Colors.transparent,
      elevation: 0,
      scrolledUnderElevation: 1,
      centerTitle: false,
    ),
    cardTheme: CardThemeData(
      color: palette.card,
      surfaceTintColor: Colors.transparent,
      elevation: 0,
      shape: RoundedRectangleBorder(
        borderRadius: BorderRadius.circular(PrismThemeTokens.cardBorderRadius),
        side: BorderSide(color: palette.border),
      ),
      margin: EdgeInsets.zero,
    ),
    dialogTheme: DialogThemeData(
      backgroundColor: palette.card,
      surfaceTintColor: Colors.transparent,
      elevation: 12,
      shape: RoundedRectangleBorder(
        borderRadius: BorderRadius.circular(PrismThemeTokens.cardBorderRadius),
        side: BorderSide(color: palette.border),
      ),
    ),
    bottomSheetTheme: BottomSheetThemeData(
      backgroundColor: palette.card,
      surfaceTintColor: Colors.transparent,
      elevation: 8,
      shape: const RoundedRectangleBorder(
        borderRadius: BorderRadius.vertical(top: Radius.circular(20)),
      ),
    ),
    dividerTheme: DividerThemeData(
      color: palette.border,
      thickness: 1,
      space: 1,
    ),
    tooltipTheme: TooltipThemeData(
      decoration: BoxDecoration(
        color: isDark ? const Color(0xFF1F2636) : const Color(0xFF0F172A),
        borderRadius: BorderRadius.circular(8),
        border: Border.all(
          color: isDark ? palette.border : const Color(0xFF334155),
        ),
      ),
      textStyle: const TextStyle(
        color: Colors.white,
        fontSize: 12,
        fontWeight: FontWeight.w500,
      ),
    ),
    outlinedButtonTheme: OutlinedButtonThemeData(
      style: OutlinedButton.styleFrom(
        foregroundColor: colorScheme.onSurface,
        side: BorderSide(color: palette.border),
        shape: RoundedRectangleBorder(
          borderRadius:
              BorderRadius.circular(PrismThemeTokens.controlBorderRadius),
        ),
      ),
    ),
    navigationRailTheme: NavigationRailThemeData(
      backgroundColor: palette.sidebar,
      elevation: 0,
      useIndicator: true,
      indicatorColor: navIndicatorColor,
      indicatorShape: navIndicatorShape,
      minWidth: PrismThemeTokens.railCompactWidth,
      minExtendedWidth: PrismThemeTokens.sidebarWidth,
      selectedIconTheme: IconThemeData(
        color: colorScheme.primary,
        size: 22,
      ),
      unselectedIconTheme: IconThemeData(
        color: palette.idle,
        size: 22,
      ),
      selectedLabelTextStyle: TextStyle(
        color: colorScheme.onSurface,
        fontSize: 12.5,
        fontWeight: FontWeight.w600,
        letterSpacing: 0.1,
      ),
      unselectedLabelTextStyle: TextStyle(
        color: palette.idle,
        fontSize: 12.5,
        fontWeight: FontWeight.w500,
        letterSpacing: 0.1,
      ),
    ),
    navigationBarTheme: NavigationBarThemeData(
      backgroundColor: palette.sidebar,
      surfaceTintColor: Colors.transparent,
      elevation: 0,
      height: 68,
      indicatorColor: navIndicatorColor,
      indicatorShape: navIndicatorShape,
      labelBehavior: NavigationDestinationLabelBehavior.alwaysShow,
      iconTheme: WidgetStateProperty.resolveWith<IconThemeData>(
        (Set<WidgetState> states) {
          final bool selected = states.contains(WidgetState.selected);
          return IconThemeData(
            color: selected ? colorScheme.primary : palette.idle,
            size: 22,
          );
        },
      ),
      labelTextStyle: WidgetStateProperty.resolveWith<TextStyle>(
        (Set<WidgetState> states) {
          final bool selected = states.contains(WidgetState.selected);
          return TextStyle(
            color: selected ? colorScheme.onSurface : palette.idle,
            fontSize: 11.5,
            fontWeight: selected ? FontWeight.w600 : FontWeight.w500,
            letterSpacing: 0.1,
          );
        },
      ),
    ),
    inputDecorationTheme: InputDecorationTheme(
      filled: true,
      fillColor: palette.sidebar,
      border: OutlineInputBorder(
        borderRadius:
            BorderRadius.circular(PrismThemeTokens.controlBorderRadius),
        borderSide: BorderSide(color: palette.border),
      ),
      enabledBorder: OutlineInputBorder(
        borderRadius:
            BorderRadius.circular(PrismThemeTokens.controlBorderRadius),
        borderSide: BorderSide(color: palette.border),
      ),
      focusedBorder: OutlineInputBorder(
        borderRadius:
            BorderRadius.circular(PrismThemeTokens.controlBorderRadius),
        borderSide: BorderSide(color: colorScheme.primary, width: 1.5),
      ),
    ),
    chipTheme: ChipThemeData(
      backgroundColor: palette.sidebar,
      side: BorderSide(color: palette.border),
      shape: RoundedRectangleBorder(
        borderRadius:
            BorderRadius.circular(PrismThemeTokens.controlBorderRadius),
      ),
    ),
    extensions: <ThemeExtension<dynamic>>[palette],
  );
}

/// Builds the Material 3 dark [ThemeData] with [PrismColors.dark] tokens.
ThemeData buildPrismDarkTheme() => buildPrismTheme(Brightness.dark);

/// Builds the Material 3 light [ThemeData] with [PrismColors.light] tokens.
ThemeData buildPrismLightTheme() => buildPrismTheme(Brightness.light);
