// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser — Security Vault (OpenSSL AES-256-GCM) & Daemon Isolation Screen
// Wired to live C++20 `prismd` via PrismApiClient (vaultEncrypt, vaultDecrypt, getHealth, listProfiles).
// Zero third-party dependencies (Flutter SDK & Dart core only).

import 'dart:async';
import 'dart:convert';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../core/api/prism_api_client.dart';

enum _VaultConnectionStatus { connecting, connected, offline }

class _VaultProfile {
  const _VaultProfile({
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

  factory _VaultProfile.fromJson(Map<String, dynamic> json) {
    return _VaultProfile(
      id: (json['id'] ?? '').toString(),
      name: (json['name'] ?? 'Unnamed Profile').toString(),
      engineFlavor: (json['engine_flavor'] ?? json['engine'] ?? 'chromium').toString(),
      anchorId: (json['anchor_id'] ?? '').toString(),
      createdAt: (json['created_at'] ?? '').toString(),
    );
  }
}

class _VaultEnvelopeResult {
  const _VaultEnvelopeResult({
    required this.alg,
    required this.kdf,
    required this.iterations,
    required this.saltHex,
    required this.ivHex,
    required this.tagHex,
    required this.ciphertextHex,
    required this.createdAtUtc,
  });

  final String alg;
  final String kdf;
  final int iterations;
  final String saltHex;
  final String ivHex;
  final String tagHex;
  final String ciphertextHex;
  final String createdAtUtc;

  Map<String, dynamic> toJson() => <String, dynamic>{
        'alg': alg,
        'kdf': kdf,
        'iterations': iterations,
        'salt_hex': saltHex,
        'iv_hex': ivHex,
        'tag_hex': tagHex,
        'ciphertext_hex': ciphertextHex,
      };

  factory _VaultEnvelopeResult.fromJson(Map<String, dynamic> json) {
    final dynamic rawIter = json['iterations'];
    final int parsedIter = rawIter is int
        ? rawIter
        : (rawIter is num
            ? rawIter.toInt()
            : int.tryParse(rawIter?.toString() ?? '') ?? 200000);
    return _VaultEnvelopeResult(
      alg: (json['alg'] ?? 'AES-256-GCM').toString(),
      kdf: (json['kdf'] ?? 'PBKDF2-HMAC-SHA256').toString(),
      iterations: parsedIter,
      saltHex: (json['salt_hex'] ?? '').toString(),
      ivHex: (json['iv_hex'] ?? '').toString(),
      tagHex: (json['tag_hex'] ?? '').toString(),
      ciphertextHex: (json['ciphertext_hex'] ?? '').toString(),
      createdAtUtc: DateTime.now().toUtc().toIso8601String(),
    );
  }
}

/// Security Vault: Live OpenSSL AES-256-GCM Encryption/Decryption via C++20 `prismd`,
/// Native Daemon Isolation Posture, and Local Cookie Payload Validator.
class SecurityVaultScreen extends StatefulWidget {
  const SecurityVaultScreen({super.key, this.apiClient});

  final PrismApiClient? apiClient;

  @override
  State<SecurityVaultScreen> createState() => _SecurityVaultScreenState();
}

class _SecurityVaultScreenState extends State<SecurityVaultScreen>
    with SingleTickerProviderStateMixin {
  static const JsonEncoder _prettyJson = JsonEncoder.withIndent('  ');

  late final PrismApiClient _apiClient = widget.apiClient ?? PrismApiClient();
  late final TabController _tabs;

  _VaultConnectionStatus _connectionStatus = _VaultConnectionStatus.connecting;
  bool _isRefreshing = false;

  String? _daemonName;
  String? _serverVersion;
  String? _engineVersion;
  bool _nativeCppOnly = false;
  bool _jsInjection = false;
  bool _pythonRuntimeRequired = false;
  int _cpp20Modules = 0;
  int _activeRelays = 0;
  int _runningProfiles = 0;
  String? _connectionError;

  List<_VaultProfile> _profiles = <_VaultProfile>[];

  // OpenSSL AES-256-GCM Vault Encrypt state
  final TextEditingController _plaintextController = TextEditingController();
  final TextEditingController _encryptPassphraseController =
      TextEditingController();
  bool _obscureEncryptPassphrase = true;
  bool _isEncrypting = false;
  String? _encryptError;
  _VaultEnvelopeResult? _lastEncrypted;

  // OpenSSL AES-256-GCM Vault Decrypt state
  final TextEditingController _decryptJsonController = TextEditingController();
  final TextEditingController _saltHexController = TextEditingController();
  final TextEditingController _ivHexController = TextEditingController();
  final TextEditingController _tagHexController = TextEditingController();
  final TextEditingController _ciphertextHexController = TextEditingController();
  final TextEditingController _decryptPassphraseController =
      TextEditingController();
  bool _obscureDecryptPassphrase = true;
  bool _isDecrypting = false;
  String? _decryptError;
  String? _decryptedPlaintext;
  String? _decryptedAtUtc;

  // Local Cookie Validator state
  String _cookieFormat = 'JSON (Playwright / EditThisCookie)';
  String? _selectedCookieProfileId;
  String _cookieValidationMessage =
      'Paste a JSON cookie array or Netscape cookie file and click Validate Payload.';
  bool _cookieValidationError = false;
  final TextEditingController _cookieInput = TextEditingController(
    text:
        '[{"name":"session_id","domain":".example.com","httpOnly":true,"secure":true}]',
  );

  @override
  void initState() {
    super.initState();
    _tabs = TabController(length: 3, vsync: this);
    unawaited(_syncFromDaemon());
  }

  @override
  void dispose() {
    _tabs.dispose();
    _plaintextController.dispose();
    _encryptPassphraseController.dispose();
    _decryptJsonController.dispose();
    _saltHexController.dispose();
    _ivHexController.dispose();
    _tagHexController.dispose();
    _ciphertextHexController.dispose();
    _decryptPassphraseController.dispose();
    _cookieInput.dispose();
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
      if (showLoading || _connectionStatus != _VaultConnectionStatus.connected) {
        _connectionStatus = _VaultConnectionStatus.connecting;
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
      final List<_VaultProfile> fetchedProfiles = rawProfiles
          .whereType<Map<String, dynamic>>()
          .map(_VaultProfile.fromJson)
          .where((_VaultProfile p) => p.id.isNotEmpty)
          .toList();

      final Set<String> validIds =
          fetchedProfiles.map((_VaultProfile p) => p.id).toSet();

      if (!mounted) return;
      setState(() {
        _daemonName = health['daemon']?.toString();
        _serverVersion = health['version']?.toString();
        _engineVersion = health['engine_version']?.toString();
        _nativeCppOnly = health['native_cpp_only'] == true;
        _jsInjection = health['js_injection'] == true;
        _pythonRuntimeRequired = health['python_runtime_required'] == true;
        _cpp20Modules = _asInt(health['cpp20_modules']);
        _activeRelays = _asInt(health['active_relays']);
        _runningProfiles = _asInt(health['running_profiles']);
        _profiles = fetchedProfiles;
        if (_selectedCookieProfileId != null &&
            !validIds.contains(_selectedCookieProfileId)) {
          _selectedCookieProfileId = null;
        }
        if (_selectedCookieProfileId == null && fetchedProfiles.isNotEmpty) {
          _selectedCookieProfileId = fetchedProfiles.first.id;
        }
        _connectionError = null;
        _connectionStatus = _VaultConnectionStatus.connected;
        _isRefreshing = false;
      });
    } catch (err) {
      if (!mounted) return;
      setState(() {
        _connectionStatus = _VaultConnectionStatus.offline;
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

  Future<void> _copyToClipboard(String text, String label) async {
    await Clipboard.setData(ClipboardData(text: text));
    _showSnack('$label copied to clipboard.');
  }

  Future<void> _encryptVaultSecret() async {
    if (_connectionStatus != _VaultConnectionStatus.connected) {
      _showSnack(
        'prismd is offline — start the C++20 daemon on ${_apiClient.baseUrl} first.',
        isError: true,
      );
      return;
    }

    final String plaintext = _plaintextController.text;
    final String passphrase = _encryptPassphraseController.text;
    if (plaintext.isEmpty) {
      setState(() => _encryptError = 'Enter plaintext secret data to encrypt.');
      return;
    }
    if (passphrase.isEmpty) {
      setState(
        () => _encryptError =
            'Enter a passphrase to derive the 256-bit AES-GCM key via PBKDF2-HMAC-SHA256.',
      );
      return;
    }

    setState(() {
      _isEncrypting = true;
      _encryptError = null;
    });

    try {
      final Map<String, dynamic> resp = await _apiClient.vaultEncrypt(
        plaintext: plaintext,
        passphrase: passphrase,
      );
      final _VaultEnvelopeResult result = _VaultEnvelopeResult.fromJson(resp);

      if (!mounted) return;
      setState(() {
        _lastEncrypted = result;
        _isEncrypting = false;
      });
      _showSnack(
        'Encrypted with OpenSSL ${result.alg} (${result.kdf}, ${result.iterations} iterations).',
      );
    } on PrismApiException catch (err) {
      if (!mounted) return;
      setState(() {
        _encryptError = 'HTTP ${err.statusCode}: ${err.message}';
        _isEncrypting = false;
      });
    } catch (err) {
      if (!mounted) return;
      setState(() {
        _encryptError = err.toString();
        _connectionStatus = _VaultConnectionStatus.offline;
        _connectionError = err.toString();
        _isEncrypting = false;
      });
    }
  }

  void _loadLastEncryptedIntoDecrypt() {
    final _VaultEnvelopeResult? last = _lastEncrypted;
    if (last == null) return;
    _saltHexController.text = last.saltHex;
    _ivHexController.text = last.ivHex;
    _tagHexController.text = last.tagHex;
    _ciphertextHexController.text = last.ciphertextHex;
    _decryptJsonController.text = _prettyJson.convert(last.toJson());
    if (_decryptPassphraseController.text.isEmpty &&
        _encryptPassphraseController.text.isNotEmpty) {
      _decryptPassphraseController.text = _encryptPassphraseController.text;
    }
    setState(() {
      _decryptError = null;
      _decryptedPlaintext = null;
      _decryptedAtUtc = null;
    });
    _showSnack('Loaded AES-256-GCM fields into Decrypt panel.');
  }

  void _parseJsonIntoDecryptFields() {
    final String raw = _decryptJsonController.text.trim();
    if (raw.isEmpty) {
      setState(() => _decryptError = 'Paste an AES-256-GCM JSON object first.');
      return;
    }
    try {
      final dynamic decoded = jsonDecode(raw);
      if (decoded is! Map<String, dynamic>) {
        setState(
          () => _decryptError =
              'Expected a JSON object containing salt_hex, iv_hex, tag_hex, and ciphertext_hex.',
        );
        return;
      }
      _saltHexController.text = (decoded['salt_hex'] ?? '').toString();
      _ivHexController.text = (decoded['iv_hex'] ?? '').toString();
      _tagHexController.text = (decoded['tag_hex'] ?? '').toString();
      _ciphertextHexController.text =
          (decoded['ciphertext_hex'] ?? '').toString();
      setState(() => _decryptError = null);
      _showSnack('Populated salt_hex, iv_hex, tag_hex, and ciphertext_hex.');
    } on FormatException catch (err) {
      setState(() => _decryptError = 'Invalid JSON syntax: ${err.message}');
    }
  }

  Future<void> _decryptVaultSecret() async {
    if (_connectionStatus != _VaultConnectionStatus.connected) {
      _showSnack(
        'prismd is offline — start the C++20 daemon on ${_apiClient.baseUrl} first.',
        isError: true,
      );
      return;
    }

    String saltHex = _saltHexController.text.trim();
    String ivHex = _ivHexController.text.trim();
    String tagHex = _tagHexController.text.trim();
    String ciphertextHex = _ciphertextHexController.text.trim();
    final String passphrase = _decryptPassphraseController.text;

    if ((saltHex.isEmpty ||
            ivHex.isEmpty ||
            tagHex.isEmpty ||
            ciphertextHex.isEmpty) &&
        _decryptJsonController.text.trim().isNotEmpty) {
      try {
        final dynamic decoded = jsonDecode(_decryptJsonController.text.trim());
        if (decoded is Map<String, dynamic>) {
          saltHex = (decoded['salt_hex'] ?? saltHex).toString().trim();
          ivHex = (decoded['iv_hex'] ?? ivHex).toString().trim();
          tagHex = (decoded['tag_hex'] ?? tagHex).toString().trim();
          ciphertextHex =
              (decoded['ciphertext_hex'] ?? ciphertextHex).toString().trim();
          _saltHexController.text = saltHex;
          _ivHexController.text = ivHex;
          _tagHexController.text = tagHex;
          _ciphertextHexController.text = ciphertextHex;
        }
      } on FormatException catch (err) {
        setState(() {
          _decryptError = 'Invalid envelope JSON: ${err.message}';
          _decryptedPlaintext = null;
        });
        return;
      }
    }

    if (saltHex.isEmpty ||
        ivHex.isEmpty ||
        tagHex.isEmpty ||
        ciphertextHex.isEmpty) {
      setState(() {
        _decryptError =
            'Provide salt_hex, iv_hex, tag_hex, and ciphertext_hex (or paste the JSON envelope).';
        _decryptedPlaintext = null;
      });
      return;
    }
    if (passphrase.isEmpty) {
      setState(() {
        _decryptError = 'Enter the decryption passphrase.';
        _decryptedPlaintext = null;
      });
      return;
    }

    setState(() {
      _isDecrypting = true;
      _decryptError = null;
      _decryptedPlaintext = null;
    });

    try {
      final Map<String, dynamic> resp = await _apiClient.vaultDecrypt(
        saltHex: saltHex,
        ivHex: ivHex,
        tagHex: tagHex,
        ciphertextHex: ciphertextHex,
        passphrase: passphrase,
      );

      final String plaintext = (resp['plaintext'] ?? '').toString();
      if (!mounted) return;
      setState(() {
        _decryptedPlaintext = plaintext;
        _decryptedAtUtc = DateTime.now().toUtc().toIso8601String();
        _isDecrypting = false;
      });
      _showSnack('AES-256-GCM tag verified and secret decrypted.');
    } on PrismApiException catch (err) {
      if (!mounted) return;
      final bool isGcmAuthFailure = err.statusCode == 401;
      setState(() {
        _decryptError = isGcmAuthFailure
            ? 'OpenSSL AES-256-GCM authentication failed (HTTP 401): wrong passphrase or tampered ciphertext/tag/IV (${err.message}).'
            : 'HTTP ${err.statusCode}: ${err.message}';
        _decryptedPlaintext = null;
        _isDecrypting = false;
      });
    } catch (err) {
      if (!mounted) return;
      setState(() {
        _decryptError = err.toString();
        _decryptedPlaintext = null;
        _connectionStatus = _VaultConnectionStatus.offline;
        _connectionError = err.toString();
        _isDecrypting = false;
      });
    }
  }

  void _validateCookiePayload() {
    final String raw = _cookieInput.text.trim();
    if (raw.isEmpty) {
      setState(() {
        _cookieValidationError = true;
        _cookieValidationMessage = 'Cookie payload is empty.';
      });
      return;
    }

    if (_cookieFormat == 'Netscape HTTP Cookie File') {
      final List<String> dataLines = raw
          .split('\n')
          .map((String l) => l.trim())
          .where((String l) => l.isNotEmpty && !l.startsWith('#'))
          .toList();
      final int validLines =
          dataLines.where((String l) => l.split('\t').length >= 7).length;
      if (dataLines.isEmpty || validLines == 0) {
        setState(() {
          _cookieValidationError = true;
          _cookieValidationMessage =
              'No valid 7-column tab-separated Netscape cookie rows found.';
        });
      } else {
        setState(() {
          _cookieValidationError = false;
          _cookieValidationMessage =
              'Validated $validLines/${dataLines.length} Netscape cookie row${validLines == 1 ? '' : 's'} locally.';
        });
      }
      return;
    }

    try {
      final dynamic decoded = jsonDecode(raw);
      List<dynamic> list;
      if (decoded is List<dynamic>) {
        list = decoded;
      } else if (decoded is Map<String, dynamic> &&
          decoded['cookies'] is List<dynamic>) {
        list = decoded['cookies'] as List<dynamic>;
      } else {
        throw const FormatException(
          'Expected a JSON array of cookie objects or {"cookies": [...]}',
        );
      }
      final List<Map<String, dynamic>> cookies =
          list.whereType<Map<String, dynamic>>().toList();
      final int secureCount =
          cookies.where((Map<String, dynamic> c) => c['secure'] == true).length;
      final int httpOnlyCount = cookies
          .where((Map<String, dynamic> c) => c['httpOnly'] == true)
          .length;
      final Set<String> domains = cookies
          .map((Map<String, dynamic> c) => (c['domain'] ?? '').toString())
          .where((String d) => d.isNotEmpty)
          .toSet();

      setState(() {
        _cookieValidationError = false;
        _cookieValidationMessage =
            'Valid $_cookieFormat payload: ${cookies.length} cookie${cookies.length == 1 ? '' : 's'} '
            'across ${domains.length} domain${domains.length == 1 ? '' : 's'} '
            '($secureCount secure, $httpOnlyCount httpOnly).';
      });
    } catch (err) {
      setState(() {
        _cookieValidationError = true;
        _cookieValidationMessage = 'Invalid JSON cookie payload: $err';
      });
    }
  }

  Widget _buildConnectionBanner(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final bool isConnected =
        _connectionStatus == _VaultConnectionStatus.connected;
    final bool isConnecting =
        _connectionStatus == _VaultConnectionStatus.connecting;

    final Color bgColor = isConnected
        ? const Color(0x1F16A34A)
        : isConnecting
            ? cs.surfaceContainerHighest
            : cs.errorContainer;
    final Color fgColor = isConnected
        ? const Color(0xFF15803D)
        : isConnecting
            ? cs.onSurfaceVariant
            : cs.onErrorContainer;

    final String title = isConnected
        ? 'C++20 prismd Vault Online${_daemonName != null ? ' ($_daemonName)' : ''}'
        : isConnecting
            ? 'Connecting to C++20 prismd (${_apiClient.baseUrl})…'
            : 'C++20 prismd Offline (${_apiClient.baseUrl})';

    final String subtitle = isConnected
        ? '${_apiClient.baseUrl}'
            '${_serverVersion != null ? ' • v$_serverVersion' : ''}'
            ' • OpenSSL AES-256-GCM (PBKDF2-HMAC-SHA256, 200,000 iter)'
            ' • ${_nativeCppOnly ? 'Native C++20' : 'Mixed'}'
            ' • JS Injection: ${_jsInjection ? 'ON' : 'OFF'}'
        : isConnecting
            ? 'Querying /api/v1/health and /api/v1/profiles'
            : (_connectionError != null && _connectionError!.isNotEmpty
                ? 'Start the native C++20 prismd daemon to use OpenSSL AES-256-GCM vault endpoints. Last error: $_connectionError'
                : 'Start the native C++20 prismd daemon to use OpenSSL AES-256-GCM vault endpoints.');

    return Card(
      color: bgColor,
      elevation: 0,
      margin: EdgeInsets.zero,
      child: Padding(
        padding: const EdgeInsets.symmetric(horizontal: 14, vertical: 10),
        child: Row(
          children: <Widget>[
            if (isConnecting)
              const SizedBox(
                width: 18,
                height: 18,
                child: CircularProgressIndicator(strokeWidth: 2),
              )
            else
              Icon(
                isConnected
                    ? Icons.verified_user_outlined
                    : Icons.cloud_off_outlined,
                color: fgColor,
                size: 20,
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
                        ?.copyWith(color: fgColor, fontWeight: FontWeight.w700),
                  ),
                  Text(
                    subtitle,
                    maxLines: 3,
                    overflow: TextOverflow.ellipsis,
                    style: Theme.of(context)
                        .textTheme
                        .bodySmall
                        ?.copyWith(color: fgColor),
                  ),
                ],
              ),
            ),
            const SizedBox(width: 8),
            TextButton.icon(
              onPressed: _isRefreshing
                  ? null
                  : () => _syncFromDaemon(showLoading: !isConnected),
              icon: const Icon(Icons.refresh, size: 18),
              label: Text(isConnected ? 'Refresh' : 'Retry'),
            ),
          ],
        ),
      ),
    );
  }

  Widget _buildHeaderStatusChip(BuildContext context) {
    if (_connectionStatus != _VaultConnectionStatus.connected) {
      return const Chip(
        avatar: Icon(Icons.cloud_off_outlined, size: 18),
        label: Text('Vault Offline'),
      );
    }
    return const Chip(
      avatar: Icon(Icons.lock_outline, color: Color(0xFF16A34A), size: 18),
      label: Text('OpenSSL AES-256-GCM Ready'),
    );
  }

  Widget _buildVaultCryptoTab(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final bool isConnected =
        _connectionStatus == _VaultConnectionStatus.connected;

    return ListView(
      padding: const EdgeInsets.all(20),
      children: <Widget>[
        Card(
          child: ListTile(
            leading: Icon(
              isConnected ? Icons.enhanced_encryption : Icons.lock_clock_outlined,
              color: isConnected ? const Color(0xFF16A34A) : cs.error,
            ),
            title: const Text(
              'OpenSSL AES-256-GCM Authenticated Vault Status',
              style: TextStyle(fontWeight: FontWeight.w700),
            ),
            subtitle: Text(
              isConnected
                  ? 'Cipher: AES-256-GCM (96-bit IV, 128-bit GCM auth tag) • KDF: PBKDF2-HMAC-SHA256 (200,000 iterations) • Endpoints: /api/v1/vault/encrypt & /api/v1/vault/decrypt'
                  : 'OpenSSL AES-256-GCM endpoints unavailable while prismd is offline.',
            ),
            trailing: Chip(
              label: Text(isConnected ? 'ONLINE' : 'OFFLINE'),
              backgroundColor: isConnected
                  ? const Color(0x2616A34A)
                  : const Color(0x26DC2626),
            ),
          ),
        ),
        const SizedBox(height: 12),
        Card(
          child: Padding(
            padding: const EdgeInsets.all(16),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: <Widget>[
                Text(
                  '1. Encrypt Secret (POST /api/v1/vault/encrypt)',
                  style: Theme.of(context)
                      .textTheme
                      .titleMedium
                      ?.copyWith(fontWeight: FontWeight.w700),
                ),
                const SizedBox(height: 10),
                TextField(
                  controller: _plaintextController,
                  enabled: isConnected && !_isEncrypting,
                  minLines: 2,
                  maxLines: 5,
                  style: const TextStyle(fontFamily: 'monospace', fontSize: 13),
                  decoration: const InputDecoration(
                    labelText: 'Plaintext Secret',
                    hintText: 'API key, proxy credentials, or session token…',
                    border: OutlineInputBorder(),
                    alignLabelWithHint: true,
                  ),
                ),
                const SizedBox(height: 10),
                TextField(
                  controller: _encryptPassphraseController,
                  enabled: isConnected && !_isEncrypting,
                  obscureText: _obscureEncryptPassphrase,
                  decoration: InputDecoration(
                    labelText: 'Vault Passphrase',
                    border: const OutlineInputBorder(),
                    suffixIcon: IconButton(
                      tooltip: _obscureEncryptPassphrase
                          ? 'Show passphrase'
                          : 'Hide passphrase',
                      onPressed: () => setState(
                        () => _obscureEncryptPassphrase =
                            !_obscureEncryptPassphrase,
                      ),
                      icon: Icon(
                        _obscureEncryptPassphrase
                            ? Icons.visibility_outlined
                            : Icons.visibility_off_outlined,
                      ),
                    ),
                  ),
                ),
                if (_encryptError != null) ...<Widget>[
                  const SizedBox(height: 10),
                  Text(
                    _encryptError!,
                    style: TextStyle(color: cs.error, fontWeight: FontWeight.w600),
                  ),
                ],
                const SizedBox(height: 12),
                FilledButton.icon(
                  onPressed: isConnected && !_isEncrypting
                      ? _encryptVaultSecret
                      : null,
                  icon: _isEncrypting
                      ? const SizedBox(
                          width: 16,
                          height: 16,
                          child: CircularProgressIndicator(strokeWidth: 2),
                        )
                      : const Icon(Icons.lock_outline, size: 18),
                  label: const Text('Encrypt with AES-256-GCM'),
                ),
                if (_lastEncrypted != null) ...<Widget>[
                  const SizedBox(height: 14),
                  Container(
                    width: double.infinity,
                    padding: const EdgeInsets.all(12),
                    decoration: BoxDecoration(
                      color: cs.surfaceContainerHighest,
                      borderRadius: BorderRadius.circular(8),
                    ),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: <Widget>[
                        Text(
                          '${_lastEncrypted!.alg} • ${_lastEncrypted!.kdf} (${_lastEncrypted!.iterations} iter) • ${_lastEncrypted!.createdAtUtc}',
                          style: Theme.of(context)
                              .textTheme
                              .bodySmall
                              ?.copyWith(fontWeight: FontWeight.w700),
                        ),
                        const SizedBox(height: 6),
                        SelectableText(
                          _prettyJson.convert(_lastEncrypted!.toJson()),
                          style: const TextStyle(
                            fontFamily: 'monospace',
                            fontSize: 12,
                          ),
                        ),
                        const SizedBox(height: 8),
                        Wrap(
                          spacing: 8,
                          runSpacing: 8,
                          children: <Widget>[
                            OutlinedButton.icon(
                              onPressed: () => _copyToClipboard(
                                _prettyJson.convert(_lastEncrypted!.toJson()),
                                'AES-256-GCM envelope JSON',
                              ),
                              icon: const Icon(Icons.copy, size: 16),
                              label: const Text('Copy JSON'),
                            ),
                            FilledButton.tonalIcon(
                              onPressed: _loadLastEncryptedIntoDecrypt,
                              icon: const Icon(Icons.south, size: 16),
                              label: const Text('Load into Decrypt'),
                            ),
                          ],
                        ),
                      ],
                    ),
                  ),
                ],
              ],
            ),
          ),
        ),
        const SizedBox(height: 12),
        Card(
          child: Padding(
            padding: const EdgeInsets.all(16),
            child: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: <Widget>[
                Text(
                  '2. Decrypt & Verify GCM Tag (POST /api/v1/vault/decrypt)',
                  style: Theme.of(context)
                      .textTheme
                      .titleMedium
                      ?.copyWith(fontWeight: FontWeight.w700),
                ),
                const SizedBox(height: 4),
                Text(
                  'Paste the full JSON envelope or enter salt_hex, iv_hex, tag_hex, and ciphertext_hex. OpenSSL verifies the 128-bit GCM tag before returning plaintext.',
                  style: Theme.of(context)
                      .textTheme
                      .bodySmall
                      ?.copyWith(color: cs.onSurfaceVariant),
                ),
                const SizedBox(height: 10),
                TextField(
                  controller: _decryptJsonController,
                  enabled: isConnected && !_isDecrypting,
                  minLines: 3,
                  maxLines: 6,
                  style: const TextStyle(fontFamily: 'monospace', fontSize: 12),
                  decoration: const InputDecoration(
                    labelText: 'Optional Envelope JSON (Quick Fill)',
                    hintText:
                        '{"salt_hex":"...","iv_hex":"...","tag_hex":"...","ciphertext_hex":"..."}',
                    border: OutlineInputBorder(),
                    alignLabelWithHint: true,
                  ),
                ),
                const SizedBox(height: 8),
                Align(
                  alignment: Alignment.centerLeft,
                  child: OutlinedButton.icon(
                    onPressed: isConnected && !_isDecrypting
                        ? _parseJsonIntoDecryptFields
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
                        enabled: isConnected && !_isDecrypting,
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
                        enabled: isConnected && !_isDecrypting,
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
                        enabled: isConnected && !_isDecrypting,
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
                        enabled: isConnected && !_isDecrypting,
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
                const SizedBox(height: 10),
                TextField(
                  controller: _decryptPassphraseController,
                  enabled: isConnected && !_isDecrypting,
                  obscureText: _obscureDecryptPassphrase,
                  decoration: InputDecoration(
                    labelText: 'Decryption Passphrase',
                    border: const OutlineInputBorder(),
                    suffixIcon: IconButton(
                      tooltip: _obscureDecryptPassphrase
                          ? 'Show passphrase'
                          : 'Hide passphrase',
                      onPressed: () => setState(
                        () => _obscureDecryptPassphrase =
                            !_obscureDecryptPassphrase,
                      ),
                      icon: Icon(
                        _obscureDecryptPassphrase
                            ? Icons.visibility_outlined
                            : Icons.visibility_off_outlined,
                      ),
                    ),
                  ),
                ),
                if (_decryptError != null) ...<Widget>[
                  const SizedBox(height: 10),
                  Text(
                    _decryptError!,
                    style: TextStyle(color: cs.error, fontWeight: FontWeight.w600),
                  ),
                ],
                const SizedBox(height: 12),
                FilledButton.icon(
                  onPressed: isConnected && !_isDecrypting
                      ? _decryptVaultSecret
                      : null,
                  icon: _isDecrypting
                      ? const SizedBox(
                          width: 16,
                          height: 16,
                          child: CircularProgressIndicator(strokeWidth: 2),
                        )
                      : const Icon(Icons.lock_open_outlined, size: 18),
                  label: const Text('Verify GCM Tag & Decrypt'),
                ),
                if (_decryptedPlaintext != null) ...<Widget>[
                  const SizedBox(height: 14),
                  Container(
                    width: double.infinity,
                    padding: const EdgeInsets.all(12),
                    decoration: BoxDecoration(
                      color: const Color(0x1A16A34A),
                      borderRadius: BorderRadius.circular(8),
                      border: Border.all(color: const Color(0x6616A34A)),
                    ),
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: <Widget>[
                        Row(
                          children: <Widget>[
                            const Icon(
                              Icons.verified,
                              color: Color(0xFF16A34A),
                              size: 18,
                            ),
                            const SizedBox(width: 8),
                            Expanded(
                              child: Text(
                                'GCM Tag Verified • ${_decryptedAtUtc ?? ''}',
                                style: const TextStyle(
                                  fontWeight: FontWeight.w700,
                                ),
                              ),
                            ),
                            TextButton.icon(
                              onPressed: () => _copyToClipboard(
                                _decryptedPlaintext!,
                                'Decrypted plaintext',
                              ),
                              icon: const Icon(Icons.copy, size: 16),
                              label: const Text('Copy'),
                            ),
                          ],
                        ),
                        const SizedBox(height: 6),
                        SelectableText(
                          _decryptedPlaintext!,
                          style: const TextStyle(
                            fontFamily: 'monospace',
                            fontSize: 13,
                          ),
                        ),
                      ],
                    ),
                  ),
                ],
              ],
            ),
          ),
        ),
      ],
    );
  }

  Widget _buildPostureTab(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    final bool isConnected =
        _connectionStatus == _VaultConnectionStatus.connected;

    if (!isConnected) {
      return Center(
        child: Padding(
          padding: const EdgeInsets.all(24),
          child: Text(
            _connectionStatus == _VaultConnectionStatus.connecting
                ? 'Loading daemon isolation posture…'
                : 'C++20 prismd is offline — start the daemon on ${_apiClient.baseUrl} to inspect live isolation posture.',
            textAlign: TextAlign.center,
            style: Theme.of(context)
                .textTheme
                .bodyMedium
                ?.copyWith(color: cs.onSurfaceVariant),
          ),
        ),
      );
    }

    return ListView(
      padding: const EdgeInsets.all(20),
      children: <Widget>[
        Card(
          child: ListTile(
            leading: Icon(
              _nativeCppOnly && !_jsInjection && !_pythonRuntimeRequired
                  ? Icons.verified_user
                  : Icons.info_outline,
              color: _nativeCppOnly && !_jsInjection && !_pythonRuntimeRequired
                  ? const Color(0xFF16A34A)
                  : Colors.orange,
            ),
            title: Text(
              _nativeCppOnly && !_jsInjection
                  ? 'Native C++20 Isolation Verified by prismd'
                  : 'prismd Isolation Posture',
            ),
            subtitle: Text(
              'native_cpp_only=$_nativeCppOnly • js_injection=$_jsInjection • '
              'python_runtime_required=$_pythonRuntimeRequired • '
              'cpp20_modules=$_cpp20Modules • engine=${_engineVersion ?? 'unknown'} • '
              '$_activeRelays active relays • $_runningProfiles running profiles',
            ),
          ),
        ),
        const SizedBox(height: 12),
        if (_profiles.isEmpty)
          Card(
            child: Padding(
              padding: const EdgeInsets.all(16),
              child: Text(
                'No profiles exist yet in C++20 prismd.',
                style: Theme.of(context)
                    .textTheme
                    .bodyMedium
                    ?.copyWith(color: cs.onSurfaceVariant),
              ),
            ),
          )
        else
          for (final _VaultProfile profile in _profiles)
            Card(
              margin: const EdgeInsets.only(bottom: 8),
              child: ListTile(
                leading: const Icon(Icons.shield_outlined),
                title: Text(profile.name),
                subtitle: Text(
                  'ID: ${profile.id} • Engine: ${profile.engineFlavor.toUpperCase()} • Anchor: ${profile.anchorId}'
                  '${profile.createdAt.isNotEmpty ? ' • Created: ${profile.createdAt}' : ''}',
                ),
              ),
            ),
      ],
    );
  }

  Widget _buildCookieInspectorTab(BuildContext context) {
    final ColorScheme cs = Theme.of(context).colorScheme;
    return ListView(
      padding: const EdgeInsets.all(20),
      children: <Widget>[
        if (_profiles.isNotEmpty) ...<Widget>[
          DropdownButtonFormField<String>(
            value: _selectedCookieProfileId,
            decoration: const InputDecoration(
              labelText: 'Target Profile (from live prismd)',
              border: OutlineInputBorder(),
            ),
            items: _profiles
                .map(
                  (_VaultProfile p) => DropdownMenuItem<String>(
                    value: p.id,
                    child: Text('${p.name} (${p.engineFlavor})'),
                  ),
                )
                .toList(),
            onChanged: (String? v) =>
                setState(() => _selectedCookieProfileId = v),
          ),
          const SizedBox(height: 12),
        ],
        DropdownButtonFormField<String>(
          value: _cookieFormat,
          decoration: const InputDecoration(
            labelText: 'Cookie Format',
            border: OutlineInputBorder(),
          ),
          items: const <DropdownMenuItem<String>>[
            DropdownMenuItem<String>(
              value: 'JSON (Playwright / EditThisCookie)',
              child: Text('JSON (Playwright / EditThisCookie)'),
            ),
            DropdownMenuItem<String>(
              value: 'Netscape HTTP Cookie File',
              child: Text('Netscape HTTP Cookie File'),
            ),
            DropdownMenuItem<String>(
              value: 'CDP Storage.setCookies',
              child: Text('CDP Storage.setCookies'),
            ),
          ],
          onChanged: (String? v) {
            if (v != null) setState(() => _cookieFormat = v);
          },
        ),
        const SizedBox(height: 12),
        TextField(
          controller: _cookieInput,
          maxLines: 6,
          style: const TextStyle(fontFamily: 'monospace', fontSize: 13),
          decoration: const InputDecoration(
            labelText: 'Cookie Payload',
            border: OutlineInputBorder(),
          ),
        ),
        const SizedBox(height: 10),
        Text(
          _cookieValidationMessage,
          style: Theme.of(context).textTheme.bodySmall?.copyWith(
                color: _cookieValidationError ? cs.error : cs.onSurfaceVariant,
              ),
        ),
        const SizedBox(height: 12),
        Wrap(
          spacing: 10,
          children: <Widget>[
            FilledButton.icon(
              onPressed: _validateCookiePayload,
              icon: const Icon(Icons.verified_outlined),
              label: const Text('Validate Payload'),
            ),
            OutlinedButton.icon(
              onPressed: () =>
                  _copyToClipboard(_cookieInput.text, 'Cookie payload'),
              icon: const Icon(Icons.copy),
              label: const Text('Copy Payload'),
            ),
          ],
        ),
      ],
    );
  }

  @override
  Widget build(BuildContext context) {
    return Column(
      children: <Widget>[
        Padding(
          padding: const EdgeInsets.fromLTRB(20, 16, 20, 0),
          child: Column(
            children: <Widget>[
              Row(
                children: <Widget>[
                  const Expanded(
                    child: Column(
                      crossAxisAlignment: CrossAxisAlignment.start,
                      children: <Widget>[
                        Text(
                          'Security Vault (OpenSSL AES-256-GCM)',
                          style: TextStyle(
                            fontSize: 20,
                            fontWeight: FontWeight.w700,
                          ),
                        ),
                        Text(
                          'Live C++20 prismd Vault • PBKDF2-HMAC-SHA256 • Native Engine Isolation',
                        ),
                      ],
                    ),
                  ),
                  _buildHeaderStatusChip(context),
                ],
              ),
              const SizedBox(height: 12),
              _buildConnectionBanner(context),
            ],
          ),
        ),
        TabBar(
          controller: _tabs,
          tabs: const <Tab>[
            Tab(icon: Icon(Icons.enhanced_encryption_outlined), text: 'AES-256-GCM Vault'),
            Tab(icon: Icon(Icons.radar_outlined), text: 'Isolation Posture'),
            Tab(icon: Icon(Icons.cookie_outlined), text: 'Cookie Validator'),
          ],
        ),
        Expanded(
          child: TabBarView(
            controller: _tabs,
            children: <Widget>[
              _buildVaultCryptoTab(context),
              _buildPostureTab(context),
              _buildCookieInspectorTab(context),
            ],
          ),
        ),
      ],
    );
  }
}
