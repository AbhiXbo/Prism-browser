# Prism Browser v0.1.0-alpha.90 - R8/ProGuard rules (Android release)
#
# The Flutter embedding and the Prism native bridge classes are resolved
# reflectively by the Flutter engine / Android framework, so they must survive
# shrinking and obfuscation.

-keep class io.flutter.** { *; }
-keep class io.flutter.plugins.** { *; }
-keep class org.prismbrowser.studio.** { *; }

# AndroidX WebKit profile APIs are accessed through reflection on older
# platform versions guarded by WebViewFeature.isFeatureSupported().
-keep class androidx.webkit.** { *; }

-dontwarn io.flutter.embedding.**
