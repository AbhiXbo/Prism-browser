// SPDX-License-Identifier: MIT OR Apache-2.0
// app/lib/widgets/fingerprint_editor_drawer.dart
// Prism Browser v0.1.0-alpha.7 — 15-Surface Hardware Fingerprint Editor Drawer (C++20 prismd)
// Supports Desktop (Windows, Linux, macOS) and Android 15 hardware anchors.
// Zero third-party Dart dependencies (Flutter SDK & Dart core only).

import 'package:flutter/material.dart';

enum FingerprintOsFamily {
  windows11('Windows 11', 'win11', 'Win32', 'Windows'),
  macOsSequoia('macOS 15 Sequoia', 'macos', 'MacIntel', 'macOS'),
  linuxUbuntu('Linux (Ubuntu 24.04)', 'linux', 'Linux x86_64', 'Linux'),
  android15('Android 15', 'android', 'Linux armv8l', 'Android');

  const FingerprintOsFamily(
    this.label,
    this.filterKey,
    this.navigatorPlatform,
    this.uaChPlatform,
  );

  final String label;
  final String filterKey;
  final String navigatorPlatform;
  final String uaChPlatform;

  bool get isMobile => this == FingerprintOsFamily.android15;
}

enum GpuPreset {
  nvidiaRtx4090(
    'NVIDIA GeForce RTX 4090 (D3D11)',
    'Google Inc. (NVIDIA)',
    'ANGLE (NVIDIA, NVIDIA GeForce RTX 4090 Direct3D11 vs_5_0 ps_5_0)',
    FingerprintOsFamily.windows11,
  ),
  nvidiaRtx4070Win(
    'NVIDIA GeForce RTX 4070 (D3D11)',
    'Google Inc. (NVIDIA)',
    'ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 (0x00002786) Direct3D11 vs_5_0 ps_5_0, D3D11)',
    FingerprintOsFamily.windows11,
  ),
  intelIrisXeWin(
    'Intel Iris Xe Graphics (D3D11)',
    'Google Inc. (Intel)',
    'ANGLE (Intel, Intel(R) Iris(R) Xe Graphics (0x00009A49) Direct3D11 vs_5_0 ps_5_0, D3D11)',
    FingerprintOsFamily.windows11,
  ),
  appleM3Pro(
    'Apple M3 Pro (Metal)',
    'Google Inc. (Apple)',
    'ANGLE (Apple, ANGLE Metal Renderer: Apple M3 Pro, Unspecified Version)',
    FingerprintOsFamily.macOsSequoia,
  ),
  appleM4Pro(
    'Apple M4 Pro (Metal)',
    'Google Inc. (Apple)',
    'ANGLE (Apple, ANGLE Metal Renderer: Apple M4 Pro, Unspecified Version)',
    FingerprintOsFamily.macOsSequoia,
  ),
  amdRadeon7900(
    'AMD Radeon RX 7900 XTX (Vulkan)',
    'Google Inc. (AMD)',
    'ANGLE (AMD, AMD Radeon RX 7900 XTX (RADV NAVI31), OpenGL 4.6)',
    FingerprintOsFamily.linuxUbuntu,
  ),
  nvidiaRtx4070Linux(
    'NVIDIA GeForce RTX 4070 (Linux Vulkan)',
    'Google Inc. (NVIDIA Corporation)',
    'ANGLE (NVIDIA Corporation, NVIDIA GeForce RTX 4070/PCIe/SSE2, OpenGL 4.6.0)',
    FingerprintOsFamily.linuxUbuntu,
  ),
  adreno750(
    'Qualcomm Adreno 750 (Vulkan)',
    'Google Inc. (Qualcomm)',
    'ANGLE (Qualcomm, Adreno (TM) 750, OpenGL ES 3.2)',
    FingerprintOsFamily.android15,
  ),
  armMaliG715(
    'ARM Mali-G715 (Vulkan)',
    'Google Inc. (ARM)',
    'ANGLE (ARM, Mali-G715, OpenGL ES 3.2)',
    FingerprintOsFamily.android15,
  );

  const GpuPreset(this.label, this.vendor, this.renderer, this.nativeOs);

  final String label;
  final String vendor;
  final String renderer;
  final FingerprintOsFamily nativeOs;
}

@immutable
class HardwareAnchorOption {
  const HardwareAnchorOption({
    required this.anchorId,
    required this.label,
    required this.osFamily,
    required this.gpuPreset,
    required this.navigatorPlatform,
    required this.architecture,
    required this.graphicsBackend,
    required this.webglVendor,
    required this.webglRenderer,
    required this.screenWidth,
    required this.screenHeight,
    required this.devicePixelRatio,
    required this.maxTouchPoints,
  });

