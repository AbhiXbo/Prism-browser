// SPDX-License-Identifier: MIT OR Apache-2.0
// Copyright (c) 2026 Prism Browser Contributors.
//
// Clean-room iOS Profile & Vault Companion bridge for Prism Browser.
// Zero JavaScript injection. Zero proprietary blobs.
//
// Architectural Disclosure (Apple iOS WebKit Restriction):
// Apple's iOS platform policy (App Store Review Guideline 2.5.6) prohibits
// general third-party native C++ browser engines (such as custom Chromium or
// Gecko runtimes) outside Apple's system WebKit framework. Rather than
// misrepresenting WKWebView as a native C++ Chromium/Gecko engine, Prism
// Browser on iOS operates honestly as an encrypted Profile, Proxy, and
// TOTP/Vault Companion that synchronizes zero-knowledge encrypted state
// (`prism-sync-v1` / `PRSMV1`) with Desktop (Windows/macOS/Linux) and
// Android (`mobile/android/PrismContainerBridge.kt`) over loopback or
// private LAN transport via URLSession.

import Foundation

/// Explicit platform capability and architectural restriction disclosure for iOS.
public struct PrismIOSPlatformDisclosure: Codable, Equatable, Sendable {
  public let platform: String
  public let companionRole: String
  public let appleWebKitRestrictionEnforced: Bool
  public let thirdPartyCppBrowserEnginesAllowed: Bool
  public let systemWebViewEngine: String
  public let syncEnvelopeVersion: String
  public let vaultFormatVersion: String
  public let zeroJsInjection: Bool
  public let architecturalSummary: String

  public static let current = PrismIOSPlatformDisclosure(
    platform: "ios",
    companionRole: "encrypted_profile_proxy_vault_companion",
    appleWebKitRestrictionEnforced: true,
    thirdPartyCppBrowserEnginesAllowed: false,
    systemWebViewEngine: "Apple WebKit (WKWebView / WKWebsiteDataStore)",
    syncEnvelopeVersion: "prism-sync-v1",
    vaultFormatVersion: "PRSMV1",
    zeroJsInjection: true,
    architecturalSummary:
      "iOS does not permit third-party C++ Chromium or Gecko browser engines outside Apple WebKit. "
      + "Prism iOS acts as an encrypted Profile, Proxy, and TOTP/Vault Companion synced with Desktop and Android."
  )
}

/// Errors returned by ``PrismSyncCompanionBridge`` during validation or companion RPC calls.
public enum PrismCompanionError: Error, Equatable, LocalizedError {
  case invalidEndpointURL(String)
  case disallowedRemoteHost(String)
  case invalidProfileId(String)
  case invalidHTTPResponse
  case httpStatusError(statusCode: Int, message: String)
  case decodingFailed(String)
  case transportError(String)

  public var errorDescription: String? {
    switch self {
    case .invalidEndpointURL(let raw):
      return "Invalid companion endpoint URL: \(raw)"
    case .disallowedRemoteHost(let host):
      return "Companion host '\(host)' is not a loopback or private LAN address"
    case .invalidProfileId(let reason):
      return "Invalid Prism profileId: \(reason)"
    case .invalidHTTPResponse:
      return "Companion server returned a non-HTTP response"
    case .httpStatusError(let statusCode, let message):
      return "Companion HTTP \(statusCode): \(message)"
    case .decodingFailed(let detail):
      return "Failed to decode companion JSON payload: \(detail)"
    case .transportError(let detail):
      return "Companion transport error: \(detail)"
    }
  }
}

/// Validated loopback or private LAN endpoint for a Desktop/Android Prism companion daemon.
public struct PrismCompanionEndpoint: Equatable, Sendable {
  public let baseURL: URL
  public let bearerToken: String?
  public let timeoutInterval: TimeInterval

  private static let allowedSchemes: Set<String> = ["http", "https"]

