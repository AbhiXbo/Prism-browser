// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.84 — Clean-Room Native C++20 Engine & SHA-256 Integrity Screen (Flutter)

import 'dart:convert';

import 'package:flutter/material.dart';

import '../core/api/prism_api_client.dart';
import '../core/native/prism_engine_ffi.dart';
import '../core/state/prism_store.dart';

class NativeEngineScreen extends StatefulWidget {
  const NativeEngineScreen({super.key, this.client, this.store});

  final PrismApiClient? client;
  final PrismStore? store;

  @override
  State<NativeEngineScreen> createState() => _NativeEngineScreenState();
}

class _NativeEngineScreenState extends State<NativeEngineScreen> {
  static const String _engineRelease = 'v0.1.0-alpha.84';
  static const int _exportedCAbiSymbolCount = 56;
  static const String _dualEnginePatchSummary =
      '1,425 Dual-Engine Patches (715 Chromium M159 + 710 Gecko 159)';
  static const List<String> _exportedCAbiSymbols = <String>[
    'prism_engine_version',
    'prism_engine_module_count',
    'prism_biometrics_generate_trajectory',
    'prism_autofill_check_scope',
    'prism_webauthn_test_isolation',
    'prism_hardware_bus_is_blocked',
    'prism_canvas_verify_determinism',
    'prism_tls_validate_ja4_profile',
    'prism_audio_verify_determinism',
    'prism_fonts_verify_os_allowlist',
    'prism_rects_verify_determinism',
    'prism_webrtc_check_policy',
    'prism_timezone_validate_iana',
    'prism_screen_validate_geometry',
    'prism_webgl_validate_pair',
    'prism_ua_validate_coherence',
    'prism_storage_validate_quota_tier',
    'prism_timing_clamp_microseconds',
    'prism_webgpu_validate_shader_tier',
    'prism_intl_validate_locale_coherence',
    'prism_screen_quantize_letterbox',
    'prism_webrtc_validate_sctp_profile',
    'prism_tls_verify_ticket_partition',
    'prism_webtransport_clamp_mtu',
    'prism_storage_verify_broadcast_scope',
    'prism_canvas_validate_color_space',
    'prism_pointer_lock_coarsen_delta',
    'prism_tls_validate_alpn_order',
    'prism_wasm_clamp_max_memory_pages',
    'prism_fonts_verify_bundled_visibility',
    'prism_timing_coarsen_intersection_ms',
    'prism_http2_validate_settings_order',
    'prism_screen_quantize_resize_box',
    'prism_tls_validate_key_share_groups',
    'prism_timing_clamp_event_duration_ms',
    'prism_tls_validate_sigalgs_order',
    'prism_timing_coarsen_loaf_ms',
    'prism_quic_clamp_datagram_frame_size',
    'prism_svg_quantize_path_length_px',
    'prism_tls_clamp_record_size_limit',
    'prism_webrtc_coarsen_ice_rtt_ms',
    'prism_tls_validate_cert_compression_algs',
    'prism_webaudio_clamp_fft_bin_db',
    'prism_quic_validate_transport_params_order',
    'prism_canvas_clamp_text_metrics_px',
    'prism_http3_validate_qpack_table_cap',
    'prism_webgl2_clamp_uniform_vectors',
    'prism_storage_quantize_quota_mb',
    'prism_webgpu_clamp_workgroup_storage_bytes',
    'prism_ua_clamp_hardware_concurrency',
    'prism_webgpu_clamp_storage_buffer_alignment',
    'prism_fonts_clamp_colr_palette_entries',
    'prism_webgl2_clamp_max_color_attachments',
    'prism_quic_clamp_ack_delay_exponent',
    'prism_webgpu_clamp_max_bind_groups_plus_vertex_buffers',
    'prism_webrtc_coarsen_ice_pair_jitter_ms',
  ];

  late final PrismApiClient _client =
      widget.client ?? widget.store?.apiClient ?? PrismApiClient();

  final TextEditingController _versionCtrl = TextEditingController(text: '144.0.7559.0');
  final TextEditingController _binaryPathCtrl = TextEditingController();