  final String anchorId;
  final String label;
  final FingerprintOsFamily osFamily;
  final GpuPreset gpuPreset;
  final String navigatorPlatform;
  final String architecture;
  final String graphicsBackend;
  final String webglVendor;
  final String webglRenderer;
  final int screenWidth;
  final int screenHeight;
  final double devicePixelRatio;
  final int maxTouchPoints;

  bool get isMobile => osFamily.isMobile;

  static const List<HardwareAnchorOption> catalog = <HardwareAnchorOption>[
    // Desktop: Windows
    HardwareAnchorOption(
      anchorId: 'windows-11-rtx3060',
      label: 'Windows 11 · NVIDIA RTX 3060 (D3D11)',
      osFamily: FingerprintOsFamily.windows11,
      gpuPreset: GpuPreset.nvidiaRtx4090,
      navigatorPlatform: 'Win32',
      architecture: 'x86_64',
      graphicsBackend: 'd3d11',
      webglVendor: 'Google Inc. (NVIDIA)',
      webglRenderer: 'ANGLE (NVIDIA, NVIDIA GeForce RTX 3060 (0x00002504) Direct3D11 vs_5_0 ps_5_0, D3D11)',
      screenWidth: 1920,
      screenHeight: 1080,
      devicePixelRatio: 1.0,
      maxTouchPoints: 0,
    ),
    HardwareAnchorOption(
      anchorId: 'windows-11-rtx4070',
      label: 'Windows 11 · NVIDIA RTX 4070 (D3D11)',
      osFamily: FingerprintOsFamily.windows11,
      gpuPreset: GpuPreset.nvidiaRtx4070Win,
      navigatorPlatform: 'Win32',
      architecture: 'x86_64',
      graphicsBackend: 'd3d11',
      webglVendor: 'Google Inc. (NVIDIA)',
      webglRenderer: 'ANGLE (NVIDIA, NVIDIA GeForce RTX 4070 (0x00002786) Direct3D11 vs_5_0 ps_5_0, D3D11)',
      screenWidth: 2560,
      screenHeight: 1440,
      devicePixelRatio: 1.0,
      maxTouchPoints: 0,
    ),
    HardwareAnchorOption(
      anchorId: 'windows-11-rtx4080',
      label: 'Windows 11 · NVIDIA RTX 4080 Super (D3D11)',
      osFamily: FingerprintOsFamily.windows11,
      gpuPreset: GpuPreset.nvidiaRtx4090,
      navigatorPlatform: 'Win32',
      architecture: 'x86_64',
      graphicsBackend: 'd3d11',
      webglVendor: 'Google Inc. (NVIDIA)',
      webglRenderer: 'ANGLE (NVIDIA, NVIDIA GeForce RTX 4080 SUPER (0x00002702) Direct3D11 vs_5_0 ps_5_0, D3D11)',
      screenWidth: 2560,
      screenHeight: 1440,
      devicePixelRatio: 1.25,
      maxTouchPoints: 0,
    ),
    HardwareAnchorOption(
      anchorId: 'windows-11-iris-xe',
      label: 'Windows 11 · Intel Iris Xe Laptop (D3D11)',
      osFamily: FingerprintOsFamily.windows11,
      gpuPreset: GpuPreset.intelIrisXeWin,
      navigatorPlatform: 'Win32',
      architecture: 'x86_64',
      graphicsBackend: 'd3d11',
      webglVendor: 'Google Inc. (Intel)',
      webglRenderer: 'ANGLE (Intel, Intel(R) Iris(R) Xe Graphics (0x00009A49) Direct3D11 vs_5_0 ps_5_0, D3D11)',
      screenWidth: 1920,
      screenHeight: 1080,
      devicePixelRatio: 1.25,
      maxTouchPoints: 0,
    ),
    // Desktop: macOS
    HardwareAnchorOption(
      anchorId: 'macos-15-m3pro',
      label: 'macOS 15 · Apple Silicon M3 Pro (Metal)',
      osFamily: FingerprintOsFamily.macOsSequoia,
      gpuPreset: GpuPreset.appleM3Pro,
      navigatorPlatform: 'MacIntel',
      architecture: 'arm64',
      graphicsBackend: 'metal',
      webglVendor: 'Google Inc. (Apple)',
      webglRenderer: 'ANGLE (Apple, ANGLE Metal Renderer: Apple M3 Pro, Unspecified Version)',
      screenWidth: 1728,
      screenHeight: 1117,
      devicePixelRatio: 2.0,
      maxTouchPoints: 0,
    ),
    HardwareAnchorOption(
      anchorId: 'macos-15-m4pro',
      label: 'macOS 15 · Apple Silicon M4 Pro (Metal)',
      osFamily: FingerprintOsFamily.macOsSequoia,
      gpuPreset: GpuPreset.appleM4Pro,
      navigatorPlatform: 'MacIntel',
      architecture: 'arm64',
      graphicsBackend: 'metal',
      webglVendor: 'Google Inc. (Apple)',
      webglRenderer: 'ANGLE (Apple, ANGLE Metal Renderer: Apple M4 Pro, Unspecified Version)',
      screenWidth: 1728,
      screenHeight: 1117,
      devicePixelRatio: 2.0,
      maxTouchPoints: 0,
    ),
    // Desktop: Linux
    HardwareAnchorOption(
      anchorId: 'linux-ubuntu-rx6600',
      label: 'Linux Ubuntu 24.04 · AMD RX 6600 (Mesa Vulkan)',
      osFamily: FingerprintOsFamily.linuxUbuntu,
      gpuPreset: GpuPreset.amdRadeon7900,
      navigatorPlatform: 'Linux x86_64',
      architecture: 'x86_64',
      graphicsBackend: 'vulkan',
      webglVendor: 'Google Inc. (AMD)',
      webglRenderer: 'ANGLE (AMD, AMD Radeon RX 6600 (radeonsi, navi23), OpenGL 4.6)',
      screenWidth: 1920,
      screenHeight: 1080,
      devicePixelRatio: 1.0,
      maxTouchPoints: 0,
    ),
    HardwareAnchorOption(
      anchorId: 'linux-fedora-rtx4070',
      label: 'Linux Fedora 41 · NVIDIA RTX 4070 (Vulkan)',
      osFamily: FingerprintOsFamily.linuxUbuntu,
      gpuPreset: GpuPreset.nvidiaRtx4070Linux,
      navigatorPlatform: 'Linux x86_64',
      architecture: 'x86_64',
      graphicsBackend: 'vulkan',
      webglVendor: 'Google Inc. (NVIDIA Corporation)',
      webglRenderer: 'ANGLE (NVIDIA Corporation, NVIDIA GeForce RTX 4070/PCIe/SSE2, OpenGL 4.6.0)',
      screenWidth: 2560,
      screenHeight: 1440,
      devicePixelRatio: 1.0,
      maxTouchPoints: 0,
    ),
    // Mobile: Android 15
    HardwareAnchorOption(
      anchorId: 'android-15-pixel9',
      label: 'Android 15 · Google Pixel 9 (ARM Mali-G715)',
      osFamily: FingerprintOsFamily.android15,
      gpuPreset: GpuPreset.armMaliG715,
      navigatorPlatform: 'Linux armv8l',
      architecture: 'arm64',
      graphicsBackend: 'vulkan',
      webglVendor: 'Google Inc. (ARM)',
      webglRenderer: 'ANGLE (ARM, Mali-G715, OpenGL ES 3.2)',
      screenWidth: 412,
      screenHeight: 915,
      devicePixelRatio: 2.625,
      maxTouchPoints: 5,
    ),
    HardwareAnchorOption(
      anchorId: 'android-15-s24ultra',
      label: 'Android 15 · Samsung Galaxy S24 Ultra (Adreno 750)',
      osFamily: FingerprintOsFamily.android15,
      gpuPreset: GpuPreset.adreno750,
      navigatorPlatform: 'Linux aarch64',
      architecture: 'arm64',
      graphicsBackend: 'vulkan',
      webglVendor: 'Google Inc. (Qualcomm)',
      webglRenderer: 'ANGLE (Qualcomm, Adreno (TM) 750, OpenGL ES 3.2)',
      screenWidth: 384,
      screenHeight: 832,
      devicePixelRatio: 3.0,
      maxTouchPoints: 5,
    ),
  ];