  public init(
    baseURL: URL,
    bearerToken: String? = nil,
    timeoutInterval: TimeInterval = 15.0
  ) throws {
    guard let scheme = baseURL.scheme?.lowercased(),
          Self.allowedSchemes.contains(scheme),
          let host = baseURL.host?.trimmingCharacters(in: .whitespacesAndNewlines),
          !host.isEmpty else {
      throw PrismCompanionError.invalidEndpointURL(baseURL.absoluteString)
    }

    guard Self.isLoopbackOrPrivateLANHost(host) else {
      throw PrismCompanionError.disallowedRemoteHost(host)
    }

    if let port = baseURL.port, !(1...65535).contains(port) {
      throw PrismCompanionError.invalidEndpointURL(baseURL.absoluteString)
    }

    self.baseURL = baseURL
    let trimmedToken = bearerToken?.trimmingCharacters(in: .whitespacesAndNewlines)
    self.bearerToken = (trimmedToken?.isEmpty == false) ? trimmedToken : nil
    self.timeoutInterval = max(1.0, timeoutInterval)
  }

  /// Creates a loopback endpoint targeting the local Prism daemon (default `http://127.0.0.1:47821`).
  public static func loopback(
    port: Int = 47821,
    bearerToken: String? = nil
  ) throws -> PrismCompanionEndpoint {
    guard (1...65535).contains(port),
          let url = URL(string: "http://127.0.0.1:\(port)") else {
      throw PrismCompanionError.invalidEndpointURL("http://127.0.0.1:\(port)")
    }
    return try PrismCompanionEndpoint(baseURL: url, bearerToken: bearerToken)
  }

  /// Verifies that a host string refers to loopback, mDNS `.local`, or RFC 1918 / RFC 4193 private LAN.
  public static func isLoopbackOrPrivateLANHost(_ rawHost: String) -> Bool {
    let host = rawHost.lowercased().trimmingCharacters(in: CharacterSet(charactersIn: "[]"))
    if host == "localhost" || host == "127.0.0.1" || host == "::1" || host.hasSuffix(".local") {
      return true
    }

    // IPv4 private / loopback / link-local ranges
    let octets = host.split(separator: ".").compactMap { UInt8($0) }
    if octets.count == 4 {
      let a = octets[0]
      let b = octets[1]
      if a == 127 { return true }                       // 127.0.0.0/8 loopback
      if a == 10 { return true }                        // 10.0.0.0/8 RFC 1918
      if a == 172 && (16...31).contains(b) { return true } // 172.16.0.0/12 RFC 1918
      if a == 192 && b == 168 { return true }           // 192.168.0.0/16 RFC 1918
      if a == 169 && b == 254 { return true }           // 169.254.0.0/16 link-local
      return false
    }

    // IPv6 Unique Local Address (fc00::/7) and Link-Local (fe80::/10)
    if host.contains(":") {
      if host.hasPrefix("fc") || host.hasPrefix("fd") || host.hasPrefix("fe80:") {
        return true
      }
    }

    return false
  }
}

/// Health payload returned by `GET /api/v1/health`.
public struct PrismCompanionHealthStatus: Codable, Equatable, Sendable {
  public let status: String
  public let version: String
  public let nativeCppOnly: Bool
  public let jsInjection: Bool
  public let uptimeSeconds: Double?

  public var isHealthy: Bool {
    status.lowercased() == "ok" && !jsInjection
  }

  private enum CodingKeys: String, CodingKey {
    case status
    case version
    case nativeCppOnly = "native_cpp_only"
    case jsInjection = "js_injection"
    case uptimeSeconds = "uptime_s"
  }
}

/// Zero-knowledge end-to-end encrypted profile sync envelope (`prism-sync-v1`).
public struct PrismEncryptedSyncEnvelope: Codable, Equatable, Sendable {
  public let version: String
  public let kdf: String
  public let cipher: String
  public let compression: String
  public let iterations: Int
  public let salt: String
  public let nonce: String
  public let mac: String
  public let ciphertext: String
  public let profileId: String?
  public let revision: Int64?

