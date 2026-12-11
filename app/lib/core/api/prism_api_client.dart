// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser v0.1.0-alpha.90 — Unified Flutter Control Plane Client for C++20 `prismd` (/api/v1/*) (8 verified applyable engine patches, 35 C++20 overlay modules, 64 C-ABI symbols, 177 `prismd` components, 410 real-device captures)
// Zero third-party dependencies (dart:async + dart:convert + dart:io HttpClient).

import 'dart:async';
import 'dart:convert';
import 'dart:io';
import 'dart:typed_data';

class PrismApiException implements Exception {
  PrismApiException(
    this.statusCode,
    this.message, {
    this.errorCode,
    this.details,
    this.retryAfter,
  });

  final int statusCode;
  final String message;
  final String? errorCode;
  final Map<String, dynamic>? details;
  final Duration? retryAfter;

  /// True when `prismd` rejected a launch because no SHA-256 verified custom
  /// Prism engine binary is registered (HTTP 409 / 422 / 503).
  bool get isEngineNotInstalled =>
      errorCode == 'patched_engine_not_installed' ||
      statusCode == 409 ||
      statusCode == 422 ||
      statusCode == 503 ||
      message.contains('EngineNotInstalledError') ||
      message.contains('SHA-256 verified custom Prism engine');

  /// True when the request was blocked because the target URI is not loopback.
  bool get isLoopbackError => errorCode == 'non_loopback_uri';

  /// True when the request failed due to a client or gateway timeout.
  bool get isTimeout =>
      errorCode == 'request_timeout' || statusCode == 408 || statusCode == 504;

  /// True when `prismd` blocked the request via anti-DNS-rebinding Host validation (HTTP 403).
  bool get isDnsRebindingBlocked =>
      errorCode == 'dns_rebinding_blocked' ||
      (statusCode == 403 && message.toLowerCase().contains('dns-rebinding'));

  /// True when `prismd` blocked the request via anti-CSRF policy (HTTP 403).
  bool get isCsrfBlocked =>
      errorCode == 'csrf_blocked' ||
      (statusCode == 403 && message.toLowerCase().contains('csrf'));

  /// True when `prismd` returned HTTP 403 Forbidden (anti-DNS-rebinding, anti-CSRF, or policy).
  bool get isForbidden =>
      statusCode == 403 ||
      errorCode == 'forbidden' ||
      isDnsRebindingBlocked ||
      isCsrfBlocked;

  /// True when `prismd` throttled the request with HTTP 429 Too Many Requests.
  bool get isRateLimited => statusCode == 429 || errorCode == 'rate_limited';

  /// True when `prismd` returned an HTTP 5xx server error.
  bool get isServerError =>
      (statusCode >= 500 && statusCode < 600) ||
      errorCode == 'server_error' ||
      errorCode == 'service_unavailable' ||
      errorCode == 'gateway_timeout';

  /// True when the response body contained malformed JSON or invalid UTF-8.
  bool get isMalformedJson =>
      errorCode == 'invalid_json_response' ||
      errorCode == 'invalid_error_json' ||
      errorCode == 'invalid_utf8_response' ||
      details?['malformed_json'] == true;

  @override
  String toString() {
    final String safeMessage = PrismApiClient.redactSensitiveText(message);
    if (errorCode != null && errorCode!.isNotEmpty) {
      final String safeCode = PrismApiClient.redactSensitiveText(errorCode!);
      return 'PrismApiException($statusCode, $safeCode): $safeMessage';
    }
    return 'PrismApiException($statusCode): $safeMessage';
  }
}

class PrismApiClient {
  PrismApiClient({
    this.host = '127.0.0.1',
    this.port = 17777,
    this.timeout = const Duration(seconds: 5),
  });

  /// Release version of the Prism Browser control-plane client.
  static const String clientVersion = 'v0.1.0-alpha.90';

  /// Maximum response payload size accepted from `prismd` (16 MiB).
  static const int maxResponseBytes = 16 * 1024 * 1024;

  /// Maximum length of sanitized error messages surfaced in exceptions.
  static const int maxErrorMessageLength = 512;

  static const int _maxSanitizeDepth = 16;

  static final RegExp _authHeaderPattern = RegExp(
    r'\b(Bearer|Basic|Token)\s+[A-Za-z0-9\-._~+/]+=*',
    caseSensitive: false,
  );
  static final RegExp _jwtPattern = RegExp(
    r'\beyJ[A-Za-z0-9_-]{8,}\.eyJ[A-Za-z0-9_-]{8,}\.[A-Za-z0-9_-]{8,}\b',
  );
  static final RegExp _uriCredentialsPattern = RegExp(
    r'([a-zA-Z][a-zA-Z0-9+.-]*://)([^/\s@]+)@',
  );
  static final RegExp _jsonSecretFieldPattern = RegExp(
    r'"([A-Za-z0-9_.-]*(?:passphrase|password|passwd|secret|token|api[-_]?key|apikey|authorization|cookie|netscape_text|plaintext|private[-_]?key|master[-_]?key|credential|session[-_]?id)[A-Za-z0-9_.-]*)"\s*:\s*"(?:\\.|[^"\\])*"',
    caseSensitive: false,
  );
  static final RegExp _kvSecretPattern = RegExp(
    r'''\b([A-Za-z0-9_-]*(?:passphrase|password|passwd|secret|token|api[-_]?key|apikey|authorization|cookie|private[-_]?key|master[-_]?key|session[-_]?id))\s*([=:])\s*(?:"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|[^\s,;&}\]]+)''',
    caseSensitive: false,
  );

  final String host;
  final int port;
  final Duration timeout;

  /// Returns `true` only when [uri] targets a local loopback endpoint
  /// (`127.0.0.1`, `localhost`, or `::1`) over `http` or `https` with no
  /// embedded userinfo credentials and a valid TCP port.
  static bool isLoopbackUri(Uri uri) {
    final String scheme = uri.scheme.toLowerCase();
    if (scheme != 'http' && scheme != 'https') {
      return false;
    }
    if (!uri.hasAuthority ||
        uri.userInfo.isNotEmpty ||
        uri.authority.contains('@')) {
      return false;
    }
    if (uri.hasPort && (uri.port < 1 || uri.port > 65535)) {
      return false;
    }
    String normalizedHost = uri.host.toLowerCase();
    if (normalizedHost.startsWith('[') && normalizedHost.endsWith(']')) {
      normalizedHost = normalizedHost.substring(1, normalizedHost.length - 1);
    }
    return normalizedHost == '127.0.0.1' ||
        normalizedHost == 'localhost' ||
        normalizedHost == '::1';
  }