  static HardwareAnchorOption defaultForOs(FingerprintOsFamily os) {
    return catalog.firstWhere(
      (HardwareAnchorOption a) => a.osFamily == os,
      orElse: () => catalog.first,
    );
  }

  static HardwareAnchorOption? byId(String id) {
    for (final HardwareAnchorOption option in catalog) {
      if (option.anchorId == id) return option;
    }
    return null;
  }
}

@immutable
class FingerprintSurfaceConfig {
  const FingerprintSurfaceConfig({
    required this.osFamily,
    required this.gpuPreset,
    required this.seed,
    required this.chromiumMajor,
    required this.webglVendor,
    required this.webglRenderer,
    required this.webgpuAdapter,
    required this.canvasFarbling,
    required this.audioFarbling,
    required this.clientRectsNoise,
    required this.tlsJa4Profile,
    required this.screenWidth,
    required this.screenHeight,
    required this.devicePixelRatio,
    required this.fontProfile,
    required this.mediaDevicesCount,
    required this.timezone,
    required this.locale,
    required this.storageQuotaGb,
    required this.webrtcPolicy,
    this.anchorId = 'windows-11-rtx3060',
    this.navigatorPlatform = 'Win32',
    this.graphicsBackend = 'd3d11',
    this.maxTouchPoints = 0,
  });