  private enum CodingKeys: String, CodingKey {
    case version
    case kdf
    case cipher
    case compression
    case iterations
    case salt
    case nonce
    case mac
    case ciphertext
    case profileId = "profile_id"
    case revision
  }
}

/// Encrypted profile metadata record returned during companion profile pull.
public struct PrismCompanionProfileRecord: Codable, Equatable, Sendable {
  public let id: String
  public let name: String
  public let groupName: String?
  public let engine: String?
  public let status: String?
  public let proxyUri: String?
  public let syncRevision: Int64?
  public let encryptedEnvelope: PrismEncryptedSyncEnvelope?

  private enum CodingKeys: String, CodingKey {
    case id
    case name
    case groupName = "group_name"
    case engine
    case status
    case proxyUri = "proxy_uri"
    case syncRevision = "sync_revision"
    case encryptedEnvelope = "encrypted_envelope"
  }
}

/// Response wrapper for `GET /api/v1/profiles`.
public struct PrismEncryptedProfilePullResponse: Codable, Equatable, Sendable {
  public let profiles: [PrismCompanionProfileRecord]
  public let syncEnvelopeVersion: String?
  public let pulledAt: String?

  private enum CodingKeys: String, CodingKey {
    case profiles
    case syncEnvelopeVersion = "sync_envelope_version"
    case pulledAt = "pulled_at"
  }
}

/// TOTP and encrypted vault synchronization status returned by `GET /api/v1/vault/sync-status`.
public struct PrismVaultTotpSyncStatus: Codable, Equatable, Sendable {
  public let vaultFormatVersion: String
  public let syncEnvelopeVersion: String
  public let totpAlgorithm: String
  public let totpPeriodSeconds: Int
  public let totpDigits: Int
  public let syncedProfileCount: Int
  public let syncedTotpEntryCount: Int
  public let latestLamportRevision: Int64
  public let vaultLocked: Bool
  public let zeroKnowledgeVerified: Bool
  public let lastSyncedAt: String?

  private enum CodingKeys: String, CodingKey {
    case vaultFormatVersion = "vault_format_version"
    case syncEnvelopeVersion = "sync_envelope_version"
    case totpAlgorithm = "totp_algorithm"
    case totpPeriodSeconds = "totp_period_seconds"
    case totpDigits = "totp_digits"
    case syncedProfileCount = "synced_profile_count"
    case syncedTotpEntryCount = "synced_totp_entry_count"
    case latestLamportRevision = "latest_lamport_revision"
    case vaultLocked = "vault_locked"
    case zeroKnowledgeVerified = "zero_knowledge_verified"
    case lastSyncedAt = "last_synced_at"
  }
}

/// URLSession-based loopback/LAN companion client for Prism Browser on iOS.
///
/// Because Apple's iOS platform restricts browser apps to WebKit and disallows
/// third-party C++ Chromium/Gecko engines, this bridge synchronizes encrypted
/// profile manifests, proxy metadata, and RFC 6238 TOTP/vault sync status with
/// a paired Desktop or Android Prism host over loopback or private LAN.
public final class PrismSyncCompanionBridge: @unchecked Sendable {
  public static let syncEnvelopeVersion = "prism-sync-v1"
  public static let vaultFormatVersion = "PRSMV1"

  private static let reservedDefaultProfile = "Default"
  private static let allowedProfileCharacters = CharacterSet(
    charactersIn: "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-"
  )
  private static let leadingProfileCharacters = CharacterSet(
    charactersIn: "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"
  )

  public let endpoint: PrismCompanionEndpoint
  private let session: URLSession
  private let decoder: JSONDecoder

  public init(
    endpoint: PrismCompanionEndpoint,
    session: URLSession? = nil
  ) {
    self.endpoint = endpoint
    if let providedSession = session {
      self.session = providedSession
    } else {
      let config = URLSessionConfiguration.ephemeral
      config.timeoutIntervalForRequest = endpoint.timeoutInterval
      config.timeoutIntervalForResource = endpoint.timeoutInterval * 2.0
      config.waitsForConnectivity = false
      config.httpShouldSetCookies = false
      config.urlCache = nil
      self.session = URLSession(configuration: config)
    }
    self.decoder = JSONDecoder()
  }