  /// Redacts sensitive tokens, credentials, cookies, and passphrases from
  /// arbitrary error text and bounds the output length.
  static String redactSensitiveText(String input) {
    if (input.isEmpty) {
      return input;
    }
    String out = input
        .replaceAllMapped(
          _authHeaderPattern,
          (Match m) => '${m.group(1)} [REDACTED]',
        )
        .replaceAll(_jwtPattern, '[REDACTED_JWT]')
        .replaceAllMapped(
          _uriCredentialsPattern,
          (Match m) => '${m.group(1)}[REDACTED]@',
        )
        .replaceAllMapped(
          _jsonSecretFieldPattern,
          (Match m) => '"${m.group(1)}":"[REDACTED]"',
        )
        .replaceAllMapped(
          _kvSecretPattern,
          (Match m) => '${m.group(1)}${m.group(2)}[REDACTED]',
        );
    if (out.length > maxErrorMessageLength) {
      out = '${out.substring(0, maxErrorMessageLength)}...';
    }
    return out;
  }

  static bool _isSensitiveKey(String key) {
    final String k = key.toLowerCase();
    return k.contains('passphrase') ||
        k.contains('password') ||
        k.contains('passwd') ||
        k.contains('secret') ||
        k.contains('token') ||
        k.contains('api_key') ||
        k.contains('api-key') ||
        k.contains('apikey') ||
        k.contains('authorization') ||
        k.contains('cookie') ||
        k == 'netscape_text' ||
        k == 'plaintext' ||
        k.contains('private_key') ||
        k.contains('private-key') ||
        k.contains('master_key') ||
        k.contains('master-key') ||
        k.contains('credential') ||
        k.contains('session_id') ||
        k.contains('session-id') ||
        k == 'auth' ||
        k == 'jwt' ||
        k == 'bearer';
  }

  static Map<String, dynamic> _sanitizeMap(
    Map<dynamic, dynamic> source, {
    int depth = 0,
  }) {
    if (depth >= _maxSanitizeDepth) {
      return const <String, dynamic>{'truncated': true};
    }
    final Map<String, dynamic> sanitized = <String, dynamic>{};
    source.forEach((dynamic rawKey, dynamic value) {
      final String key = rawKey.toString();
      if (_isSensitiveKey(key)) {
        sanitized[key] = '[REDACTED]';
      } else {
        sanitized[key] = _sanitizeValue(value, depth: depth + 1);
      }
    });
    return sanitized;
  }

  static dynamic _sanitizeValue(dynamic value, {int depth = 0}) {
    if (depth >= _maxSanitizeDepth) {
      return '[TRUNCATED]';
    }
    if (value is String) {
      return redactSensitiveText(value);
    }
    if (value is Map) {
      return _sanitizeMap(value, depth: depth + 1);
    }
    if (value is List) {
      return value
          .map<dynamic>((dynamic item) => _sanitizeValue(item, depth: depth + 1))
          .toList(growable: false);
    }
    return value;
  }

  String get baseUrl {
    final String formattedHost =
        host.contains(':') && !host.startsWith('[') ? '[$host]' : host;
    return 'http://$formattedHost:$port';
  }

  Uri _uri(String path, [Map<String, String>? query]) {
    String uriHost = host;
    if (uriHost.startsWith('[') && uriHost.endsWith(']')) {
      uriHost = uriHost.substring(1, uriHost.length - 1);
    }
    if (!path.startsWith('/') ||
        path.startsWith('//') ||
        path.contains('\r') ||
        path.contains('\n') ||
        path.contains('\u0000') ||
        path.contains('\\')) {
      throw const FormatException(
        'API path must be an absolute root-relative path',
      );
    }
    if (query == null) {
      final int qIdx = path.indexOf('?');
      if (qIdx != -1) {
        return Uri(
          scheme: 'http',
          host: uriHost,
          port: port,
          path: path.substring(0, qIdx),
          query: path.substring(qIdx + 1),
        );
      }
    }
    return Uri(
      scheme: 'http',
      host: uriHost,
      port: port,
      path: path,
      queryParameters: query,
    );
  }

  static Duration? _parseRetryAfter(String? headerValue) {
    if (headerValue == null) {
      return null;
    }
    final String trimmed = headerValue.trim();
    if (trimmed.isEmpty) {
      return null;
    }
    final int? seconds = int.tryParse(trimmed);
    if (seconds != null) {
      final int clamped = seconds < 0 ? 0 : (seconds > 3600 ? 3600 : seconds);
      return Duration(seconds: clamped);
    }
    try {
      final DateTime target = HttpDate.parse(trimmed);
      final Duration delta = target.difference(DateTime.now().toUtc());
      if (delta.isNegative) {
        return Duration.zero;
      }
      return delta.inSeconds > 3600 ? const Duration(seconds: 3600) : delta;
    } on HttpException {
      return null;
    } on FormatException {
      return null;
    }
  }

  static String _classifyHttpErrorCode(
    int statusCode,
    String combinedLower, {
    required bool isRedirect,
    required bool jsonDecodeFailed,
  }) {
    if (isRedirect) {
      return 'redirect_blocked';
    }
    if (statusCode == HttpStatus.forbidden) {
      if (combinedLower.contains('dns-rebinding') ||
          combinedLower.contains('dns rebinding') ||
          combinedLower.contains('host header')) {
        return 'dns_rebinding_blocked';
      }
      if (combinedLower.contains('csrf') ||
          combinedLower.contains('cross-site') ||
          combinedLower.contains('sec-fetch-site')) {
        return 'csrf_blocked';
      }
      return 'forbidden';
    }
    if (statusCode == HttpStatus.requestTimeout) {
      return 'request_timeout';
    }
    if (statusCode == HttpStatus.tooManyRequests) {
      return 'rate_limited';
    }
    if (statusCode == HttpStatus.serviceUnavailable) {
      return 'service_unavailable';
    }
    if (statusCode == HttpStatus.gatewayTimeout) {
      return 'gateway_timeout';
    }
    if (statusCode >= 500 && statusCode < 600) {
      return 'server_error';
    }
    if (jsonDecodeFailed) {
      return 'invalid_error_json';
    }
    return 'http_error';
  }

  Future<String> _readResponseBody(HttpClientResponse resp) async {
    final BytesBuilder builder = BytesBuilder(copy: false);
    int totalBytes = 0;
    await for (final List<int> chunk in resp) {
      totalBytes += chunk.length;
      if (totalBytes > maxResponseBytes) {
        throw PrismApiException(
          resp.statusCode,
          'Response body exceeded maximum allowed size ($maxResponseBytes bytes)',
          errorCode: 'response_too_large',
        );
      }
      builder.add(chunk);
    }
    try {
      return utf8.decode(builder.takeBytes());
    } on FormatException {
      throw PrismApiException(
        resp.statusCode,
        'Response body contained invalid UTF-8',
        errorCode: 'invalid_utf8_response',
      );
    }
  }