  final FingerprintOsFamily osFamily;
  final GpuPreset gpuPreset;
  final int seed;
  final int chromiumMajor;
  final String webglVendor;
  final String webglRenderer;
  final String webgpuAdapter;
  final bool canvasFarbling;
  final bool audioFarbling;
  final bool clientRectsNoise;
  final String tlsJa4Profile;
  final int screenWidth;
  final int screenHeight;
  final double devicePixelRatio;
  final String fontProfile;
  final int mediaDevicesCount;
  final String timezone;
  final String locale;
  final int storageQuotaGb;
  final String webrtcPolicy;
  final String anchorId;
  final String navigatorPlatform;
  final String graphicsBackend;
  final int maxTouchPoints;

  factory FingerprintSurfaceConfig.preset({
    required FingerprintOsFamily osFamily,
    required GpuPreset gpuPreset,
    int seed = 0x9000A1B2,
  }) {
    final bool isMac = osFamily == FingerprintOsFamily.macOsSequoia;
    final bool isMobile = osFamily == FingerprintOsFamily.android15;
    final HardwareAnchorOption defaultAnchor = HardwareAnchorOption.defaultForOs(osFamily);
    return FingerprintSurfaceConfig(
      osFamily: osFamily,
      gpuPreset: gpuPreset,
      seed: seed,
      chromiumMajor: 146,
      webglVendor: gpuPreset.vendor,
      webglRenderer: gpuPreset.renderer,
      webgpuAdapter: gpuPreset.label,
      canvasFarbling: true,
      audioFarbling: true,
      clientRectsNoise: true,
      tlsJa4Profile: 'chrome_146_${osFamily.filterKey}_mlkem768',
      screenWidth: isMobile ? 412 : (isMac ? 1728 : 1920),
      screenHeight: isMobile ? 915 : (isMac ? 1117 : 1080),
      devicePixelRatio: isMobile ? 2.625 : (isMac ? 2.0 : 1.0),
      fontProfile: '${osFamily.filterKey}_standard_set',
      mediaDevicesCount: isMobile ? 2 : 3,
      timezone: 'America/New_York',
      locale: 'en-US',
      storageQuotaGb: isMobile ? 128 : 512,
      webrtcPolicy: 'proxy_exit_rewrite',
      anchorId: defaultAnchor.anchorId,
      navigatorPlatform: defaultAnchor.navigatorPlatform,
      graphicsBackend: defaultAnchor.graphicsBackend,
      maxTouchPoints: isMobile ? 5 : 0,
    );
  }

  factory FingerprintSurfaceConfig.fromAnchor(
    HardwareAnchorOption anchor, {
    int seed = 0x9000A1B2,
    String timezone = 'America/New_York',
    String locale = 'en-US',
  }) {
    final bool isMobile = anchor.isMobile;
    return FingerprintSurfaceConfig(
      osFamily: anchor.osFamily,
      gpuPreset: anchor.gpuPreset,
      seed: seed,
      chromiumMajor: 146,
      webglVendor: anchor.webglVendor,
      webglRenderer: anchor.webglRenderer,
      webgpuAdapter: anchor.gpuPreset.label,
      canvasFarbling: true,
      audioFarbling: true,
      clientRectsNoise: true,
      tlsJa4Profile: 'chrome_146_${anchor.osFamily.filterKey}_mlkem768',
      screenWidth: anchor.screenWidth,
      screenHeight: anchor.screenHeight,
      devicePixelRatio: anchor.devicePixelRatio,
      fontProfile: '${anchor.osFamily.filterKey}_standard_set',
      mediaDevicesCount: isMobile ? 2 : 3,
      timezone: timezone,
      locale: locale,
      storageQuotaGb: isMobile ? 128 : 512,
      webrtcPolicy: 'proxy_exit_rewrite',
      anchorId: anchor.anchorId,
      navigatorPlatform: anchor.navigatorPlatform,
      graphicsBackend: anchor.graphicsBackend,
      maxTouchPoints: anchor.maxTouchPoints,
    );
  }