  /// Returns the honest iOS platform capability and WebKit restriction disclosure.
  public func platformDisclosure() -> PrismIOSPlatformDisclosure {
    return PrismIOSPlatformDisclosure.current
  }

  /// Validates a profile identifier against path traversal and reserved names,
  /// matching the contract enforced by `mobile/android/PrismContainerBridge.kt`.
  public static func validateProfileId(_ profileId: String) throws -> String {
    let trimmed = profileId.trimmingCharacters(in: .whitespacesAndNewlines)
    guard !trimmed.isEmpty else {
      throw PrismCompanionError.invalidProfileId("must not be blank")
    }
    guard trimmed != reservedDefaultProfile && trimmed != "." && trimmed != ".." else {
      throw PrismCompanionError.invalidProfileId("'\(trimmed)' is reserved")
    }
    guard !trimmed.contains("..") else {
      throw PrismCompanionError.invalidProfileId("must not contain path traversal segments")
    }
    guard trimmed.count <= 64 else {
      throw PrismCompanionError.invalidProfileId("must not exceed 64 characters")
    }
    guard let firstScalar = trimmed.unicodeScalars.first,
          leadingProfileCharacters.contains(firstScalar),
          trimmed.unicodeScalars.allSatisfy({ allowedProfileCharacters.contains($0) }) else {
      throw PrismCompanionError.invalidProfileId("must match ^[A-Za-z0-9][A-Za-z0-9._-]{0,63}$")
    }
    return trimmed
  }

  // MARK: - Companion Health Check

  /// Checks companion daemon health via `GET /api/v1/health`.
  @discardableResult
  public func checkHealth(
    completion: @escaping @Sendable (Result<PrismCompanionHealthStatus, PrismCompanionError>) -> Void
  ) -> URLSessionDataTask? {
    return performGET(
      path: "/api/v1/health",
      queryItems: [],
      responseType: PrismCompanionHealthStatus.self,
      completion: completion
    )
  }

  /// Async/await companion health check via `GET /api/v1/health`.
  @available(iOS 15.0, macOS 12.0, *)
  public func checkHealth() async throws -> PrismCompanionHealthStatus {
    return try await performAsyncGET(
      path: "/api/v1/health",
      queryItems: [],
      responseType: PrismCompanionHealthStatus.self
    )
  }

  // MARK: - Encrypted Profile Pull

  /// Pulls encrypted profile records from the paired companion host via `GET /api/v1/profiles`.
  @discardableResult
  public func pullEncryptedProfiles(
    group: String? = nil,
    search: String? = nil,
    completion: @escaping @Sendable (Result<PrismEncryptedProfilePullResponse, PrismCompanionError>) -> Void
  ) -> URLSessionDataTask? {
    let queryItems = buildProfileQueryItems(group: group, search: search)
    return performGET(
      path: "/api/v1/profiles",
      queryItems: queryItems,
      responseType: PrismEncryptedProfilePullResponse.self,
      completion: completion
    )
  }

  /// Async/await encrypted profile pull via `GET /api/v1/profiles`.
  @available(iOS 15.0, macOS 12.0, *)
  public func pullEncryptedProfiles(
    group: String? = nil,
    search: String? = nil
  ) async throws -> PrismEncryptedProfilePullResponse {
    let queryItems = buildProfileQueryItems(group: group, search: search)
    return try await performAsyncGET(
      path: "/api/v1/profiles",
      queryItems: queryItems,
      responseType: PrismEncryptedProfilePullResponse.self
    )
  }

