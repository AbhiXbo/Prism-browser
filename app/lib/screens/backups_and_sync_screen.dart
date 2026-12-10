// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser — Encrypted Profile Backups & Zero-Knowledge Sync Screen
// Wired to live C++20 `prismd` via PrismApiClient (exportEncryptedProfiles, importEncryptedProfiles).
// Zero third-party Dart dependencies (Flutter SDK & Dart core only).

import 'dart:async';
import 'dart:convert';

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../core/api/prism_api_client.dart';

enum _SyncConnectionStatus { connecting, connected, offline }

class _LiveProfileSummary {
  const _LiveProfileSummary({
    required this.id,
    required this.name,
    required this.engineFlavor,
    required this.anchorId,
    required this.createdAt,
  });

  final String id;
  final String name;
  final String engineFlavor;
  final String anchorId;
  final String createdAt;

  factory _LiveProfileSummary.fromJson(Map<String, dynamic> json) {
    return _LiveProfileSummary(
      id: (json['id'] ?? '').toString(),
      name: (json['name'] ?? 'Unnamed Profile').toString(),
      engineFlavor:
          (json['engine_flavor'] ?? json['engine'] ?? 'chromium').toString(),
      anchorId: (json['anchor_id'] ?? '').toString(),
      createdAt: (json['created_at'] ?? '').toString(),
    );
  }
}

class _ExportedBundleRecord {
  const _ExportedBundleRecord({
    required this.id,
    required this.createdAtUtc,
    required this.alg,
    required this.kdf,
    required this.iterations,
    required this.profileCount,
    required this.saltHex,
    required this.ivHex,
    required this.tagHex,
    required this.ciphertextHex,
    required this.envelopeBytes,
    required this.envelopeJson,
  });

  final String id;
  final String createdAtUtc;
  final String alg;
  final String kdf;
  final int iterations;
  final int profileCount;
  final String saltHex;
  final String ivHex;
  final String tagHex;
  final String ciphertextHex;
  final int envelopeBytes;
  final String envelopeJson;

  String get tagPreview =>
      tagHex.length > 16 ? '${tagHex.substring(0, 16)}…' : tagHex;
}

class _ImportOutcome {
  const _ImportOutcome({
    required this.importedAtUtc,
    required this.importedCount,
  });

  final String importedAtUtc;
  final int importedCount;
}

/// Live Zero-Knowledge Encrypted Backup & Sync Screen backed by C++20 `prismd`
/// (`exportEncryptedProfiles` and `importEncryptedProfiles` over OpenSSL AES-256-GCM).
class BackupsAndSyncScreen extends StatefulWidget {
  const BackupsAndSyncScreen({super.key, this.apiClient});

  final PrismApiClient? apiClient;

  @override
  State<BackupsAndSyncScreen> createState() => _BackupsAndSyncScreenState();
}