  String _selectedEngine = 'chromium';
  String _ffiSummary =
      'Probing native libprism_engine.so ($_exportedCAbiSymbolCount exported C-ABI symbols · $_engineRelease) via dart:ffi…';
  String _enginesRawJson = 'Loading /api/v1/engines/status…';
  DaemonHealth? _health;
  EnginesStatusSnapshot? _enginesStatus;
  String? _statusError;
  bool _loading = false;
  bool _registering = false;

  @override
  void initState() {
    super.initState();
    _refresh();
  }

  @override
  void dispose() {
    _versionCtrl.dispose();
    _binaryPathCtrl.dispose();
    super.dispose();
  }

  void _showSnack(String message, {bool isError = false}) {
    if (!mounted) return;
    final ColorScheme cs = Theme.of(context).colorScheme;
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(
        content: Text(message),
        backgroundColor: isError ? cs.error : null,
      ),
    );
  }

  Future<void> _refresh() async {
    setState(() {
      _loading = true;
      _statusError = null;
    });

    String ffiMsg;
    try {
      final PrismEngineFfi ffi = PrismEngineFfi.open();
      ffiMsg =
          'LIVE dart:ffi (libprism_engine.so · $_exportedCAbiSymbolCount exported C-ABI symbols) — '
          'v${ffi.version()} · ${ffi.moduleCount()} C++20 modules loaded';
    } catch (e) {
      ffiMsg =
          'dart:ffi standby (${PrismEngineFfi.defaultLibraryName()} · '
          '$_exportedCAbiSymbolCount exported C-ABI symbols · $_engineRelease clean-room native engine '
          'not in library path: $e)';
    }

    DaemonHealth? health;
    EnginesStatusSnapshot? snapshot;
    String rawJson;
    String? apiError;

    try {
      final List<Map<String, dynamic>> results =
          await Future.wait<Map<String, dynamic>>(<Future<Map<String, dynamic>>>[
        _client.getHealth(),
        _client.getEnginesStatus(),
      ]);
      health = DaemonHealth.fromJson(results[0]);
      snapshot = EnginesStatusSnapshot.fromJson(results[1]);
      rawJson = const JsonEncoder.withIndent('  ').convert(results[1]);
    } on PrismApiException catch (e) {
      apiError = 'Control plane error (HTTP ${e.statusCode}): ${e.message}';
      rawJson = apiError;
    } catch (e) {
      apiError = 'Control plane offline (${_client.baseUrl}): $e';
      rawJson = apiError;
    }

    if (!mounted) return;
    setState(() {
      _ffiSummary = ffiMsg;
      _health = health;
      _enginesStatus = snapshot;
      _enginesRawJson = rawJson;
      _statusError = apiError;
      _loading = false;
    });
  }

  Future<void> _registerEngine() async {
    final String version = _versionCtrl.text.trim();
    final String binaryPath = _binaryPathCtrl.text.trim();
    if (version.isEmpty || binaryPath.isEmpty) {
      _showSnack(
        'Both engine version and absolute binary path are required.',
        isError: true,
      );
      return;
    }

    setState(() => _registering = true);
    try {
      final Map<String, dynamic> resp = widget.store != null
          ? await widget.store!.registerEngine(
              engine: _selectedEngine,
              version: version,
              binaryPath: binaryPath,
            )
          : await _client.registerEngine(
              engine: _selectedEngine,
              version: version,
              binaryPath: binaryPath,
            );
      if (!mounted) return;
      final bool valid = resp['integrity_valid'] == true;
      _showSnack(
        'Registered $_selectedEngine $version '
        '(SHA-256 integrity: ${valid ? 'VERIFIED' : 'INVALID'}).',
        isError: !valid,
      );
      _binaryPathCtrl.clear();
      await _refresh();
    } on PrismApiException catch (e) {
      _showSnack(
        'Engine registration failed (HTTP ${e.statusCode}): ${e.message}',
        isError: true,
      );
    } catch (e) {
      _showSnack(
        'Engine registration failed: prismd unreachable ($e)',
        isError: true,
      );
    } finally {
      if (mounted) {
        setState(() => _registering = false);
      }
    }
  }

  Widget _buildIntegrityStatusSection(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final EnginesStatusSnapshot? status = _enginesStatus;

    if (_statusError != null) {
      return Card(
        color: cs.errorContainer,
        child: ListTile(
          leading: Icon(Icons.cloud_off_outlined, color: cs.onErrorContainer),
          title: Text(
            'prismd Control Plane Offline',
            style: TextStyle(color: cs.onErrorContainer, fontWeight: FontWeight.w700),
          ),
          subtitle: Text(
            _statusError!,
            style: TextStyle(color: cs.onErrorContainer),
          ),
          trailing: TextButton.icon(
            onPressed: _loading ? null : _refresh,
            icon: Icon(Icons.refresh, size: 16, color: cs.onErrorContainer),
            label: Text(
              _loading ? 'Retrying…' : 'Retry',
              style: TextStyle(color: cs.onErrorContainer),
            ),
          ),
        ),
      );
    }

    if (status == null) {
      return const Card(
        child: ListTile(
          leading: SizedBox(
            width: 20,
            height: 20,
            child: CircularProgressIndicator(strokeWidth: 2),
          ),
          title: Text('Querying live SHA-256 engine registry…'),
        ),
      );
    }

    final bool hasEngines = status.engines.isNotEmpty;
    final bool allValid =
        hasEngines && status.engines.every((RegisteredEngineInfo e) => e.integrityValid);

    return Column(
      crossAxisAlignment: CrossAxisAlignment.stretch,
      children: <Widget>[
        Card(
          color: allValid
              ? const Color(0xFF16A34A).withOpacity(0.12)
              : cs.secondaryContainer.withOpacity(0.55),
          child: Padding(
            padding: const EdgeInsets.all(14),
            child: Wrap(
              spacing: 16,
              runSpacing: 8,
              crossAxisAlignment: WrapCrossAlignment.center,
              children: <Widget>[
                Icon(
                  allValid ? Icons.verified_outlined : Icons.gpp_maybe_outlined,
                  color: allValid ? const Color(0xFF15803D) : cs.primary,
                ),
                Text(
                  hasEngines
                      ? '${status.installedCount} Registered Engine Binary(s) · '
                          '${allValid ? 'All SHA-256 Digests Verified' : 'Integrity Check Warning'}'
                      : 'No SHA-256 Verified Custom Engine Registered (0 installed)',
                  style: Theme.of(context)
                      .textTheme
                      .titleSmall
                      ?.copyWith(fontWeight: FontWeight.w700),
                ),
                Chip(
                  label: Text(
                    'stock_chrome_faking: ${status.stockChromeFaking}',
                    style: const TextStyle(fontFamily: 'monospace', fontSize: 11.5),
                  ),
                ),
                if (_health != null)
                  Chip(
                    label: Text(
                      '${_health!.daemon} v${_health!.version} · ${_health!.cpp20Modules} C++20 modules',
                      style: const TextStyle(fontSize: 11.5),
                    ),
                  ),
              ],
            ),
          ),
        ),
        const SizedBox(height: 10),
        if (!hasEngines)
          Card(
            child: Padding(
              padding: const EdgeInsets.all(14),
              child: Row(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: <Widget>[
                  Icon(Icons.info_outline, color: cs.primary),
                  const SizedBox(width: 12),
                  const Expanded(
                    child: Text(
                      'Profile launches require a SHA-256 verified custom Prism Chromium or Gecko '
                      'binary. Launching a profile before registering an engine returns an honest '
                      'HTTP 409 EngineNotInstalledError with zero stock-Chrome faking.',
                    ),
                  ),
                ],
              ),
            ),
          )
        else
          ...status.engines.map((RegisteredEngineInfo eng) {
            final bool ok = eng.integrityValid;
            return Card(
              margin: const EdgeInsets.only(bottom: 8),
              child: Padding(
                padding: const EdgeInsets.all(14),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    Row(
                      children: <Widget>[
                        Icon(
                          ok ? Icons.verified_user : Icons.error_outline,
                          color: ok ? const Color(0xFF16A34A) : cs.error,
                          size: 20,
                        ),
                        const SizedBox(width: 8),
                        Expanded(
                          child: Text(
                            '${eng.engine.toUpperCase()}  v${eng.version}',
                            style: Theme.of(context)
                                .textTheme
                                .titleSmall
                                ?.copyWith(fontWeight: FontWeight.w700),
                          ),
                        ),
                        Container(
                          padding: const EdgeInsets.symmetric(horizontal: 10, vertical: 4),
                          decoration: BoxDecoration(
                            color: ok
                                ? const Color(0xFF16A34A).withOpacity(0.14)
                                : cs.errorContainer,
                            borderRadius: BorderRadius.circular(999),
                          ),
                          child: Text(
                            ok ? 'SHA-256 VERIFIED' : 'INTEGRITY MISMATCH',
                            style: TextStyle(
                              fontSize: 11,
                              fontWeight: FontWeight.w700,
                              color: ok ? const Color(0xFF15803D) : cs.onErrorContainer,
                            ),
                          ),
                        ),
                        const SizedBox(width: 8),
                        Text(
                          '${eng.cppModules} C++ modules',
                          style: Theme.of(context).textTheme.bodySmall,
                        ),
                      ],
                    ),
                    const SizedBox(height: 8),
                    SelectableText(
                      'SHA-256: ${eng.sha256}',
                      style: const TextStyle(fontFamily: 'monospace', fontSize: 12),
                    ),
                  ],
                ),
              ),
            );
          }),
      ],
    );
  }

  Widget _buildRegisterEngineCard(BuildContext context) {
    return Card(
      child: Padding(
        padding: const EdgeInsets.all(16),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: <Widget>[
            Text(
              'Register Custom Prism Engine Binary',
              style: Theme.of(context)
                  .textTheme
                  .titleMedium
                  ?.copyWith(fontWeight: FontWeight.w700),
            ),
            const SizedBox(height: 4),
            Text(
              'POST /api/v1/engines/register — prismd hashes the binary with OpenSSL SHA-256 '
              'and verifies integrity before permitting profile launches.',
              style: Theme.of(context).textTheme.bodySmall,
            ),
            const SizedBox(height: 12),
            LayoutBuilder(
              builder: (BuildContext ctx, BoxConstraints constraints) {
                final bool wide = constraints.maxWidth >= 720;
                final Widget engineDropdown = DropdownButtonFormField<String>(
                  value: _selectedEngine,
                  isExpanded: true,
                  decoration: const InputDecoration(
                    labelText: 'Engine Flavor',
                    border: OutlineInputBorder(),
                    isDense: true,
                  ),
                  items: const <DropdownMenuItem<String>>[
                    DropdownMenuItem<String>(
                      value: 'chromium',
                      child: Text('chromium (Patched Chromium C++)'),
                    ),
                    DropdownMenuItem<String>(
                      value: 'gecko',
                      child: Text('gecko (Patched Gecko/Firefox C++)'),
                    ),
                  ],
                  onChanged: _registering
                      ? null
                      : (String? v) {
                          if (v != null) {
                            setState(() => _selectedEngine = v);
                          }
                        },
                );
                final Widget versionField = TextField(
                  controller: _versionCtrl,
                  enabled: !_registering,
                  decoration: const InputDecoration(
                    labelText: 'Engine Version',
                    hintText: '144.0.7559.0',
                    border: OutlineInputBorder(),
                    isDense: true,
                  ),
                );
                final Widget pathField = TextField(
                  controller: _binaryPathCtrl,
                  enabled: !_registering,
                  decoration: const InputDecoration(
                    labelText: 'Custom Binary Path (Absolute)',
                    hintText: '/opt/prism/engines/prism-chromium-144/chrome',
                    border: OutlineInputBorder(),
                    isDense: true,
                  ),
                );
                final Widget submitBtn = FilledButton.icon(
                  onPressed: _registering ? null : _registerEngine,
                  icon: _registering
                      ? const SizedBox(
                          width: 16,
                          height: 16,
                          child: CircularProgressIndicator(strokeWidth: 2),
                        )
                      : const Icon(Icons.fingerprint, size: 18),
                  label: Text(_registering ? 'Hashing…' : 'Register Engine'),
                );

                if (wide) {
                  return Column(
                    crossAxisAlignment: CrossAxisAlignment.stretch,
                    children: <Widget>[
                      Row(
                        children: <Widget>[
                          Expanded(flex: 2, child: engineDropdown),
                          const SizedBox(width: 12),
                          Expanded(flex: 2, child: versionField),
                        ],
                      ),
                      const SizedBox(height: 12),
                      Row(
                        children: <Widget>[
                          Expanded(child: pathField),
                          const SizedBox(width: 12),
                          submitBtn,
                        ],
                      ),
                    ],
                  );
                }

                return Column(
                  crossAxisAlignment: CrossAxisAlignment.stretch,
                  children: <Widget>[
                    engineDropdown,
                    const SizedBox(height: 10),
                    versionField,
                    const SizedBox(height: 10),
                    pathField,
                    const SizedBox(height: 10),
                    Align(alignment: Alignment.centerRight, child: submitBtn),
                  ],
                );
              },
            ),
          ],
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    return Scaffold(
      body: SingleChildScrollView(
        padding: const EdgeInsets.all(20),
        child: Column(
          crossAxisAlignment: CrossAxisAlignment.start,
          children: <Widget>[
            Row(
              children: <Widget>[
                Expanded(
                  child: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: <Widget>[
                      Text(
                        'Native C++20 Engine & SHA-256 Registry',
                        style: Theme.of(context)
                            .textTheme
                            .headlineSmall
                            ?.copyWith(fontWeight: FontWeight.w700),
                      ),
                      const SizedBox(height: 4),
                      Text(
                        '$_engineRelease Clean-Room Native C++20 Engine · '
                        '$_exportedCAbiSymbolCount Exported C-ABI Symbols (libprism_engine.so) · '
                        '$_dualEnginePatchSummary · '
                        'Zero JavaScript Injection',
                        style: Theme.of(context)
                            .textTheme
                            .bodySmall
                            ?.copyWith(color: cs.onSurfaceVariant),
                      ),
                    ],
                  ),
                ),
                FilledButton.icon(
                  onPressed: _loading ? null : _refresh,
                  icon: const Icon(Icons.refresh, size: 18),
                  label: const Text('Refresh'),
                ),
              ],
            ),
            const SizedBox(height: 16),
            Card(
              child: ExpansionTile(
                leading: Icon(Icons.memory_rounded, color: cs.primary),
                title: const Text(
                  'Direct Flutter dart:ffi Bridge (libprism_engine.so · $_exportedCAbiSymbolCount Exported C-ABI Symbols)',
                ),
                subtitle: Text(_ffiSummary),
                children: <Widget>[
                  Padding(
                    padding: const EdgeInsets.fromLTRB(16, 0, 16, 14),
                    child: Align(
                      alignment: Alignment.centerLeft,
                      child: Wrap(
                        spacing: 6,
                        runSpacing: 6,
                        children: _exportedCAbiSymbols
                            .map(
                              (String sym) => Chip(
                                visualDensity: VisualDensity.compact,
                                label: Text(
                                  sym,
                                  style: const TextStyle(
                                    fontFamily: 'monospace',
                                    fontSize: 11,
                                  ),
                                ),
                              ),
                            )
                            .toList(growable: false),
                      ),
                    ),
                  ),
                ],
              ),
            ),
            const SizedBox(height: 12),
            _buildIntegrityStatusSection(context),
            const SizedBox(height: 12),
            _buildRegisterEngineCard(context),
            const SizedBox(height: 12),
            Card(
              child: ExpansionTile(
                title: const Text('Raw /api/v1/engines/status JSON'),
                subtitle: Text(_client.baseUrl),
                children: <Widget>[
                  Container(
                    width: double.infinity,
                    padding: const EdgeInsets.all(14),
                    child: SelectableText(
                      _enginesRawJson,
                      style: const TextStyle(fontFamily: 'monospace', fontSize: 12),
                    ),
                  ),
                ],
              ),
            ),
          ],
        ),
      ),
    );
  }
}