  Future<Map<String, dynamic>> _request(
    String method,
    String path, {
    Map<String, dynamic>? body,
    Map<String, String>? query,
  }) async {
    if (timeout <= Duration.zero) {
      throw PrismApiException(
        0,
        'Invalid prismd client timeout configuration',
        errorCode: 'invalid_configuration',
      );
    }

    final Uri targetUri;
    try {
      targetUri = _uri(path, query);
    } on FormatException {
      throw PrismApiException(
        0,
        'Refused invalid or non-loopback prismd request URI',
        errorCode: 'non_loopback_uri',
      );
    } on ArgumentError {
      throw PrismApiException(
        0,
        'Refused invalid or non-loopback prismd request URI',
        errorCode: 'non_loopback_uri',
      );
    }

    if (!isLoopbackUri(targetUri)) {
      throw PrismApiException(
        0,
        'Refused non-loopback prismd request; only 127.0.0.1, localhost, and ::1 are permitted.',
        errorCode: 'non_loopback_uri',
        details: const <String, dynamic>{
          'allowed_hosts': <String>['127.0.0.1', 'localhost', '::1'],
        },
      );
    }

    List<int>? encodedBody;
    if (body != null) {
      try {
        encodedBody = utf8.encode(jsonEncode(body));
      } on JsonUnsupportedObjectError {
        throw PrismApiException(
          0,
          'Failed to serialize request payload as JSON',
          errorCode: 'request_encode_error',
        );
      } on FormatException {
        throw PrismApiException(
          0,
          'Failed to serialize request payload as JSON',
          errorCode: 'request_encode_error',
        );
      }
    }

    final Stopwatch stopwatch = Stopwatch()..start();
    Duration remainingTimeout() {
      final Duration remaining = timeout - stopwatch.elapsed;
      if (remaining <= Duration.zero) {
        throw TimeoutException(
          'Request to prismd timed out after ${timeout.inMilliseconds}ms',
          timeout,
        );
      }
      return remaining;
    }

    final HttpClient client = HttpClient()
      ..connectionTimeout = timeout
      ..findProxy = (Uri _) => 'DIRECT';
    try {
      final HttpClientRequest req =
          await client.openUrl(method, targetUri).timeout(remainingTimeout());
      req.followRedirects = false;
      req.maxRedirects = 0;
      req.headers.set(HttpHeaders.acceptHeader, 'application/json');
      req.headers.set('Sec-Fetch-Site', 'same-origin');
      if (encodedBody != null) {
        req.headers.contentType = ContentType.json;
        req.headers.contentLength = encodedBody.length;
        req.add(encodedBody);
      }
      final HttpClientResponse resp =
          await req.close().timeout(remainingTimeout());
      final String raw =
          await _readResponseBody(resp).timeout(remainingTimeout());

      final bool isSuccess = resp.statusCode >= 200 && resp.statusCode < 300;
      final bool isRedirect = resp.statusCode >= 300 && resp.statusCode < 400;

      dynamic decoded;
      bool jsonDecodeFailed = false;
      if (raw.isEmpty ||
          (resp.statusCode == HttpStatus.noContent && raw.trim().isEmpty)) {
        decoded = <String, dynamic>{};
      } else {
        try {
          decoded = jsonDecode(raw);
        } on FormatException {
          jsonDecodeFailed = true;
        }
      }

      if (!isSuccess) {
        final Duration? retryAfter =
            _parseRetryAfter(resp.headers.value(HttpHeaders.retryAfterHeader));
        String msg = isRedirect
            ? 'Unexpected HTTP redirect (${resp.statusCode}) blocked by loopback policy'
            : (raw.isNotEmpty
                ? 'HTTP ${resp.statusCode}: ${redactSensitiveText(raw)}'
                : 'HTTP ${resp.statusCode}');
        String? explicitCode;
        Map<String, dynamic>? detailMap;

        if (!jsonDecodeFailed && decoded is Map) {
          detailMap = _sanitizeMap(decoded);
          final dynamic rawExplicitCode = detailMap['error_code'];
          if (rawExplicitCode != null && rawExplicitCode.toString().isNotEmpty) {
            explicitCode = redactSensitiveText(rawExplicitCode.toString());
          }
          final dynamic rawMsg = detailMap['message'] ?? detailMap['error'];
          if (rawMsg != null && rawMsg.toString().isNotEmpty) {
            msg = redactSensitiveText(rawMsg.toString());
          }
        } else if (jsonDecodeFailed && !isRedirect) {
          detailMap = <String, dynamic>{'malformed_json': true};
        }

        final String errCode = explicitCode ??
            _classifyHttpErrorCode(
              resp.statusCode,
              '${msg.toLowerCase()} ${raw.toLowerCase()}',
              isRedirect: isRedirect,
              jsonDecodeFailed: jsonDecodeFailed,
            );

        if (retryAfter != null) {
          detailMap = <String, dynamic>{
            if (detailMap != null) ...detailMap,
            'retry_after_seconds': retryAfter.inSeconds,
          };
        }

        throw PrismApiException(
          resp.statusCode,
          msg,
          errorCode: errCode,
          details: detailMap,
          retryAfter: retryAfter,
        );
      }

      if (jsonDecodeFailed) {
        throw PrismApiException(
          resp.statusCode,
          'Invalid JSON response from prismd',
          errorCode: 'invalid_json_response',
          details: const <String, dynamic>{'malformed_json': true},
        );
      }

      if (decoded is Map<String, dynamic>) {
        return decoded;
      }
      if (decoded is Map) {
        return Map<String, dynamic>.from(decoded);
      }
      return <String, dynamic>{'data': decoded};
    } on PrismApiException {
      rethrow;
    } on TimeoutException {
      throw PrismApiException(
        0,
        'Request to prismd timed out after ${timeout.inMilliseconds}ms',
        errorCode: 'request_timeout',
      );
    } on SocketException {
      throw PrismApiException(
        0,
        'Unable to connect to local prismd daemon',
        errorCode: 'daemon_unreachable',
      );
    } on HttpException {
      throw PrismApiException(
        0,
        'HTTP transport error communicating with prismd',
        errorCode: 'http_transport_error',
      );
    } on HandshakeException {
      throw PrismApiException(
        0,
        'TLS handshake error communicating with prismd',
        errorCode: 'tls_error',
      );
    } on TlsException {
      throw PrismApiException(
        0,
        'TLS error communicating with prismd',
        errorCode: 'tls_error',
      );
    } finally {
      client.close(force: true);
    }
  }

  // -- System, Engines & Diagnostics ------------------------------------------

  Future<Map<String, dynamic>> getHealth() => _request('GET', '/api/v1/health');
  Future<Map<String, dynamic>> getEnginesStatus() =>
      _request('GET', '/api/v1/engines/status');

  Future<Map<String, dynamic>> registerEngine({
    required String engine,
    required String version,
    required String binaryPath,
  }) =>
      _request(
        'POST',
        '/api/v1/engines/register',
        body: <String, dynamic>{
          'engine': engine,
          'version': version,
          'binary_path': binaryPath,
        },
      );

  Future<Map<String, dynamic>> listProcesses() =>
      _request('GET', '/api/v1/processes');

  // Backwards-compatible aliases used by existing screens.
  Future<Map<String, dynamic>> health() => getHealth();
  Future<Map<String, dynamic>> enginesStatus() => getEnginesStatus();