class _BackupsAndSyncScreenState extends State<BackupsAndSyncScreen>
    with SingleTickerProviderStateMixin {
  static const JsonEncoder _prettyJson = JsonEncoder.withIndent('  ');

  late final PrismApiClient _apiClient = widget.apiClient ?? PrismApiClient();
  late final TabController _tabs;

  _SyncConnectionStatus _connectionStatus = _SyncConnectionStatus.connecting;
  bool _isRefreshing = false;
  String? _daemonName;
  String? _serverVersion;
  String? _connectionError;

  List<_LiveProfileSummary> _profiles = <_LiveProfileSummary>[];

  // Export state
  final TextEditingController _exportPassphraseController =
      TextEditingController();
  bool _obscureExportPassphrase = true;
  bool _isExporting = false;
  String? _exportError;
  final List<_ExportedBundleRecord> _sessionExports = <_ExportedBundleRecord>[];

  // Import state
  final TextEditingController _importEnvelopeController =
      TextEditingController();
  final TextEditingController _saltHexController = TextEditingController();
  final TextEditingController _ivHexController = TextEditingController();
  final TextEditingController _tagHexController = TextEditingController();
  final TextEditingController _ciphertextHexController = TextEditingController();
  final TextEditingController _importPassphraseController =
      TextEditingController();
  bool _obscureImportPassphrase = true;
  bool _isImporting = false;
  String? _importError;
  bool _importErrorIsGcmAuth = false;
  _ImportOutcome? _importOutcome;

  @override
  void initState() {
    super.initState();
    _tabs = TabController(length: 2, vsync: this);
    unawaited(_syncFromDaemon());
  }

  @override
  void dispose() {
    _tabs.dispose();
    _exportPassphraseController.dispose();
    _importEnvelopeController.dispose();
    _saltHexController.dispose();
    _ivHexController.dispose();
    _tagHexController.dispose();
    _ciphertextHexController.dispose();
    _importPassphraseController.dispose();
    super.dispose();
  }

  int _asInt(dynamic value, {int fallback = 0}) {
    if (value is int) return value;
    if (value is num) return value.toInt();
    return int.tryParse(value?.toString() ?? '') ?? fallback;
  }

  Future<void> _syncFromDaemon({bool showLoading = false}) async {
    if (_isRefreshing) return;
    setState(() {
      _isRefreshing = true;
      if (showLoading || _connectionStatus != _SyncConnectionStatus.connected) {
        _connectionStatus = _SyncConnectionStatus.connecting;
      }
    });

    try {
      final List<Map<String, dynamic>> responses =
          await Future.wait<Map<String, dynamic>>(
        <Future<Map<String, dynamic>>>[
          _apiClient.getHealth(),
          _apiClient.listProfiles(),
        ],
      );

      final Map<String, dynamic> health = responses[0];
      final Map<String, dynamic> profilesResp = responses[1];
      final List<dynamic> rawProfiles = profilesResp['profiles'] is List
          ? profilesResp['profiles'] as List<dynamic>
          : <dynamic>[];
      final List<_LiveProfileSummary> fetchedProfiles = rawProfiles
          .whereType<Map<String, dynamic>>()
          .map(_LiveProfileSummary.fromJson)
          .where((_LiveProfileSummary p) => p.id.isNotEmpty)
          .toList();

      if (!mounted) return;
      setState(() {
        _daemonName = health['daemon']?.toString();
        _serverVersion = health['version']?.toString();
        _profiles = fetchedProfiles;
        _connectionError = null;
        _connectionStatus = _SyncConnectionStatus.connected;
        _isRefreshing = false;
      });
    } catch (err) {
      if (!mounted) return;
      setState(() {
        _connectionStatus = _SyncConnectionStatus.offline;
        _connectionError = err.toString();
        _isRefreshing = false;
      });
    }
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

  Future<void> _exportEncryptedProfiles() async {
    if (_connectionStatus != _SyncConnectionStatus.connected) {
      _showSnack(
        'prismd is offline — start the C++20 daemon on ${_apiClient.baseUrl} before exporting.',
        isError: true,
      );
      return;
    }

    final String passphrase = _exportPassphraseController.text;
    if (passphrase.isEmpty) {
      setState(() {
        _exportError =
            'Enter a passphrase to derive the OpenSSL AES-256-GCM key (PBKDF2-HMAC-SHA256).';
      });
      return;
    }

    setState(() {
      _isExporting = true;
      _exportError = null;
    });

    try {
      final Map<String, dynamic> resp =
          await _apiClient.exportEncryptedProfiles(passphrase);

      final String alg = (resp['alg'] ?? 'AES-256-GCM').toString();
      final String kdf = (resp['kdf'] ?? 'PBKDF2-HMAC-SHA256').toString();
      final int iterations = _asInt(resp['iterations'], fallback: 200000);
      final int profileCount =
          _asInt(resp['profile_count'], fallback: _profiles.length);
      final String saltHex = (resp['salt_hex'] ?? '').toString();
      final String ivHex = (resp['iv_hex'] ?? '').toString();
      final String tagHex = (resp['tag_hex'] ?? '').toString();
      final String ciphertextHex = (resp['ciphertext_hex'] ?? '').toString();
      final String prettyEnvelope = _prettyJson.convert(resp);

      final _ExportedBundleRecord record = _ExportedBundleRecord(
        id: 'gcm-${DateTime.now().millisecondsSinceEpoch}',
        createdAtUtc: DateTime.now().toUtc().toIso8601String(),
        alg: alg,
        kdf: kdf,
        iterations: iterations,
        profileCount: profileCount,
        saltHex: saltHex,
        ivHex: ivHex,
        tagHex: tagHex,
        ciphertextHex: ciphertextHex,
        envelopeBytes: utf8.encode(prettyEnvelope).length,
        envelopeJson: prettyEnvelope,
      );

      if (!mounted) return;
      setState(() {
        _sessionExports.insert(0, record);
        _isExporting = false;
      });
      _showSnack(
        'Exported $profileCount profile${profileCount == 1 ? '' : 's'} with OpenSSL $alg.',
      );
    } on PrismApiException catch (err) {
      if (!mounted) return;
      setState(() {
        _exportError = 'HTTP ${err.statusCode}: ${err.message}';
        _isExporting = false;
      });
    } catch (err) {
      if (!mounted) return;
      setState(() {
        _exportError = err.toString();
        _connectionStatus = _SyncConnectionStatus.offline;
        _connectionError = err.toString();
        _isExporting = false;
      });
    }
  }

  void _populateImportFieldsFromJson() {
    final String raw = _importEnvelopeController.text.trim();
    if (raw.isEmpty) {
      setState(() {
        _importError = 'Paste an exported AES-256-GCM bundle JSON first.';
        _importErrorIsGcmAuth = false;
      });
      return;
    }
    try {
      final dynamic decoded = jsonDecode(raw);
      if (decoded is! Map<String, dynamic>) {
        setState(() {
          _importError =
              'Expected a JSON object with salt_hex, iv_hex, tag_hex, and ciphertext_hex.';
          _importErrorIsGcmAuth = false;
        });
        return;
      }
      _saltHexController.text = (decoded['salt_hex'] ?? '').toString();
      _ivHexController.text = (decoded['iv_hex'] ?? '').toString();
      _tagHexController.text = (decoded['tag_hex'] ?? '').toString();
      _ciphertextHexController.text =
          (decoded['ciphertext_hex'] ?? '').toString();
      setState(() {
        _importError = null;
        _importErrorIsGcmAuth = false;
      });
      _showSnack('Loaded salt_hex, iv_hex, tag_hex, and ciphertext_hex.');
    } on FormatException catch (err) {
      setState(() {
        _importError = 'Invalid JSON syntax: ${err.message}';
        _importErrorIsGcmAuth = false;
      });
    }
  }

  Future<void> _importEncryptedProfiles() async {
    if (_connectionStatus != _SyncConnectionStatus.connected) {
      _showSnack(
        'prismd is offline — start the C++20 daemon on ${_apiClient.baseUrl} before importing.',
        isError: true,
      );
      return;
    }

    String saltHex = _saltHexController.text.trim();
    String ivHex = _ivHexController.text.trim();
    String tagHex = _tagHexController.text.trim();
    String ciphertextHex = _ciphertextHexController.text.trim();
    final String passphrase = _importPassphraseController.text;

    if ((saltHex.isEmpty ||
            ivHex.isEmpty ||
            tagHex.isEmpty ||
            ciphertextHex.isEmpty) &&
        _importEnvelopeController.text.trim().isNotEmpty) {
      try {
        final dynamic decoded =
            jsonDecode(_importEnvelopeController.text.trim());
        if (decoded is! Map<String, dynamic>) {
          setState(() {
            _importError =
                'Envelope must be a JSON object with salt_hex, iv_hex, tag_hex, and ciphertext_hex.';
            _importErrorIsGcmAuth = false;
            _importOutcome = null;
          });
          return;
        }
        saltHex = (decoded['salt_hex'] ?? saltHex).toString().trim();
        ivHex = (decoded['iv_hex'] ?? ivHex).toString().trim();
        tagHex = (decoded['tag_hex'] ?? tagHex).toString().trim();
        ciphertextHex =
            (decoded['ciphertext_hex'] ?? ciphertextHex).toString().trim();
        _saltHexController.text = saltHex;
        _ivHexController.text = ivHex;
        _tagHexController.text = tagHex;
        _ciphertextHexController.text = ciphertextHex;
      } on FormatException catch (err) {
        setState(() {
          _importError = 'Invalid JSON syntax: ${err.message}';
          _importErrorIsGcmAuth = false;
          _importOutcome = null;
        });
        return;
      }
    }

    if (saltHex.isEmpty ||
        ivHex.isEmpty ||
        tagHex.isEmpty ||
        ciphertextHex.isEmpty) {
      setState(() {
        _importError =
            'Provide salt_hex, iv_hex, tag_hex, and ciphertext_hex (or paste the exported JSON bundle).';
        _importErrorIsGcmAuth = false;
        _importOutcome = null;
      });
      return;
    }
    if (passphrase.isEmpty) {
      setState(() {
        _importError = 'Enter the passphrase used to encrypt this backup.';
        _importErrorIsGcmAuth = false;
        _importOutcome = null;
      });
      return;
    }

    setState(() {
      _isImporting = true;
      _importError = null;
      _importErrorIsGcmAuth = false;
      _importOutcome = null;
    });

    try {
      final Map<String, dynamic> resp =
          await _apiClient.importEncryptedProfiles(
        saltHex: saltHex,
        ivHex: ivHex,
        tagHex: tagHex,
        ciphertextHex: ciphertextHex,
        passphrase: passphrase,
      );

      final int importedCount = _asInt(resp['imported_count']);
      if (!mounted) return;
      setState(() {
        _importOutcome = _ImportOutcome(
          importedAtUtc: DateTime.now().toUtc().toIso8601String(),
          importedCount: importedCount,
        );
        _isImporting = false;
      });
      _showSnack(
        'GCM authentication succeeded — imported $importedCount profile${importedCount == 1 ? '' : 's'}.',
      );
      await _syncFromDaemon();
    } on PrismApiException catch (err) {
      if (!mounted) return;
      final bool isGcmAuthFailure = err.statusCode == 401 ||
          err.message.toLowerCase().contains('gcm') ||
          err.message.toLowerCase().contains('auth') ||
          err.message.toLowerCase().contains('decrypt');
      setState(() {
        _importErrorIsGcmAuth = isGcmAuthFailure;
        _importError = isGcmAuthFailure
            ? 'AES-256-GCM authentication failed (HTTP ${err.statusCode}): wrong passphrase or tampered salt_hex/iv_hex/tag_hex/ciphertext_hex. No profiles were modified. (${err.message})'
            : 'HTTP ${err.statusCode}: ${err.message}';
        _importOutcome = null;
        _isImporting = false;
      });
    } catch (err) {
      if (!mounted) return;
      setState(() {
        _importError = err.toString();
        _importErrorIsGcmAuth = false;
        _importOutcome = null;
        _connectionStatus = _SyncConnectionStatus.offline;
        _connectionError = err.toString();
        _isImporting = false;
      });
    }
  }

  void _loadExportIntoImportTab(_ExportedBundleRecord record) {
    _importEnvelopeController.text = record.envelopeJson;
    _saltHexController.text = record.saltHex;
    _ivHexController.text = record.ivHex;
    _tagHexController.text = record.tagHex;
    _ciphertextHexController.text = record.ciphertextHex;
    if (_importPassphraseController.text.isEmpty &&
        _exportPassphraseController.text.isNotEmpty) {
      _importPassphraseController.text = _exportPassphraseController.text;
    }
    setState(() {
      _importError = null;
      _importErrorIsGcmAuth = false;
      _importOutcome = null;
    });
    _tabs.animateTo(1);
  }

  Future<void> _copyToClipboard(String text, String label) async {
    await Clipboard.setData(ClipboardData(text: text));
    _showSnack('$label copied to clipboard.');
  }

  Widget _buildConnectionBanner(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final bool isConnected =
        _connectionStatus == _SyncConnectionStatus.connected;
    final bool isConnecting =
        _connectionStatus == _SyncConnectionStatus.connecting;

    final Color containerColor = isConnected
        ? const Color(0x1A16A34A)
        : isConnecting
            ? cs.surfaceContainerHighest
            : cs.errorContainer;
    final Color borderColor = isConnected
        ? const Color(0x6616A34A)
        : isConnecting
            ? cs.outlineVariant
            : cs.error;
    final Color iconColor = isConnected
        ? const Color(0xFF16A34A)
        : isConnecting
            ? cs.primary
            : cs.error;

    final String title;
    final String subtitle;
    if (isConnected) {
      final String versionTag =
          _serverVersion != null && _serverVersion!.isNotEmpty
              ? ' v$_serverVersion'
              : '';
      title =
          'C++20 prismd Online${_daemonName != null ? ' ($_daemonName)' : ''}$versionTag';
      subtitle =
          '${_apiClient.baseUrl} • ${_profiles.length} live profile${_profiles.length == 1 ? '' : 's'} ready for OpenSSL AES-256-GCM export/import';
    } else if (isConnecting) {
      title = 'Connecting to C++20 prismd…';
      subtitle =
          'Probing ${_apiClient.baseUrl}/api/v1/health and /api/v1/profiles';
    } else {
      title = 'C++20 prismd Offline (${_apiClient.baseUrl})';
      subtitle = _connectionError != null && _connectionError!.isNotEmpty
          ? 'Start the native C++20 prismd daemon to enable encrypted profile export/import. Last error: $_connectionError'
          : 'Start the native C++20 prismd daemon to enable encrypted profile export/import.';
    }

    return Padding(
      padding: const EdgeInsets.fromLTRB(20, 12, 20, 8),
      child: Container(
        padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 12),
        decoration: BoxDecoration(
          color: containerColor,
          borderRadius: BorderRadius.circular(12),
          border: Border.all(color: borderColor),
        ),
        child: Row(
          children: <Widget>[
            Icon(
              isConnected
                  ? Icons.cloud_done_outlined
                  : isConnecting
                      ? Icons.sync
                      : Icons.cloud_off_outlined,
              color: iconColor,
            ),
            const SizedBox(width: 12),
            Expanded(
              child: Column(
                crossAxisAlignment: CrossAxisAlignment.start,
                children: <Widget>[
                  Text(
                    title,
                    style: Theme.of(context)
                        .textTheme
                        .titleSmall
                        ?.copyWith(fontWeight: FontWeight.w700),
                  ),
                  const SizedBox(height: 2),
                  Text(
                    subtitle,
                    maxLines: 3,
                    overflow: TextOverflow.ellipsis,
                    style: Theme.of(context).textTheme.bodySmall,
                  ),
                ],
              ),
            ),
            const SizedBox(width: 12),
            FilledButton.tonalIcon(
              onPressed: _isRefreshing
                  ? null
                  : () => _syncFromDaemon(showLoading: !isConnected),
              icon: _isRefreshing
                  ? const SizedBox(
                      width: 16,
                      height: 16,
                      child: CircularProgressIndicator(strokeWidth: 2),
                    )
                  : const Icon(Icons.refresh, size: 18),
              label: Text(isConnected ? 'Refresh' : 'Retry'),
            ),
          ],
        ),
      ),
    );
  }

  Widget _buildExportTab(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final bool isConnected =
        _connectionStatus == _SyncConnectionStatus.connected;

    return ListView(
      padding: const EdgeInsets.all(20),
      children: <Widget>[
        Card(
          child: Padding(
            padding: const EdgeInsets.all(16),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: <Widget>[
                Text(
                  'Export Encrypted Profiles (OpenSSL AES-256-GCM)',
                  style: Theme.of(context)
                      .textTheme
                      .titleMedium
                      ?.copyWith(fontWeight: FontWeight.w700),
                ),
                const SizedBox(height: 4),
                Text(
                  'Calls POST /api/v1/profiles/export-encrypted on C++20 prismd using PBKDF2-HMAC-SHA256 (200,000 iterations) and AES-256-GCM.',
                  style: Theme.of(context)
                      .textTheme
                      .bodySmall
                      ?.copyWith(color: cs.onSurfaceVariant),
                ),
                const SizedBox(height: 14),
                TextField(
                  controller: _exportPassphraseController,
                  enabled: isConnected && !_isExporting,
                  obscureText: _obscureExportPassphrase,
                  decoration: InputDecoration(
                    labelText: 'Backup Encryption Passphrase',
                    border: const OutlineInputBorder(),
                    suffixIcon: IconButton(
                      tooltip: _obscureExportPassphrase
                          ? 'Show passphrase'
                          : 'Hide passphrase',
                      onPressed: () => setState(
                        () => _obscureExportPassphrase =
                            !_obscureExportPassphrase,
                      ),
                      icon: Icon(
                        _obscureExportPassphrase
                            ? Icons.visibility_outlined
                            : Icons.visibility_off_outlined,
                      ),
                    ),
                  ),
                ),
                if (_exportError != null) ...<Widget>[
                  const SizedBox(height: 12),
                  Text(
                    _exportError!,
                    style: TextStyle(
                      color: cs.error,
                      fontWeight: FontWeight.w600,
                    ),
                  ),
                ],
                const SizedBox(height: 14),
                Wrap(
                  spacing: 10,
                  runSpacing: 8,
                  crossAxisAlignment: WrapCrossAlignment.center,
                  children: <Widget>[
                    FilledButton.icon(
                      onPressed: isConnected && !_isExporting
                          ? _exportEncryptedProfiles
                          : null,
                      icon: _isExporting
                          ? const SizedBox(
                              width: 16,
                              height: 16,
                              child: CircularProgressIndicator(strokeWidth: 2),
                            )
                          : const Icon(Icons.enhanced_encryption_outlined),
                      label: Text(
                        'Export ${_profiles.length} Profile${_profiles.length == 1 ? '' : 's'}',
                      ),
                    ),
                    if (isConnected && _profiles.isEmpty)
                      Text(
                        'Store currently has 0 profiles; export will produce an encrypted empty bundle.',
                        style: Theme.of(context)
                            .textTheme
                            .bodySmall
                            ?.copyWith(color: cs.onSurfaceVariant),
                      ),
                  ],
                ),
              ],
            ),
          ),
        ),
        const SizedBox(height: 16),
        Text(
          'Session Encrypted Exports (${_sessionExports.length})',
          style: Theme.of(context)
              .textTheme
              .titleMedium
              ?.copyWith(fontWeight: FontWeight.w700),
        ),
        const SizedBox(height: 8),
        if (_sessionExports.isEmpty)
          Card(
            child: Padding(
              padding: const EdgeInsets.all(16),
              child: Text(
                'No encrypted exports generated in this session yet. Enter a passphrase above and click Export.',
                style: Theme.of(context)
                    .textTheme
                    .bodyMedium
                    ?.copyWith(color: cs.onSurfaceVariant),
              ),
            ),
          )
        else
          for (final _ExportedBundleRecord rec in _sessionExports)
            Card(
              margin: const EdgeInsets.only(bottom: 10),
              child: Padding(
                padding: const EdgeInsets.all(14),
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    Row(
                      children: <Widget>[
                        const Icon(
                          Icons.verified_user_outlined,
                          color: Color(0xFF16A34A),
                        ),
                        const SizedBox(width: 10),
                        Expanded(
                          child: Column(
                            crossAxisAlignment: CrossAxisAlignment.start,
                            children: <Widget>[
                              Text(
                                'Encrypted Profile Bundle (${rec.id})',
                                style: const TextStyle(
                                  fontWeight: FontWeight.w700,
                                ),
                              ),
                              const SizedBox(height: 2),
                              Text(
                                '${rec.createdAtUtc} • ${rec.profileCount} profile${rec.profileCount == 1 ? '' : 's'} • ${rec.envelopeBytes} bytes',
                                style: Theme.of(context)
                                    .textTheme
                                    .bodySmall
                                    ?.copyWith(color: cs.onSurfaceVariant),
                              ),
                              Text(
                                '${rec.alg} • ${rec.kdf} (${rec.iterations} iter) • GCM Tag ${rec.tagPreview}',
                                style: Theme.of(context)
                                    .textTheme
                                    .bodySmall
                                    ?.copyWith(color: cs.onSurfaceVariant),
                              ),
                            ],
                          ),
                        ),
                      ],
                    ),
                    const SizedBox(height: 10),
                    Wrap(
                      spacing: 8,
                      runSpacing: 8,
                      children: <Widget>[
                        OutlinedButton.icon(
                          onPressed: () => _copyToClipboard(
                            rec.envelopeJson,
                            'Encrypted bundle JSON',
                          ),
                          icon: const Icon(Icons.copy, size: 16),
                          label: const Text('Copy JSON'),
                        ),
                        FilledButton.tonalIcon(
                          onPressed: () => _loadExportIntoImportTab(rec),
                          icon: const Icon(Icons.file_download_outlined, size: 16),
                          label: const Text('Load into Import'),
                        ),
                      ],
                    ),
                  ],
                ),
              ),
            ),
      ],
    );
  }

  Widget _buildImportTab(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final bool isConnected =
        _connectionStatus == _SyncConnectionStatus.connected;

    return ListView(
      padding: const EdgeInsets.all(20),
      children: <Widget>[
        Card(
          child: Padding(
            padding: const EdgeInsets.all(16),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: <Widget>[
                Text(
                  'Verify AES-256-GCM & Import Profiles',
                  style: Theme.of(context)
                      .textTheme
                      .titleMedium
                      ?.copyWith(fontWeight: FontWeight.w700),
                ),
                const SizedBox(height: 4),
                Text(
                  'Calls POST /api/v1/profiles/import-encrypted on C++20 prismd. OpenSSL validates the 128-bit GCM tag before importing; wrong passphrases or tampered bytes return HTTP 401 without modifying stored profiles.',
                  style: Theme.of(context)
                      .textTheme
                      .bodySmall
                      ?.copyWith(color: cs.onSurfaceVariant),
                ),
                const SizedBox(height: 14),
                TextField(
                  controller: _importEnvelopeController,
                  enabled: isConnected && !_isImporting,
                  minLines: 4,
                  maxLines: 8,
                  style: const TextStyle(fontFamily: 'monospace', fontSize: 12),
                  decoration: const InputDecoration(
                    labelText: 'Exported AES-256-GCM Bundle JSON (Optional Quick Fill)',
                    hintText:
                        '{"salt_hex": "...", "iv_hex": "...", "tag_hex": "...", "ciphertext_hex": "..."}',
                    border: OutlineInputBorder(),
                    alignLabelWithHint: true,
                  ),
                ),
                const SizedBox(height: 8),
                Align(
                  alignment: Alignment.centerLeft,
                  child: OutlinedButton.icon(
                    onPressed: isConnected && !_isImporting
                        ? _populateImportFieldsFromJson
                        : null,
                    icon: const Icon(Icons.auto_fix_high_outlined, size: 16),
                    label: const Text('Populate Hex Fields from JSON'),
                  ),
                ),
                const SizedBox(height: 10),
                Row(
                  children: <Widget>[
                    Expanded(
                      child: TextField(
                        controller: _saltHexController,
                        enabled: isConnected && !_isImporting,
                        style: const TextStyle(
                          fontFamily: 'monospace',
                          fontSize: 12,
                        ),
                        decoration: const InputDecoration(
                          labelText: 'salt_hex',
                          border: OutlineInputBorder(),
                        ),
                      ),
                    ),
                    const SizedBox(width: 10),
                    Expanded(
                      child: TextField(
                        controller: _ivHexController,
                        enabled: isConnected && !_isImporting,
                        style: const TextStyle(
                          fontFamily: 'monospace',
                          fontSize: 12,
                        ),
                        decoration: const InputDecoration(
                          labelText: 'iv_hex',
                          border: OutlineInputBorder(),
                        ),
                      ),
                    ),
                  ],
                ),
                const SizedBox(height: 10),
                Row(
                  children: <Widget>[
                    Expanded(
                      child: TextField(
                        controller: _tagHexController,
                        enabled: isConnected && !_isImporting,
                        style: const TextStyle(
                          fontFamily: 'monospace',
                          fontSize: 12,
                        ),
                        decoration: const InputDecoration(
                          labelText: 'tag_hex',
                          border: OutlineInputBorder(),
                        ),
                      ),
                    ),
                    const SizedBox(width: 10),
                    Expanded(
                      child: TextField(
                        controller: _ciphertextHexController,
                        enabled: isConnected && !_isImporting,
                        style: const TextStyle(
                          fontFamily: 'monospace',
                          fontSize: 12,
                        ),
                        decoration: const InputDecoration(
                          labelText: 'ciphertext_hex',
                          border: OutlineInputBorder(),
                        ),
                      ),
                    ),
                  ],
                ),
                const SizedBox(height: 12),
                TextField(
                  controller: _importPassphraseController,
                  enabled: isConnected && !_isImporting,
                  obscureText: _obscureImportPassphrase,
                  decoration: InputDecoration(
                    labelText: 'Decryption Passphrase',
                    border: const OutlineInputBorder(),
                    suffixIcon: IconButton(
                      tooltip: _obscureImportPassphrase
                          ? 'Show passphrase'
                          : 'Hide passphrase',
                      onPressed: () => setState(
                        () => _obscureImportPassphrase =
                            !_obscureImportPassphrase,
                      ),
                      icon: Icon(
                        _obscureImportPassphrase
                            ? Icons.visibility_outlined
                            : Icons.visibility_off_outlined,
                      ),
                    ),
                  ),
                ),
                if (_importError != null) ...<Widget>[
                  const SizedBox(height: 12),
                  Container(
                    width: double.infinity,
                    padding: const EdgeInsets.all(12),
                    decoration: BoxDecoration(
                      color: cs.errorContainer,
                      borderRadius: BorderRadius.circular(8),
                    ),
                    child: Row(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: <Widget>[
                        Icon(
                          _importErrorIsGcmAuth
                              ? Icons.gpp_bad_outlined
                              : Icons.error_outline,
                          color: cs.onErrorContainer,
                          size: 20,
                        ),
                        const SizedBox(width: 10),
                        Expanded(
                          child: Text(
                            _importError!,
                            style: TextStyle(
                              color: cs.onErrorContainer,
                              fontWeight: FontWeight.w600,
                            ),
                          ),
                        ),
                      ],
                    ),
                  ),
                ],
                const SizedBox(height: 14),
                FilledButton.icon(
                  onPressed: isConnected && !_isImporting
                      ? _importEncryptedProfiles
                      : null,
                  icon: _isImporting
                      ? const SizedBox(
                          width: 16,
                          height: 16,
                          child: CircularProgressIndicator(strokeWidth: 2),
                        )
                      : const Icon(Icons.verified_outlined),
                  label: const Text('Verify GCM Tag & Import Profiles'),
                ),
              ],
            ),
          ),
        ),
        if (_importOutcome != null) ...<Widget>[
          const SizedBox(height: 16),
          Card(
            child: Padding(
              padding: const EdgeInsets.all(16),
              child: Row(
                children: <Widget>[
                  const Icon(
                    Icons.verified,
                    color: Color(0xFF16A34A),
                  ),
                  const SizedBox(width: 10),
                  Expanded(
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: <Widget>[
                        Text(
                          'AES-256-GCM Bundle Authenticated & Imported',
                          style: Theme.of(context)
                              .textTheme
                              .titleMedium
                              ?.copyWith(fontWeight: FontWeight.w700),
                        ),
                        const SizedBox(height: 2),
                        Text(
                          'Imported ${_importOutcome!.importedCount} profile${_importOutcome!.importedCount == 1 ? '' : 's'} at ${_importOutcome!.importedAtUtc}.',
                          style: Theme.of(context)
                              .textTheme
                              .bodySmall
                              ?.copyWith(color: cs.onSurfaceVariant),
                        ),
                      ],
                    ),
                  ),
                ],
              ),
            ),
          ),
        ],
      ],
    );
  }

  @override
  Widget build(BuildContext context) {
    return Column(
      children: <Widget>[
        Padding(
          padding: const EdgeInsets.fromLTRB(20, 16, 20, 0),
          child: Row(
            children: <Widget>[
              const Expanded(
                child: Column(
                  crossAxisAlignment: CrossAxisAlignment.start,
                  children: <Widget>[
                    Text(
                      'Backups & Zero-Knowledge Sync',
                      style: TextStyle(
                        fontSize: 20,
                        fontWeight: FontWeight.w700,
                      ),
                    ),
                    Text(
                      'C++20 prismd • OpenSSL AES-256-GCM /api/v1/profiles/export-encrypted & import-encrypted',
                    ),
                  ],
                ),
              ),
              Chip(
                avatar: Icon(
                  _connectionStatus == _SyncConnectionStatus.connected
                      ? Icons.check_circle_outline
                      : Icons.cloud_off_outlined,
                  size: 18,
                ),
                label: Text(
                  _connectionStatus == _SyncConnectionStatus.connected
                      ? '${_profiles.length} Live Profiles'
                      : 'Offline',
                ),
              ),
            ],
          ),
        ),
        _buildConnectionBanner(context),
        TabBar(
          controller: _tabs,
          tabs: const <Tab>[
            Tab(
              icon: Icon(Icons.enhanced_encryption_outlined),
              text: 'Export Encrypted',
            ),
            Tab(
              icon: Icon(Icons.lock_open_outlined),
              text: 'Import & Verify GCM',
            ),
          ],
        ),
        Expanded(
          child: TabBarView(
            controller: _tabs,
            children: <Widget>[
              _buildExportTab(context),
              _buildImportTab(context),
            ],
          ),
        ),
      ],
    );
  }
}