  /// Pulls a single profile's zero-knowledge `prism-sync-v1` envelope via
  /// `GET /api/v1/profiles/<profileId>/sync-envelope`.
  @discardableResult
  public func pullEncryptedProfileEnvelope(
    profileId: String,
    completion: @escaping @Sendable (Result<PrismEncryptedSyncEnvelope, PrismCompanionError>) -> Void
  ) -> URLSessionDataTask? {
    let safeId: String
    do {
      safeId = try Self.validateProfileId(profileId)
    } catch let error as PrismCompanionError {
      completion(.failure(error))
      return nil
    } catch {
      completion(.failure(.invalidProfileId(error.localizedDescription)))
      return nil
    }

    return performGET(
      path: "/api/v1/profiles/\(safeId)/sync-envelope",
      queryItems: [URLQueryItem(name: "envelope_version", value: Self.syncEnvelopeVersion)],
      responseType: PrismEncryptedSyncEnvelope.self,
      completion: completion
    )
  }

  /// Async/await pull of a single profile's `prism-sync-v1` encrypted envelope.
  @available(iOS 15.0, macOS 12.0, *)
  public func pullEncryptedProfileEnvelope(
    profileId: String
  ) async throws -> PrismEncryptedSyncEnvelope {
    let safeId = try Self.validateProfileId(profileId)
    return try await performAsyncGET(
      path: "/api/v1/profiles/\(safeId)/sync-envelope",
      queryItems: [URLQueryItem(name: "envelope_version", value: Self.syncEnvelopeVersion)],
      responseType: PrismEncryptedSyncEnvelope.self
    )
  }

  // MARK: - TOTP & Vault Sync Status

  /// Fetches RFC 6238 TOTP and `PRSMV1` vault synchronization status via
  /// `GET /api/v1/vault/sync-status`.
  @discardableResult
  public func fetchVaultSyncStatus(
    profileId: String? = nil,
    completion: @escaping @Sendable (Result<PrismVaultTotpSyncStatus, PrismCompanionError>) -> Void
  ) -> URLSessionDataTask? {
    var queryItems: [URLQueryItem] = [
      URLQueryItem(name: "vault_format", value: Self.vaultFormatVersion),
    ]
    if let rawProfileId = profileId {
      do {
        let safeId = try Self.validateProfileId(rawProfileId)
        queryItems.append(URLQueryItem(name: "profile_id", value: safeId))
      } catch let error as PrismCompanionError {
        completion(.failure(error))
        return nil
      } catch {
        completion(.failure(.invalidProfileId(error.localizedDescription)))
        return nil
      }
    }

    return performGET(
      path: "/api/v1/vault/sync-status",
      queryItems: queryItems,
      responseType: PrismVaultTotpSyncStatus.self,
      completion: completion
    )
  }

  /// Async/await fetch of TOTP and vault synchronization status via
  /// `GET /api/v1/vault/sync-status`.
  @available(iOS 15.0, macOS 12.0, *)
  public func fetchVaultSyncStatus(
    profileId: String? = nil
  ) async throws -> PrismVaultTotpSyncStatus {
    var queryItems: [URLQueryItem] = [
      URLQueryItem(name: "vault_format", value: Self.vaultFormatVersion),
    ]
    if let rawProfileId = profileId {
      let safeId = try Self.validateProfileId(rawProfileId)
      queryItems.append(URLQueryItem(name: "profile_id", value: safeId))
    }

    return try await performAsyncGET(
      path: "/api/v1/vault/sync-status",
      queryItems: queryItems,
      responseType: PrismVaultTotpSyncStatus.self
    )
  }

  // MARK: - Internal URLSession Transport

  private func buildProfileQueryItems(group: String?, search: String?) -> [URLQueryItem] {
    var items: [URLQueryItem] = [
      URLQueryItem(name: "sync_mode", value: "encrypted"),
      URLQueryItem(name: "envelope_version", value: Self.syncEnvelopeVersion),
    ]
    if let trimmedGroup = group?.trimmingCharacters(in: .whitespacesAndNewlines),
       !trimmedGroup.isEmpty {
      items.append(URLQueryItem(name: "group", value: trimmedGroup))
    }
    if let trimmedSearch = search?.trimmingCharacters(in: .whitespacesAndNewlines),
       !trimmedSearch.isEmpty {
      items.append(URLQueryItem(name: "search", value: trimmedSearch))
    }
    return items
  }