  // -- Profiles & Process Lifecycle -------------------------------------------

  Future<Map<String, dynamic>> listProfiles({
    String? search,
    String? group,
    String? status,
  }) {
    final Map<String, String> q = <String, String>{};
    if (search != null && search.isNotEmpty) q['search'] = search;
    if (group != null && group.isNotEmpty) q['group'] = group;
    if (status != null && status.isNotEmpty) q['status'] = status;
    return _request('GET', '/api/v1/profiles', query: q.isEmpty ? null : q);
  }

  Future<Map<String, dynamic>> createProfile({
    required String name,
    required String anchorId,
    String engineFlavor = 'chromium',
    List<String> tags = const <String>[],
    String? groupName,
    String? notes,
    String? proxyId,
    Map<String, dynamic>? fingerprint,
  }) {
    final Map<String, dynamic> payload = <String, dynamic>{
      'name': name,
      'anchor_id': anchorId,
      'engine_flavor': engineFlavor,
      'tags': tags,
    };
    if (groupName != null && groupName.isNotEmpty) {
      payload['group_name'] = groupName;
    }
    if (notes != null && notes.isNotEmpty) {
      payload['notes'] = notes;
    }
    if (proxyId != null && proxyId.isNotEmpty) {
      payload['proxy_id'] = proxyId;
    }
    if (fingerprint != null && fingerprint.isNotEmpty) {
      payload['fingerprint'] = fingerprint;
    }
    return _request('POST', '/api/v1/profiles', body: payload);
  }

  Future<Map<String, dynamic>> deleteProfile(String id) {
    final String encoded = Uri.encodeComponent(id);
    return _request('DELETE', '/api/v1/profiles/$encoded');
  }

  Future<Map<String, dynamic>> launchProfile(
    String id, {
    String? binaryPath,
    String? captureId,
  }) {
    final String encoded = Uri.encodeComponent(id);
    final Map<String, dynamic> body = <String, dynamic>{};
    if (binaryPath != null && binaryPath.isNotEmpty) {
      body['binary_path'] = binaryPath;
    }
    if (captureId != null && captureId.isNotEmpty) {
      body['capture_id'] = captureId;
    }
    return _request('POST', '/api/v1/profiles/$encoded/launch', body: body);
  }

  Future<Map<String, dynamic>> stopProfile(String id) {
    final String encoded = Uri.encodeComponent(id);
    return _request('POST', '/api/v1/profiles/$encoded/stop', body: <String, dynamic>{});
  }

  // -- Native C++20 Loopback Proxy Relays (HTTP + SOCKS5 RFC 1929) ------------

  Future<Map<String, dynamic>> listProxies() => _request('GET', '/api/v1/proxies');

  Future<Map<String, dynamic>> startProxyRelay({
    required String profileId,
    required String upstreamScheme,
    required String upstreamHost,
    required int upstreamPort,
    String username = '',
    String password = '',
  }) =>
      _request(
        'POST',
        '/api/v1/proxies/start',
        body: <String, dynamic>{
          'profile_id': profileId,
          'upstream_scheme': upstreamScheme,
          'upstream_host': upstreamHost,
          'upstream_port': upstreamPort,
          'username': username,
          'password': password,
        },
      );

  Future<Map<String, dynamic>> stopProxyRelay(String profileId) =>
      _request(
        'POST',
        '/api/v1/proxies/stop',
        body: <String, dynamic>{'profile_id': profileId},
      );

  // -- Real-Device Captures ---------------------------------------------------

  Future<Map<String, dynamic>> listDeviceCaptures() =>
      _request('GET', '/api/v1/captures');

  Future<Map<String, dynamic>> importDeviceCapture(Map<String, dynamic> captureJson) =>
      _request('POST', '/api/v1/captures/import', body: captureJson);

  // -- OpenSSL AES-256-GCM Vault ----------------------------------------------

  Future<Map<String, dynamic>> vaultEncrypt({
    required String plaintext,
    required String passphrase,
  }) =>
      _request(
        'POST',
        '/api/v1/vault/encrypt',
        body: <String, dynamic>{
          'plaintext': plaintext,
          'passphrase': passphrase,
        },
      );

  Future<Map<String, dynamic>> vaultDecrypt({
    required String saltHex,
    required String ivHex,
    required String tagHex,
    required String ciphertextHex,
    required String passphrase,
  }) =>
      _request(
        'POST',
        '/api/v1/vault/decrypt',
        body: <String, dynamic>{
          'salt_hex': saltHex,
          'iv_hex': ivHex,
          'tag_hex': tagHex,
          'ciphertext_hex': ciphertextHex,
          'passphrase': passphrase,
        },
      );

  Future<Map<String, dynamic>> exportEncryptedProfiles(String passphrase) =>
      _request(
        'POST',
        '/api/v1/profiles/export-encrypted',
        body: <String, dynamic>{'passphrase': passphrase},
      );

  Future<Map<String, dynamic>> importEncryptedProfiles({
    required String saltHex,
    required String ivHex,
    required String tagHex,
    required String ciphertextHex,
    required String passphrase,
  }) =>
      _request(
        'POST',
        '/api/v1/profiles/import-encrypted',
        body: <String, dynamic>{
          'salt_hex': saltHex,
          'iv_hex': ivHex,
          'tag_hex': tagHex,
          'ciphertext_hex': ciphertextHex,
          'passphrase': passphrase,
        },
      );

  // -- Tamper-Evident SHA-256 Audit Ledger ------------------------------------

  Future<Map<String, dynamic>> auditLogs() => _request('GET', '/api/v1/audit-logs');
  Future<Map<String, dynamic>> verifyAuditLogs() =>
      _request('GET', '/api/v1/audit-logs/verify');

  // -- Crash-Safe Atomic Profile Snapshots ------------------------------------

  Future<Map<String, dynamic>> createProfileSnapshot(String id, {String label = ''}) {
    final String encoded = Uri.encodeComponent(id);
    return _request(
      'POST',
      '/api/v1/profiles/$encoded/snapshots',
      body: <String, dynamic>{'label': label},
    );
  }

  Future<Map<String, dynamic>> listProfileSnapshots(String id) {
    final String encoded = Uri.encodeComponent(id);
    return _request('GET', '/api/v1/profiles/$encoded/snapshots');
  }

  // -- Launch Policy & Fleet Collision Audit ----------------------------------

  Future<Map<String, dynamic>> checkProfilePolicy(String id) {
    final String encoded = Uri.encodeComponent(id);
    return _request('POST', '/api/v1/profiles/$encoded/policy-check', body: <String, dynamic>{});
  }

  Future<Map<String, dynamic>> getCollisionAudit() =>
      _request('GET', '/api/v1/profiles/collision-audit');

  // -- Profile Cloning & RFC 6238 TOTP ----------------------------------------