  FingerprintSurfaceConfig copyWith({
    FingerprintOsFamily? osFamily,
    GpuPreset? gpuPreset,
    int? seed,
    int? chromiumMajor,
    String? webglVendor,
    String? webglRenderer,
    String? webgpuAdapter,
    bool? canvasFarbling,
    bool? audioFarbling,
    bool? clientRectsNoise,
    String? tlsJa4Profile,
    int? screenWidth,
    int? screenHeight,
    double? devicePixelRatio,
    String? fontProfile,
    int? mediaDevicesCount,
    String? timezone,
    String? locale,
    int? storageQuotaGb,
    String? webrtcPolicy,
    String? anchorId,
    String? navigatorPlatform,
    String? graphicsBackend,
    int? maxTouchPoints,
  }) {
    return FingerprintSurfaceConfig(
      osFamily: osFamily ?? this.osFamily,
      gpuPreset: gpuPreset ?? this.gpuPreset,
      seed: seed ?? this.seed,
      chromiumMajor: chromiumMajor ?? this.chromiumMajor,
      webglVendor: webglVendor ?? this.webglVendor,
      webglRenderer: webglRenderer ?? this.webglRenderer,
      webgpuAdapter: webgpuAdapter ?? this.webgpuAdapter,
      canvasFarbling: canvasFarbling ?? this.canvasFarbling,
      audioFarbling: audioFarbling ?? this.audioFarbling,
      clientRectsNoise: clientRectsNoise ?? this.clientRectsNoise,
      tlsJa4Profile: tlsJa4Profile ?? this.tlsJa4Profile,
      screenWidth: screenWidth ?? this.screenWidth,
      screenHeight: screenHeight ?? this.screenHeight,
      devicePixelRatio: devicePixelRatio ?? this.devicePixelRatio,
      fontProfile: fontProfile ?? this.fontProfile,
      mediaDevicesCount: mediaDevicesCount ?? this.mediaDevicesCount,
      timezone: timezone ?? this.timezone,
      locale: locale ?? this.locale,
      storageQuotaGb: storageQuotaGb ?? this.storageQuotaGb,
      webrtcPolicy: webrtcPolicy ?? this.webrtcPolicy,
      anchorId: anchorId ?? this.anchorId,
      navigatorPlatform: navigatorPlatform ?? this.navigatorPlatform,
      graphicsBackend: graphicsBackend ?? this.graphicsBackend,
      maxTouchPoints: maxTouchPoints ?? this.maxTouchPoints,
    );
  }
}

@immutable
class CoherenceReport {
  const CoherenceReport({required this.score, required this.warnings});
  final int score;
  final List<String> warnings;
}

class CoherenceEngine {
  static CoherenceReport evaluate(FingerprintSurfaceConfig cfg) {
    int score = 100;
    final List<String> warnings = <String>[];

    if (cfg.gpuPreset.nativeOs != cfg.osFamily) {
      score -= 22;
      warnings.add(
        'GPU preset (${cfg.gpuPreset.label}) mismatches OS (${cfg.osFamily.label}).',
      );
    }
    if (!cfg.tlsJa4Profile.contains(cfg.osFamily.filterKey)) {
      score -= 12;
      warnings.add('TLS JA4 profile does not match OS stack.');
    }
    if (!cfg.fontProfile.startsWith(cfg.osFamily.filterKey)) {
      score -= 10;
      warnings.add('Font pack mismatches OS native system fonts.');
    }
    if (cfg.osFamily == FingerprintOsFamily.macOsSequoia && cfg.devicePixelRatio < 2.0) {
      score -= 8;
      warnings.add('macOS Retina displays normally report DPR >= 2.0.');
    }
    if (cfg.osFamily == FingerprintOsFamily.android15) {
      if (cfg.maxTouchPoints <= 0) {
        score -= 8;
        warnings.add('Android 15 hardware anchors should report maxTouchPoints > 0.');
      }
      if (cfg.navigatorPlatform != 'Linux armv8l' && cfg.navigatorPlatform != 'Linux aarch64') {
        score -= 8;
        warnings.add('Android 15 should expose Linux armv8l or Linux aarch64 platform.');
      }
    } else if (cfg.maxTouchPoints > 0) {
      score -= 8;
      warnings.add('Desktop OS (${cfg.osFamily.label}) should report maxTouchPoints = 0.');
    }
    if (!cfg.canvasFarbling || !cfg.audioFarbling || !cfg.clientRectsNoise) {
      score -= 9;
      warnings.add('One or more deterministic C++20 farbling surfaces disabled.');
    }
    if (cfg.chromiumMajor < 144 || cfg.chromiumMajor > 160) {
      score -= 15;
      warnings.add('Chromium major M${cfg.chromiumMajor} is outside M144–M160.');
    }

    return CoherenceReport(score: score.clamp(0, 100), warnings: warnings);
  }