  private func buildRequest(path: String, queryItems: [URLQueryItem]) throws -> URLRequest {
    guard var components = URLComponents(url: endpoint.baseURL, resolvingAgainstBaseURL: false) else {
      throw PrismCompanionError.invalidEndpointURL(endpoint.baseURL.absoluteString)
    }

    let basePath = components.path.hasSuffix("/") ? String(components.path.dropLast()) : components.path
    components.path = basePath + path
    if !queryItems.isEmpty {
      components.queryItems = queryItems
    }

    guard let url = components.url else {
      throw PrismCompanionError.invalidEndpointURL(endpoint.baseURL.absoluteString + path)
    }

    var request = URLRequest(url: url, cachePolicy: .reloadIgnoringLocalCacheData, timeoutInterval: endpoint.timeoutInterval)
    request.httpMethod = "GET"
    request.setValue("application/json", forHTTPHeaderField: "Accept")
    request.setValue("ios", forHTTPHeaderField: "X-Prism-Companion-Platform")
    request.setValue(Self.syncEnvelopeVersion, forHTTPHeaderField: "X-Prism-Sync-Version")
    request.setValue("true", forHTTPHeaderField: "X-Prism-Zero-JS-Injection")
    if let token = endpoint.bearerToken {
      request.setValue("Bearer \(token)", forHTTPHeaderField: "Authorization")
    }
    return request
  }

  private func decodeResponse<T: Decodable>(
    data: Data,
    response: URLResponse,
    as type: T.Type
  ) throws -> T {
    guard let httpResponse = response as? HTTPURLResponse else {
      throw PrismCompanionError.invalidHTTPResponse
    }
    guard (200...299).contains(httpResponse.statusCode) else {
      let bodyText = String(data: data, encoding: .utf8)?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
      throw PrismCompanionError.httpStatusError(
        statusCode: httpResponse.statusCode,
        message: bodyText.isEmpty ? HTTPURLResponse.localizedString(forStatusCode: httpResponse.statusCode) : bodyText
      )
    }
    do {
      return try decoder.decode(type, from: data)
    } catch {
      throw PrismCompanionError.decodingFailed(error.localizedDescription)
    }
  }

  private func performGET<T: Decodable & Sendable>(
    path: String,
    queryItems: [URLQueryItem],
    responseType: T.Type,
    completion: @escaping @Sendable (Result<T, PrismCompanionError>) -> Void
  ) -> URLSessionDataTask? {
    let request: URLRequest
    do {
      request = try buildRequest(path: path, queryItems: queryItems)
    } catch let error as PrismCompanionError {
      completion(.failure(error))
      return nil
    } catch {
      completion(.failure(.transportError(error.localizedDescription)))
      return nil
    }

    let task = session.dataTask(with: request) { [weak self] data, response, error in
      if let error = error {
        completion(.failure(.transportError(error.localizedDescription)))
        return
      }
      guard let self = self, let data = data, let response = response else {
        completion(.failure(.invalidHTTPResponse))
        return
      }
      do {
        let decoded = try self.decodeResponse(data: data, response: response, as: responseType)
        completion(.success(decoded))
      } catch let companionError as PrismCompanionError {
        completion(.failure(companionError))
      } catch {
        completion(.failure(.decodingFailed(error.localizedDescription)))
      }
    }
    task.resume()
    return task
  }

  @available(iOS 15.0, macOS 12.0, *)
  private func performAsyncGET<T: Decodable>(
    path: String,
    queryItems: [URLQueryItem],
    responseType: T.Type
  ) async throws -> T {
    let request = try buildRequest(path: path, queryItems: queryItems)
    let data: Data
    let response: URLResponse
    do {
      (data, response) = try await session.data(for: request)
    } catch {
      throw PrismCompanionError.transportError(error.localizedDescription)
    }
    return try decodeResponse(data: data, response: response, as: responseType)
  }
}