  Future<Map<String, dynamic>> cloneProfile(String id, {String name = ''}) {
    final String encoded = Uri.encodeComponent(id);
    return _request(
      'POST',
      '/api/v1/profiles/$encoded/clone',
      body: name.isEmpty ? <String, dynamic>{} : <String, dynamic>{'name': name},
    );
  }

  Future<Map<String, dynamic>> generateTotp({required String secret}) =>
      _request('POST', '/api/v1/vault/totp', body: <String, dynamic>{'secret': secret});

  // -- Daemon Runtime Stats & Netscape Cookie Parser --------------------------

  Future<Map<String, dynamic>> getStats() => _request('GET', '/api/v1/stats');

  Future<Map<String, dynamic>> parseNetscapeCookies(String netscapeText) =>
      _request(
        'POST',
        '/api/v1/vault/parse-cookies',
        body: <String, dynamic>{'netscape_text': netscapeText},
      );

  Future<Map<String, dynamic>> probeProxy({required String host, required int port}) =>
      _request('POST', '/api/v1/proxies/probe', body: <String, dynamic>{'host': host, 'port': port});

  Future<Map<String, dynamic>> bulkParseProxies(String rawText) =>
      _request('POST', '/api/v1/proxies/bulk-parse', body: <String, dynamic>{'raw': rawText});

  Future<Map<String, dynamic>> verifyAllEngines() =>
      _request('GET', '/api/v1/engines/verify-all');

  Future<Map<String, dynamic>> getDiagnostics() => _request('GET', '/api/v1/diagnostics');

  Future<Map<String, dynamic>> setProfileMeta(
    String id, {
    String groupName = '',
    String tagsCsv = '',
    String notes = '',
  }) {
    final String encoded = Uri.encodeComponent(id);
    return _request(
      'POST',
      '/api/v1/profiles/$encoded/meta',
      body: <String, dynamic>{
        'group_name': groupName,
        'tags_csv': tagsCsv,
        'notes': notes,
      },
    );
  }

  Future<Map<String, dynamic>> getProfileMeta(String id) {
    final String encoded = Uri.encodeComponent(id);
    return _request('GET', '/api/v1/profiles/$encoded/meta');
  }

  Future<Map<String, dynamic>> listAnchors() => _request('GET', '/api/v1/anchors');

  Future<Map<String, dynamic>> getAnchor(String anchorId) {
    final String encoded = Uri.encodeComponent(anchorId);
    return _request('GET', '/api/v1/anchors/$encoded');
  }

  Future<Map<String, dynamic>> getProfileBundle(String id) {
    final String encoded = Uri.encodeComponent(id);
    return _request('GET', '/api/v1/profiles/$encoded/bundle');
  }

  Future<Map<String, dynamic>> listCapturesByOs(String osFamily) {
    final String encoded = Uri.encodeQueryComponent(osFamily);
    return _request('GET', osFamily.isEmpty ? '/api/v1/captures' : '/api/v1/captures?os=$encoded');
  }

  Future<Map<String, dynamic>> getCapture(String captureId) {
    final String encoded = Uri.encodeComponent(captureId);
    return _request('GET', '/api/v1/captures/$encoded');
  }

  Future<Map<String, dynamic>> getAuditSummary() =>
      _request('GET', '/api/v1/audit-logs/summary');

  Future<Map<String, dynamic>> getProfileSnapshot(String profileId, String snapshotId) {
    final String encPid = Uri.encodeComponent(profileId);
    final String encSid = Uri.encodeComponent(snapshotId);
    return _request('GET', '/api/v1/profiles/$encPid/snapshots/$encSid');
  }

  Future<Map<String, dynamic>> getProxySummary() =>
      _request('GET', '/api/v1/proxies/summary');

  Future<Map<String, dynamic>> validateProfile(String id) {
    final String encoded = Uri.encodeComponent(id);
    return _request('GET', '/api/v1/profiles/$encoded/validate');
  }

  Future<Map<String, dynamic>> getFleetSummary() =>
      _request('GET', '/api/v1/fleet/summary');

  Future<Map<String, dynamic>> diffProfiles(String profileA, String profileB) {
    final String encA = Uri.encodeQueryComponent(profileA);
    final String encB = Uri.encodeQueryComponent(profileB);
    return _request('GET', '/api/v1/profiles/diff?a=$encA&b=$encB');
  }

  Future<Map<String, dynamic>> getEngineSummary() =>
      _request('GET', '/api/v1/engines/summary');

  Future<Map<String, dynamic>> getCaptureSummary() =>
      _request('GET', '/api/v1/captures/summary');

  Future<Map<String, dynamic>> listProfilesByTag(String tag) {
    final String enc = Uri.encodeQueryComponent(tag);
    return _request('GET', '/api/v1/profiles/by-tag?tag=$enc');
  }

  Future<Map<String, dynamic>> listProfilesByGroup(String group) {
    final String enc = Uri.encodeQueryComponent(group);
    return _request('GET', '/api/v1/profiles/by-group?group=$enc');
  }

  Future<Map<String, dynamic>> searchAuditLogs(String eventPrefix) {
    final String enc = Uri.encodeQueryComponent(eventPrefix);
    return _request('GET', '/api/v1/audit-logs/search?event=$enc');
  }

  Future<Map<String, dynamic>> getBatchStatus() =>
      _request('GET', '/api/v1/profiles/batch-status');

  Future<Map<String, dynamic>> getExportManifest() =>
      _request('GET', '/api/v1/export/manifest');

  Future<Map<String, dynamic>> checkAnchorCompat(String anchorId, String engine) {
    final String encAid = Uri.encodeQueryComponent(anchorId);
    final String encEng = Uri.encodeQueryComponent(engine);
    return _request('GET', '/api/v1/anchors/compat?anchor_id=$encAid&engine=$encEng');
  }

  Future<Map<String, dynamic>> checkProfileName(String name) {
    final String enc = Uri.encodeQueryComponent(name);
    return _request('GET', '/api/v1/profiles/check-name?name=$enc');
  }

  Future<Map<String, dynamic>> planSnapshotRetention(String profileId, {int keep = 5}) {
    final String encPid = Uri.encodeComponent(profileId);
    return _request('GET', '/api/v1/profiles/$encPid/snapshots/retention-plan?keep=$keep');
  }

  Future<Map<String, dynamic>> recommendAnchors({
    String os = '',
    String gpu = '',
    int limit = 5,
  }) {
    final String encOs = Uri.encodeQueryComponent(os);
    final String encGpu = Uri.encodeQueryComponent(gpu);
    return _request('GET', '/api/v1/anchors/recommend?os=$encOs&gpu=$encGpu&limit=$limit');
  }

  Future<Map<String, dynamic>> getTagsCatalog() =>
      _request('GET', '/api/v1/tags/catalog');

  Future<Map<String, dynamic>> getReadiness() =>
      _request('GET', '/api/v1/readiness');