  static FingerprintSurfaceConfig autoRepair(FingerprintSurfaceConfig cfg) {
    final HardwareAnchorOption? existingAnchor = HardwareAnchorOption.byId(cfg.anchorId);
    final HardwareAnchorOption anchor = (existingAnchor != null && existingAnchor.osFamily == cfg.osFamily)
        ? existingAnchor
        : HardwareAnchorOption.defaultForOs(cfg.osFamily);
    return FingerprintSurfaceConfig.fromAnchor(
      anchor,
      seed: cfg.seed,
      timezone: cfg.timezone,
      locale: cfg.locale,
    );
  }
}

Future<FingerprintSurfaceConfig?> showFingerprintEditorDrawer({
  required BuildContext context,
  required String profileName,
  required FingerprintSurfaceConfig initialConfig,
}) {
  return showGeneralDialog<FingerprintSurfaceConfig>(
    context: context,
    barrierDismissible: true,
    barrierLabel: 'Fingerprint Editor',
    barrierColor: Colors.black54,
    transitionDuration: const Duration(milliseconds: 220),
    pageBuilder: (BuildContext ctx, _, __) => Align(
      alignment: Alignment.centerRight,
      child: Material(
        elevation: 16,
        color: Theme.of(ctx).colorScheme.surface,
        child: SizedBox(
          width: MediaQuery.sizeOf(ctx).width < 600 ? MediaQuery.sizeOf(ctx).width : 540,
          height: double.infinity,
          child: FingerprintEditorDrawer(
            profileName: profileName,
            initialConfig: initialConfig,
          ),
        ),
      ),
    ),
  );
}

class FingerprintEditorDrawer extends StatefulWidget {
  const FingerprintEditorDrawer({
    super.key,
    required this.profileName,
    required this.initialConfig,
  });

  final String profileName;
  final FingerprintSurfaceConfig initialConfig;

  @override
  State<FingerprintEditorDrawer> createState() => _FingerprintEditorDrawerState();
}

enum _AnchorPlatformFilter { all, desktop, android15 }

class _FingerprintEditorDrawerState extends State<FingerprintEditorDrawer> {
  late FingerprintSurfaceConfig _config;
  _AnchorPlatformFilter _anchorFilter = _AnchorPlatformFilter.all;

  @override
  void initState() {
    super.initState();
    _config = widget.initialConfig;
  }

  List<HardwareAnchorOption> get _filteredAnchors {
    return HardwareAnchorOption.catalog.where((HardwareAnchorOption a) {
      return switch (_anchorFilter) {
        _AnchorPlatformFilter.all => true,
        _AnchorPlatformFilter.desktop => !a.isMobile,
        _AnchorPlatformFilter.android15 => a.isMobile,
      };
    }).toList();
  }

  void _applyAnchor(HardwareAnchorOption anchor) {
    setState(() {
      _config = FingerprintSurfaceConfig.fromAnchor(
        anchor,
        seed: _config.seed,
        timezone: _config.timezone,
        locale: _config.locale,
      ).copyWith(
        canvasFarbling: _config.canvasFarbling,
        audioFarbling: _config.audioFarbling,
        clientRectsNoise: _config.clientRectsNoise,
        webrtcPolicy: _config.webrtcPolicy,
      );
    });
  }