  Future<Map<String, dynamic>> verifyBundleDigest({
    required String bundleJson,
    required String expectedSha256,
  }) =>
      _request(
        'POST',
        '/api/v1/bundles/verify',
        body: <String, dynamic>{
          'bundle_json': bundleJson,
          'expected_sha256': expectedSha256,
        },
      );

  Future<Map<String, dynamic>> validateProxyUrl(String url) =>
      _request('POST', '/api/v1/proxies/validate', body: <String, dynamic>{'url': url});

  Future<Map<String, dynamic>> getAnchorStats() =>
      _request('GET', '/api/v1/anchors/stats');

  Future<Map<String, dynamic>> getFleetQuota() =>
      _request('GET', '/api/v1/fleet/quota');

  Future<Map<String, dynamic>> exportAuditLogs() =>
      _request('GET', '/api/v1/audit-logs/export');

  Future<Map<String, dynamic>> getProfileDrift() =>
      _request('GET', '/api/v1/profiles/drift');

  Future<Map<String, dynamic>> getProxyRotationPlan({int? threshold}) =>
      _request(
        'GET',
        '/api/v1/proxies/rotation-plan',
        query: threshold != null
            ? <String, String>{'threshold': '$threshold'}
            : null,
      );

  Future<Map<String, dynamic>> getStorageBudget({int? budgetBytes}) =>
      _request(
        'GET',
        '/api/v1/storage/budget',
        query: budgetBytes != null
            ? <String, String>{'budget_bytes': '$budgetBytes'}
            : null,
      );

  Future<Map<String, dynamic>> getProfilePreflight(String profileId) =>
      _request(
        'GET',
        '/api/v1/profiles/${Uri.encodeComponent(profileId)}/preflight',
      );

  Future<Map<String, dynamic>> getFleetHygiene() =>
      _request('GET', '/api/v1/fleet/hygiene');

  Future<Map<String, dynamic>> diffProfileSnapshots(
    String profileId,
    String snapshotA,
    String snapshotB,
  ) =>
      _request(
        'GET',
        '/api/v1/profiles/${Uri.encodeComponent(profileId)}/snapshots/diff',
        query: <String, String>{
          'a': snapshotA,
          'b': snapshotB,
        },
      );

  Future<Map<String, dynamic>> getAnchorMatrix() =>
      _request('GET', '/api/v1/anchors/matrix');

  Future<Map<String, dynamic>> getAuditVerifyReport() =>
      _request('GET', '/api/v1/audit-logs/verify');

  Future<Map<String, dynamic>> getProfileClonePlan(
    String profileId, {
    int count = 3,
  }) =>
      _request(
        'GET',
        '/api/v1/profiles/${Uri.encodeComponent(profileId)}/clone-plan',
        query: <String, String>{'count': '$count'},
      );

  Future<Map<String, dynamic>> getProxyRelayHealth() =>
      _request('GET', '/api/v1/proxies/health');

  Future<Map<String, dynamic>> getProfileExportPlan(
    String profileId, {
    bool includeSnapshots = true,
  }) =>
      _request(
        'GET',
        '/api/v1/profiles/${Uri.encodeComponent(profileId)}/export-plan',
        query: <String, String>{'include_snapshots': '$includeSnapshots'},
      );

  Future<Map<String, dynamic>> getFleetTimeline({int limit = 50}) =>
      _request(
        'GET',
        '/api/v1/fleet/timeline',
        query: <String, String>{'limit': '$limit'},
      );

  Future<Map<String, dynamic>> getProfileHealthScore(String profileId) =>
      _request(
        'GET',
        '/api/v1/profiles/${Uri.encodeComponent(profileId)}/health-score',
      );

  Future<Map<String, dynamic>> getCaptureMatrix() =>
      _request('GET', '/api/v1/captures/matrix');

  Future<Map<String, dynamic>> getTagMatrix() =>
      _request('GET', '/api/v1/tags/matrix');

  Future<Map<String, dynamic>> getFleetCompliance() =>
      _request('GET', '/api/v1/fleet/compliance');

  Future<Map<String, dynamic>> getFleetCapacity({
    int? maxProfiles,
    int? maxRelays,
  }) {
    final Map<String, String> q = <String, String>{};
    if (maxProfiles != null) q['max_profiles'] = '$maxProfiles';
    if (maxRelays != null) q['max_relays'] = '$maxRelays';
    return _request(
      'GET',
      '/api/v1/fleet/capacity',
      query: q.isEmpty ? null : q,
    );
  }

  Future<Map<String, dynamic>> getEngineMatrix() =>
      _request('GET', '/api/v1/engines/matrix');

  Future<Map<String, dynamic>> getSnapshotSummary() =>
      _request('GET', '/api/v1/snapshots/summary');

  Future<Map<String, dynamic>> getVaultStatus() =>
      _request('GET', '/api/v1/vault/status');

  Future<Map<String, dynamic>> getProfileActivity(
    String profileId, {
    int limit = 50,
  }) =>
      _request(
        'GET',
        '/api/v1/profiles/${Uri.encodeComponent(profileId)}/activity',
        query: <String, String>{'limit': '$limit'},
      );

  Future<Map<String, dynamic>> getFleetAlerts() =>
      _request('GET', '/api/v1/fleet/alerts');

  Future<Map<String, dynamic>> getFleetInventory() =>
      _request('GET', '/api/v1/fleet/inventory');

  Future<Map<String, dynamic>> getAnchorDiversity() =>
      _request('GET', '/api/v1/anchors/diversity');

  Future<Map<String, dynamic>> getSecurityPosture() =>
      _request('GET', '/api/v1/security/posture');

  Future<Map<String, dynamic>> getMemorySafetyAudit() =>
      _request('GET', '/api/v1/diagnostics/safety');

  Future<Map<String, dynamic>> getSystemManifest() =>
      _request('GET', '/api/v1/system/manifest');

  Future<Map<String, dynamic>> getProxyCoverageAudit() =>
      _request('GET', '/api/v1/proxies/audit');

  Future<Map<String, dynamic>> getFleetScorecard() =>
      _request('GET', '/api/v1/fleet/scorecard');

  Future<Map<String, dynamic>> getAnchorOsSummary() =>
      _request('GET', '/api/v1/anchors/os-summary');

  Future<Map<String, dynamic>> getFleetReadinessMatrix() =>
      _request('GET', '/api/v1/fleet/readiness-matrix');

  Future<Map<String, dynamic>> getAuditTimelineStats() =>
      _request('GET', '/api/v1/audit-logs/stats');

  Future<Map<String, dynamic>> getFleetSyncStatus() =>
      _request('GET', '/api/v1/fleet/sync-status');

  Future<Map<String, dynamic>> getAnchorGpuSummary() =>
      _request('GET', '/api/v1/anchors/gpu-summary');

  Future<Map<String, dynamic>> getProxyProtocolSummary() =>
      _request('GET', '/api/v1/proxies/protocol-summary');

  Future<Map<String, dynamic>> getSnapshotAgeReport() =>
      _request('GET', '/api/v1/snapshots/age-report');

  Future<Map<String, dynamic>> getFleetEngineDistribution() =>
      _request('GET', '/api/v1/fleet/engine-distribution');

  Future<Map<String, dynamic>> getAnchorLocaleSummary() =>
      _request('GET', '/api/v1/anchors/locale-summary');

  Future<Map<String, dynamic>> getFleetTagSummary() =>
      _request('GET', '/api/v1/fleet/tag-summary');

  Future<Map<String, dynamic>> getAnchorScreenSummary() =>
      _request('GET', '/api/v1/anchors/screen-summary');

  Future<Map<String, dynamic>> getFleetAnchorCoverage() =>
      _request('GET', '/api/v1/fleet/anchor-coverage');

  Future<Map<String, dynamic>> getAuditActorSummary() =>
      _request('GET', '/api/v1/audit-logs/actors');

  Future<Map<String, dynamic>> getFleetProxyHealth() =>
      _request('GET', '/api/v1/fleet/proxy-health');

  Future<Map<String, dynamic>> getAnchorCpuSummary() =>
      _request('GET', '/api/v1/anchors/cpu-summary');

  Future<Map<String, dynamic>> getFleetOsDistribution() =>
      _request('GET', '/api/v1/fleet/os-distribution');

  Future<Map<String, dynamic>> getCaptureOsBreakdown() =>
      _request('GET', '/api/v1/captures/os-breakdown');

  Future<Map<String, dynamic>> getFleetHealthSummary() =>
      _request('GET', '/api/v1/fleet/health-summary');

  Future<Map<String, dynamic>> getVaultKeyStatus() =>
      _request('GET', '/api/v1/vault/key-status');

  Future<Map<String, dynamic>> getFleetPolicyAudit() =>
      _request('GET', '/api/v1/fleet/policy-audit');

  Future<Map<String, dynamic>> getRelayLatencySummary() =>
      _request('GET', '/api/v1/proxies/latency-summary');

  Future<Map<String, dynamic>> getFleetSnapshotCoverage() =>
      _request('GET', '/api/v1/fleet/snapshot-coverage');

  Future<Map<String, dynamic>> getEnginePatchSummary() =>
      _request('GET', '/api/v1/engines/patch-summary');

  Future<Map<String, dynamic>> getFleetAuditDigest() =>
      _request('GET', '/api/v1/fleet/audit-digest');

  Future<Map<String, dynamic>> getAnchorPlatformMatrix() =>
      _request('GET', '/api/v1/anchors/platform-matrix');

  Future<Map<String, dynamic>> getBundledFontRegistryStatus() =>
      _request('GET', '/api/v1/fonts/registry-status');

  Future<Map<String, dynamic>> getPortableKeyStatus() =>
      _request('GET', '/api/v1/vault/portable-key-status');

  Future<Map<String, dynamic>> getRfpIsolationStatus() =>
      _request('GET', '/api/v1/privacy/rfp-isolation-status');

  Future<Map<String, dynamic>> getRelayPoolDiagnostics() =>
      _request('GET', '/api/v1/relays/pool-diagnostics');

  Future<Map<String, dynamic>> getCookieIsolationAudit() =>
      _request('GET', '/api/v1/privacy/cookie-isolation-audit');

  Future<Map<String, dynamic>> getVaultRotationPlan() =>
      _request('GET', '/api/v1/vault/rotation-plan');

  Future<Map<String, dynamic>> getDnsPartitionAudit() =>
      _request('GET', '/api/v1/privacy/dns-partition-audit');

  Future<Map<String, dynamic>> getShaderCoherenceStatus() =>
      _request('GET', '/api/v1/engine/shader-coherence-status');

  Future<Map<String, dynamic>> getStoragePartitionAudit() =>
      _request('GET', '/api/v1/privacy/storage-partition-audit');

  Future<Map<String, dynamic>> getTlsPartitionStatus() =>
      _request('GET', '/api/v1/privacy/tls-partition-status');

  Future<Map<String, dynamic>> getNetworkHeaderCoherence() =>
      _request('GET', '/api/v1/privacy/network-header-coherence');

  Future<Map<String, dynamic>> getMediaSurfaceIsolation() =>
      _request('GET', '/api/v1/privacy/media-surface-isolation');

  Future<Map<String, dynamic>> getCanvasWebGpuCoherence() =>
      _request('GET', '/api/v1/engine/canvas-webgpu-coherence');

  Future<Map<String, dynamic>> getVaultZeroKnowledgeAudit() =>
      _request('GET', '/api/v1/vault/zero-knowledge-audit');

  Future<Map<String, dynamic>> getWebRtcLeakAudit() =>
      _request('GET', '/api/v1/privacy/webrtc-leak-audit');

  Future<Map<String, dynamic>> getLocaleSensorCoherence() =>
      _request('GET', '/api/v1/privacy/locale-sensor-coherence');

  Future<Map<String, dynamic>> getWebCodecsPeripheralGuard() =>
      _request('GET', '/api/v1/privacy/webcodecs-peripheral-guard');

  Future<Map<String, dynamic>> getFpiNetworkSummary() =>
      _request('GET', '/api/v1/privacy/fpi-network-summary');

  Future<Map<String, dynamic>> getTimingPrecisionAudit() =>
      _request('GET', '/api/v1/privacy/timing-precision-audit');

  Future<Map<String, dynamic>> getRelayCircuitIsolation() =>
      _request('GET', '/api/v1/relays/circuit-isolation');

  Future<Map<String, dynamic>> getChipsBounceIsolation() =>
      _request('GET', '/api/v1/privacy/chips-bounce-isolation');

  Future<Map<String, dynamic>> getVaultKdfIntegrity() =>
      _request('GET', '/api/v1/vault/kdf-integrity');

  Future<Map<String, dynamic>> getFontSubframeCoherence() =>
      _request('GET', '/api/v1/privacy/font-subframe-coherence');

  Future<Map<String, dynamic>> getNetworkEchAlpsStatus() =>
      _request('GET', '/api/v1/privacy/network-ech-alps-status');

  Future<Map<String, dynamic>> getAudioWebAuthnGuard() =>
      _request('GET', '/api/v1/privacy/audio-webauthn-guard');

  Future<Map<String, dynamic>> getCookieStoreSyncIsolation() =>
      _request('GET', '/api/v1/privacy/cookiestore-sync-isolation');

  Future<Map<String, dynamic>> getWebgpuPipelineIsolation() =>
      _request('GET', '/api/v1/privacy/webgpu-pipeline-isolation');

  Future<Map<String, dynamic>> getLetterboxSctpAudit() =>
      _request('GET', '/api/v1/privacy/letterbox-sctp-audit');

  Future<Map<String, dynamic>> getQpackTicketPartition() =>
      _request('GET', '/api/v1/privacy/qpack-ticket-partition');

  Future<Map<String, dynamic>> getBfcacheImeGuard() =>
      _request('GET', '/api/v1/privacy/bfcache-ime-guard');