  @override
  Widget build(BuildContext context) {
    final CoherenceReport report = CoherenceEngine.evaluate(_config);
    final ColorScheme cs = Theme.of(context).colorScheme;
    final Color scoreColor = report.score >= 90
        ? const Color(0xFF16A34A)
        : report.score >= 70
            ? const Color(0xFFF59E0B)
            : cs.error;

    final List<HardwareAnchorOption> anchors = _filteredAnchors;
    final String? selectedAnchorId =
        anchors.any((HardwareAnchorOption a) => a.anchorId == _config.anchorId)
            ? _config.anchorId
            : null;

    return SafeArea(
      child: Column(
        children: <Widget>[
          Padding(
            padding: const EdgeInsets.fromLTRB(20, 16, 12, 12),
            child: Row(
              children: <Widget>[
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: <Widget>[
                      Text(
                        '15-Surface C++20 Fingerprint',
                        style: Theme.of(context).textTheme.titleLarge?.copyWith(
                              fontWeight: FontWeight.w700,
                            ),
                      ),
                      Text(
                        widget.profileName,
                        style: Theme.of(context).textTheme.bodySmall,
                      ),
                    ],
                  ),
                ),
                IconButton(
                  onPressed: () => Navigator.of(context).pop(),
                  icon: const Icon(Icons.close),
                ),
              ],
            ),
          ),
          const Divider(height: 1),
          Padding(
            padding: const EdgeInsets.all(16),
            child: Card(
              child: Padding(
                padding: const EdgeInsets.all(14),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    Row(
                      children: <Widget>[
                        SizedBox(
                          width: 48,
                          height: 48,
                          child: Stack(
                            alignment: Alignment.center,
                            children: <Widget>[
                              CircularProgressIndicator(
                                value: report.score / 100.0,
                                strokeWidth: 5,
                                color: scoreColor,
                              ),
                              Text(
                                '${report.score}',
                                style: const TextStyle(fontWeight: FontWeight.bold),
                              ),
                            ],
                          ),
                        ),
                        const SizedBox(width: 14),
                        Expanded(
                          child: Column(
                            crossAxisAlignment: CrossAxisAlignment.start,
                            children: <Widget>[
                              const Text(
                                'Live Coherence Score',
                                style: TextStyle(fontWeight: FontWeight.w600),
                              ),
                              Text(
                                report.warnings.isEmpty
                                    ? 'All 15 C++20 surfaces coherent (zero leaks).'
                                    : '${report.warnings.length} mismatch warning(s) detected.',
                                style: Theme.of(context).textTheme.bodySmall,
                              ),
                            ],
                          ),
                        ),
                        FilledButton.tonalIcon(
                          onPressed: () => setState(() {
                            _config = CoherenceEngine.autoRepair(_config);
                          }),
                          icon: const Icon(Icons.auto_fix_high, size: 18),
                          label: const Text('Auto-Repair'),
                        ),
                      ],
                    ),
                    if (report.warnings.isNotEmpty) ...<Widget>[
                      const SizedBox(height: 10),
                      for (final String w in report.warnings)
                        Padding(
                          padding: const EdgeInsets.only(top: 4),
                          child: Text('• $w', style: TextStyle(color: cs.error, fontSize: 12)),
                        ),
                    ],
                  ],
                ),
              ),
            ),
          ),
          Expanded(
            child: ListView(
              padding: const EdgeInsets.symmetric(horizontal: 16),
              children: <Widget>[
                Wrap(
                  spacing: 8,
                  runSpacing: 6,
                  children: <Widget>[
                    ChoiceChip(
                      label: const Text('All Anchors'),
                      selected: _anchorFilter == _AnchorPlatformFilter.all,
                      onSelected: (_) =>
                          setState(() => _anchorFilter = _AnchorPlatformFilter.all),
                    ),
                    ChoiceChip(
                      label: const Text('Desktop (Win / macOS / Linux)'),
                      selected: _anchorFilter == _AnchorPlatformFilter.desktop,
                      onSelected: (_) =>
                          setState(() => _anchorFilter = _AnchorPlatformFilter.desktop),
                    ),
                    ChoiceChip(
                      label: const Text('Android 15'),
                      selected: _anchorFilter == _AnchorPlatformFilter.android15,
                      onSelected: (_) =>
                          setState(() => _anchorFilter = _AnchorPlatformFilter.android15),
                    ),
                  ],
                ),
                const SizedBox(height: 10),
                DropdownButtonFormField<String>(
                  value: selectedAnchorId,
                  isExpanded: true,
                  decoration: const InputDecoration(
                    labelText: 'Hardware Anchor Preset (Desktop & Android 15)',
                    border: OutlineInputBorder(),
                  ),
                  hint: const Text('Select a coherent hardware anchor'),
                  items: anchors
                      .map(
                        (HardwareAnchorOption a) => DropdownMenuItem<String>(
                          value: a.anchorId,
                          child: Text(a.label, overflow: TextOverflow.ellipsis),
                        ),
                      )
                      .toList(),
                  onChanged: (String? id) {
                    if (id == null) return;
                    final HardwareAnchorOption? anchor = HardwareAnchorOption.byId(id);
                    if (anchor != null) _applyAnchor(anchor);
                  },
                ),
                const SizedBox(height: 12),
                DropdownButtonFormField<FingerprintOsFamily>(
                  value: _config.osFamily,
                  decoration: const InputDecoration(
                    labelText: '1–2. OS & UA-CH Platform',
                    border: OutlineInputBorder(),
                  ),
                  items: FingerprintOsFamily.values
                      .map(
                        (FingerprintOsFamily os) => DropdownMenuItem<FingerprintOsFamily>(
                          value: os,
                          child: Text(os.label),
                        ),
                      )
                      .toList(),
                  onChanged: (FingerprintOsFamily? v) {
                    if (v != null) {
                      setState(() => _config = _config.copyWith(
                            osFamily: v,
                            navigatorPlatform: v.navigatorPlatform,
                            maxTouchPoints: v.isMobile ? 5 : 0,
                          ));
                    }
                  },
                ),
                const SizedBox(height: 12),
                DropdownButtonFormField<GpuPreset>(
                  value: _config.gpuPreset,
                  isExpanded: true,
                  decoration: const InputDecoration(
                    labelText: '3–4. WebGL & WebGPU Hardware Preset',
                    border: OutlineInputBorder(),
                  ),
                  items: GpuPreset.values
                      .map(
                        (GpuPreset g) => DropdownMenuItem<GpuPreset>(
                          value: g,
                          child: Text(g.label, overflow: TextOverflow.ellipsis),
                        ),
                      )
                      .toList(),
                  onChanged: (GpuPreset? v) {
                    if (v != null) {
                      setState(() => _config = _config.copyWith(
                            gpuPreset: v,
                            webglVendor: v.vendor,
                            webglRenderer: v.renderer,
                            webgpuAdapter: v.label,
                          ));
                    }
                  },
                ),
                const SizedBox(height: 12),
                SwitchListTile(
                  title: const Text('5. Deterministic Canvas Pixel Farbling'),
                  subtitle: Text('Seed: 0x${_config.seed.toRadixString(16).toUpperCase()}'),
                  value: _config.canvasFarbling,
                  onChanged: (bool v) =>
                      setState(() => _config = _config.copyWith(canvasFarbling: v)),
                ),
                SwitchListTile(
                  title: const Text('6. Deterministic WebAudio Signal Farbling'),
                  value: _config.audioFarbling,
                  onChanged: (bool v) =>
                      setState(() => _config = _config.copyWith(audioFarbling: v)),
                ),
                SwitchListTile(
                  title: const Text('7. ClientRects Sub-Pixel Perturbation'),
                  value: _config.clientRectsNoise,
                  onChanged: (bool v) =>
                      setState(() => _config = _config.copyWith(clientRectsNoise: v)),
                ),
                ListTile(
                  title: const Text('8. TLS JA4 + H2 Profile'),
                  subtitle: Text(_config.tlsJa4Profile),
                  trailing: const Chip(label: Text('X25519MLKEM768')),
                ),
                ListTile(
                  title: const Text('9–10. Screen / Viewport, Platform & Font Pack'),
                  subtitle: Text(
                    '${_config.screenWidth}x${_config.screenHeight} @ ${_config.devicePixelRatio}x'
                    ' • ${_config.navigatorPlatform} • touch=${_config.maxTouchPoints}'
                    ' • ${_config.fontProfile}',
                  ),
                ),
                ListTile(
                  title: const Text('11–13. MediaDevices, StorageQuota & WebRTC'),
                  subtitle: Text(
                    '${_config.mediaDevicesCount} devices • ${_config.storageQuotaGb} GB quota'
                    ' • ${_config.graphicsBackend.toUpperCase()} • ${_config.webrtcPolicy}',
                  ),
                ),
                ListTile(
                  title: const Text('14–15. Timezone (ICU) & Intl Collator'),
                  subtitle: Text('${_config.timezone} • ${_config.locale} • anchor=${_config.anchorId}'),
                ),
              ],
            ),
          ),
          const Divider(height: 1),
          Padding(
            padding: const EdgeInsets.all(16),
            child: Row(
              mainAxisAlignment: MainAxisAlignment.end,
              children: <Widget>[
                TextButton(
                  onPressed: () => Navigator.of(context).pop(),
                  child: const Text('Cancel'),
                ),
                const SizedBox(width: 8),
                FilledButton.icon(
                  onPressed: () => Navigator.of(context).pop(_config),
                  icon: const Icon(Icons.save_outlined),
                  label: const Text('Save 15 Surfaces'),
                ),
              ],
            ),
          ),
        ],
      ),
    );
  }
}