  Future<Map<String, dynamic>> getSvcbGreaseGuard() =>
      _request('GET', '/api/v1/privacy/svcb-grease-guard');

  Future<Map<String, dynamic>> getBroadcastClipboardGuard() =>
      _request('GET', '/api/v1/privacy/broadcast-clipboard-guard');

  Future<Map<String, dynamic>> getHttp2AlpnCoherence() =>
      _request('GET', '/api/v1/privacy/http2-alpn-coherence');

  Future<Map<String, dynamic>> getPointerViewportGuard() =>
      _request('GET', '/api/v1/privacy/pointer-viewport-guard');

  Future<Map<String, dynamic>> getQuicGreaseCoherence() =>
      _request('GET', '/api/v1/privacy/quic-grease-coherence');

  Future<Map<String, dynamic>> getWasmFontVisibilityGuard() =>
      _request('GET', '/api/v1/privacy/wasm-font-visibility-guard');

  Future<Map<String, dynamic>> getQuicSpinbitSettingsGuard() =>
      _request('GET', '/api/v1/privacy/quic-spinbit-settings-guard');

  Future<Map<String, dynamic>> getDtlsRelaxedSimdAudit() =>
      _request('GET', '/api/v1/privacy/dtls-relaxed-simd-audit');

  Future<Map<String, dynamic>> getVaultKeyRotationAudit() =>
      _request('GET', '/api/v1/privacy/vault-key-rotation-audit');

  Future<Map<String, dynamic>> getRelayDnsLeakGuard() =>
      _request('GET', '/api/v1/privacy/relay-dns-leak-guard');

  Future<Map<String, dynamic>> getTlsKeyshareWeblocksGuard() =>
      _request('GET', '/api/v1/privacy/tls-keyshare-weblocks-guard');

  Future<Map<String, dynamic>> getResizeObserverTextAudit() =>
      _request('GET', '/api/v1/privacy/resize-observer-text-audit');

  Future<Map<String, dynamic>> getPrivacySandboxFpiGuard() =>
      _request('GET', '/api/v1/privacy/privacy-sandbox-fpi-guard');

  Future<Map<String, dynamic>> getLoafQuicDatagramAudit() =>
      _request('GET', '/api/v1/privacy/loaf-quic-datagram-audit');

  Future<Map<String, dynamic>> getCssMediaFontSynthesisGuard() =>
      _request('GET', '/api/v1/privacy/css-media-font-synthesis-guard');

  Future<Map<String, dynamic>> getWebRtcWasmGcAudit() =>
      _request('GET', '/api/v1/privacy/webrtc-wasm-gc-audit');

  Future<Map<String, dynamic>> getSvgTlsRecordGuard() =>
      _request('GET', '/api/v1/privacy/svg-tls-record-guard');

  Future<Map<String, dynamic>> getWebGpuSubgridFpiAudit() =>
      _request('GET', '/api/v1/privacy/webgpu-subgrid-fpi-audit');

  Future<Map<String, dynamic>> getVaultPassphraseHygiene() =>
      _request('GET', '/api/v1/privacy/vault-passphrase-hygiene');

  Future<Map<String, dynamic>> getRelayCircuitEntropyAudit() =>
      _request('GET', '/api/v1/privacy/relay-circuit-entropy-audit');

  Future<Map<String, dynamic>> getCanvasTextMetricsGuard() =>
      _request('GET', '/api/v1/privacy/canvas-text-metrics-guard');

  Future<Map<String, dynamic>> getHttp3QpackEntropyAudit() =>
      _request('GET', '/api/v1/privacy/http3-qpack-entropy-audit');

  Future<Map<String, dynamic>> getWebAudioFftEntropyGuard() =>
      _request('GET', '/api/v1/privacy/webaudio-fft-entropy-guard');

  Future<Map<String, dynamic>> getQuicTransportOrderAudit() =>
      _request('GET', '/api/v1/privacy/quic-transport-order-audit');

  Future<Map<String, dynamic>> getWebGpuWorkgroupIsolationGuard() =>
      _request('GET', '/api/v1/privacy/webgpu-workgroup-isolation-guard');

  Future<Map<String, dynamic>> getFpiTokensLocksAudit() =>
      _request('GET', '/api/v1/privacy/fpi-tokens-locks-audit');

  Future<Map<String, dynamic>> getWebGpuStorageAlignmentGuard() =>
      _request('GET', '/api/v1/privacy/webgpu-storage-alignment-guard');

  Future<Map<String, dynamic>> getFontsColrPaletteAudit() =>
      _request('GET', '/api/v1/privacy/fonts-colr-palette-audit');

  Future<Map<String, dynamic>> getScrollTimelinePrivacyGuard() =>
      _request('GET', '/api/v1/privacy/scroll-timeline-privacy-guard');

  Future<Map<String, dynamic>> getQuicUdpPayloadAudit() =>
      _request('GET', '/api/v1/privacy/quic-udp-payload-audit');

  Future<Map<String, dynamic>> getWebGl2CanvasBlurGuard() =>
      _request('GET', '/api/v1/privacy/webgl2-canvas-blur-guard');

  Future<Map<String, dynamic>> getQuicAckFpiAudit() =>
      _request('GET', '/api/v1/privacy/quic-ack-fpi-audit');

  Future<Map<String, dynamic>> getWebGpuIceJitterGuard() =>
      _request('GET', '/api/v1/privacy/webgpu-ice-jitter-guard');

  Future<Map<String, dynamic>> getQuicStreamFpiAudit() =>
      _request('GET', '/api/v1/privacy/quic-stream-fpi-audit');

  Future<Map<String, dynamic>> getWebGpuSamplerAnisotropyGuard() =>
      _request('GET', '/api/v1/privacy/webgpu-sampler-anisotropy-guard');

  Future<Map<String, dynamic>> getTlsKeyUpdateFpiAudit() =>
      _request('GET', '/api/v1/privacy/tls-key-update-fpi-audit');

  Future<Map<String, dynamic>> getCanvasShadowBlurGuard() =>
      _request('GET', '/api/v1/privacy/canvas-shadow-blur-guard');

  Future<Map<String, dynamic>> getQuicIdleFpiLocksAudit() =>
      _request('GET', '/api/v1/privacy/quic-idle-fpi-locks-audit');

  Future<Map<String, dynamic>> getElementRenderTimingGuard() =>
      _request('GET', '/api/v1/privacy/element-render-timing-guard');

  Future<Map<String, dynamic>> getHttp3PriorityFpiAudit() =>
      _request('GET', '/api/v1/privacy/http3-priority-fpi-audit');

  Future<Map<String, dynamic>> getWebGl2UniformBlockGuard() =>
      _request('GET', '/api/v1/privacy/webgl2-uniform-block-guard');

  Future<Map<String, dynamic>> getWasmMultiMemoryFpiAudit() =>
      _request('GET', '/api/v1/privacy/wasm-multi-memory-fpi-audit');
}
