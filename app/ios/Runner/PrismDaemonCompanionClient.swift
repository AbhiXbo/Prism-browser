// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0
// Prism Browser iOS Companion Client — prismd contract parity: v0.1.0-alpha.88

import Foundation

/// Honest platform capability descriptor for the Prism Browser iOS Companion.
///
/// Apple's iOS platform rules (App Store Review Guidelines 2.5.6) restrict
/// general-distribution iOS apps from shipping custom C++ Blink/Chromium or
/// Gecko rendering engines; all in-app web content on standard iOS must use
/// Apple's WebKit (`WKWebView`).
///
/// Accordingly, Prism Browser on iOS operates strictly as an **honest Profile,
/// Vault, and Encrypted Sync Companion** to the native C++20 `prismd` control
/// plane—paired with `PrismNetworkBridge` for isolated `WKWebsiteDataStore`
/// containers and `NEProxySettings` / iOS 17+ `ProxyConfiguration` routing.
/// Prism Browser NEVER pretends to run a patched Chromium/Gecko engine on iOS
/// and NEVER injects JavaScript fingerprint-spoofing scripts into `WKWebView`.
public struct PrismIOSCompanionCapabilities: Codable, Equatable, Sendable {
  public let platform: String
  public let role: String
  public let webkitRestrictedPlatform: Bool
  public let customCppBrowserEngineSupported: Bool
  public let jsFingerprintInjection: Bool
  public let supportsEncryptedProfileSync: Bool
  public let supportsLoopbackDaemonBridge: Bool

  public static let current = PrismIOSCompanionCapabilities(
    platform: "ios",
    role: "profile-vault-sync-companion",
    webkitRestrictedPlatform: true,
    customCppBrowserEngineSupported: false,
    jsFingerprintInjection: false,
    supportsEncryptedProfileSync: true,
    supportsLoopbackDaemonBridge: true
  )
}

public struct PrismDaemonHealth: Codable, Equatable, Sendable {
  public let status: String
  public let daemon: String
  public let version: String
  public let engineVersion: String
  public let cpp20Modules: Int
  public let nativeCppOnly: Bool
  public let jsInjection: Bool
  public let pythonRuntimeRequired: Bool
  public let activeRelays: Int
  public let runningProfiles: Int
  public let storedCaptures: Int

  enum CodingKeys: String, CodingKey {
    case status
    case daemon
    case version
    case engineVersion = "engine_version"
    case cpp20Modules = "cpp20_modules"
    case nativeCppOnly = "native_cpp_only"
    case jsInjection = "js_injection"
    case pythonRuntimeRequired = "python_runtime_required"
    case activeRelays = "active_relays"
    case runningProfiles = "running_profiles"
    case storedCaptures = "stored_captures"
  }
}

public struct PrismProfileSummary: Codable, Equatable, Sendable {
  public let id: String
  public let name: String
  public let anchorId: String
  public let engineFlavor: String
  public let createdAt: String

  enum CodingKeys: String, CodingKey {
    case id
    case name
    case anchorId = "anchor_id"
    case engineFlavor = "engine_flavor"
    case createdAt = "created_at"
  }
}

public struct PrismProfileListResponse: Codable, Equatable, Sendable {
  public let count: Int
  public let profiles: [PrismProfileSummary]
}

public struct PrismFilteredProfileSummary: Codable, Equatable, Sendable {
  public let id: String
  public let name: String
  public let anchorId: String
  public let engineFlavor: String
  public let createdAt: String?

  enum CodingKeys: String, CodingKey {
    case id
    case name
    case anchorId = "anchor_id"
    case engineFlavor = "engine_flavor"
    case createdAt = "created_at"
  }
}

public struct PrismFilteredProfileListResponse: Codable, Equatable, Sendable {
  public let count: Int
  public let profiles: [PrismFilteredProfileSummary]
}

public struct PrismProfileBatchStatusItem: Codable, Equatable, Sendable {
  public let profileId: String
  public let name: String?
  public let running: Bool
  public let pid: Int?
  public let hasRelay: Bool?
  public let proxyPort: Int?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case name
    case running
    case pid
    case hasRelay = "has_relay"
    case proxyPort = "proxy_port"
  }
}

public struct PrismProfileBatchStatusResponse: Codable, Equatable, Sendable {
  public let count: Int
  public let runningCount: Int?
  public let stoppedCount: Int?
  public let profiles: [PrismProfileBatchStatusItem]

  enum CodingKeys: String, CodingKey {
    case count
    case runningCount = "running_count"
    case stoppedCount = "stopped_count"
    case profiles
  }
}

public struct PrismAnchorSummary: Codable, Equatable, Sendable {
  public let anchorId: String
  public let osFamily: String
  public let gpuRenderer: String
  public let timezone: String

  enum CodingKeys: String, CodingKey {
    case anchorId = "anchor_id"
    case osFamily = "os_family"
    case gpuRenderer = "gpu_renderer"
    case timezone
  }
}

public struct PrismAnchorListResponse: Codable, Equatable, Sendable {
  public let count: Int
  public let anchors: [PrismAnchorSummary]
}

public struct PrismProfileBundlePayload: Codable, Equatable, Sendable {
  public let id: String
  public let name: String
  public let anchorId: String
  public let engineFlavor: String
  public let createdAt: String
  public let groupName: String
  public let tagsCsv: String
  public let notes: String

  enum CodingKeys: String, CodingKey {
    case id
    case name
    case anchorId = "anchor_id"
    case engineFlavor = "engine_flavor"
    case createdAt = "created_at"
    case groupName = "group_name"
    case tagsCsv = "tags_csv"
    case notes
  }
}

public struct PrismProfileBundleResponse: Codable, Equatable, Sendable {
  public let profileId: String
  public let sha256: String
  public let bundle: PrismProfileBundlePayload

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case sha256
    case bundle
  }
}

public struct PrismProfileSnapshotDetail: Codable, Equatable, Sendable {
  public let snapshotId: String
  public let profileId: String
  public let label: String
  public let sha256: String
  public let verified: Bool

  enum CodingKeys: String, CodingKey {
    case snapshotId = "snapshot_id"
    case profileId = "profile_id"
    case label
    case sha256
    case verified
  }
}

public struct PrismProfileValidationReport: Codable, Equatable, Sendable {
  public let valid: Bool
  public let profileId: String
  public let errors: [String]
  public let warnings: [String]

  enum CodingKeys: String, CodingKey {
    case valid
    case profileId = "profile_id"
    case errors
    case warnings
  }
}

public struct PrismFleetSummary: Codable, Equatable, Sendable {
  public let totalProfiles: Int
  public let runningProfiles: Int
  public let activeRelays: Int
  public let totalSnapshots: Int
  public let byEngineFlavor: [String: Int]
  public let byAnchorId: [String: Int]

  enum CodingKeys: String, CodingKey {
    case totalProfiles = "total_profiles"
    case runningProfiles = "running_profiles"
    case activeRelays = "active_relays"
    case totalSnapshots = "total_snapshots"
    case byEngineFlavor = "by_engine_flavor"
    case byAnchorId = "by_anchor_id"
  }
}

public struct PrismProfileDiff: Codable, Equatable, Sendable {
  public let profileAId: String
  public let profileBId: String
  public let identical: Bool
  public let changedFields: [String]

  enum CodingKeys: String, CodingKey {
    case profileAId = "profile_a_id"
    case profileBId = "profile_b_id"
    case identical
    case changedFields = "changed_fields"
  }
}

public struct PrismEngineSummary: Codable, Equatable, Sendable {
  public let totalRegistered: Int
  public let validCount: Int
  public let invalidCount: Int
  public let byEngine: [String: Int]

  enum CodingKeys: String, CodingKey {
    case totalRegistered = "total_registered"
    case validCount = "valid_count"
    case invalidCount = "invalid_count"
    case byEngine = "by_engine"
  }
}

public struct PrismDeviceCaptureSummary: Codable, Equatable, Sendable {
  public let captureId: String
  public let osFamily: String
  public let gpuRenderer: String
  public let sha256: String

  enum CodingKeys: String, CodingKey {
    case captureId = "capture_id"
    case osFamily = "os_family"
    case gpuRenderer = "gpu_renderer"
    case sha256
  }
}

public struct PrismCaptureListResponse: Codable, Equatable, Sendable {
  public let count: Int
  public let captures: [PrismDeviceCaptureSummary]
}

public struct PrismDeviceCaptureDetail: Codable, Equatable, Sendable {
  public let captureId: String
  public let osFamily: String
  public let gpuRenderer: String
  public let userAgent: String
  public let timezone: String
  public let locale: String
  public let sha256: String

  enum CodingKeys: String, CodingKey {
    case captureId = "capture_id"
    case osFamily = "os_family"
    case gpuRenderer = "gpu_renderer"
    case userAgent = "user_agent"
    case timezone
    case locale
    case sha256
  }
}

public struct PrismCaptureSummary: Codable, Equatable, Sendable {
  public let totalCaptures: Int
  public let uniqueGpuRenderers: Int
  public let byOsFamily: [String: Int]

  enum CodingKeys: String, CodingKey {
    case totalCaptures = "total_captures"
    case uniqueGpuRenderers = "unique_gpu_renderers"
    case byOsFamily = "by_os_family"
  }
}

public struct PrismAuditLogSummary: Codable, Equatable, Sendable {
  public let totalEntries: Int
  public let chainValid: Bool
  public let latestHash: String
  public let eventCounts: [String: Int]

  enum CodingKeys: String, CodingKey {
    case totalEntries = "total_entries"
    case chainValid = "chain_valid"
    case latestHash = "latest_hash"
    case eventCounts = "event_counts"
  }
}

public struct PrismAuditLogEntry: Codable, Equatable, Sendable {
  public let seq: Int
  public let timestampUtc: String
  public let event: String
  public let detail: String
  public let prevHash: String?
  public let hash: String

  enum CodingKeys: String, CodingKey {
    case seq
    case timestampUtc = "timestamp_utc"
    case event
    case detail
    case prevHash = "prev_hash"
    case hash
  }
}

public struct PrismAuditLogSearchResponse: Codable, Equatable, Sendable {
  public let count: Int
  public let chainValid: Bool?
  public let entries: [PrismAuditLogEntry]

  enum CodingKeys: String, CodingKey {
    case count
    case chainValid = "chain_valid"
    case entries
  }
}

public struct PrismRelaySummary: Codable, Equatable, Sendable {
  public let totalActive: Int
  public let httpCount: Int
  public let socks5Count: Int
  public let profileIds: [String]

  enum CodingKeys: String, CodingKey {
    case totalActive = "total_active"
    case httpCount = "http_count"
    case socks5Count = "socks5_count"
    case profileIds = "profile_ids"
  }
}

public struct PrismEncryptedProfileBundle: Codable, Equatable, Sendable {
  public let alg: String
  public let kdf: String
  public let iterations: Int
  public let profileCount: Int
  public let saltHex: String
  public let ivHex: String
  public let tagHex: String
  public let ciphertextHex: String

  enum CodingKeys: String, CodingKey {
    case alg
    case kdf
    case iterations
    case profileCount = "profile_count"
    case saltHex = "salt_hex"
    case ivHex = "iv_hex"
    case tagHex = "tag_hex"
    case ciphertextHex = "ciphertext_hex"
  }
}

public struct PrismImportEncryptedResult: Codable, Equatable, Sendable {
  public let imported: Bool
  public let importedCount: Int

  enum CodingKeys: String, CodingKey {
    case imported
    case importedCount = "imported_count"
  }
}

public struct PrismExportManifest: Codable, Equatable, Sendable {
  public let schemaVersion: String
  public let profileCount: Int
  public let snapshotCount: Int
  public let captureCount: Int
  public let manifestSha256: String

  enum CodingKeys: String, CodingKey {
    case schemaVersion = "schema_version"
    case profileCount = "profile_count"
    case snapshotCount = "snapshot_count"
    case captureCount = "capture_count"
    case manifestSha256 = "manifest_sha256"
  }
}

public struct PrismAnchorCompatibilityResult: Codable, Equatable, Sendable {
  public let compatible: Bool
  public let anchorFound: Bool
  public let anchorId: String
  public let engineFlavor: String
  public let osFamily: String
  public let notes: String

  enum CodingKeys: String, CodingKey {
    case compatible
    case anchorFound = "anchor_found"
    case anchorId = "anchor_id"
    case engineFlavor = "engine_flavor"
    case osFamily = "os_family"
    case notes
  }
}

public struct PrismProfileNameCheckResult: Codable, Equatable, Sendable {
  public let valid: Bool
  public let available: Bool
  public let normalizedName: String
  public let slug: String
  public let reason: String

  enum CodingKeys: String, CodingKey {
    case valid
    case available
    case normalizedName = "normalized_name"
    case slug
    case reason
  }
}

public struct PrismSnapshotRetentionPlan: Codable, Equatable, Sendable {
  public let profileId: String
  public let totalSnapshots: Int
  public let keepCount: Int
  public let pruneCount: Int
  public let pruneSnapshotIds: [String]

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case totalSnapshots = "total_snapshots"
    case keepCount = "keep_count"
    case pruneCount = "prune_count"
    case pruneSnapshotIds = "prune_snapshot_ids"
  }
}

public struct PrismTagsCatalog: Codable, Equatable, Sendable {
  public let totalProfilesWithMeta: Int
  public let tagCounts: [String: Int]
  public let groupCounts: [String: Int]

  enum CodingKeys: String, CodingKey {
    case totalProfilesWithMeta = "total_profiles_with_meta"
    case tagCounts = "tag_counts"
    case groupCounts = "group_counts"
  }
}

public struct PrismReadinessReport: Codable, Equatable, Sendable {
  public let ready: Bool
  public let auditChainValid: Bool
  public let engineCount: Int
  public let validEngineCount: Int
  public let profileCount: Int
  public let captureCount: Int
  public let anchorCount: Int
  public let issues: [String]

  enum CodingKeys: String, CodingKey {
    case ready
    case auditChainValid = "audit_chain_valid"
    case engineCount = "engine_count"
    case validEngineCount = "valid_engine_count"
    case profileCount = "profile_count"
    case captureCount = "capture_count"
    case anchorCount = "anchor_count"
    case issues
  }
}

public struct PrismProxyValidationResult: Codable, Equatable, Sendable {
  public let valid: Bool
  public let scheme: String
  public let host: String
  public let port: Int
  public let hasAuth: Bool
  public let error: String

  enum CodingKeys: String, CodingKey {
    case valid
    case scheme
    case host
    case port
    case hasAuth = "has_auth"
    case error
  }
}

public struct PrismAnchorStats: Codable, Equatable, Sendable {
  public let totalAnchors: Int
  public let uniqueTimezones: Int
  public let byOsFamily: [String: Int]

  enum CodingKeys: String, CodingKey {
    case totalAnchors = "total_anchors"
    case uniqueTimezones = "unique_timezones"
    case byOsFamily = "by_os_family"
  }
}

public struct PrismFleetQuota: Codable, Equatable, Sendable {
  public let totalProfiles: Int?
  public let maxProfiles: Int?
  public let runningProfiles: Int?
  public let maxRunningProfiles: Int?
  public let activeRelays: Int?
  public let maxActiveRelays: Int?
  public let totalSnapshots: Int?
  public let maxSnapshots: Int?
  public let withinQuota: Bool?
  public let warnings: [String]?

  enum CodingKeys: String, CodingKey {
    case totalProfiles = "total_profiles"
    case maxProfiles = "max_profiles"
    case runningProfiles = "running_profiles"
    case maxRunningProfiles = "max_running_profiles"
    case activeRelays = "active_relays"
    case maxActiveRelays = "max_active_relays"
    case totalSnapshots = "total_snapshots"
    case maxSnapshots = "max_snapshots"
    case withinQuota = "within_quota"
    case warnings
  }
}

public struct PrismAuditLogExport: Codable, Equatable, Sendable {
  public let schemaVersion: String?
  public let exportedAt: String?
  public let count: Int?
  public let totalEntries: Int?
  public let chainValid: Bool?
  public let latestHash: String?
  public let sha256: String?
  public let entries: [PrismAuditLogEntry]?
  public let ndjson: String?

  enum CodingKeys: String, CodingKey {
    case schemaVersion = "schema_version"
    case exportedAt = "exported_at"
    case count
    case totalEntries = "total_entries"
    case chainValid = "chain_valid"
    case latestHash = "latest_hash"
    case sha256
    case entries
    case ndjson
  }
}

public struct PrismProfileDriftItem: Codable, Equatable, Sendable {
  public let profileId: String?
  public let name: String?
  public let anchorId: String?
  public let drifted: Bool?
  public let issues: [String]?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case name
    case anchorId = "anchor_id"
    case drifted
    case issues
  }
}

public struct PrismProfileDriftReport: Codable, Equatable, Sendable {
  public let totalProfiles: Int?
  public let driftedCount: Int?
  public let inSyncCount: Int?
  public let profiles: [PrismProfileDriftItem]?

  enum CodingKeys: String, CodingKey {
    case totalProfiles = "total_profiles"
    case driftedCount = "drifted_count"
    case inSyncCount = "in_sync_count"
    case profiles
  }
}

public struct PrismProxyRotationCandidate: Codable, Equatable, Sendable {
  public let profileId: String?
  public let proxyUrl: String?
  public let reason: String?
  public let currentCount: Int?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case proxyUrl = "proxy_url"
    case reason
    case currentCount = "current_count"
  }
}

public struct PrismProxyRotationPlan: Codable, Equatable, Sendable {
  public let threshold: Int?
  public let totalProxies: Int?
  public let rotationNeededCount: Int?
  public let candidates: [PrismProxyRotationCandidate]?
  public let recommendedProfileIds: [String]?

  enum CodingKeys: String, CodingKey {
    case threshold
    case totalProxies = "total_proxies"
    case rotationNeededCount = "rotation_needed_count"
    case candidates
    case recommendedProfileIds = "recommended_profile_ids"
  }
}

public struct PrismStorageBudgetReport: Codable, Equatable, Sendable {
  public let budgetBytes: Int64?
  public let totalBytes: Int64?
  public let profilesBytes: Int64?
  public let snapshotsBytes: Int64?
  public let auditBytes: Int64?
  public let otherBytes: Int64?
  public let fileCount: Int?
  public let profileCount: Int?
  public let snapshotCount: Int?
  public let utilizationPct: Double?
  public let overBudget: Bool?

  enum CodingKeys: String, CodingKey {
    case budgetBytes = "budget_bytes"
    case totalBytes = "total_bytes"
    case profilesBytes = "profiles_bytes"
    case snapshotsBytes = "snapshots_bytes"
    case auditBytes = "audit_bytes"
    case otherBytes = "other_bytes"
    case fileCount = "file_count"
    case profileCount = "profile_count"
    case snapshotCount = "snapshot_count"
    case utilizationPct = "utilization_pct"
    case overBudget = "over_budget"
  }
}

public struct PrismPreflightCheck: Codable, Equatable, Sendable {
  public let code: String?
  public let severity: String?
  public let message: String?
}

public struct PrismProfilePreflightReport: Codable, Equatable, Sendable {
  public let profileId: String?
  public let profileName: String?
  public let anchorId: String?
  public let engineFlavor: String?
  public let ready: Bool?
  public let anchorFound: Bool?
  public let relayActive: Bool?
  public let engineRegistered: Bool?
  public let blockers: [PrismPreflightCheck]?
  public let warnings: [PrismPreflightCheck]?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case profileName = "profile_name"
    case anchorId = "anchor_id"
    case engineFlavor = "engine_flavor"
    case ready
    case anchorFound = "anchor_found"
    case relayActive = "relay_active"
    case engineRegistered = "engine_registered"
    case blockers
    case warnings
  }
}

public struct PrismFleetHygieneReport: Codable, Equatable, Sendable {
  public let score: Int?
  public let grade: String?
  public let totalProfiles: Int?
  public let validAnchorProfiles: Int?
  public let proxiedProfiles: Int?
  public let auditChainValid: Bool?
  public let recommendations: [String]?

  enum CodingKeys: String, CodingKey {
    case score
    case grade
    case totalProfiles = "total_profiles"
    case validAnchorProfiles = "valid_anchor_profiles"
    case proxiedProfiles = "proxied_profiles"
    case auditChainValid = "audit_chain_valid"
    case recommendations
  }
}

public struct PrismSnapshotFieldChange: Codable, Equatable, Sendable {
  public let field: String?
  public let beforeValue: String?
  public let afterValue: String?

  enum CodingKeys: String, CodingKey {
    case field
    case beforeValue = "before_value"
    case afterValue = "after_value"
  }
}

public struct PrismSnapshotDiffReport: Codable, Equatable, Sendable {
  public let profileId: String?
  public let snapshotAId: String?
  public let snapshotBId: String?
  public let identical: Bool?
  public let changedFields: [String]?
  public let changes: [PrismSnapshotFieldChange]?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case snapshotAId = "snapshot_a_id"
    case snapshotBId = "snapshot_b_id"
    case identical
    case changedFields = "changed_fields"
    case changes
  }
}

public struct PrismAnchorMatrixRow: Codable, Equatable, Sendable {
  public let osFamily: String?
  public let availableAnchors: Int?
  public let boundProfiles: Int?
  public let byGpuVendor: [String: Int]?

  enum CodingKeys: String, CodingKey {
    case osFamily = "os_family"
    case availableAnchors = "available_anchors"
    case boundProfiles = "bound_profiles"
    case byGpuVendor = "by_gpu_vendor"
  }
}

public struct PrismAnchorCoverageMatrix: Codable, Equatable, Sendable {
  public let totalAnchors: Int?
  public let totalActiveProfiles: Int?
  public let boundActiveProfiles: Int?
  public let unboundActiveProfiles: Int?
  public let rows: [PrismAnchorMatrixRow]?

  enum CodingKeys: String, CodingKey {
    case totalAnchors = "total_anchors"
    case totalActiveProfiles = "total_active_profiles"
    case boundActiveProfiles = "bound_active_profiles"
    case unboundActiveProfiles = "unbound_active_profiles"
    case rows
  }
}

public struct PrismAuditVerifyReport: Codable, Equatable, Sendable {
  public let chainValid: Bool?
  public let totalEntries: Int?
  public let firstTimestamp: String?
  public let lastTimestamp: String?
  public let headHash: String?
  public let distinctEventTypes: Int?
  public let eventTypeCounts: [String: Int]?

  enum CodingKeys: String, CodingKey {
    case chainValid = "chain_valid"
    case totalEntries = "total_entries"
    case firstTimestamp = "first_timestamp"
    case lastTimestamp = "last_timestamp"
    case headHash = "head_hash"
    case distinctEventTypes = "distinct_event_types"
    case eventTypeCounts = "event_type_counts"
  }
}

public struct PrismProfileCloneCandidate: Codable, Equatable, Sendable {
  public let cloneIndex: Int?
  public let proposedName: String?
  public let proposedSlug: String?
  public let anchorId: String?
  public let engineFlavor: String?

  enum CodingKeys: String, CodingKey {
    case cloneIndex = "clone_index"
    case proposedName = "proposed_name"
    case proposedSlug = "proposed_slug"
    case anchorId = "anchor_id"
    case engineFlavor = "engine_flavor"
  }
}

public struct PrismProfileClonePlan: Codable, Equatable, Sendable {
  public let sourceProfileId: String?
  public let sourceName: String?
  public let sourceAnchorId: String?
  public let engineFlavor: String?
  public let requestedCount: Int?
  public let plannedCount: Int?
  public let candidates: [PrismProfileCloneCandidate]?
  public let warnings: [String]?

  enum CodingKeys: String, CodingKey {
    case sourceProfileId = "source_profile_id"
    case sourceName = "source_name"
    case sourceAnchorId = "source_anchor_id"
    case engineFlavor = "engine_flavor"
    case requestedCount = "requested_count"
    case plannedCount = "planned_count"
    case candidates
    case warnings
  }
}

public struct PrismProxyRelayHealthItem: Codable, Equatable, Sendable {
  public let profileId: String?
  public let scheme: String?
  public let listenPort: Int?
  public let healthy: Bool?
  public let status: String?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case scheme
    case listenPort = "listen_port"
    case healthy
    case status
  }
}

public struct PrismProxyRelayHealthReport: Codable, Equatable, Sendable {
  public let healthy: Bool?
  public let totalRelays: Int?
  public let healthyRelays: Int?
  public let degradedRelays: Int?
  public let httpRelays: Int?
  public let socks5Relays: Int?
  public let relays: [PrismProxyRelayHealthItem]?
  public let issues: [String]?

  enum CodingKeys: String, CodingKey {
    case healthy
    case totalRelays = "total_relays"
    case healthyRelays = "healthy_relays"
    case degradedRelays = "degraded_relays"
    case httpRelays = "http_relays"
    case socks5Relays = "socks5_relays"
    case relays
    case issues
  }
}

public struct PrismProfileExportPlan: Codable, Equatable, Sendable {
  public let profileId: String?
  public let profileName: String?
  public let anchorId: String?
  public let engineFlavor: String?
  public let includeSnapshots: Bool?
  public let snapshotCount: Int?
  public let tagCount: Int?
  public let hasActiveRelay: Bool?
  public let estimatedPayloadBytes: Int64?
  public let encryptionCipher: String?
  public let kdf: String?
  public let warnings: [String]?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case profileName = "profile_name"
    case anchorId = "anchor_id"
    case engineFlavor = "engine_flavor"
    case includeSnapshots = "include_snapshots"
    case snapshotCount = "snapshot_count"
    case tagCount = "tag_count"
    case hasActiveRelay = "has_active_relay"
    case estimatedPayloadBytes = "estimated_payload_bytes"
    case encryptionCipher = "encryption_cipher"
    case kdf
    case warnings
  }
}

public struct PrismFleetTimelineEvent: Codable, Equatable, Sendable {
  public let index: Int?
  public let timestamp: String?
  public let eventType: String?
  public let detail: String?
  public let hashPrefix: String?

  enum CodingKeys: String, CodingKey {
    case index
    case timestamp
    case eventType = "event_type"
    case detail
    case hashPrefix = "hash_prefix"
  }
}

public struct PrismFleetTimelineReport: Codable, Equatable, Sendable {
  public let totalEvents: Int?
  public let returnedEvents: Int?
  public let limit: Int?
  public let chainValid: Bool?
  public let events: [PrismFleetTimelineEvent]?

  enum CodingKeys: String, CodingKey {
    case totalEvents = "total_events"
    case returnedEvents = "returned_events"
    case limit
    case chainValid = "chain_valid"
    case events
  }
}

public struct PrismProfileHealthFactor: Codable, Equatable, Sendable {
  public let code: String?
  public let delta: Int?
  public let detail: String?
}

public struct PrismProfileHealthScoreReport: Codable, Equatable, Sendable {
  public let profileId: String?
  public let profileName: String?
  public let score: Int?
  public let grade: String?
  public let anchorValid: Bool?
  public let relayActive: Bool?
  public let hasSnapshot: Bool?
  public let engineRegistered: Bool?
  public let factors: [PrismProfileHealthFactor]?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case profileName = "profile_name"
    case score
    case grade
    case anchorValid = "anchor_valid"
    case relayActive = "relay_active"
    case hasSnapshot = "has_snapshot"
    case engineRegistered = "engine_registered"
    case factors
  }
}

public struct PrismCaptureMatrixCell: Codable, Equatable, Sendable {
  public let osFamily: String?
  public let gpuVendor: String?
  public let count: Int?

  enum CodingKeys: String, CodingKey {
    case osFamily = "os_family"
    case gpuVendor = "gpu_vendor"
    case count
  }
}

public struct PrismCaptureMatrixReport: Codable, Equatable, Sendable {
  public let totalCaptures: Int?
  public let osCount: Int?
  public let vendorCount: Int?
  public let byOs: [String: Int]?
  public let byVendor: [String: Int]?
  public let cells: [PrismCaptureMatrixCell]?

  enum CodingKeys: String, CodingKey {
    case totalCaptures = "total_captures"
    case osCount = "os_count"
    case vendorCount = "vendor_count"
    case byOs = "by_os"
    case byVendor = "by_vendor"
    case cells
  }
}

public struct PrismTagMatrixReport: Codable, Equatable, Sendable {
  public let totalActiveProfiles: Int?
  public let taggedProfiles: Int?
  public let untaggedProfiles: Int?
  public let groupCount: Int?
  public let tagCount: Int?
  public let byGroup: [String: Int]?
  public let byTag: [String: Int]?

  enum CodingKeys: String, CodingKey {
    case totalActiveProfiles = "total_active_profiles"
    case taggedProfiles = "tagged_profiles"
    case untaggedProfiles = "untagged_profiles"
    case groupCount = "group_count"
    case tagCount = "tag_count"
    case byGroup = "by_group"
    case byTag = "by_tag"
  }
}

public struct PrismComplianceCheckItem: Codable, Equatable, Sendable {
  public let id: String?
  public let passed: Bool?
  public let detail: String?
}

public struct PrismFleetComplianceReport: Codable, Equatable, Sendable {
  public let compliant: Bool?
  public let totalChecks: Int?
  public let passedChecks: Int?
  public let failedChecks: Int?
  public let checks: [PrismComplianceCheckItem]?

  enum CodingKeys: String, CodingKey {
    case compliant
    case totalChecks = "total_checks"
    case passedChecks = "passed_checks"
    case failedChecks = "failed_checks"
    case checks
  }
}

public struct PrismFleetCapacityReport: Codable, Equatable, Sendable {
  public let activeProfiles: Int?
  public let maxProfiles: Int?
  public let profileHeadroom: Int?
  public let activeRelays: Int?
  public let maxRelays: Int?
  public let relayHeadroom: Int?
  public let totalSnapshots: Int?
  public let totalAnchors: Int?
  public let unusedAnchors: Int?
  public let saturated: Bool?

  enum CodingKeys: String, CodingKey {
    case activeProfiles = "active_profiles"
    case maxProfiles = "max_profiles"
    case profileHeadroom = "profile_headroom"
    case activeRelays = "active_relays"
    case maxRelays = "max_relays"
    case relayHeadroom = "relay_headroom"
    case totalSnapshots = "total_snapshots"
    case totalAnchors = "total_anchors"
    case unusedAnchors = "unused_anchors"
    case saturated
  }
}

public struct PrismEngineFlavorRow: Codable, Equatable, Sendable {
  public let engineFlavor: String?
  public let profileCount: Int?
  public let registeredBinaries: Int?
  public let hasValidBinary: Bool?

  enum CodingKeys: String, CodingKey {
    case engineFlavor = "engine_flavor"
    case profileCount = "profile_count"
    case registeredBinaries = "registered_binaries"
    case hasValidBinary = "has_valid_binary"
  }
}

public struct PrismEngineMatrixReport: Codable, Equatable, Sendable {
  public let totalActiveProfiles: Int?
  public let totalRegisteredEngines: Int?
  public let flavors: [PrismEngineFlavorRow]?

  enum CodingKeys: String, CodingKey {
    case totalActiveProfiles = "total_active_profiles"
    case totalRegisteredEngines = "total_registered_engines"
    case flavors
  }
}

public struct PrismSnapshotSummaryReport: Codable, Equatable, Sendable {
  public let totalActiveProfiles: Int?
  public let profilesWithSnapshots: Int?
  public let profilesWithoutSnapshots: Int?
  public let totalSnapshots: Int?
  public let maxSnapshotsPerProfile: Int?
  public let oldestSnapshotAt: String?
  public let newestSnapshotAt: String?
  public let byProfile: [String: Int]?

  enum CodingKeys: String, CodingKey {
    case totalActiveProfiles = "total_active_profiles"
    case profilesWithSnapshots = "profiles_with_snapshots"
    case profilesWithoutSnapshots = "profiles_without_snapshots"
    case totalSnapshots = "total_snapshots"
    case maxSnapshotsPerProfile = "max_snapshots_per_profile"
    case oldestSnapshotAt = "oldest_snapshot_at"
    case newestSnapshotAt = "newest_snapshot_at"
    case byProfile = "by_profile"
  }
}

public struct PrismVaultStatusReport: Codable, Equatable, Sendable {
  public let status: String?
  public let cipher: String?
  public let kdf: String?
  public let keyBits: Int?
  public let dataDirExists: Bool?
  public let profilesDbPresent: Bool?
  public let auditLogPresent: Bool?
  public let encryptedFileCount: Int?
  public let totalVaultBytes: Int64?

  enum CodingKeys: String, CodingKey {
    case status
    case cipher
    case kdf
    case keyBits = "key_bits"
    case dataDirExists = "data_dir_exists"
    case profilesDbPresent = "profiles_db_present"
    case auditLogPresent = "audit_log_present"
    case encryptedFileCount = "encrypted_file_count"
    case totalVaultBytes = "total_vault_bytes"
  }
}

public struct PrismProfileActivityEvent: Codable, Equatable, Sendable {
  public let timestamp: String?
  public let eventType: String?
  public let detail: String?
  public let hashPrefix: String?

  enum CodingKeys: String, CodingKey {
    case timestamp
    case eventType = "event_type"
    case detail
    case hashPrefix = "hash_prefix"
  }
}

public struct PrismProfileActivityReport: Codable, Equatable, Sendable {
  public let profileId: String?
  public let profileName: String?
  public let totalMatchingEvents: Int?
  public let returnedEvents: Int?
  public let limit: Int?
  public let lastEventAt: String?
  public let events: [PrismProfileActivityEvent]?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case profileName = "profile_name"
    case totalMatchingEvents = "total_matching_events"
    case returnedEvents = "returned_events"
    case limit
    case lastEventAt = "last_event_at"
    case events
  }
}

public struct PrismFleetAlertItem: Codable, Equatable, Sendable {
  public let severity: String?
  public let code: String?
  public let message: String?
  public let profileId: String?

  enum CodingKeys: String, CodingKey {
    case severity
    case code
    case message
    case profileId = "profile_id"
  }
}

public struct PrismFleetAlertsReport: Codable, Equatable, Sendable {
  public let status: String?
  public let totalAlerts: Int?
  public let criticalCount: Int?
  public let warningCount: Int?
  public let infoCount: Int?
  public let alerts: [PrismFleetAlertItem]?

  enum CodingKeys: String, CodingKey {
    case status
    case totalAlerts = "total_alerts"
    case criticalCount = "critical_count"
    case warningCount = "warning_count"
    case infoCount = "info_count"
    case alerts
  }
}

public struct PrismFleetInventoryItem: Codable, Equatable, Sendable {
  public let profileId: String?
  public let name: String?
  public let anchorId: String?
  public let anchorValid: Bool?
  public let engineFlavor: String?
  public let groupName: String?
  public let snapshotCount: Int?
  public let relayActive: Bool?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case name
    case anchorId = "anchor_id"
    case anchorValid = "anchor_valid"
    case engineFlavor = "engine_flavor"
    case groupName = "group_name"
    case snapshotCount = "snapshot_count"
    case relayActive = "relay_active"
  }
}

public struct PrismFleetInventoryReport: Codable, Equatable, Sendable {
  public let totalActiveProfiles: Int?
  public let totalSnapshots: Int?
  public let totalActiveRelays: Int?
  public let totalAnchors: Int?
  public let items: [PrismFleetInventoryItem]?

  enum CodingKeys: String, CodingKey {
    case totalActiveProfiles = "total_active_profiles"
    case totalSnapshots = "total_snapshots"
    case totalActiveRelays = "total_active_relays"
    case totalAnchors = "total_anchors"
    case items
  }
}

public struct PrismOverusedAnchor: Codable, Equatable, Sendable {
  public let anchorId: String?
  public let profileCount: Int?

  enum CodingKeys: String, CodingKey {
    case anchorId = "anchor_id"
    case profileCount = "profile_count"
  }
}

public struct PrismAnchorDiversityReport: Codable, Equatable, Sendable {
  public let activeProfiles: Int?
  public let distinctAnchorsUsed: Int?
  public let distinctOsFamiliesUsed: Int?
  public let maxProfilesOnSameAnchor: Int?
  public let diversityRatio: Double?
  public let collisionsDetected: Bool?
  public let overusedAnchors: [PrismOverusedAnchor]?

  enum CodingKeys: String, CodingKey {
    case activeProfiles = "active_profiles"
    case distinctAnchorsUsed = "distinct_anchors_used"
    case distinctOsFamiliesUsed = "distinct_os_families_used"
    case maxProfilesOnSameAnchor = "max_profiles_on_same_anchor"
    case diversityRatio = "diversity_ratio"
    case collisionsDetected = "collisions_detected"
    case overusedAnchors = "overused_anchors"
  }
}

public struct PrismSecurityControlStatus: Codable, Equatable, Sendable {
  public let id: String?
  public let passed: Bool?
  public let detail: String?
}

public struct PrismSecurityPostureReport: Codable, Equatable, Sendable {
  public let score: Int?
  public let grade: String?
  public let loopbackOnly: Bool?
  public let antiDnsRebinding: Bool?
  public let antiCsrf: Bool?
  public let auditChainValid: Bool?
  public let vaultEncrypted: Bool?
  public let orphanedRelays: Int?
  public let controls: [PrismSecurityControlStatus]?

  enum CodingKeys: String, CodingKey {
    case score
    case grade
    case loopbackOnly = "loopback_only"
    case antiDnsRebinding = "anti_dns_rebinding"
    case antiCsrf = "anti_csrf"
    case auditChainValid = "audit_chain_valid"
    case vaultEncrypted = "vault_encrypted"
    case orphanedRelays = "orphaned_relays"
    case controls
  }
}

public struct PrismSafetyInvariant: Codable, Equatable, Sendable {
  public let id: String?
  public let satisfied: Bool?
  public let detail: String?
}

public struct PrismMemorySafetyAuditReport: Codable, Equatable, Sendable {
  public let status: String?
  public let cppStandard: String?
  public let raiiEnforced: Bool?
  public let werrorClean: Bool?
  public let boundedLimitsOk: Bool?
  public let activeProfiles: Int?
  public let totalSnapshots: Int?
  public let activeRelays: Int?
  public let invariants: [PrismSafetyInvariant]?

  enum CodingKeys: String, CodingKey {
    case status
    case cppStandard = "cpp_standard"
    case raiiEnforced = "raii_enforced"
    case werrorClean = "werror_clean"
    case boundedLimitsOk = "bounded_limits_ok"
    case activeProfiles = "active_profiles"
    case totalSnapshots = "total_snapshots"
    case activeRelays = "active_relays"
    case invariants
  }
}

public struct PrismSystemManifestReport: Codable, Equatable, Sendable {
  public let version: String?
  public let architecture: String?
  public let license: String?
  public let cppStandard: String?
  public let pythonRuntimeDependency: Bool?
  public let jsInjectionEnabled: Bool?
  public let activeProfiles: Int?
  public let totalSnapshots: Int?
  public let activeRelays: Int?
  public let builtinAnchors: Int?
  public let auditChainValid: Bool?

  enum CodingKeys: String, CodingKey {
    case version
    case architecture
    case license
    case cppStandard = "cpp_standard"
    case pythonRuntimeDependency = "python_runtime_dependency"
    case jsInjectionEnabled = "js_injection_enabled"
    case activeProfiles = "active_profiles"
    case totalSnapshots = "total_snapshots"
    case activeRelays = "active_relays"
    case builtinAnchors = "builtin_anchors"
    case auditChainValid = "audit_chain_valid"
  }
}

public struct PrismProxyCoverageAuditReport: Codable, Equatable, Sendable {
  public let totalActiveProfiles: Int?
  public let proxiedProfiles: Int?
  public let directProfiles: Int?
  public let coveragePct: Double?
  public let authenticatedRelays: Int?
  public let unauthenticatedRelays: Int?
  public let unprotectedProfileIds: [String]?

  enum CodingKeys: String, CodingKey {
    case totalActiveProfiles = "total_active_profiles"
    case proxiedProfiles = "proxied_profiles"
    case directProfiles = "direct_profiles"
    case coveragePct = "coverage_pct"
    case authenticatedRelays = "authenticated_relays"
    case unauthenticatedRelays = "unauthenticated_relays"
    case unprotectedProfileIds = "unprotected_profile_ids"
  }
}

public struct PrismFleetScorecardEntry: Codable, Equatable, Sendable {
  public let profileId: String?
  public let name: String?
  public let score: Int?
  public let grade: String?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case name
    case score
    case grade
  }
}

public struct PrismFleetScorecardReport: Codable, Equatable, Sendable {
  public let totalActiveProfiles: Int?
  public let averageScore: Double?
  public let gradeDistribution: [String: Int]?
  public let topProfiles: [PrismFleetScorecardEntry]?
  public let needsAttention: [PrismFleetScorecardEntry]?

  enum CodingKeys: String, CodingKey {
    case totalActiveProfiles = "total_active_profiles"
    case averageScore = "average_score"
    case gradeDistribution = "grade_distribution"
    case topProfiles = "top_profiles"
    case needsAttention = "needs_attention"
  }
}

public struct PrismAnchorOsBucket: Codable, Equatable, Sendable {
  public let osFamily: String?
  public let anchorCount: Int?
  public let sharePct: Double?
  public let distinctGpuRenderers: Int?
  public let sampleAnchorId: String?

  enum CodingKeys: String, CodingKey {
    case osFamily = "os_family"
    case anchorCount = "anchor_count"
    case sharePct = "share_pct"
    case distinctGpuRenderers = "distinct_gpu_renderers"
    case sampleAnchorId = "sample_anchor_id"
  }
}

public struct PrismAnchorOsSummaryReport: Codable, Equatable, Sendable {
  public let totalAnchors: Int?
  public let osFamilies: [PrismAnchorOsBucket]?

  enum CodingKeys: String, CodingKey {
    case totalAnchors = "total_anchors"
    case osFamilies = "os_families"
  }
}

public struct PrismFleetReadinessMatrixReport: Codable, Equatable, Sendable {
  public let totalActiveProfiles: Int?
  public let readyProfiles: Int?
  public let blockedProfiles: Int?
  public let readinessPct: Double?
  public let blockerCounts: [String: Int]?
  public let warningCounts: [String: Int]?
  public let blockedProfileIds: [String]?

  enum CodingKeys: String, CodingKey {
    case totalActiveProfiles = "total_active_profiles"
    case readyProfiles = "ready_profiles"
    case blockedProfiles = "blocked_profiles"
    case readinessPct = "readiness_pct"
    case blockerCounts = "blocker_counts"
    case warningCounts = "warning_counts"
    case blockedProfileIds = "blocked_profile_ids"
  }
}

public struct PrismAuditTimelineStatsReport: Codable, Equatable, Sendable {
  public let totalEntries: Int?
  public let chainValid: Bool?
  public let distinctDays: Int?
  public let distinctEventTypes: Int?
  public let mostFrequentEvent: String?
  public let byDay: [String: Int]?
  public let byEventType: [String: Int]?

  enum CodingKeys: String, CodingKey {
    case totalEntries = "total_entries"
    case chainValid = "chain_valid"
    case distinctDays = "distinct_days"
    case distinctEventTypes = "distinct_event_types"
    case mostFrequentEvent = "most_frequent_event"
    case byDay = "by_day"
    case byEventType = "by_event_type"
  }
}

public struct PrismFleetSyncStatusReport: Codable, Equatable, Sendable {
  public let totalActiveProfiles: Int?
  public let syncedProfiles: Int?
  public let unsyncedProfiles: Int?
  public let syncCoveragePct: Double?
  public let totalSnapshots: Int?
  public let profilesWithSnapshots: Int?
  public let latestSnapshotProfileIds: [String]?
  public let unsyncedProfileIds: [String]?

  enum CodingKeys: String, CodingKey {
    case totalActiveProfiles = "total_active_profiles"
    case syncedProfiles = "synced_profiles"
    case unsyncedProfiles = "unsynced_profiles"
    case syncCoveragePct = "sync_coverage_pct"
    case totalSnapshots = "total_snapshots"
    case profilesWithSnapshots = "profiles_with_snapshots"
    case latestSnapshotProfileIds = "latest_snapshot_profile_ids"
    case unsyncedProfileIds = "unsynced_profile_ids"
  }
}

public struct PrismAnchorGpuBucket: Codable, Equatable, Sendable {
  public let gpuVendor: String?
  public let anchorCount: Int?
  public let sharePct: Double?
  public let distinctOsFamilies: Int?
  public let sampleRenderer: String?
  public let sampleAnchorId: String?

  enum CodingKeys: String, CodingKey {
    case gpuVendor = "gpu_vendor"
    case anchorCount = "anchor_count"
    case sharePct = "share_pct"
    case distinctOsFamilies = "distinct_os_families"
    case sampleRenderer = "sample_renderer"
    case sampleAnchorId = "sample_anchor_id"
  }
}

public struct PrismAnchorGpuSummaryReport: Codable, Equatable, Sendable {
  public let totalAnchors: Int?
  public let distinctVendors: Int?
  public let distinctRenderers: Int?
  public let byVendor: [String: Int]?
  public let gpuVendors: [PrismAnchorGpuBucket]?

  enum CodingKeys: String, CodingKey {
    case totalAnchors = "total_anchors"
    case distinctVendors = "distinct_vendors"
    case distinctRenderers = "distinct_renderers"
    case byVendor = "by_vendor"
    case gpuVendors = "gpu_vendors"
  }
}

public struct PrismProxyProtocolBucket: Codable, Equatable, Sendable {
  public let protocolName: String?
  public let count: Int?
  public let percentage: Double?

  enum CodingKeys: String, CodingKey {
    case protocolName = "protocol"
    case count
    case percentage
  }
}

public struct PrismProxyProtocolSummaryReport: Codable, Equatable, Sendable {
  public let totalProfiles: Int?
  public let profilesWithProxy: Int?
  public let profilesWithoutProxy: Int?
  public let activeRelays: Int?
  public let relayCoveragePct: Double?
  public let byProtocol: [PrismProxyProtocolBucket]?

  enum CodingKeys: String, CodingKey {
    case totalProfiles = "total_profiles"
    case profilesWithProxy = "profiles_with_proxy"
    case profilesWithoutProxy = "profiles_without_proxy"
    case activeRelays = "active_relays"
    case relayCoveragePct = "relay_coverage_pct"
    case byProtocol = "by_protocol"
  }
}

public struct PrismProfileSnapshotAgeEntry: Codable, Equatable, Sendable {
  public let profileId: String?
  public let name: String?
  public let snapshotCount: Int?
  public let latestSnapshotId: String?
  public let status: String?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case name
    case snapshotCount = "snapshot_count"
    case latestSnapshotId = "latest_snapshot_id"
    case status
  }
}

public struct PrismSnapshotAgeReport: Codable, Equatable, Sendable {
  public let totalProfiles: Int?
  public let profilesWithSnapshots: Int?
  public let profilesWithoutSnapshots: Int?
  public let totalSnapshots: Int?
  public let coveragePct: Double?
  public let profiles: [PrismProfileSnapshotAgeEntry]?

  enum CodingKeys: String, CodingKey {
    case totalProfiles = "total_profiles"
    case profilesWithSnapshots = "profiles_with_snapshots"
    case profilesWithoutSnapshots = "profiles_without_snapshots"
    case totalSnapshots = "total_snapshots"
    case coveragePct = "coverage_pct"
    case profiles
  }
}

public struct PrismEngineDistributionBucket: Codable, Equatable, Sendable {
  public let engine: String?
  public let count: Int?
  public let percentage: Double?
}

public struct PrismFleetEngineDistributionReport: Codable, Equatable, Sendable {
  public let totalProfiles: Int?
  public let uniqueEngines: Int?
  public let chromiumCount: Int?
  public let geckoCount: Int?
  public let dominantEngine: String?
  public let byEngine: [PrismEngineDistributionBucket]?

  enum CodingKeys: String, CodingKey {
    case totalProfiles = "total_profiles"
    case uniqueEngines = "unique_engines"
    case chromiumCount = "chromium_count"
    case geckoCount = "gecko_count"
    case dominantEngine = "dominant_engine"
    case byEngine = "by_engine"
  }
}

public struct PrismAnchorLocaleBucket: Codable, Equatable, Sendable {
  public let name: String?
  public let count: Int?
  public let percentage: Double?
}

public struct PrismAnchorLocaleSummaryReport: Codable, Equatable, Sendable {
  public let totalAnchors: Int?
  public let uniqueLocales: Int?
  public let uniqueTimezones: Int?
  public let byLocale: [PrismAnchorLocaleBucket]?
  public let byTimezone: [PrismAnchorLocaleBucket]?

  enum CodingKeys: String, CodingKey {
    case totalAnchors = "total_anchors"
    case uniqueLocales = "unique_locales"
    case uniqueTimezones = "unique_timezones"
    case byLocale = "by_locale"
    case byTimezone = "by_timezone"
  }
}

public struct PrismFleetTagBucket: Codable, Equatable, Sendable {
  public let tag: String?
  public let count: Int?
  public let percentage: Double?
}

public struct PrismFleetTagSummaryReport: Codable, Equatable, Sendable {
  public let totalProfiles: Int?
  public let taggedProfiles: Int?
  public let untaggedProfiles: Int?
  public let uniqueTags: Int?
  public let tagCoveragePct: Double?
  public let topTags: [PrismFleetTagBucket]?

  enum CodingKeys: String, CodingKey {
    case totalProfiles = "total_profiles"
    case taggedProfiles = "tagged_profiles"
    case untaggedProfiles = "untagged_profiles"
    case uniqueTags = "unique_tags"
    case tagCoveragePct = "tag_coverage_pct"
    case topTags = "top_tags"
  }
}

public struct PrismAnchorScreenBucket: Codable, Equatable, Sendable {
  public let label: String?
  public let count: Int?
  public let percentage: Double?
}

public struct PrismAnchorScreenSummaryReport: Codable, Equatable, Sendable {
  public let totalAnchors: Int?
  public let uniqueResolutions: Int?
  public let uniqueDprs: Int?
  public let byResolution: [PrismAnchorScreenBucket]?
  public let byDpr: [PrismAnchorScreenBucket]?

  enum CodingKeys: String, CodingKey {
    case totalAnchors = "total_anchors"
    case uniqueResolutions = "unique_resolutions"
    case uniqueDprs = "unique_dprs"
    case byResolution = "by_resolution"
    case byDpr = "by_dpr"
  }
}

public struct PrismFleetAnchorBucket: Codable, Equatable, Sendable {
  public let anchorId: String?
  public let count: Int?
  public let percentage: Double?

  enum CodingKeys: String, CodingKey {
    case anchorId = "anchor_id"
    case count
    case percentage
  }
}

public struct PrismFleetAnchorCoverageReport: Codable, Equatable, Sendable {
  public let totalProfiles: Int?
  public let profilesWithValidAnchor: Int?
  public let profilesWithMissingAnchor: Int?
  public let uniqueAnchorsUsed: Int?
  public let catalogAnchorCount: Int?
  public let validCoveragePct: Double?
  public let topAnchors: [PrismFleetAnchorBucket]?

  enum CodingKeys: String, CodingKey {
    case totalProfiles = "total_profiles"
    case profilesWithValidAnchor = "profiles_with_valid_anchor"
    case profilesWithMissingAnchor = "profiles_with_missing_anchor"
    case uniqueAnchorsUsed = "unique_anchors_used"
    case catalogAnchorCount = "catalog_anchor_count"
    case validCoveragePct = "valid_coverage_pct"
    case topAnchors = "top_anchors"
  }
}

public struct PrismAuditActorBucket: Codable, Equatable, Sendable {
  public let name: String?
  public let count: Int?
  public let percentage: Double?
}

public struct PrismAuditActorSummaryReport: Codable, Equatable, Sendable {
  public let totalEvents: Int?
  public let uniqueActors: Int?
  public let uniqueActions: Int?
  public let byActor: [PrismAuditActorBucket]?
  public let byAction: [PrismAuditActorBucket]?

  enum CodingKeys: String, CodingKey {
    case totalEvents = "total_events"
    case uniqueActors = "unique_actors"
    case uniqueActions = "unique_actions"
    case byActor = "by_actor"
    case byAction = "by_action"
  }
}

public struct PrismProfileProxyHealthEntry: Codable, Equatable, Sendable {
  public let profileId: String?
  public let name: String?
  public let hasProxy: Bool?
  public let relayActive: Bool?
  public let status: String?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case name
    case hasProxy = "has_proxy"
    case relayActive = "relay_active"
    case status
  }
}

public struct PrismFleetProxyHealthReport: Codable, Equatable, Sendable {
  public let totalProfiles: Int?
  public let profilesWithProxy: Int?
  public let profilesWithActiveRelay: Int?
  public let profilesWithInactiveRelay: Int?
  public let directProfiles: Int?
  public let activeRelayCoveragePct: Double?
  public let profiles: [PrismProfileProxyHealthEntry]?

  enum CodingKeys: String, CodingKey {
    case totalProfiles = "total_profiles"
    case profilesWithProxy = "profiles_with_proxy"
    case profilesWithActiveRelay = "profiles_with_active_relay"
    case profilesWithInactiveRelay = "profiles_with_inactive_relay"
    case directProfiles = "direct_profiles"
    case activeRelayCoveragePct = "active_relay_coverage_pct"
    case profiles
  }
}

public struct PrismAnchorCpuBucket: Codable, Equatable, Sendable {
  public let label: String?
  public let count: Int?
  public let percentage: Double?
}

public struct PrismAnchorCpuSummaryReport: Codable, Equatable, Sendable {
  public let totalAnchors: Int?
  public let uniqueCoreCounts: Int?
  public let uniqueMemoryGb: Int?
  public let byCores: [PrismAnchorCpuBucket]?
  public let byMemoryGb: [PrismAnchorCpuBucket]?

  enum CodingKeys: String, CodingKey {
    case totalAnchors = "total_anchors"
    case uniqueCoreCounts = "unique_core_counts"
    case uniqueMemoryGb = "unique_memory_gb"
    case byCores = "by_cores"
    case byMemoryGb = "by_memory_gb"
  }
}

public struct PrismFleetOsBucket: Codable, Equatable, Sendable {
  public let osFamily: String?
  public let count: Int?
  public let percentage: Double?

  enum CodingKeys: String, CodingKey {
    case osFamily = "os_family"
    case count
    case percentage
  }
}

public struct PrismFleetOsDistributionReport: Codable, Equatable, Sendable {
  public let totalProfiles: Int?
  public let resolvedProfiles: Int?
  public let unresolvedProfiles: Int?
  public let uniqueOsFamilies: Int?
  public let dominantOs: String?
  public let byOs: [PrismFleetOsBucket]?

  enum CodingKeys: String, CodingKey {
    case totalProfiles = "total_profiles"
    case resolvedProfiles = "resolved_profiles"
    case unresolvedProfiles = "unresolved_profiles"
    case uniqueOsFamilies = "unique_os_families"
    case dominantOs = "dominant_os"
    case byOs = "by_os"
  }
}

public struct PrismCaptureOsBucket: Codable, Equatable, Sendable {
  public let osFamily: String?
  public let count: Int?
  public let percentage: Double?

  enum CodingKeys: String, CodingKey {
    case osFamily = "os_family"
    case count
    case percentage
  }
}

public struct PrismCaptureOsBreakdownReport: Codable, Equatable, Sendable {
  public let totalBuiltinCaptures: Int?
  public let uniqueOsFamilies: Int?
  public let byOs: [PrismCaptureOsBucket]?

  enum CodingKeys: String, CodingKey {
    case totalBuiltinCaptures = "total_builtin_captures"
    case uniqueOsFamilies = "unique_os_families"
    case byOs = "by_os"
  }
}

public struct PrismFleetHealthBucket: Codable, Equatable, Sendable {
  public let status: String?
  public let count: Int?
  public let percentage: Double?
}

public struct PrismFleetHealthSummaryReport: Codable, Equatable, Sendable {
  public let totalProfiles: Int?
  public let healthyProfiles: Int?
  public let warningProfiles: Int?
  public let criticalProfiles: Int?
  public let averageHealthScore: Double?
  public let fleetGrade: String?
  public let statusBuckets: [PrismFleetHealthBucket]?

  enum CodingKeys: String, CodingKey {
    case totalProfiles = "total_profiles"
    case healthyProfiles = "healthy_profiles"
    case warningProfiles = "warning_profiles"
    case criticalProfiles = "critical_profiles"
    case averageHealthScore = "average_health_score"
    case fleetGrade = "fleet_grade"
    case statusBuckets = "status_buckets"
  }
}

public struct PrismVaultKeyStatusReport: Codable, Equatable, Sendable {
  public let cipherSuite: String?
  public let kdf: String?
  public let keyBits: Int?
  public let nonceBits: Int?
  public let tagBits: Int?
  public let profileCount: Int?
  public let snapshotCount: Int?
  public let dataDirReady: Bool?
  public let zeroKnowledgeEnforced: Bool?

  enum CodingKeys: String, CodingKey {
    case cipherSuite = "cipher_suite"
    case kdf
    case keyBits = "key_bits"
    case nonceBits = "nonce_bits"
    case tagBits = "tag_bits"
    case profileCount = "profile_count"
    case snapshotCount = "snapshot_count"
    case dataDirReady = "data_dir_ready"
    case zeroKnowledgeEnforced = "zero_knowledge_enforced"
  }
}

public struct PrismProfilePolicyAuditEntry: Codable, Equatable, Sendable {
  public let profileId: String?
  public let name: String?
  public let compliant: Bool?
  public let findingCount: Int?
  public let findings: [String]?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case name
    case compliant
    case findingCount = "finding_count"
    case findings
  }
}

public struct PrismFleetPolicyAuditReport: Codable, Equatable, Sendable {
  public let totalProfiles: Int?
  public let compliantProfiles: Int?
  public let nonCompliantProfiles: Int?
  public let compliancePct: Double?
  public let totalFindings: Int?
  public let profiles: [PrismProfilePolicyAuditEntry]?

  enum CodingKeys: String, CodingKey {
    case totalProfiles = "total_profiles"
    case compliantProfiles = "compliant_profiles"
    case nonCompliantProfiles = "non_compliant_profiles"
    case compliancePct = "compliance_pct"
    case totalFindings = "total_findings"
    case profiles
  }
}

public struct PrismRelayStatusItem: Codable, Equatable, Sendable {
  public let profileId: String?
  public let scheme: String?
  public let active: Bool?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case scheme
    case active
  }
}

public struct PrismRelayLatencySummaryReport: Codable, Equatable, Sendable {
  public let totalConfiguredRelays: Int?
  public let activeRelays: Int?
  public let inactiveRelays: Int?
  public let httpRelays: Int?
  public let socks5Relays: Int?
  public let readyRatioPct: Double?
  public let relays: [PrismRelayStatusItem]?

  enum CodingKeys: String, CodingKey {
    case totalConfiguredRelays = "total_configured_relays"
    case activeRelays = "active_relays"
    case inactiveRelays = "inactive_relays"
    case httpRelays = "http_relays"
    case socks5Relays = "socks5_relays"
    case readyRatioPct = "ready_ratio_pct"
    case relays
  }
}

public struct PrismFleetSnapshotCoverageReport: Codable, Equatable, Sendable {
  public let totalProfiles: Int?
  public let coveredProfiles: Int?
  public let uncoveredProfiles: Int?
  public let totalSnapshots: Int?
  public let avgSnapshotsPerProfile: Double?
  public let coveragePct: Double?
  public let uncoveredProfileIds: [String]?

  enum CodingKeys: String, CodingKey {
    case totalProfiles = "total_profiles"
    case coveredProfiles = "covered_profiles"
    case uncoveredProfiles = "uncovered_profiles"
    case totalSnapshots = "total_snapshots"
    case avgSnapshotsPerProfile = "avg_snapshots_per_profile"
    case coveragePct = "coverage_pct"
    case uncoveredProfileIds = "uncovered_profile_ids"
  }
}

public struct PrismEnginePatchSummaryReport: Codable, Equatable, Sendable {
  public let chromiumPatches: Int?
  public let geckoPatches: Int?
  public let totalPatches: Int?
  public let chromiumSeriesPresent: Bool?
  public let geckoSeriesPresent: Bool?

  enum CodingKeys: String, CodingKey {
    case chromiumPatches = "chromium_patches"
    case geckoPatches = "gecko_patches"
    case totalPatches = "total_patches"
    case chromiumSeriesPresent = "chromium_series_present"
    case geckoSeriesPresent = "gecko_series_present"
  }
}

public struct PrismFleetAuditDigestReport: Codable, Equatable, Sendable {
  public let totalEvents: Int?
  public let chainValid: Bool?
  public let latestHash: String?
  public let uniqueActions: Int?
  public let uniqueProfilesReferenced: Int?
  public let eventsPerProfileAvg: Double?

  enum CodingKeys: String, CodingKey {
    case totalEvents = "total_events"
    case chainValid = "chain_valid"
    case latestHash = "latest_hash"
    case uniqueActions = "unique_actions"
    case uniqueProfilesReferenced = "unique_profiles_referenced"
    case eventsPerProfileAvg = "events_per_profile_avg"
  }
}

public struct PrismAnchorPlatformCell: Codable, Equatable, Sendable {
  public let osFamily: String?
  public let backend: String?
  public let count: Int?
  public let percentage: Double?

  enum CodingKeys: String, CodingKey {
    case osFamily = "os_family"
    case backend
    case count
    case percentage
  }
}

public struct PrismAnchorPlatformMatrixReport: Codable, Equatable, Sendable {
  public let totalAnchors: Int?
  public let uniquePairs: Int?
  public let cells: [PrismAnchorPlatformCell]?

  enum CodingKeys: String, CodingKey {
    case totalAnchors = "total_anchors"
    case uniquePairs = "unique_pairs"
    case cells
  }
}

public struct PrismOsFontPackEntry: Codable, Equatable, Sendable {
  public let osFamily: String?
  public let packName: String?
  public let expectedCoreFonts: Int?
  public let presentOnDisk: Bool?
  public let status: String?

  enum CodingKeys: String, CodingKey {
    case osFamily = "os_family"
    case packName = "pack_name"
    case expectedCoreFonts = "expected_core_fonts"
    case presentOnDisk = "present_on_disk"
    case status
  }
}

public struct PrismBundledFontRegistryStatusReport: Codable, Equatable, Sendable {
  public let fontRootPresent: Bool?
  public let osFamiliesSupported: Int?
  public let packsPresentOnDisk: Int?
  public let totalExpectedFonts: Int?
  public let crossOsIsolationEnforced: Bool?
  public let registeredPacks: [PrismOsFontPackEntry]?

  enum CodingKeys: String, CodingKey {
    case fontRootPresent = "font_root_present"
    case osFamiliesSupported = "os_families_supported"
    case packsPresentOnDisk = "packs_present_on_disk"
    case totalExpectedFonts = "total_expected_fonts"
    case crossOsIsolationEnforced = "cross_os_isolation_enforced"
    case registeredPacks = "registered_packs"
  }
}

public struct PrismPortableKeyStatusReport: Codable, Equatable, Sendable {
  public let portableKeyVersion: String?
  public let keyDerivation: String?
  public let cipher: String?
  public let machineBindingDisabled: Bool?
  public let crossDeviceSyncCompatible: Bool?
  public let totalProfiles: Int?
  public let portableReadyProfiles: Int?
  public let portableReadinessPct: Double?

  enum CodingKeys: String, CodingKey {
    case portableKeyVersion = "portable_key_version"
    case keyDerivation = "key_derivation"
    case cipher
    case machineBindingDisabled = "machine_binding_disabled"
    case crossDeviceSyncCompatible = "cross_device_sync_compatible"
    case totalProfiles = "total_profiles"
    case portableReadyProfiles = "portable_ready_profiles"
    case portableReadinessPct = "portable_readiness_pct"
  }
}

public struct PrismRfpIsolationStatusReport: Codable, Equatable, Sendable {
  public let firstPartyIsolationEnforced: Bool?
  public let letterboxingEnabled: Bool?
  public let letterboxStepX: Int?
  public let letterboxStepY: Int?
  public let rafTimingCoarsened: Bool?
  public let crossOsFontIsolation: Bool?
  public let totalProfiles: Int?
  public let isolatedProfiles: Int?
  public let isolationCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case firstPartyIsolationEnforced = "first_party_isolation_enforced"
    case letterboxingEnabled = "letterboxing_enabled"
    case letterboxStepX = "letterbox_step_x"
    case letterboxStepY = "letterbox_step_y"
    case rafTimingCoarsened = "raf_timing_coarsened"
    case crossOsFontIsolation = "cross_os_font_isolation"
    case totalProfiles = "total_profiles"
    case isolatedProfiles = "isolated_profiles"
    case isolationCoveragePct = "isolation_coverage_pct"
  }
}

public struct PrismRelayPoolDiagnosticsReport: Codable, Equatable, Sendable {
  public let totalProfiles: Int?
  public let proxyBoundProfiles: Int?
  public let directProfiles: Int?
  public let activeRelays: Int?
  public let loopbackOnlyBind: Bool?
  public let dnsLeakGuardEnforced: Bool?
  public let proxyCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case totalProfiles = "total_profiles"
    case proxyBoundProfiles = "proxy_bound_profiles"
    case directProfiles = "direct_profiles"
    case activeRelays = "active_relays"
    case loopbackOnlyBind = "loopback_only_bind"
    case dnsLeakGuardEnforced = "dns_leak_guard_enforced"
    case proxyCoveragePct = "proxy_coverage_pct"
  }
}

public struct PrismCookieIsolationAuditReport: Codable, Equatable, Sendable {
  public let perProfileDbPartitioned: Bool?
  public let firstPartyCookieJarEnforced: Bool?
  public let portableCookieKeyWrapped: Bool?
  public let totalProfiles: Int?
  public let isolatedCookieJars: Int?
  public let isolationCompliancePct: Double?

  enum CodingKeys: String, CodingKey {
    case perProfileDbPartitioned = "per_profile_db_partitioned"
    case firstPartyCookieJarEnforced = "first_party_cookie_jar_enforced"
    case portableCookieKeyWrapped = "portable_cookie_key_wrapped"
    case totalProfiles = "total_profiles"
    case isolatedCookieJars = "isolated_cookie_jars"
    case isolationCompliancePct = "isolation_compliance_pct"
  }
}

public struct PrismVaultRotationPlanReport: Codable, Equatable, Sendable {
  public let activeCipher: String?
  public let activeKdf: String?
  public let zeroDowntimeSupported: Bool?
  public let totalProfiles: Int?
  public let totalSnapshots: Int?
  public let recommendedBatchSize: Int?
  public let estimatedBatches: Int?

  enum CodingKeys: String, CodingKey {
    case activeCipher = "active_cipher"
    case activeKdf = "active_kdf"
    case zeroDowntimeSupported = "zero_downtime_supported"
    case totalProfiles = "total_profiles"
    case totalSnapshots = "total_snapshots"
    case recommendedBatchSize = "recommended_batch_size"
    case estimatedBatches = "estimated_batches"
  }
}

public struct PrismDnsPartitionAuditReport: Codable, Equatable, Sendable {
  public let perProfileDnsCacheIsolated: Bool?
  public let proxyTunnelDnsEnforced: Bool?
  public let hostOsDnsFallbackDisabled: Bool?
  public let totalProfiles: Int?
  public let proxyTunneledProfiles: Int?
  public let activeRelays: Int?
  public let dnsIsolationCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case perProfileDnsCacheIsolated = "per_profile_dns_cache_isolated"
    case proxyTunnelDnsEnforced = "proxy_tunnel_dns_enforced"
    case hostOsDnsFallbackDisabled = "host_os_dns_fallback_disabled"
    case totalProfiles = "total_profiles"
    case proxyTunneledProfiles = "proxy_tunneled_profiles"
    case activeRelays = "active_relays"
    case dnsIsolationCoveragePct = "dns_isolation_coverage_pct"
  }
}

public struct PrismShaderCoherenceStatusReport: Codable, Equatable, Sendable {
  public let webgl2PrecisionAnchored: Bool?
  public let canvasWarmupDeterministic: Bool?
  public let webaudioFftFloorEnforced: Bool?
  public let totalAnchors: Int?
  public let d3d11Anchors: Int?
  public let metalAnchors: Int?
  public let vulkanAnchors: Int?
  public let openglAnchors: Int?
  public let totalProfiles: Int?

  enum CodingKeys: String, CodingKey {
    case webgl2PrecisionAnchored = "webgl2_precision_anchored"
    case canvasWarmupDeterministic = "canvas_warmup_deterministic"
    case webaudioFftFloorEnforced = "webaudio_fft_floor_enforced"
    case totalAnchors = "total_anchors"
    case d3d11Anchors = "d3d11_anchors"
    case metalAnchors = "metal_anchors"
    case vulkanAnchors = "vulkan_anchors"
    case openglAnchors = "opengl_anchors"
    case totalProfiles = "total_profiles"
  }
}

public struct PrismStoragePartitionAuditReport: Codable, Equatable, Sendable {
  public let fpiStorageKeyEnforced: Bool?
  public let broadcastChannelIsolated: Bool?
  public let sharedWorkerIsolated: Bool?
  public let webLocksIsolated: Bool?
  public let quotaGibBucketingEnabled: Bool?
  public let totalProfiles: Int?
  public let partitionedProfiles: Int?
  public let partitionCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case fpiStorageKeyEnforced = "fpi_storage_key_enforced"
    case broadcastChannelIsolated = "broadcast_channel_isolated"
    case sharedWorkerIsolated = "shared_worker_isolated"
    case webLocksIsolated = "web_locks_isolated"
    case quotaGibBucketingEnabled = "quota_gib_bucketing_enabled"
    case totalProfiles = "total_profiles"
    case partitionedProfiles = "partitioned_profiles"
    case partitionCoveragePct = "partition_coverage_pct"
  }
}

public struct PrismTlsPartitionStatusReport: Codable, Equatable, Sendable {
  public let sessionTicketFpiIsolated: Bool?
  public let ocspCacheIsolated: Bool?
  public let clientCertCacheIsolated: Bool?
  public let quicCoalescingIsolated: Bool?
  public let totalProfiles: Int?
  public let activeRelays: Int?
  public let tlsIsolationCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case sessionTicketFpiIsolated = "session_ticket_fpi_isolated"
    case ocspCacheIsolated = "ocsp_cache_isolated"
    case clientCertCacheIsolated = "client_cert_cache_isolated"
    case quicCoalescingIsolated = "quic_coalescing_isolated"
    case totalProfiles = "total_profiles"
    case activeRelays = "active_relays"
    case tlsIsolationCoveragePct = "tls_isolation_coverage_pct"
  }
}

public struct PrismNetworkHeaderCoherenceReport: Codable, Equatable, Sendable {
  public let acceptLanguageRfpNormalized: Bool?
  public let refererStrictTrimmed: Bool?
  public let clientHintsOsCoherent: Bool?
  public let websocketSseFpiIsolated: Bool?
  public let totalProfiles: Int?
  public let coherentProfiles: Int?
  public let coherenceCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case acceptLanguageRfpNormalized = "accept_language_rfp_normalized"
    case refererStrictTrimmed = "referer_strict_trimmed"
    case clientHintsOsCoherent = "client_hints_os_coherent"
    case websocketSseFpiIsolated = "websocket_sse_fpi_isolated"
    case totalProfiles = "total_profiles"
    case coherentProfiles = "coherent_profiles"
    case coherenceCoveragePct = "coherence_coverage_pct"
  }
}

public struct PrismMediaSurfaceIsolationReport: Codable, Equatable, Sendable {
  public let audioSinkidIsolated: Bool?
  public let batteryVibrationSuppressed: Bool?
  public let wakeLockEyedropperGuarded: Bool?
  public let webrtcRtpOrderAnchored: Bool?
  public let totalProfiles: Int?
  public let isolatedProfiles: Int?
  public let isolationCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case audioSinkidIsolated = "audio_sinkid_isolated"
    case batteryVibrationSuppressed = "battery_vibration_suppressed"
    case wakeLockEyedropperGuarded = "wake_lock_eyedropper_guarded"
    case webrtcRtpOrderAnchored = "webrtc_rtp_order_anchored"
    case totalProfiles = "total_profiles"
    case isolatedProfiles = "isolated_profiles"
    case isolationCoveragePct = "isolation_coverage_pct"
  }
}

public struct PrismCanvasWebGpuCoherenceReport: Codable, Equatable, Sendable {
  public let colorSpaceAnchored: Bool?
  public let pngFilterDeterministic: Bool?
  public let webgpuTimestampCoarsened: Bool?
  public let webgpuTimestampBucketUs: Int?
  public let preferredCanvasFormatAnchored: Bool?
  public let totalProfiles: Int?
  public let coherentProfiles: Int?
  public let coherenceCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case colorSpaceAnchored = "color_space_anchored"
    case pngFilterDeterministic = "png_filter_deterministic"
    case webgpuTimestampCoarsened = "webgpu_timestamp_coarsened"
    case webgpuTimestampBucketUs = "webgpu_timestamp_bucket_us"
    case preferredCanvasFormatAnchored = "preferred_canvas_format_anchored"
    case totalProfiles = "total_profiles"
    case coherentProfiles = "coherent_profiles"
    case coherenceCoveragePct = "coherence_coverage_pct"
  }
}

public struct PrismVaultZeroKnowledgeAuditReport: Codable, Equatable, Sendable {
  public let cipher: String?
  public let kdf: String?
  public let zeroPlaintextAtRest: Bool?
  public let localKeyCustodyOnly: Bool?
  public let aeadTagVerified: Bool?
  public let auditedProfiles: Int?
  public let auditedSnapshots: Int?
  public let complianceScorePct: Double?

  enum CodingKeys: String, CodingKey {
    case cipher
    case kdf
    case zeroPlaintextAtRest = "zero_plaintext_at_rest"
    case localKeyCustodyOnly = "local_key_custody_only"
    case aeadTagVerified = "aead_tag_verified"
    case auditedProfiles = "audited_profiles"
    case auditedSnapshots = "audited_snapshots"
    case complianceScorePct = "compliance_score_pct"
  }
}

public struct PrismWebRtcLeakAuditReport: Codable, Equatable, Sendable {
  public let privateLanIpBlocked: Bool?
  public let mdnsLocalHostStripped: Bool?
  public let ephemeralIceUfragEnforced: Bool?
  public let totalProfiles: Int?
  public let proxyProtectedProfiles: Int?
  public let activeRelays: Int?
  public let leakProtectionPct: Double?

  enum CodingKeys: String, CodingKey {
    case privateLanIpBlocked = "private_lan_ip_blocked"
    case mdnsLocalHostStripped = "mdns_local_host_stripped"
    case ephemeralIceUfragEnforced = "ephemeral_ice_ufrag_enforced"
    case totalProfiles = "total_profiles"
    case proxyProtectedProfiles = "proxy_protected_profiles"
    case activeRelays = "active_relays"
    case leakProtectionPct = "leak_protection_pct"
  }
}

public struct PrismLocaleSensorCoherenceReport: Codable, Equatable, Sendable {
  public let bcp47TimezoneCoherent: Bool?
  public let desktopTouchPointsClamped: Bool?
  public let desktopMotionSensorsBlocked: Bool?
  public let mediaDeviceLabelsMasked: Bool?
  public let totalProfiles: Int?
  public let coherentProfiles: Int?
  public let coherenceCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case bcp47TimezoneCoherent = "bcp47_timezone_coherent"
    case desktopTouchPointsClamped = "desktop_touch_points_clamped"
    case desktopMotionSensorsBlocked = "desktop_motion_sensors_blocked"
    case mediaDeviceLabelsMasked = "media_device_labels_masked"
    case totalProfiles = "total_profiles"
    case coherentProfiles = "coherent_profiles"
    case coherenceCoveragePct = "coherence_coverage_pct"
  }
}

public struct PrismWebCodecsPeripheralGuardReport: Codable, Equatable, Sendable {
  public let webcodecsConcurrencyClamped: Bool?
  public let maxConcurrentDecoders: Int?
  public let peripheralApisBlockedByDefault: Bool?
  public let bluetoothDiscoverySuppressed: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case webcodecsConcurrencyClamped = "webcodecs_concurrency_clamped"
    case maxConcurrentDecoders = "max_concurrent_decoders"
    case peripheralApisBlockedByDefault = "peripheral_apis_blocked_by_default"
    case bluetoothDiscoverySuppressed = "bluetooth_discovery_suppressed"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardCoveragePct = "guard_coverage_pct"
  }
}

public struct PrismFpiNetworkSummaryReport: Codable, Equatable, Sendable {
  public let dnsPrefetchIsolated: Bool?
  public let http3GreaseCoherent: Bool?
  public let cspReportingPartitioned: Bool?
  public let adTopicsSuppressed: Bool?
  public let storageAccessStrict: Bool?
  public let totalProfiles: Int?
  public let activeRelays: Int?
  public let fpiCompliancePct: Double?

  enum CodingKeys: String, CodingKey {
    case dnsPrefetchIsolated = "dns_prefetch_isolated"
    case http3GreaseCoherent = "http3_grease_coherent"
    case cspReportingPartitioned = "csp_reporting_partitioned"
    case adTopicsSuppressed = "ad_topics_suppressed"
    case storageAccessStrict = "storage_access_strict"
    case totalProfiles = "total_profiles"
    case activeRelays = "active_relays"
    case fpiCompliancePct = "fpi_compliance_pct"
  }
}

public struct PrismTimingPrecisionAuditReport: Codable, Equatable, Sendable {
  public let timerCoarseningEnabled: Bool?
  public let performanceNowResolutionUs: Int?
  public let sharedArrayBufferIsolated: Bool?
  public let deterministicJitterPerProfile: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let coveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case timerCoarseningEnabled = "timer_coarsening_enabled"
    case performanceNowResolutionUs = "performance_now_resolution_us"
    case sharedArrayBufferIsolated = "shared_array_buffer_isolated"
    case deterministicJitterPerProfile = "deterministic_jitter_per_profile"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case coveragePct = "coverage_pct"
  }
}

public struct PrismRelayCircuitIsolationReport: Codable, Equatable, Sendable {
  public let perProfileCircuitIsolation: Bool?
  public let credentialRedactionEnforced: Bool?
  public let totalProfiles: Int?
  public let relayBackedProfiles: Int?
  public let directProfiles: Int?
  public let isolatedCircuits: Int?
  public let isolationCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case perProfileCircuitIsolation = "per_profile_circuit_isolation"
    case credentialRedactionEnforced = "credential_redaction_enforced"
    case totalProfiles = "total_profiles"
    case relayBackedProfiles = "relay_backed_profiles"
    case directProfiles = "direct_profiles"
    case isolatedCircuits = "isolated_circuits"
    case isolationCoveragePct = "isolation_coverage_pct"
  }
}

public struct PrismChipsBounceIsolationReport: Codable, Equatable, Sendable {
  public let chipsPartitionedCookiesEnforced: Bool?
  public let bounceTrackingPurgeEnabled: Bool?
  public let storageBucketsIsolated: Bool?
  public let totalProfiles: Int?
  public let protectedProfiles: Int?
  public let protectionCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case chipsPartitionedCookiesEnforced = "chips_partitioned_cookies_enforced"
    case bounceTrackingPurgeEnabled = "bounce_tracking_purge_enabled"
    case storageBucketsIsolated = "storage_buckets_isolated"
    case totalProfiles = "total_profiles"
    case protectedProfiles = "protected_profiles"
    case protectionCoveragePct = "protection_coverage_pct"
  }
}

public struct PrismVaultKdfIntegrityReport: Codable, Equatable, Sendable {
  public let aes256GcmEnforced: Bool?
  public let portableProfileKeyIsolated: Bool?
  public let zeroPlaintextLeakage: Bool?
  public let kdfMinIterations: Int?
  public let totalProfiles: Int?
  public let encryptedProfiles: Int?
  public let integrityCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case aes256GcmEnforced = "aes_256_gcm_enforced"
    case portableProfileKeyIsolated = "portable_profile_key_isolated"
    case zeroPlaintextLeakage = "zero_plaintext_leakage"
    case kdfMinIterations = "kdf_min_iterations"
    case totalProfiles = "total_profiles"
    case encryptedProfiles = "encrypted_profiles"
    case integrityCoveragePct = "integrity_coverage_pct"
  }
}

public struct PrismFontSubframeCoherenceReport: Codable, Equatable, Sendable {
  public let osBundledFontsEnforced: Bool?
  public let maxExposedFonts: Int?
  public let subframeCommitCoarsened: Bool?
  public let offscreenCanvasSeeded: Bool?
  public let totalProfiles: Int?
  public let coherentProfiles: Int?
  public let coherencePct: Double?

  enum CodingKeys: String, CodingKey {
    case osBundledFontsEnforced = "os_bundled_fonts_enforced"
    case maxExposedFonts = "max_exposed_fonts"
    case subframeCommitCoarsened = "subframe_commit_coarsened"
    case offscreenCanvasSeeded = "offscreen_canvas_seeded"
    case totalProfiles = "total_profiles"
    case coherentProfiles = "coherent_profiles"
    case coherencePct = "coherence_pct"
  }
}

public struct PrismNetworkEchAlpsStatusReport: Codable, Equatable, Sendable {
  public let echConfigPartitioned: Bool?
  public let tlsAlpsCoherent: Bool?
  public let earlyHints103Isolated: Bool?
  public let nelReportingSuppressed: Bool?
  public let totalProfiles: Int?
  public let isolatedProfiles: Int?
  public let isolationPct: Double?

  enum CodingKeys: String, CodingKey {
    case echConfigPartitioned = "ech_config_partitioned"
    case tlsAlpsCoherent = "tls_alps_coherent"
    case earlyHints103Isolated = "early_hints_103_isolated"
    case nelReportingSuppressed = "nel_reporting_suppressed"
    case totalProfiles = "total_profiles"
    case isolatedProfiles = "isolated_profiles"
    case isolationPct = "isolation_pct"
  }
}

public struct PrismAudioWebAuthnGuardReport: Codable, Equatable, Sendable {
  public let biquadCoeffDeterministic: Bool?
  public let compressorReductionClamped: Bool?
  public let webauthnPrfIsolated: Bool?
  public let mediaSessionCoarsened: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case biquadCoeffDeterministic = "biquad_coeff_deterministic"
    case compressorReductionClamped = "compressor_reduction_clamped"
    case webauthnPrfIsolated = "webauthn_prf_isolated"
    case mediaSessionCoarsened = "media_session_coarsened"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardCoveragePct = "guard_coverage_pct"
  }
}

public struct PrismCookieStoreSyncIsolationReport: Codable, Equatable, Sendable {
  public let cookieStoreFpiEnforced: Bool?
  public let backgroundSyncIsolated: Bool?
  public let pushSubscriptionPartitioned: Bool?
  public let dohBootstrapIsolated: Bool?
  public let totalProfiles: Int?
  public let isolatedProfiles: Int?
  public let isolationCoveragePct: Double?

  enum CodingKeys: String, CodingKey {
    case cookieStoreFpiEnforced = "cookie_store_fpi_enforced"
    case backgroundSyncIsolated = "background_sync_isolated"
    case pushSubscriptionPartitioned = "push_subscription_partitioned"
    case dohBootstrapIsolated = "doh_bootstrap_isolated"
    case totalProfiles = "total_profiles"
    case isolatedProfiles = "isolated_profiles"
    case isolationCoveragePct = "isolation_coverage_pct"
  }
}

public struct PrismWebgpuPipelineIsolationReport: Codable, Equatable, Sendable {
  public let pipelineCachePartitioned: Bool?
  public let wgslF32Deterministic: Bool?
  public let shaderWarmupIsolated: Bool?
  public let totalProfiles: Int?
  public let isolatedProfiles: Int?
  public let isolationPct: Double?

  enum CodingKeys: String, CodingKey {
    case pipelineCachePartitioned = "pipeline_cache_partitioned"
    case wgslF32Deterministic = "wgsl_f32_deterministic"
    case shaderWarmupIsolated = "shader_warmup_isolated"
    case totalProfiles = "total_profiles"
    case isolatedProfiles = "isolated_profiles"
    case isolationPct = "isolation_pct"
  }
}

public struct PrismLetterboxSctpAuditReport: Codable, Equatable, Sendable {
  public let letterbox200x100Enforced: Bool?
  public let containerQueryClamped: Bool?
  public let wcoGeometryClamped: Bool?
  public let sctpDatachannelGuarded: Bool?
  public let totalProfiles: Int?
  public let compliantProfiles: Int?
  public let compliancePct: Double?

  enum CodingKeys: String, CodingKey {
    case letterbox200x100Enforced = "letterbox_200x100_enforced"
    case containerQueryClamped = "container_query_clamped"
    case wcoGeometryClamped = "wco_geometry_clamped"
    case sctpDatachannelGuarded = "sctp_datachannel_guarded"
    case totalProfiles = "total_profiles"
    case compliantProfiles = "compliant_profiles"
    case compliancePct = "compliance_pct"
  }
}

public struct PrismQpackTicketPartitionReport: Codable, Equatable, Sendable {
  public let qpackTablePartitioned: Bool?
  public let tlsTicketFpiIsolated: Bool?
  public let webtransportMtuClamped: Bool?
  public let totalProfiles: Int?
  public let isolatedProfiles: Int?
  public let isolationPct: Double?

  enum CodingKeys: String, CodingKey {
    case qpackTablePartitioned = "qpack_table_partitioned"
    case tlsTicketFpiIsolated = "tls_ticket_fpi_isolated"
    case webtransportMtuClamped = "webtransport_mtu_clamped"
    case totalProfiles = "total_profiles"
    case isolatedProfiles = "isolated_profiles"
    case isolationPct = "isolation_pct"
  }
}

public struct PrismBfcacheImeGuardReport: Codable, Equatable, Sendable {
  public let bfcacheCrossSiteEvicted: Bool?
  public let prerenderFpiGuarded: Bool?
  public let imeBoundsLetterboxed: Bool?
  public let virtualKeyboardClamped: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case bfcacheCrossSiteEvicted = "bfcache_cross_site_evicted"
    case prerenderFpiGuarded = "prerender_fpi_guarded"
    case imeBoundsLetterboxed = "ime_bounds_letterboxed"
    case virtualKeyboardClamped = "virtual_keyboard_clamped"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismSvcbGreaseGuardReport: Codable, Equatable, Sendable {
  public let svcbEchRetryPartitioned: Bool?
  public let http3GreaseSeeded: Bool?
  public let periodicBgSyncGated: Bool?
  public let totalProfiles: Int?
  public let protectedProfiles: Int?
  public let protectionPct: Double?

  enum CodingKeys: String, CodingKey {
    case svcbEchRetryPartitioned = "svcb_ech_retry_partitioned"
    case http3GreaseSeeded = "http3_grease_seeded"
    case periodicBgSyncGated = "periodic_bg_sync_gated"
    case totalProfiles = "total_profiles"
    case protectedProfiles = "protected_profiles"
    case protectionPct = "protection_pct"
  }
}

public struct PrismBroadcastClipboardGuardReport: Codable, Equatable, Sendable {
  public let broadcastChannelFpiIsolated: Bool?
  public let clipboardCustomFormatGuarded: Bool?
  public let canvasColorspaceAnchored: Bool?
  public let fullscreenLetterboxClamped: Bool?
  public let totalProfiles: Int?
  public let isolatedProfiles: Int?
  public let isolationPct: Double?

  enum CodingKeys: String, CodingKey {
    case broadcastChannelFpiIsolated = "broadcast_channel_fpi_isolated"
    case clipboardCustomFormatGuarded = "clipboard_custom_format_guarded"
    case canvasColorspaceAnchored = "canvas_colorspace_anchored"
    case fullscreenLetterboxClamped = "fullscreen_letterbox_clamped"
    case totalProfiles = "total_profiles"
    case isolatedProfiles = "isolated_profiles"
    case isolationPct = "isolation_pct"
  }
}

public struct PrismHttp2AlpnCoherenceReport: Codable, Equatable, Sendable {
  public let http2WindowAnchored: Bool?
  public let tlsAlpnOrderValid: Bool?
  public let swNavPreloadFpiGated: Bool?
  public let totalProfiles: Int?
  public let coherentProfiles: Int?
  public let coherencePct: Double?

  enum CodingKeys: String, CodingKey {
    case http2WindowAnchored = "http2_window_anchored"
    case tlsAlpnOrderValid = "tls_alpn_order_valid"
    case swNavPreloadFpiGated = "sw_nav_preload_fpi_gated"
    case totalProfiles = "total_profiles"
    case coherentProfiles = "coherent_profiles"
    case coherencePct = "coherence_pct"
  }
}

public struct PrismPointerViewportGuardReport: Codable, Equatable, Sendable {
  public let pointerLockCoarsened: Bool?
  public let visualViewportLetterboxed: Bool?
  public let hdrDynamicRangeAnchored: Bool?
  public let indexeddbFpiBucketed: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case pointerLockCoarsened = "pointer_lock_coarsened"
    case visualViewportLetterboxed = "visual_viewport_letterboxed"
    case hdrDynamicRangeAnchored = "hdr_dynamic_range_anchored"
    case indexeddbFpiBucketed = "indexeddb_fpi_bucketed"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismQuicGreaseCoherenceReport: Codable, Equatable, Sendable {
  public let quicInitialPadded: Bool?
  public let http3GreaseAnchored: Bool?
  public let fetchKeepaliveFpiPartitioned: Bool?
  public let totalProfiles: Int?
  public let coherentProfiles: Int?
  public let coherencePct: Double?

  enum CodingKeys: String, CodingKey {
    case quicInitialPadded = "quic_initial_padded"
    case http3GreaseAnchored = "http3_grease_anchored"
    case fetchKeepaliveFpiPartitioned = "fetch_keepalive_fpi_partitioned"
    case totalProfiles = "total_profiles"
    case coherentProfiles = "coherent_profiles"
    case coherencePct = "coherence_pct"
  }
}

public struct PrismWasmFontVisibilityGuardReport: Codable, Equatable, Sendable {
  public let wasmMemoryPagesClamped: Bool?
  public let bundledFontVisibilityEnforced: Bool?
  public let storageTextureFormatAnchored: Bool?
  public let scrollendTimingCoarsened: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case wasmMemoryPagesClamped = "wasm_memory_pages_clamped"
    case bundledFontVisibilityEnforced = "bundled_font_visibility_enforced"
    case storageTextureFormatAnchored = "storage_texture_format_anchored"
    case scrollendTimingCoarsened = "scrollend_timing_coarsened"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismQuicSpinbitSettingsGuardReport: Codable, Equatable, Sendable {
  public let quicSpinBitZeroed: Bool?
  public let http2SettingsOrderValid: Bool?
  public let earlyHintsFpiPartitioned: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case quicSpinBitZeroed = "quic_spin_bit_zeroed"
    case http2SettingsOrderValid = "http2_settings_order_valid"
    case earlyHintsFpiPartitioned = "early_hints_fpi_partitioned"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismDtlsRelaxedSimdAuditReport: Codable, Equatable, Sendable {
  public let dtlsEphemeralPerFpi: Bool?
  public let wasmRelaxedSimdGated: Bool?
  public let intersectionTimingCoarsened: Bool?
  public let speculationRulesFpiGated: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case dtlsEphemeralPerFpi = "dtls_ephemeral_per_fpi"
    case wasmRelaxedSimdGated = "wasm_relaxed_simd_gated"
    case intersectionTimingCoarsened = "intersection_timing_coarsened"
    case speculationRulesFpiGated = "speculation_rules_fpi_gated"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismVaultKeyRotationAuditReport: Codable, Equatable, Sendable {
  public let aeadCipherAes256Gcm: Bool?
  public let argon2KdfHardened: Bool?
  public let zeroKnowledgePassphraseIsolated: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case aeadCipherAes256Gcm = "aead_cipher_aes256_gcm"
    case argon2KdfHardened = "argon2_kdf_hardened"
    case zeroKnowledgePassphraseIsolated = "zero_knowledge_passphrase_isolated"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismRelayDnsLeakGuardReport: Codable, Equatable, Sendable {
  public let socks5hRemoteDnsEnforced: Bool?
  public let dohFpiCircuitIsolated: Bool?
  public let webrtcLocalIpMasked: Bool?
  public let dnsPrefetchDisabled: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case socks5hRemoteDnsEnforced = "socks5h_remote_dns_enforced"
    case dohFpiCircuitIsolated = "doh_fpi_circuit_isolated"
    case webrtcLocalIpMasked = "webrtc_local_ip_masked"
    case dnsPrefetchDisabled = "dns_prefetch_disabled"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismTlsKeyshareWeblocksGuardReport: Codable, Equatable, Sendable {
  public let tlsKeyShareOrderAnchored: Bool?
  public let webLocksFpiPartitioned: Bool?
  public let sharedStorageDisabled: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case tlsKeyShareOrderAnchored = "tls_key_share_order_anchored"
    case webLocksFpiPartitioned = "web_locks_fpi_partitioned"
    case sharedStorageDisabled = "shared_storage_disabled"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismResizeObserverTextAuditReport: Codable, Equatable, Sendable {
  public let resizeObserverQuantized: Bool?
  public let canvasTextMetricsQuantized: Bool?
  public let fontFeatureSettingsAnchored: Bool?
  public let iceEphemeralUfragIsolated: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case resizeObserverQuantized = "resize_observer_quantized"
    case canvasTextMetricsQuantized = "canvas_text_metrics_quantized"
    case fontFeatureSettingsAnchored = "font_feature_settings_anchored"
    case iceEphemeralUfragIsolated = "ice_ephemeral_ufrag_isolated"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismPrivacySandboxFpiGuardReport: Codable, Equatable, Sendable {
  public let topicsApiDisabled: Bool?
  public let fencedFramesFpiGated: Bool?
  public let trustTokensDisabled: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case topicsApiDisabled = "topics_api_disabled"
    case fencedFramesFpiGated = "fenced_frames_fpi_gated"
    case trustTokensDisabled = "trust_tokens_disabled"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismLoafQuicDatagramAuditReport: Codable, Equatable, Sendable {
  public let loafTimingCoarsened: Bool?
  public let quicDatagramMtuClamped: Bool?
  public let tlsSigalgsOrderAnchored: Bool?
  public let samplerAnisotropyAnchored: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case loafTimingCoarsened = "loaf_timing_coarsened"
    case quicDatagramMtuClamped = "quic_datagram_mtu_clamped"
    case tlsSigalgsOrderAnchored = "tls_sigalgs_order_anchored"
    case samplerAnisotropyAnchored = "sampler_anisotropy_anchored"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismCssMediaFontSynthesisGuardReport: Codable, Equatable, Sendable {
  public let prefersReducedMotionAnchored: Bool?
  public let fontSynthesisClamped: Bool?
  public let svgCtmQuantized: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case prefersReducedMotionAnchored = "prefers_reduced_motion_anchored"
    case fontSynthesisClamped = "font_synthesis_clamped"
    case svgCtmQuantized = "svg_ctm_quantized"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismWebrtcWasmGcAuditReport: Codable, Equatable, Sendable {
  public let webrtcEncodedTransformCoarsened: Bool?
  public let wasmGcTimingClamped: Bool?
  public let webaudioHrtfAnchored: Bool?
  public let intlDisplayNamesAnchored: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case webrtcEncodedTransformCoarsened = "webrtc_encoded_transform_coarsened"
    case wasmGcTimingClamped = "wasm_gc_timing_clamped"
    case webaudioHrtfAnchored = "webaudio_hrtf_anchored"
    case intlDisplayNamesAnchored = "intl_display_names_anchored"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismSvgTlsRecordGuardReport: Codable, Equatable, Sendable {
  public let svgFilterTimingCoarsened: Bool?
  public let tlsRecordSizeLimitAnchored: Bool?
  public let svgTextBboxQuantized: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case svgFilterTimingCoarsened = "svg_filter_timing_coarsened"
    case tlsRecordSizeLimitAnchored = "tls_record_size_limit_anchored"
    case svgTextBboxQuantized = "svg_text_bbox_quantized"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismWebGpuSubgridFpiAuditReport: Codable, Equatable, Sendable {
  public let webgpuAdapterLimitsAnchored: Bool?
  public let cssSubgridMetricsQuantized: Bool?
  public let storageAccessFpiPartitioned: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case webgpuAdapterLimitsAnchored = "webgpu_adapter_limits_anchored"
    case cssSubgridMetricsQuantized = "css_subgrid_metrics_quantized"
    case storageAccessFpiPartitioned = "storage_access_fpi_partitioned"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismVaultPassphraseHygieneReport: Codable, Equatable, Sendable {
  public let minEntropyBitsEnforced: Bool?
  public let kdfMemoryHardened: Bool?
  public let passphraseReuseBlocked: Bool?
  public let totalProfiles: Int?
  public let compliantProfiles: Int?
  public let hygienePct: Double?

  enum CodingKeys: String, CodingKey {
    case minEntropyBitsEnforced = "min_entropy_bits_enforced"
    case kdfMemoryHardened = "kdf_memory_hardened"
    case passphraseReuseBlocked = "passphrase_reuse_blocked"
    case totalProfiles = "total_profiles"
    case compliantProfiles = "compliant_profiles"
    case hygienePct = "hygiene_pct"
  }
}

public struct PrismRelayCircuitEntropyAuditReport: Codable, Equatable, Sendable {
  public let ephemeralCircuitNonceVerified: Bool?
  public let relayHopDiversityAnchored: Bool?
  public let circuitRotationIntervalEnforced: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case ephemeralCircuitNonceVerified = "ephemeral_circuit_nonce_verified"
    case relayHopDiversityAnchored = "relay_hop_diversity_anchored"
    case circuitRotationIntervalEnforced = "circuit_rotation_interval_enforced"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismCanvasTextMetricsGuardReport: Codable, Equatable, Sendable {
  public let canvasMeasureTextQuantized: Bool?
  public let fontBoundingBoxNormalized: Bool?
  public let subpixelGlyphNoiseBounded: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case canvasMeasureTextQuantized = "canvas_measure_text_quantized"
    case fontBoundingBoxNormalized = "font_bounding_box_normalized"
    case subpixelGlyphNoiseBounded = "subpixel_glyph_noise_bounded"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismHttp3QpackEntropyAuditReport: Codable, Equatable, Sendable {
  public let qpackDynamicTableCapped: Bool?
  public let http3SettingsOrderAnchored: Bool?
  public let qpackBlockedStreamsBounded: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case qpackDynamicTableCapped = "qpack_dynamic_table_capped"
    case http3SettingsOrderAnchored = "http3_settings_order_anchored"
    case qpackBlockedStreamsBounded = "qpack_blocked_streams_bounded"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismWebAudioFftEntropyGuardReport: Codable, Equatable, Sendable {
  public let analyserFftBinsQuantized: Bool?
  public let offlineAudioRenderNormalized: Bool?
  public let audioContextSampleRateAnchored: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case analyserFftBinsQuantized = "analyser_fft_bins_quantized"
    case offlineAudioRenderNormalized = "offline_audio_render_normalized"
    case audioContextSampleRateAnchored = "audio_context_sample_rate_anchored"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismQuicTransportOrderAuditReport: Codable, Equatable, Sendable {
  public let transportParamOrderAnchored: Bool?
  public let quicInitialPaddingNormalized: Bool?
  public let greaseTransportParamVerified: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case transportParamOrderAnchored = "transport_param_order_anchored"
    case quicInitialPaddingNormalized = "quic_initial_padding_normalized"
    case greaseTransportParamVerified = "grease_transport_param_verified"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismWebGpuWorkgroupIsolationGuardReport: Codable, Equatable, Sendable {
  public let workgroupStorageBucketed: Bool?
  public let bufferMapAsyncCoarsened: Bool?
  public let adapterFeatureTierMasked: Bool?
  public let shaderUniformVectorsClamped: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case workgroupStorageBucketed = "workgroup_storage_bucketed"
    case bufferMapAsyncCoarsened = "buffer_map_async_coarsened"
    case adapterFeatureTierMasked = "adapter_feature_tier_masked"
    case shaderUniformVectorsClamped = "shader_uniform_vectors_clamped"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismFpiTokensLocksAuditReport: Codable, Equatable, Sendable {
  public let privateStateTokensPartitioned: Bool?
  public let topicsApiEpochIsolated: Bool?
  public let webLocksStorageKeyed: Bool?
  public let fedcmSigninStatusPartitioned: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case privateStateTokensPartitioned = "private_state_tokens_partitioned"
    case topicsApiEpochIsolated = "topics_api_epoch_isolated"
    case webLocksStorageKeyed = "web_locks_storage_keyed"
    case fedcmSigninStatusPartitioned = "fedcm_signin_status_partitioned"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismWebGpuStorageAlignmentGuardReport: Codable, Equatable, Sendable {
  public let storageBufferAlignmentTiered: Bool?
  public let uniformBufferAlignmentAnchored: Bool?
  public let bindGroupLayoutMasked: Bool?
  public let dynamicOffsetGranularityFixed: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case storageBufferAlignmentTiered = "storage_buffer_alignment_tiered"
    case uniformBufferAlignmentAnchored = "uniform_buffer_alignment_anchored"
    case bindGroupLayoutMasked = "bind_group_layout_masked"
    case dynamicOffsetGranularityFixed = "dynamic_offset_granularity_fixed"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismFontsColrPaletteAuditReport: Codable, Equatable, Sendable {
  public let colrV1PaletteClamped: Bool?
  public let osEmojiFontIsolated: Bool?
  public let bundledFontRegistryActive: Bool?
  public let fallbackFamilyCanonicalized: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case colrV1PaletteClamped = "colr_v1_palette_clamped"
    case osEmojiFontIsolated = "os_emoji_font_isolated"
    case bundledFontRegistryActive = "bundled_font_registry_active"
    case fallbackFamilyCanonicalized = "fallback_family_canonicalized"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismScrollTimelinePrivacyGuardReport: Codable, Equatable, Sendable {
  public let scrollTimelineProgressCoarsened: Bool?
  public let viewTransitionReadyQuantized: Bool?
  public let path2dWindingRuleDeterministic: Bool?
  public let webgl2TransformFeedbackCapped: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case scrollTimelineProgressCoarsened = "scroll_timeline_progress_coarsened"
    case viewTransitionReadyQuantized = "view_transition_ready_quantized"
    case path2dWindingRuleDeterministic = "path2d_winding_rule_deterministic"
    case webgl2TransformFeedbackCapped = "webgl2_transform_feedback_capped"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismQuicUdpPayloadAuditReport: Codable, Equatable, Sendable {
  public let quicMaxUdpPayloadAnchored: Bool?
  public let tlsAlpsCodepointOrdered: Bool?
  public let webrtcSctpMaxMessageAnchored: Bool?
  public let wasmMemory64PagesClamped: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case quicMaxUdpPayloadAnchored = "quic_max_udp_payload_anchored"
    case tlsAlpsCodepointOrdered = "tls_alps_codepoint_ordered"
    case webrtcSctpMaxMessageAnchored = "webrtc_sctp_max_message_anchored"
    case wasmMemory64PagesClamped = "wasm_memory64_pages_clamped"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismWebGl2CanvasBlurGuardReport: Codable, Equatable, Sendable {
  public let canvasBlurKernelDeterministic: Bool?
  public let webgpuVertexStrideClamped: Bool?
  public let variableFontAxisAnchored: Bool?
  public let webgl2ColorAttachmentsClamped: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case canvasBlurKernelDeterministic = "canvas_blur_kernel_deterministic"
    case webgpuVertexStrideClamped = "webgpu_vertex_stride_clamped"
    case variableFontAxisAnchored = "variable_font_axis_anchored"
    case webgl2ColorAttachmentsClamped = "webgl2_color_attachments_clamped"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismQuicAckFpiAuditReport: Codable, Equatable, Sendable {
  public let quicAckDelayExponentClamped: Bool?
  public let tlsDelegatedCredentialsAnchored: Bool?
  public let fencedFrameUrnPartitioned: Bool?
  public let softNavigationTimingCoarsened: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case quicAckDelayExponentClamped = "quic_ack_delay_exponent_clamped"
    case tlsDelegatedCredentialsAnchored = "tls_delegated_credentials_anchored"
    case fencedFrameUrnPartitioned = "fenced_frame_urn_partitioned"
    case softNavigationTimingCoarsened = "soft_navigation_timing_coarsened"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismWebGpuIceJitterGuardReport: Codable, Equatable, Sendable {
  public let webgpuBindGroupsVertexBuffersClamped: Bool?
  public let webgpuBindGroupsVertexBuffersTier: Int?
  public let webrtcIceRttJitterCoarsened: Bool?
  public let webrtcIceJitterQuantumMs: Double?
  public let canvasImageSmoothingQualityNormalized: Bool?
  public let bundledFontStretchOpticalAnchored: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case webgpuBindGroupsVertexBuffersClamped = "webgpu_bind_groups_vertex_buffers_clamped"
    case webgpuBindGroupsVertexBuffersTier = "webgpu_bind_groups_vertex_buffers_tier"
    case webrtcIceRttJitterCoarsened = "webrtc_ice_rtt_jitter_coarsened"
    case webrtcIceJitterQuantumMs = "webrtc_ice_jitter_quantum_ms"
    case canvasImageSmoothingQualityNormalized = "canvas_image_smoothing_quality_normalized"
    case bundledFontStretchOpticalAnchored = "bundled_font_stretch_optical_anchored"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismQuicStreamFpiAuditReport: Codable, Equatable, Sendable {
  public let quicBidiLocalStreamDataAnchored: Bool?
  public let tlsSupportedVersionsGreaseCoherent: Bool?
  public let fpiSharedWorkerBroadcastPartitioned: Bool?
  public let fpiCacheStorageOpaquePadded: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case quicBidiLocalStreamDataAnchored = "quic_bidi_local_stream_data_anchored"
    case tlsSupportedVersionsGreaseCoherent = "tls_supported_versions_grease_coherent"
    case fpiSharedWorkerBroadcastPartitioned = "fpi_shared_worker_broadcast_partitioned"
    case fpiCacheStorageOpaquePadded = "fpi_cache_storage_opaque_padded"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismWebGpuSamplerAnisotropyGuardReport: Codable, Equatable, Sendable {
  public let webgpuSamplerAnisotropyClamped: Bool?
  public let webgpuMaxAnisotropyCap: Int?
  public let webgl2ShaderPrecisionNormalized: Bool?
  public let canvasTextRenderingAnchored: Bool?
  public let bundledFontOpticalSizingAnchored: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?

  enum CodingKeys: String, CodingKey {
    case webgpuSamplerAnisotropyClamped = "webgpu_sampler_anisotropy_clamped"
    case webgpuMaxAnisotropyCap = "webgpu_max_anisotropy_cap"
    case webgl2ShaderPrecisionNormalized = "webgl2_shader_precision_normalized"
    case canvasTextRenderingAnchored = "canvas_text_rendering_anchored"
    case bundledFontOpticalSizingAnchored = "bundled_font_optical_sizing_anchored"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
  }
}

public struct PrismTlsKeyUpdateFpiAuditReport: Codable, Equatable, Sendable {
  public let tlsKeyUpdateCadenceClamped: Bool?
  public let quicSpinBitZeroed: Bool?
  public let fpiServiceWorkerScoped: Bool?
  public let fpiIndexedDbBucketPadded: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?

  enum CodingKeys: String, CodingKey {
    case tlsKeyUpdateCadenceClamped = "tls_key_update_cadence_clamped"
    case quicSpinBitZeroed = "quic_spin_bit_zeroed"
    case fpiServiceWorkerScoped = "fpi_service_worker_scoped"
    case fpiIndexedDbBucketPadded = "fpi_indexeddb_bucket_padded"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
  }
}

public struct PrismCanvasShadowBlurProfileAudit: Codable, Equatable, Sendable {
  public let profileId: String?
  public let name: String?
  public let osFamily: String?
  public let anchored: Bool?
  public let canvasShadowBlurQuantized: Bool?
  public let canvasShadowBlurMaxPx: Double?
  public let webgpuTextureFormatTierClamped: Bool?
  public let fontSynthesisSmallCapsAnchored: Bool?
  public let webgl2DrawBuffersAnchored: Bool?
  public let guarded: Bool?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case name
    case osFamily = "os_family"
    case anchored
    case canvasShadowBlurQuantized = "canvas_shadow_blur_quantized"
    case canvasShadowBlurMaxPx = "canvas_shadow_blur_max_px"
    case webgpuTextureFormatTierClamped = "webgpu_texture_format_tier_clamped"
    case fontSynthesisSmallCapsAnchored = "font_synthesis_small_caps_anchored"
    case webgl2DrawBuffersAnchored = "webgl2_draw_buffers_anchored"
    case guarded
  }
}

public struct PrismCanvasShadowBlurGuardReport: Codable, Equatable, Sendable {
  public let canvasShadowBlurQuantized: Bool?
  public let canvasShadowBlurMaxPx: Double?
  public let webgpuTextureFormatTierClamped: Bool?
  public let fontSynthesisSmallCapsAnchored: Bool?
  public let webgl2DrawBuffersAnchored: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?
  public let profiles: [PrismCanvasShadowBlurProfileAudit]?

  enum CodingKeys: String, CodingKey {
    case canvasShadowBlurQuantized = "canvas_shadow_blur_quantized"
    case canvasShadowBlurMaxPx = "canvas_shadow_blur_max_px"
    case webgpuTextureFormatTierClamped = "webgpu_texture_format_tier_clamped"
    case fontSynthesisSmallCapsAnchored = "font_synthesis_small_caps_anchored"
    case webgl2DrawBuffersAnchored = "webgl2_draw_buffers_anchored"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
    case profiles
  }
}

public struct PrismQuicIdleFpiLocksProfileAudit: Codable, Equatable, Sendable {
  public let profileId: String?
  public let name: String?
  public let osFamily: String?
  public let anchored: Bool?
  public let deleted: Bool?
  public let quicMaxIdleTimeoutBucketed: Bool?
  public let tlsSessionIdEchoZeroed: Bool?
  public let fpiWebLocksIsolated: Bool?
  public let fpiFsAccessPartitioned: Bool?
  public let audited: Bool?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case name
    case osFamily = "os_family"
    case anchored
    case deleted
    case quicMaxIdleTimeoutBucketed = "quic_max_idle_timeout_bucketed"
    case tlsSessionIdEchoZeroed = "tls_session_id_echo_zeroed"
    case fpiWebLocksIsolated = "fpi_web_locks_isolated"
    case fpiFsAccessPartitioned = "fpi_fs_access_partitioned"
    case audited
  }
}

public struct PrismQuicIdleFpiLocksAuditReport: Codable, Equatable, Sendable {
  public let quicMaxIdleTimeoutBucketed: Bool?
  public let tlsSessionIdEchoZeroed: Bool?
  public let fpiWebLocksIsolated: Bool?
  public let fpiFsAccessPartitioned: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?
  public let profiles: [PrismQuicIdleFpiLocksProfileAudit]?

  enum CodingKeys: String, CodingKey {
    case quicMaxIdleTimeoutBucketed = "quic_max_idle_timeout_bucketed"
    case tlsSessionIdEchoZeroed = "tls_session_id_echo_zeroed"
    case fpiWebLocksIsolated = "fpi_web_locks_isolated"
    case fpiFsAccessPartitioned = "fpi_fs_access_partitioned"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
    case profiles
  }
}

public struct PrismElementRenderTimingProfileAudit: Codable, Equatable, Sendable {
  public let profileId: String?
  public let name: String?
  public let osFamily: String?
  public let anchored: Bool?
  public let elementRenderTimeCoarsened: Bool?
  public let elementRenderTimeQuantumMs: Double?
  public let paintTimingSubframeCoarsened: Bool?
  public let rafCadenceBucketed: Bool?
  public let eventTimingDurationQuantized: Bool?
  public let guarded: Bool?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case name
    case osFamily = "os_family"
    case anchored
    case elementRenderTimeCoarsened = "element_render_time_coarsened"
    case elementRenderTimeQuantumMs = "element_render_time_quantum_ms"
    case paintTimingSubframeCoarsened = "paint_timing_subframe_coarsened"
    case rafCadenceBucketed = "raf_cadence_bucketed"
    case eventTimingDurationQuantized = "event_timing_duration_quantized"
    case guarded
  }
}

public struct PrismElementRenderTimingGuardReport: Codable, Equatable, Sendable {
  public let elementRenderTimeCoarsened: Bool?
  public let elementRenderTimeQuantumMs: Double?
  public let paintTimingSubframeCoarsened: Bool?
  public let rafCadenceBucketed: Bool?
  public let eventTimingDurationQuantized: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?
  public let profiles: [PrismElementRenderTimingProfileAudit]?

  enum CodingKeys: String, CodingKey {
    case elementRenderTimeCoarsened = "element_render_time_coarsened"
    case elementRenderTimeQuantumMs = "element_render_time_quantum_ms"
    case paintTimingSubframeCoarsened = "paint_timing_subframe_coarsened"
    case rafCadenceBucketed = "raf_cadence_bucketed"
    case eventTimingDurationQuantized = "event_timing_duration_quantized"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
    case profiles
  }
}

public struct PrismHttp3PriorityFpiProfileAudit: Codable, Equatable, Sendable {
  public let profileId: String?
  public let name: String?
  public let osFamily: String?
  public let anchored: Bool?
  public let deleted: Bool?
  public let http3PriorityUpdateNormalized: Bool?
  public let tlsEarlyDataZeroRttDisabled: Bool?
  public let fpiServiceWorkerScopeIsolated: Bool?
  public let fpiBroadcastChannelPartitioned: Bool?
  public let audited: Bool?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case name
    case osFamily = "os_family"
    case anchored
    case deleted
    case http3PriorityUpdateNormalized = "http3_priority_update_normalized"
    case tlsEarlyDataZeroRttDisabled = "tls_early_data_zero_rtt_disabled"
    case fpiServiceWorkerScopeIsolated = "fpi_service_worker_scope_isolated"
    case fpiBroadcastChannelPartitioned = "fpi_broadcast_channel_partitioned"
    case audited
  }
}

public struct PrismHttp3PriorityFpiAuditReport: Codable, Equatable, Sendable {
  public let http3PriorityUpdateNormalized: Bool?
  public let tlsEarlyDataZeroRttDisabled: Bool?
  public let fpiServiceWorkerScopeIsolated: Bool?
  public let fpiBroadcastChannelPartitioned: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?
  public let profiles: [PrismHttp3PriorityFpiProfileAudit]?

  enum CodingKeys: String, CodingKey {
    case http3PriorityUpdateNormalized = "http3_priority_update_normalized"
    case tlsEarlyDataZeroRttDisabled = "tls_early_data_zero_rtt_disabled"
    case fpiServiceWorkerScopeIsolated = "fpi_service_worker_scope_isolated"
    case fpiBroadcastChannelPartitioned = "fpi_broadcast_channel_partitioned"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
    case profiles
  }
}

public struct PrismWebGl2UniformBlockProfileAudit: Codable, Equatable, Sendable {
  public let profileId: String?
  public let name: String?
  public let osFamily: String?
  public let anchored: Bool?
  public let webgl2MaxUniformBlockSizeBytes: Int?
  public let webgpuComputeWorkgroupInvocationsClamped: Bool?
  public let canvasImageBitmapColorSpaceAnchored: Bool?
  public let fontStretchFamilyAnchored: Bool?
  public let guarded: Bool?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case name
    case osFamily = "os_family"
    case anchored
    case webgl2MaxUniformBlockSizeBytes = "webgl2_max_uniform_block_size_bytes"
    case webgpuComputeWorkgroupInvocationsClamped = "webgpu_compute_workgroup_invocations_clamped"
    case canvasImageBitmapColorSpaceAnchored = "canvas_image_bitmap_color_space_anchored"
    case fontStretchFamilyAnchored = "font_stretch_family_anchored"
    case guarded
  }
}

public struct PrismWebGl2UniformBlockGuardReport: Codable, Equatable, Sendable {
  public let webgl2MaxUniformBlockSizeBytes: Int?
  public let webgpuComputeWorkgroupInvocationsClamped: Bool?
  public let canvasImageBitmapColorSpaceAnchored: Bool?
  public let fontStretchFamilyAnchored: Bool?
  public let totalProfiles: Int?
  public let guardedProfiles: Int?
  public let guardPct: Double?
  public let profiles: [PrismWebGl2UniformBlockProfileAudit]?

  enum CodingKeys: String, CodingKey {
    case webgl2MaxUniformBlockSizeBytes = "webgl2_max_uniform_block_size_bytes"
    case webgpuComputeWorkgroupInvocationsClamped = "webgpu_compute_workgroup_invocations_clamped"
    case canvasImageBitmapColorSpaceAnchored = "canvas_image_bitmap_color_space_anchored"
    case fontStretchFamilyAnchored = "font_stretch_family_anchored"
    case totalProfiles = "total_profiles"
    case guardedProfiles = "guarded_profiles"
    case guardPct = "guard_pct"
    case profiles
  }
}

public struct PrismWasmMultiMemoryFpiProfileAudit: Codable, Equatable, Sendable {
  public let profileId: String?
  public let name: String?
  public let osFamily: String?
  public let anchored: Bool?
  public let deleted: Bool?
  public let wasmMultiMemoryMaxCount: Int?
  public let tlsAlpsCodepointOrderAnchored: Bool?
  public let fpiSharedWorkerOriginIsolated: Bool?
  public let fpiSpeculationRulesPartitioned: Bool?
  public let audited: Bool?

  enum CodingKeys: String, CodingKey {
    case profileId = "profile_id"
    case name
    case osFamily = "os_family"
    case anchored
    case deleted
    case wasmMultiMemoryMaxCount = "wasm_multi_memory_max_count"
    case tlsAlpsCodepointOrderAnchored = "tls_alps_codepoint_order_anchored"
    case fpiSharedWorkerOriginIsolated = "fpi_shared_worker_origin_isolated"
    case fpiSpeculationRulesPartitioned = "fpi_speculation_rules_partitioned"
    case audited
  }
}

public struct PrismWasmMultiMemoryFpiAuditReport: Codable, Equatable, Sendable {
  public let wasmMultiMemoryMaxCount: Int?
  public let tlsAlpsCodepointOrderAnchored: Bool?
  public let fpiSharedWorkerOriginIsolated: Bool?
  public let fpiSpeculationRulesPartitioned: Bool?
  public let totalProfiles: Int?
  public let auditedProfiles: Int?
  public let auditPct: Double?
  public let profiles: [PrismWasmMultiMemoryFpiProfileAudit]?

  enum CodingKeys: String, CodingKey {
    case wasmMultiMemoryMaxCount = "wasm_multi_memory_max_count"
    case tlsAlpsCodepointOrderAnchored = "tls_alps_codepoint_order_anchored"
    case fpiSharedWorkerOriginIsolated = "fpi_shared_worker_origin_isolated"
    case fpiSpeculationRulesPartitioned = "fpi_speculation_rules_partitioned"
    case totalProfiles = "total_profiles"
    case auditedProfiles = "audited_profiles"
    case auditPct = "audit_pct"
    case profiles
  }
}

public enum PrismDaemonCompanionError: Error, LocalizedError, Equatable, Sendable {
  case invalidBaseURL(String)
  case nonLoopbackHostRefused(String)
  case invalidInput(String)
  case invalidResponse
  case responseTooLarge(Int)
  case httpError(statusCode: Int, endpoint: String, daemonMessage: String?)
  case decodingError(endpoint: String, detail: String)

  public var errorDescription: String? {
    switch self {
    case .invalidBaseURL(let raw):
      return "Invalid prismd base URL: \(raw)"
    case .nonLoopbackHostRefused(let host):
      return "Refusing non-loopback prismd host '\(host)'; prismd enforces a strict loopback perimeter."
    case .invalidInput(let reason):
      return "Invalid companion request input: \(reason)"
    case .invalidResponse:
      return "Received a non-HTTP response from prismd."
    case .responseTooLarge(let limit):
      return "prismd response exceeded maximum permitted size (\(limit) bytes)."
    case .httpError(let statusCode, let endpoint, let daemonMessage):
      if let daemonMessage, !daemonMessage.isEmpty {
        return "prismd \(endpoint) failed with HTTP \(statusCode): \(daemonMessage)"
      }
      return "prismd \(endpoint) failed with HTTP \(statusCode)"
    case .decodingError(let endpoint, let detail):
      return "Failed to decode prismd response for \(endpoint): \(detail)"
    }
  }
}

private struct PrismDaemonErrorBody: Decodable {
  let error: String?
}

private struct CreateProfilePayload: Encodable {
  let name: String
  let anchorId: String
  let engineFlavor: String

  enum CodingKeys: String, CodingKey {
    case name
    case anchorId = "anchor_id"
    case engineFlavor = "engine_flavor"
  }
}

private struct ExportEncryptedPayload: Encodable {
  let passphrase: String
}

private struct ValidateProxyURLPayload: Encodable {
  let url: String
}

private struct ImportEncryptedPayload: Encodable {
  let saltHex: String
  let ivHex: String
  let tagHex: String
  let ciphertextHex: String
  let passphrase: String

  enum CodingKeys: String, CodingKey {
    case saltHex = "salt_hex"
    case ivHex = "iv_hex"
    case tagHex = "tag_hex"
    case ciphertextHex = "ciphertext_hex"
    case passphrase
  }
}

/// Blocks all HTTP redirects so requests cannot be bounced off the loopback
/// `prismd` perimeter.
private final class LoopbackRedirectBlocker: NSObject, URLSessionTaskDelegate, @unchecked Sendable {
  func urlSession(
    _ session: URLSession,
    task: URLSessionTask,
    willPerformHTTPRedirection response: HTTPURLResponse,
    newRequest request: URLRequest,
    completionHandler: @escaping (URLRequest?) -> Void
  ) {
    completionHandler(nil)
  }
}

/// Clean-room, zero-third-party-dependency `Foundation.URLSession` companion
/// client for the native C++20 `prismd` daemon (`http://127.0.0.1:17777`).
///
/// Contract parity: `v0.1.0-alpha.88` (loopback-only host validation via
/// `isLoopbackHost` and `LoopbackRedirectBlocker`).
///
/// Designed for the iOS Profile, Vault, and Encrypted Sync Companion role
/// (explicitly respecting Apple's iOS WebKit restriction).
public final class PrismDaemonCompanionClient: @unchecked Sendable {
  public static let defaultBaseURL = URL(string: "http://127.0.0.1:17777")!
  public static let contractParityVersion = "v0.1.0-alpha.88"
  public static let clientUserAgent = "prism-ios-companion/0.1.0-alpha.35"
  public static let defaultMaxResponseBytes = 16 * 1024 * 1024

  public static let pathHealth = "/api/v1/health"
  public static let pathProfiles = "/api/v1/profiles"
  public static let pathProfilesByTag = "/api/v1/profiles/by-tag"
  public static let pathProfilesByGroup = "/api/v1/profiles/by-group"
  public static let pathProfilesBatchStatus = "/api/v1/profiles/batch-status"
  public static let pathProfilesDiff = "/api/v1/profiles/diff"
  public static let pathProfilesCheckName = "/api/v1/profiles/check-name"
  public static let pathProfilesDrift = "/api/v1/profiles/drift"
  public static let pathAnchors = "/api/v1/anchors"
  public static let pathAnchorsCompat = "/api/v1/anchors/compat"
  public static let pathAnchorsRecommend = "/api/v1/anchors/recommend"
  public static let pathAnchorsStats = "/api/v1/anchors/stats"
  public static let pathAnchorsMatrix = "/api/v1/anchors/matrix"
  public static let pathAnchorsDiversity = "/api/v1/anchors/diversity"
  public static let pathTagsCatalog = "/api/v1/tags/catalog"
  public static let pathTagsMatrix = "/api/v1/tags/matrix"
  public static let pathReadiness = "/api/v1/readiness"
  public static let pathCaptures = "/api/v1/captures"
  public static let pathCapturesSummary = "/api/v1/captures/summary"
  public static let pathCapturesMatrix = "/api/v1/captures/matrix"
  public static let pathFleetSummary = "/api/v1/fleet/summary"
  public static let pathFleetQuota = "/api/v1/fleet/quota"
  public static let pathFleetHygiene = "/api/v1/fleet/hygiene"
  public static let pathFleetTimeline = "/api/v1/fleet/timeline"
  public static let pathFleetCompliance = "/api/v1/fleet/compliance"
  public static let pathFleetCapacity = "/api/v1/fleet/capacity"
  public static let pathFleetAlerts = "/api/v1/fleet/alerts"
  public static let pathFleetInventory = "/api/v1/fleet/inventory"
  public static let pathEnginesSummary = "/api/v1/engines/summary"
  public static let pathEnginesMatrix = "/api/v1/engines/matrix"
  public static let pathSnapshotsSummary = "/api/v1/snapshots/summary"
  public static let pathVaultStatus = "/api/v1/vault/status"
  public static let pathAuditLogsSummary = "/api/v1/audit-logs/summary"
  public static let pathAuditLogsSearch = "/api/v1/audit-logs/search"
  public static let pathAuditLogsExport = "/api/v1/audit-logs/export"
  public static let pathAuditLogsVerify = "/api/v1/audit-logs/verify"
  public static let pathProxiesSummary = "/api/v1/proxies/summary"
  public static let pathProxiesValidate = "/api/v1/proxies/validate"
  public static let pathProxiesRotationPlan = "/api/v1/proxies/rotation-plan"
  public static let pathProxiesHealth = "/api/v1/proxies/health"
  public static let pathStorageBudget = "/api/v1/storage/budget"
  public static let pathProfilesExportEncrypted = "/api/v1/profiles/export-encrypted"
  public static let pathProfilesImportEncrypted = "/api/v1/profiles/import-encrypted"
  public static let pathExportManifest = "/api/v1/export/manifest"
  public static let pathSecurityPosture = "/api/v1/security/posture"
  public static let pathDiagnosticsSafety = "/api/v1/diagnostics/safety"
  public static let pathSystemManifest = "/api/v1/system/manifest"
  public static let pathProxiesAudit = "/api/v1/proxies/audit"
  public static let pathFleetScorecard = "/api/v1/fleet/scorecard"
  public static let pathAnchorsOsSummary = "/api/v1/anchors/os-summary"
  public static let pathFleetReadinessMatrix = "/api/v1/fleet/readiness-matrix"
  public static let pathAuditLogsStats = "/api/v1/audit-logs/stats"
  public static let pathFleetSyncStatus = "/api/v1/fleet/sync-status"
  public static let pathAnchorsGpuSummary = "/api/v1/anchors/gpu-summary"
  public static let pathProxiesProtocolSummary = "/api/v1/proxies/protocol-summary"
  public static let pathSnapshotsAgeReport = "/api/v1/snapshots/age-report"
  public static let pathFleetEngineDistribution = "/api/v1/fleet/engine-distribution"
  public static let pathAnchorsLocaleSummary = "/api/v1/anchors/locale-summary"
  public static let pathFleetTagSummary = "/api/v1/fleet/tag-summary"
  public static let pathAnchorsScreenSummary = "/api/v1/anchors/screen-summary"
  public static let pathFleetAnchorCoverage = "/api/v1/fleet/anchor-coverage"
  public static let pathAuditLogsActors = "/api/v1/audit-logs/actors"
  public static let pathFleetProxyHealth = "/api/v1/fleet/proxy-health"
  public static let pathAnchorsCpuSummary = "/api/v1/anchors/cpu-summary"
  public static let pathFleetOsDistribution = "/api/v1/fleet/os-distribution"
  public static let pathCapturesOsBreakdown = "/api/v1/captures/os-breakdown"
  public static let pathFleetHealthSummary = "/api/v1/fleet/health-summary"
  public static let pathVaultKeyStatus = "/api/v1/vault/key-status"
  public static let pathFleetPolicyAudit = "/api/v1/fleet/policy-audit"
  public static let pathProxiesLatencySummary = "/api/v1/proxies/latency-summary"
  public static let pathFleetSnapshotCoverage = "/api/v1/fleet/snapshot-coverage"
  public static let pathEnginesPatchSummary = "/api/v1/engines/patch-summary"
  public static let pathFleetAuditDigest = "/api/v1/fleet/audit-digest"
  public static let pathAnchorsPlatformMatrix = "/api/v1/anchors/platform-matrix"
  public static let pathFontsRegistryStatus = "/api/v1/fonts/registry-status"
  public static let pathVaultPortableKeyStatus = "/api/v1/vault/portable-key-status"
  public static let pathPrivacyRfpIsolationStatus = "/api/v1/privacy/rfp-isolation-status"
  public static let pathRelaysPoolDiagnostics = "/api/v1/relays/pool-diagnostics"
  public static let pathPrivacyCookieIsolationAudit = "/api/v1/privacy/cookie-isolation-audit"
  public static let pathVaultRotationPlan = "/api/v1/vault/rotation-plan"
  public static let pathPrivacyDnsPartitionAudit = "/api/v1/privacy/dns-partition-audit"
  public static let pathEngineShaderCoherenceStatus = "/api/v1/engine/shader-coherence-status"
  public static let pathPrivacyStoragePartitionAudit = "/api/v1/privacy/storage-partition-audit"
  public static let pathPrivacyTlsPartitionStatus = "/api/v1/privacy/tls-partition-status"
  public static let pathPrivacyNetworkHeaderCoherence = "/api/v1/privacy/network-header-coherence"
  public static let pathPrivacyMediaSurfaceIsolation = "/api/v1/privacy/media-surface-isolation"
  public static let pathEngineCanvasWebGpuCoherence = "/api/v1/engine/canvas-webgpu-coherence"
  public static let pathVaultZeroKnowledgeAudit = "/api/v1/vault/zero-knowledge-audit"
  public static let pathPrivacyWebRtcLeakAudit = "/api/v1/privacy/webrtc-leak-audit"
  public static let pathPrivacyLocaleSensorCoherence = "/api/v1/privacy/locale-sensor-coherence"
  public static let pathPrivacyWebCodecsPeripheralGuard = "/api/v1/privacy/webcodecs-peripheral-guard"
  public static let pathPrivacyFpiNetworkSummary = "/api/v1/privacy/fpi-network-summary"
  public static let pathPrivacyTimingPrecisionAudit = "/api/v1/privacy/timing-precision-audit"
  public static let pathRelaysCircuitIsolation = "/api/v1/relays/circuit-isolation"
  public static let pathPrivacyChipsBounceIsolation = "/api/v1/privacy/chips-bounce-isolation"
  public static let pathVaultKdfIntegrity = "/api/v1/vault/kdf-integrity"
  public static let pathPrivacyFontSubframeCoherence = "/api/v1/privacy/font-subframe-coherence"
  public static let pathPrivacyNetworkEchAlpsStatus = "/api/v1/privacy/network-ech-alps-status"
  public static let pathPrivacyAudioWebAuthnGuard = "/api/v1/privacy/audio-webauthn-guard"
  public static let pathPrivacyCookieStoreSyncIsolation = "/api/v1/privacy/cookiestore-sync-isolation"
  public static let pathPrivacyWebgpuPipelineIsolation = "/api/v1/privacy/webgpu-pipeline-isolation"
  public static let pathPrivacyLetterboxSctpAudit = "/api/v1/privacy/letterbox-sctp-audit"
  public static let pathPrivacyQpackTicketPartition = "/api/v1/privacy/qpack-ticket-partition"
  public static let pathPrivacyBfcacheImeGuard = "/api/v1/privacy/bfcache-ime-guard"
  public static let pathPrivacySvcbGreaseGuard = "/api/v1/privacy/svcb-grease-guard"
  public static let pathPrivacyBroadcastClipboardGuard = "/api/v1/privacy/broadcast-clipboard-guard"
  public static let pathPrivacyHttp2AlpnCoherence = "/api/v1/privacy/http2-alpn-coherence"
  public static let pathPrivacyPointerViewportGuard = "/api/v1/privacy/pointer-viewport-guard"
  public static let pathPrivacyQuicGreaseCoherence = "/api/v1/privacy/quic-grease-coherence"
  public static let pathPrivacyWasmFontVisibilityGuard = "/api/v1/privacy/wasm-font-visibility-guard"
  public static let pathPrivacyQuicSpinbitSettingsGuard = "/api/v1/privacy/quic-spinbit-settings-guard"
  public static let pathPrivacyDtlsRelaxedSimdAudit = "/api/v1/privacy/dtls-relaxed-simd-audit"
  public static let pathPrivacyVaultKeyRotationAudit = "/api/v1/privacy/vault-key-rotation-audit"
  public static let pathPrivacyRelayDnsLeakGuard = "/api/v1/privacy/relay-dns-leak-guard"
  public static let pathPrivacyTlsKeyshareWeblocksGuard = "/api/v1/privacy/tls-keyshare-weblocks-guard"
  public static let pathPrivacyResizeObserverTextAudit = "/api/v1/privacy/resize-observer-text-audit"
  public static let pathPrivacySandboxFpiGuard = "/api/v1/privacy/privacy-sandbox-fpi-guard"
  public static let pathPrivacyLoafQuicDatagramAudit = "/api/v1/privacy/loaf-quic-datagram-audit"
  public static let pathPrivacyCssMediaFontSynthesisGuard = "/api/v1/privacy/css-media-font-synthesis-guard"
  public static let pathPrivacyWebrtcWasmGcAudit = "/api/v1/privacy/webrtc-wasm-gc-audit"
  public static let pathPrivacySvgTlsRecordGuard = "/api/v1/privacy/svg-tls-record-guard"
  public static let pathPrivacyWebGpuSubgridFpiAudit = "/api/v1/privacy/webgpu-subgrid-fpi-audit"
  public static let pathPrivacyVaultPassphraseHygiene = "/api/v1/privacy/vault-passphrase-hygiene"
  public static let pathPrivacyRelayCircuitEntropyAudit = "/api/v1/privacy/relay-circuit-entropy-audit"
  public static let pathPrivacyCanvasTextMetricsGuard = "/api/v1/privacy/canvas-text-metrics-guard"
  public static let pathPrivacyHttp3QpackEntropyAudit = "/api/v1/privacy/http3-qpack-entropy-audit"
  public static let pathPrivacyWebAudioFftEntropyGuard = "/api/v1/privacy/webaudio-fft-entropy-guard"
  public static let pathPrivacyQuicTransportOrderAudit = "/api/v1/privacy/quic-transport-order-audit"
  public static let pathPrivacyWebGpuWorkgroupIsolationGuard = "/api/v1/privacy/webgpu-workgroup-isolation-guard"
  public static let pathPrivacyFpiTokensLocksAudit = "/api/v1/privacy/fpi-tokens-locks-audit"
  public static let pathPrivacyWebGpuStorageAlignmentGuard = "/api/v1/privacy/webgpu-storage-alignment-guard"
  public static let pathPrivacyFontsColrPaletteAudit = "/api/v1/privacy/fonts-colr-palette-audit"
  public static let pathPrivacyScrollTimelinePrivacyGuard = "/api/v1/privacy/scroll-timeline-privacy-guard"
  public static let pathPrivacyQuicUdpPayloadAudit = "/api/v1/privacy/quic-udp-payload-audit"
  public static let pathPrivacyWebGl2CanvasBlurGuard = "/api/v1/privacy/webgl2-canvas-blur-guard"
  public static let pathPrivacyQuicAckFpiAudit = "/api/v1/privacy/quic-ack-fpi-audit"
  public static let pathPrivacyWebGpuIceJitterGuard = "/api/v1/privacy/webgpu-ice-jitter-guard"
  public static let pathPrivacyQuicStreamFpiAudit = "/api/v1/privacy/quic-stream-fpi-audit"
  public static let pathPrivacyWebGpuSamplerAnisotropyGuard = "/api/v1/privacy/webgpu-sampler-anisotropy-guard"
  public static let pathPrivacyTlsKeyUpdateFpiAudit = "/api/v1/privacy/tls-key-update-fpi-audit"
  public static let pathPrivacyCanvasShadowBlurGuard = "/api/v1/privacy/canvas-shadow-blur-guard"
  public static let pathPrivacyQuicIdleFpiLocksAudit = "/api/v1/privacy/quic-idle-fpi-locks-audit"
  public static let pathPrivacyElementRenderTimingGuard = "/api/v1/privacy/element-render-timing-guard"
  public static let pathPrivacyHttp3PriorityFpiAudit = "/api/v1/privacy/http3-priority-fpi-audit"
  public static let pathPrivacyWebGl2UniformBlockGuard = "/api/v1/privacy/webgl2-uniform-block-guard"
  public static let pathPrivacyWasmMultiMemoryFpiAudit = "/api/v1/privacy/wasm-multi-memory-fpi-audit"

  private static let allowedLoopbackHosts: Set<String> = ["127.0.0.1", "localhost", "::1"]

  /// Returns `true` only when `host` normalizes to an allowed loopback target
  /// (`127.0.0.1`, `localhost`, or `::1`), refusing external or empty hosts.
  public static func isLoopbackHost(_ host: String) -> Bool {
    let normalized = host
      .trimmingCharacters(in: .whitespacesAndNewlines)
      .trimmingCharacters(in: CharacterSet(charactersIn: "[]"))
      .lowercased()
    return allowedLoopbackHosts.contains(normalized)
  }

  public let baseURL: URL
  public let capabilities: PrismIOSCompanionCapabilities = .current
  private let session: URLSession
  private let ownsSession: Bool
  private let maxResponseBytes: Int
  private let encoder = JSONEncoder()
  private let decoder = JSONDecoder()

  public init(
    baseURL: URL = PrismDaemonCompanionClient.defaultBaseURL,
    timeoutInterval: TimeInterval = 10.0,
    maxResponseBytes: Int = PrismDaemonCompanionClient.defaultMaxResponseBytes,
    session: URLSession? = nil
  ) throws {
    guard let components = URLComponents(url: baseURL, resolvingAgainstBaseURL: false),
          let scheme = components.scheme?.lowercased(),
          scheme == "http" || scheme == "https" else {
      throw PrismDaemonCompanionError.invalidBaseURL(baseURL.absoluteString)
    }

    let rawHost = (components.host ?? "").lowercased().trimmingCharacters(in: CharacterSet(charactersIn: "[]"))
    guard Self.isLoopbackHost(rawHost) else {
      throw PrismDaemonCompanionError.nonLoopbackHostRefused(rawHost)
    }

    self.baseURL = baseURL
    self.maxResponseBytes = max(1024, min(maxResponseBytes, 64 * 1024 * 1024))

    if let customSession = session {
      self.session = customSession
      self.ownsSession = false
    } else {
      let config = URLSessionConfiguration.ephemeral
      config.timeoutIntervalForRequest = timeoutInterval
      config.timeoutIntervalForResource = timeoutInterval * 2.0
      config.requestCachePolicy = .reloadIgnoringLocalCacheData
      config.httpShouldSetCookies = false
      config.httpCookieAcceptPolicy = .never
      config.urlCache = nil
      self.session = URLSession(
        configuration: config,
        delegate: LoopbackRedirectBlocker(),
        delegateQueue: nil
      )
      self.ownsSession = true
    }
  }

  deinit {
    if ownsSession {
      session.invalidateAndCancel()
    }
  }

  /// `GET /api/v1/health`
  /// Checks native C++20 `prismd` liveness, module count, and zero-JS-injection invariant.
  public func fetchHealth() async throws -> PrismDaemonHealth {
    try await sendRequest(method: "GET", path: Self.pathHealth, body: Optional<Int>.none)
  }

  /// `GET /api/v1/readiness`
  /// Fetches a read-only readiness report from the connected `prismd` host
  /// covering audit-chain integrity, registered engine validity, and profile,
  /// capture, and anchor counts as companion telemetry (iOS itself uses
  /// Apple's WebKit and never runs custom C++ browser engines locally).
  public func getReadinessReport() async throws -> PrismReadinessReport {
    try await sendRequest(
      method: "GET",
      path: Self.pathReadiness,
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/profiles`
  /// Lists persisted profiles from `prismd` for companion inspection and sync.
  public func listProfiles() async throws -> PrismProfileListResponse {
    try await sendRequest(method: "GET", path: Self.pathProfiles, body: Optional<Int>.none)
  }

  /// `GET /api/v1/profiles/by-tag?tag=<tag>`
  /// Lists persisted profiles in `prismd` matching the specified metadata tag
  /// for companion inspection and organization.
  public func listProfilesByTag(tag: String) async throws -> PrismFilteredProfileListResponse {
    let trimmedTag = tag.trimmingCharacters(in: .whitespacesAndNewlines)
    guard !trimmedTag.isEmpty else {
      throw PrismDaemonCompanionError.invalidInput("tag must not be empty")
    }
    return try await sendRequest(
      method: "GET",
      path: Self.pathProfilesByTag,
      queryItems: [URLQueryItem(name: "tag", value: trimmedTag)],
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/profiles/by-group?group=<group>`
  /// Lists persisted profiles in `prismd` belonging to the specified group
  /// for companion inspection and organization.
  public func listProfilesByGroup(group: String) async throws -> PrismFilteredProfileListResponse {
    let trimmedGroup = group.trimmingCharacters(in: .whitespacesAndNewlines)
    guard !trimmedGroup.isEmpty else {
      throw PrismDaemonCompanionError.invalidInput("group must not be empty")
    }
    return try await sendRequest(
      method: "GET",
      path: Self.pathProfilesByGroup,
      queryItems: [URLQueryItem(name: "group", value: trimmedGroup)],
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/tags/catalog`
  /// Fetches the aggregate tag and group catalog across persisted profiles in
  /// `prismd` for companion organization and vault inspection.
  public func getTagsCatalog() async throws -> PrismTagsCatalog {
    try await sendRequest(
      method: "GET",
      path: Self.pathTagsCatalog,
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/tags/matrix`
  /// Fetches the active profile tag and group usage matrix across persisted
  /// profiles on the connected `prismd` host as read-only companion telemetry.
  public func fetchTagMatrix() async throws -> PrismTagMatrixReport {
    try await sendRequest(method: "GET", path: Self.pathTagsMatrix, body: Optional<Int>.none)
  }

  /// `GET /api/v1/profiles/batch-status`
  /// Fetches aggregate running and relay status across persisted profiles on
  /// the connected `prismd` host as read-only companion telemetry.
  public func getBatchStatus() async throws -> PrismProfileBatchStatusResponse {
    try await sendRequest(
      method: "GET",
      path: Self.pathProfilesBatchStatus,
      body: Optional<Int>.none
    )
  }

  /// `POST /api/v1/profiles`
  /// Creates a desktop/Android profile record inside `prismd`.
  public func createProfile(
    name: String,
    anchorId: String,
    engineFlavor: String = "chromium"
  ) async throws -> PrismProfileSummary {
    let trimmedName = name.trimmingCharacters(in: .whitespacesAndNewlines)
    let trimmedAnchor = anchorId.trimmingCharacters(in: .whitespacesAndNewlines)
    let trimmedFlavor = engineFlavor.trimmingCharacters(in: .whitespacesAndNewlines)
    guard !trimmedName.isEmpty, !trimmedAnchor.isEmpty, !trimmedFlavor.isEmpty else {
      throw PrismDaemonCompanionError.invalidInput("name, anchorId, and engineFlavor must be non-empty")
    }
    let payload = CreateProfilePayload(
      name: trimmedName,
      anchorId: trimmedAnchor,
      engineFlavor: trimmedFlavor
    )
    return try await sendRequest(method: "POST", path: Self.pathProfiles, body: payload)
  }

  /// `GET /api/v1/profiles/<id>/bundle`
  /// Fetches a deterministic profile + metadata JSON bundle and its SHA-256 digest
  /// from `prismd` for companion inspection and vault verification.
  public func getProfileBundle(profileId: String) async throws -> PrismProfileBundleResponse {
    let validId = try Self.validatePathSegment(profileId, label: "profileId")
    let path = "\(Self.pathProfiles)/\(validId)/bundle"
    return try await sendRequest(method: "GET", path: path, body: Optional<Int>.none)
  }

  /// `GET /api/v1/profiles/<pid>/snapshots/<sid>`
  /// Retrieves metadata and SHA-256 integrity status for a single profile snapshot
  /// stored in `prismd` for companion vault verification.
  public func getProfileSnapshot(
    profileId: String,
    snapshotId: String
  ) async throws -> PrismProfileSnapshotDetail {
    let validProfileId = try Self.validatePathSegment(profileId, label: "profileId")
    let validSnapshotId = try Self.validatePathSegment(snapshotId, label: "snapshotId")
    let path = "\(Self.pathProfiles)/\(validProfileId)/snapshots/\(validSnapshotId)"
    return try await sendRequest(method: "GET", path: path, body: Optional<Int>.none)
  }

  /// `GET /api/v1/profiles/<pid>/snapshots/retention-plan?keep=<keep>`
  /// Computes a read-only snapshot retention plan for a profile stored in
  /// `prismd`, reporting how many snapshots would be kept or pruned.
  public func planSnapshotRetention(
    profileId: String,
    keep: Int = 5
  ) async throws -> PrismSnapshotRetentionPlan {
    let validProfileId = try Self.validatePathSegment(profileId, label: "profileId")
    guard keep >= 0 else {
      throw PrismDaemonCompanionError.invalidInput("keep must be non-negative")
    }
    let path = "\(Self.pathProfiles)/\(validProfileId)/snapshots/retention-plan"
    return try await sendRequest(
      method: "GET",
      path: path,
      queryItems: [URLQueryItem(name: "keep", value: String(keep))],
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/profiles/<profileId>/snapshots/diff?a=<snapshotA>&b=<snapshotB>`
  /// Compares two persisted snapshots for a profile stored in `prismd` and
  /// returns changed field names and before/after diffs for companion review.
  public func diffProfileSnapshots(
    profileId: String,
    snapshotA: String,
    snapshotB: String
  ) async throws -> PrismSnapshotDiffReport {
    let validProfileId = try Self.validatePathSegment(profileId, label: "profileId")
    let validA = try Self.validatePathSegment(snapshotA, label: "snapshotA")
    let validB = try Self.validatePathSegment(snapshotB, label: "snapshotB")
    let path = "\(Self.pathProfiles)/\(validProfileId)/snapshots/diff"
    return try await sendRequest(
      method: "GET",
      path: path,
      queryItems: [
        URLQueryItem(name: "a", value: validA),
        URLQueryItem(name: "b", value: validB),
      ],
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/profiles/check-name?name=<name>`
  /// Validates and normalizes a candidate profile name, derives its canonical
  /// slug, and checks availability across stored profiles in `prismd`.
  public func checkProfileName(name: String) async throws -> PrismProfileNameCheckResult {
    let trimmedName = name.trimmingCharacters(in: .whitespacesAndNewlines)
    guard !trimmedName.isEmpty else {
      throw PrismDaemonCompanionError.invalidInput("name must not be empty")
    }
    return try await sendRequest(
      method: "GET",
      path: Self.pathProfilesCheckName,
      queryItems: [URLQueryItem(name: "name", value: trimmedName)],
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/profiles/<pid>/validate`
  /// Validates a profile record against built-in hardware anchors in `prismd`
  /// and returns structured errors and warnings for companion inspection.
  public func validateProfile(profileId: String) async throws -> PrismProfileValidationReport {
    let validId = try Self.validatePathSegment(profileId, label: "profileId")
    let path = "\(Self.pathProfiles)/\(validId)/validate"
    return try await sendRequest(method: "GET", path: path, body: Optional<Int>.none)
  }

  /// `GET /api/v1/profiles/diff?a=<profileA>&b=<profileB>`
  /// Compares two profile records stored in `prismd` and returns the list of
  /// differing fields for companion review and sync reconciliation.
  public func diffProfiles(
    profileA: String,
    profileB: String
  ) async throws -> PrismProfileDiff {
    let validA = try Self.validatePathSegment(profileA, label: "profileA")
    let validB = try Self.validatePathSegment(profileB, label: "profileB")
    return try await sendRequest(
      method: "GET",
      path: Self.pathProfilesDiff,
      queryItems: [
        URLQueryItem(name: "a", value: validA),
        URLQueryItem(name: "b", value: validB),
      ],
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/profiles/drift`
  /// Fetches profile anchor and configuration drift telemetry across persisted
  /// profiles on the connected `prismd` host for companion inspection.
  public func fetchProfileDrift() async throws -> PrismProfileDriftReport {
    try await sendRequest(method: "GET", path: Self.pathProfilesDrift, body: Optional<Int>.none)
  }

  /// `GET /api/v1/profiles/<profileId>/preflight`
  /// Runs a read-only launch preflight check for a persisted profile on the
  /// connected `prismd` host, reporting readiness, blockers, and warnings for
  /// companion review.
  public func fetchProfilePreflight(profileId: String) async throws -> PrismProfilePreflightReport {
    let validId = try Self.validatePathSegment(profileId, label: "profileId")
    let path = "\(Self.pathProfiles)/\(validId)/preflight"
    return try await sendRequest(method: "GET", path: path, body: Optional<Int>.none)
  }

  /// `GET /api/v1/profiles/<profileId>/clone-plan?count=<count>`
  /// Computes a read-only dry-run clone plan for a persisted profile on the
  /// connected `prismd` host, returning proposed clone names, slugs, anchor
  /// assignments, and warnings for companion review.
  public func fetchProfileClonePlan(
    profileId: String,
    count: Int = 3
  ) async throws -> PrismProfileClonePlan {
    let validId = try Self.validatePathSegment(profileId, label: "profileId")
    guard count > 0 else {
      throw PrismDaemonCompanionError.invalidInput("count must be positive")
    }
    let path = "\(Self.pathProfiles)/\(validId)/clone-plan"
    return try await sendRequest(
      method: "GET",
      path: path,
      queryItems: [URLQueryItem(name: "count", value: String(count))],
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/profiles/<profileId>/export-plan?include_snapshots=<bool>`
  /// Computes a read-only dry-run export plan for a persisted profile on the
  /// connected `prismd` host, reporting estimated payload size, snapshot and
  /// tag counts, cipher parameters, and warnings for companion review.
  public func fetchProfileExportPlan(
    profileId: String,
    includeSnapshots: Bool = true
  ) async throws -> PrismProfileExportPlan {
    let validId = try Self.validatePathSegment(profileId, label: "profileId")
    let path = "\(Self.pathProfiles)/\(validId)/export-plan"
    return try await sendRequest(
      method: "GET",
      path: path,
      queryItems: [URLQueryItem(name: "include_snapshots", value: includeSnapshots ? "true" : "false")],
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/profiles/<profileId>/health-score`
  /// Computes a read-only 0-100 health score, letter grade, component flags,
  /// and itemized scoring factors for a persisted profile on the connected
  /// `prismd` host for companion telemetry review.
  public func fetchProfileHealthScore(
    profileId: String
  ) async throws -> PrismProfileHealthScoreReport {
    let validId = try Self.validatePathSegment(profileId, label: "profileId")
    let path = "\(Self.pathProfiles)/\(validId)/health-score"
    return try await sendRequest(method: "GET", path: path, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/summary`
  /// Summarizes profile, snapshot, relay, and running-process counts on the
  /// connected `prismd` host as read-only companion telemetry.
  public func getFleetSummary() async throws -> PrismFleetSummary {
    try await sendRequest(method: "GET", path: Self.pathFleetSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/quota`
  /// Fetches fleet capacity and quota utilization metrics from the connected
  /// `prismd` host as read-only companion telemetry.
  public func getFleetQuota() async throws -> PrismFleetQuota {
    try await sendRequest(method: "GET", path: Self.pathFleetQuota, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/hygiene`
  /// Fetches the fleet hygiene score, letter grade, anchor/proxy coverage,
  /// audit-chain status, and recommendations from the connected `prismd` host
  /// as read-only companion telemetry.
  public func fetchFleetHygiene() async throws -> PrismFleetHygieneReport {
    try await sendRequest(method: "GET", path: Self.pathFleetHygiene, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/timeline?limit=<limit>`
  /// Fetches recent tamper-evident audit timeline events from the connected
  /// `prismd` host as read-only companion telemetry.
  public func fetchFleetTimeline(limit: Int = 50) async throws -> PrismFleetTimelineReport {
    guard limit > 0 else {
      throw PrismDaemonCompanionError.invalidInput("limit must be positive")
    }
    return try await sendRequest(
      method: "GET",
      path: Self.pathFleetTimeline,
      queryItems: [URLQueryItem(name: "limit", value: String(limit))],
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/fleet/compliance`
  /// Evaluates read-only fleet compliance checks across persisted profiles,
  /// hardware anchors, active proxy relays, and audit-chain integrity on the
  /// connected `prismd` host as companion telemetry.
  public func fetchFleetCompliance() async throws -> PrismFleetComplianceReport {
    try await sendRequest(method: "GET", path: Self.pathFleetCompliance, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/capacity` or `GET /api/v1/fleet/capacity?max_profiles=<maxProfiles>&max_relays=<maxRelays>`
  /// Evaluates read-only fleet capacity and headroom across active profiles,
  /// proxy relays, snapshots, and hardware anchors on the connected `prismd`
  /// host as companion telemetry.
  public func fetchFleetCapacity(
    maxProfiles: Int? = nil,
    maxRelays: Int? = nil
  ) async throws -> PrismFleetCapacityReport {
    var queryItems: [URLQueryItem] = []
    if let maxProfiles {
      guard maxProfiles >= 0 else {
        throw PrismDaemonCompanionError.invalidInput("maxProfiles must be non-negative")
      }
      queryItems.append(URLQueryItem(name: "max_profiles", value: String(maxProfiles)))
    }
    if let maxRelays {
      guard maxRelays >= 0 else {
        throw PrismDaemonCompanionError.invalidInput("maxRelays must be non-negative")
      }
      queryItems.append(URLQueryItem(name: "max_relays", value: String(maxRelays)))
    }
    return try await sendRequest(
      method: "GET",
      path: Self.pathFleetCapacity,
      queryItems: queryItems.isEmpty ? nil : queryItems,
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/engines/summary`
  /// Summarizes registered browser engine manifests and integrity counts on the
  /// connected `prismd` host as read-only companion telemetry (iOS itself uses
  /// Apple's WebKit and never runs custom C++ browser engines locally).
  public func getEngineSummary() async throws -> PrismEngineSummary {
    try await sendRequest(method: "GET", path: Self.pathEnginesSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/engines/matrix`
  /// Fetches the engine-flavor-to-profile coverage matrix across active
  /// profiles and registered native engine binaries on the connected `prismd`
  /// host as read-only companion telemetry (iOS itself uses Apple's WebKit
  /// and never runs custom C++ browser engines locally).
  public func fetchEngineMatrix() async throws -> PrismEngineMatrixReport {
    try await sendRequest(method: "GET", path: Self.pathEnginesMatrix, body: Optional<Int>.none)
  }

  /// `GET /api/v1/snapshots/summary`
  /// Summarizes snapshot coverage across all active profiles on the connected
  /// `prismd` host, including aggregate counts, timestamp bounds, and
  /// per-profile snapshot counts, as read-only companion telemetry.
  public func fetchSnapshotSummary() async throws -> PrismSnapshotSummaryReport {
    try await sendRequest(method: "GET", path: Self.pathSnapshotsSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/vault/status`
  /// Inspects cryptographic vault readiness, cipher/KDF configuration, file
  /// presence, and total vault bytes on the connected `prismd` host as
  /// read-only companion telemetry.
  public func fetchVaultStatus() async throws -> PrismVaultStatusReport {
    try await sendRequest(method: "GET", path: Self.pathVaultStatus, body: Optional<Int>.none)
  }

  /// `GET /api/v1/profiles/<profileId>/activity?limit=<limit>`
  /// Fetches recent tamper-evident audit activity events associated with a
  /// persisted profile on the connected `prismd` host, along with matching
  /// event counts and latest timestamp, as read-only companion telemetry.
  public func fetchProfileActivity(
    profileId: String,
    limit: Int = 50
  ) async throws -> PrismProfileActivityReport {
    let validId = try Self.validatePathSegment(profileId, label: "profileId")
    guard limit > 0 else {
      throw PrismDaemonCompanionError.invalidInput("limit must be positive")
    }
    let path = "\(Self.pathProfiles)/\(validId)/activity"
    return try await sendRequest(
      method: "GET",
      path: path,
      queryItems: [URLQueryItem(name: "limit", value: String(limit))],
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/fleet/alerts`
  /// Evaluates read-only operational alerts across the fleet on the connected
  /// `prismd` host (audit-chain integrity, unknown hardware anchors, profiles
  /// without snapshots, and orphaned proxy relays) as companion telemetry.
  public func fetchFleetAlerts() async throws -> PrismFleetAlertsReport {
    try await sendRequest(method: "GET", path: Self.pathFleetAlerts, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/inventory`
  /// Retrieves a consolidated read-only inventory of all active profiles on the
  /// connected `prismd` host, including anchor validity, engine flavor, group
  /// name, snapshot count, and active relay status, as companion telemetry.
  public func fetchFleetInventory() async throws -> PrismFleetInventoryReport {
    try await sendRequest(method: "GET", path: Self.pathFleetInventory, body: Optional<Int>.none)
  }

  /// `GET /api/v1/anchors` or `GET /api/v1/anchors?os=<osFamily>`
  /// Lists built-in hardware anchors exposed by `prismd`, optionally filtered by OS family.
  public func listAnchors(osFamily: String? = nil) async throws -> PrismAnchorListResponse {
    try await sendRequest(
      method: "GET",
      path: Self.pathAnchors,
      queryItems: Self.osQueryItems(osFamily),
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/anchors/<id>`
  /// Retrieves a single hardware anchor descriptor by ID from `prismd`.
  public func getAnchor(anchorId: String) async throws -> PrismAnchorSummary {
    let validId = try Self.validatePathSegment(anchorId, label: "anchorId")
    let path = "\(Self.pathAnchors)/\(validId)"
    return try await sendRequest(method: "GET", path: path, body: Optional<Int>.none)
  }

  /// `GET /api/v1/anchors/compat?anchor_id=<anchorId>&engine=<engine>`
  /// Evaluates compatibility between a built-in hardware anchor and a target
  /// native engine flavor on the connected `prismd` host for companion
  /// profile configuration and validation.
  public func checkAnchorCompat(
    anchorId: String,
    engine: String
  ) async throws -> PrismAnchorCompatibilityResult {
    let trimmedAnchorId = anchorId.trimmingCharacters(in: .whitespacesAndNewlines)
    let trimmedEngine = engine.trimmingCharacters(in: .whitespacesAndNewlines)
    guard !trimmedAnchorId.isEmpty, !trimmedEngine.isEmpty else {
      throw PrismDaemonCompanionError.invalidInput("anchorId and engine must not be empty")
    }
    return try await sendRequest(
      method: "GET",
      path: Self.pathAnchorsCompat,
      queryItems: [
        URLQueryItem(name: "anchor_id", value: trimmedAnchorId),
        URLQueryItem(name: "engine", value: trimmedEngine),
      ],
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/anchors/recommend?os=<osFamily>&gpu=<gpu>&limit=<limit>`
  /// Queries `prismd` for recommended built-in hardware anchors filtered by
  /// optional OS family and GPU keyword for companion profile configuration.
  public func recommendAnchors(
    osFamily: String = "",
    gpu: String = "",
    limit: Int = 5
  ) async throws -> PrismAnchorListResponse {
    guard limit > 0 else {
      throw PrismDaemonCompanionError.invalidInput("limit must be positive")
    }
    let trimmedOs = osFamily.trimmingCharacters(in: .whitespacesAndNewlines)
    let trimmedGpu = gpu.trimmingCharacters(in: .whitespacesAndNewlines)
    return try await sendRequest(
      method: "GET",
      path: Self.pathAnchorsRecommend,
      queryItems: [
        URLQueryItem(name: "os", value: trimmedOs),
        URLQueryItem(name: "gpu", value: trimmedGpu),
        URLQueryItem(name: "limit", value: String(limit)),
      ],
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/anchors/stats`
  /// Fetches aggregate statistics across built-in hardware anchors exposed by
  /// `prismd` (`total_anchors`, `unique_timezones`, and `by_os_family`) as
  /// read-only companion telemetry.
  public func getAnchorStats() async throws -> PrismAnchorStats {
    try await sendRequest(method: "GET", path: Self.pathAnchorsStats, body: Optional<Int>.none)
  }

  /// `GET /api/v1/anchors/matrix`
  /// Fetches the hardware anchor coverage matrix across OS families, GPU
  /// vendors, and active profile bindings from the connected `prismd` host as
  /// read-only companion telemetry.
  public func fetchAnchorMatrix() async throws -> PrismAnchorCoverageMatrix {
    try await sendRequest(method: "GET", path: Self.pathAnchorsMatrix, body: Optional<Int>.none)
  }

  /// `GET /api/v1/anchors/diversity`
  /// Evaluates hardware anchor diversity and collision metrics across active
  /// profiles on the connected `prismd` host, including distinct anchors and OS
  /// families used, diversity ratio, and overused anchors, as companion telemetry.
  public func fetchAnchorDiversity() async throws -> PrismAnchorDiversityReport {
    try await sendRequest(method: "GET", path: Self.pathAnchorsDiversity, body: Optional<Int>.none)
  }

  /// `GET /api/v1/captures` or `GET /api/v1/captures?os=<osFamily>`
  /// Lists verified real-device hardware captures stored in `prismd`, optionally filtered by OS family.
  public func listCaptures(osFamily: String? = nil) async throws -> PrismCaptureListResponse {
    try await sendRequest(
      method: "GET",
      path: Self.pathCaptures,
      queryItems: Self.osQueryItems(osFamily),
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/captures/<id>`
  /// Retrieves full metadata for a single verified real-device capture stored in `prismd`.
  public func getCapture(captureId: String) async throws -> PrismDeviceCaptureDetail {
    let validId = try Self.validatePathSegment(captureId, label: "captureId")
    let path = "\(Self.pathCaptures)/\(validId)"
    return try await sendRequest(method: "GET", path: path, body: Optional<Int>.none)
  }

  /// `GET /api/v1/captures/summary`
  /// Summarizes imported real-device hardware captures stored in `prismd`
  /// (`total_captures`, `unique_gpu_renderers`, and `by_os_family`) as companion telemetry.
  public func getCaptureSummary() async throws -> PrismCaptureSummary {
    try await sendRequest(method: "GET", path: Self.pathCapturesSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/captures/matrix`
  /// Fetches the OS-family x GPU-vendor coverage matrix across stored
  /// real-device hardware captures on the connected `prismd` host as
  /// read-only companion telemetry.
  public func fetchCaptureMatrix() async throws -> PrismCaptureMatrixReport {
    try await sendRequest(method: "GET", path: Self.pathCapturesMatrix, body: Optional<Int>.none)
  }

  /// `GET /api/v1/audit-logs/summary`
  /// Summarizes the `prismd` tamper-evident audit ledger (entry count, chain validity,
  /// latest hash, and per-event breakdown) for companion integrity inspection.
  public func getAuditSummary() async throws -> PrismAuditLogSummary {
    try await sendRequest(method: "GET", path: Self.pathAuditLogsSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/audit-logs/search?event=<eventPrefix>`
  /// Searches the `prismd` tamper-evident audit ledger for entries whose event
  /// name matches the given prefix for companion integrity inspection.
  public func searchAuditLogs(eventPrefix: String) async throws -> PrismAuditLogSearchResponse {
    let trimmedPrefix = eventPrefix.trimmingCharacters(in: .whitespacesAndNewlines)
    guard !trimmedPrefix.isEmpty else {
      throw PrismDaemonCompanionError.invalidInput("eventPrefix must not be empty")
    }
    return try await sendRequest(
      method: "GET",
      path: Self.pathAuditLogsSearch,
      queryItems: [URLQueryItem(name: "event", value: trimmedPrefix)],
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/audit-logs/export`
  /// Exports the tamper-evident audit ledger from the connected `prismd` host
  /// for companion vault archival and integrity verification.
  public func exportAuditLogs() async throws -> PrismAuditLogExport {
    try await sendRequest(method: "GET", path: Self.pathAuditLogsExport, body: Optional<Int>.none)
  }

  /// `GET /api/v1/audit-logs/verify`
  /// Fetches the tamper-evident SHA-256 audit ledger verification report
  /// (chain validity, entry counts, timestamp bounds, head hash, and per-event
  /// breakdown) from the connected `prismd` host for companion integrity review.
  public func fetchAuditVerifyReport() async throws -> PrismAuditVerifyReport {
    try await sendRequest(method: "GET", path: Self.pathAuditLogsVerify, body: Optional<Int>.none)
  }

  /// `GET /api/v1/proxies/summary`
  /// Summarizes active loopback proxy relays managed by `prismd` (HTTP/SOCKS5 counts
  /// and bound profile IDs) as companion telemetry.
  public func getRelaySummary() async throws -> PrismRelaySummary {
    try await sendRequest(method: "GET", path: Self.pathProxiesSummary, body: Optional<Int>.none)
  }

  /// `POST /api/v1/proxies/validate`
  /// Validates a candidate proxy URL on the connected `prismd` host and returns
  /// parsed scheme, host, port, authentication presence, and any validation
  /// error for companion profile configuration.
  public func validateProxyUrl(url: String) async throws -> PrismProxyValidationResult {
    let trimmedURL = url.trimmingCharacters(in: .whitespacesAndNewlines)
    guard !trimmedURL.isEmpty else {
      throw PrismDaemonCompanionError.invalidInput("url must not be empty")
    }
    return try await sendRequest(
      method: "POST",
      path: Self.pathProxiesValidate,
      body: ValidateProxyURLPayload(url: trimmedURL)
    )
  }

  /// `GET /api/v1/proxies/rotation-plan` or `GET /api/v1/proxies/rotation-plan?threshold=<threshold>`
  /// Computes a read-only proxy rotation plan on the connected `prismd` host,
  /// optionally parameterized by a rotation threshold, for companion review.
  public func fetchProxyRotationPlan(threshold: Int? = nil) async throws -> PrismProxyRotationPlan {
    var queryItems: [URLQueryItem]? = nil
    if let threshold {
      guard threshold >= 0 else {
        throw PrismDaemonCompanionError.invalidInput("threshold must be non-negative")
      }
      queryItems = [URLQueryItem(name: "threshold", value: String(threshold))]
    }
    return try await sendRequest(
      method: "GET",
      path: Self.pathProxiesRotationPlan,
      queryItems: queryItems,
      body: Optional<Int>.none
    )
  }

  /// `GET /api/v1/proxies/health`
  /// Fetches loopback proxy relay health telemetry from the connected `prismd`
  /// host, including overall health status, per-scheme counts, per-relay status
  /// items, and any detected issues, as read-only companion telemetry.
  public func fetchProxyRelayHealth() async throws -> PrismProxyRelayHealthReport {
    try await sendRequest(method: "GET", path: Self.pathProxiesHealth, body: Optional<Int>.none)
  }

  /// `GET /api/v1/storage/budget` or `GET /api/v1/storage/budget?budget_bytes=<budgetBytes>`
  /// Fetches data-directory storage usage and budget utilization metrics from
  /// the connected `prismd` host, optionally parameterized by a custom byte
  /// ceiling, as read-only companion telemetry.
  public func fetchStorageBudget(budgetBytes: Int64? = nil) async throws -> PrismStorageBudgetReport {
    var queryItems: [URLQueryItem]? = nil
    if let budgetBytes {
      guard budgetBytes >= 0 else {
        throw PrismDaemonCompanionError.invalidInput("budgetBytes must be non-negative")
      }
      queryItems = [URLQueryItem(name: "budget_bytes", value: String(budgetBytes))]
    }
    return try await sendRequest(
      method: "GET",
      path: Self.pathStorageBudget,
      queryItems: queryItems,
      body: Optional<Int>.none
    )
  }

  /// `POST /api/v1/profiles/export-encrypted`
  /// Exports an AES-256-GCM + PBKDF2-HMAC-SHA256 encrypted profile sync bundle.
  public func exportEncryptedProfiles(passphrase: String) async throws -> PrismEncryptedProfileBundle {
    guard !passphrase.isEmpty else {
      throw PrismDaemonCompanionError.invalidInput("passphrase must not be empty")
    }
    return try await sendRequest(
      method: "POST",
      path: Self.pathProfilesExportEncrypted,
      body: ExportEncryptedPayload(passphrase: passphrase)
    )
  }

  /// `POST /api/v1/profiles/import-encrypted`
  /// Imports an encrypted AES-256-GCM profile sync bundle into `prismd`.
  public func importEncryptedProfiles(
    bundle: PrismEncryptedProfileBundle,
    passphrase: String
  ) async throws -> PrismImportEncryptedResult {
    guard !passphrase.isEmpty else {
      throw PrismDaemonCompanionError.invalidInput("passphrase must not be empty")
    }
    let payload = ImportEncryptedPayload(
      saltHex: bundle.saltHex,
      ivHex: bundle.ivHex,
      tagHex: bundle.tagHex,
      ciphertextHex: bundle.ciphertextHex,
      passphrase: passphrase
    )
    return try await sendRequest(
      method: "POST",
      path: Self.pathProfilesImportEncrypted,
      body: payload
    )
  }

  /// `GET /api/v1/export/manifest`
  /// Fetches a deterministic export manifest summarizing stored profiles,
  /// snapshots, and real-device captures alongside its SHA-256 digest for
  /// companion vault verification and drift detection.
  public func getExportManifest() async throws -> PrismExportManifest {
    try await sendRequest(method: "GET", path: Self.pathExportManifest, body: Optional<Int>.none)
  }

  /// `GET /api/v1/security/posture`
  /// Evaluates the daemon's read-only security posture on the connected
  /// `prismd` host (loopback binding, anti-DNS-rebinding, anti-CSRF,
  /// audit-chain integrity, vault encryption, orphaned relays, and control
  /// checks) as companion telemetry.
  public func fetchSecurityPosture() async throws -> PrismSecurityPostureReport {
    try await sendRequest(method: "GET", path: Self.pathSecurityPosture, body: Optional<Int>.none)
  }

  /// `GET /api/v1/diagnostics/safety`
  /// Retrieves the daemon's C++20 memory-safety and bounded-capacity audit
  /// report from the connected `prismd` host as read-only companion telemetry.
  public func fetchMemorySafetyAudit() async throws -> PrismMemorySafetyAuditReport {
    try await sendRequest(method: "GET", path: Self.pathDiagnosticsSafety, body: Optional<Int>.none)
  }

  /// `GET /api/v1/system/manifest`
  /// Retrieves the daemon's release manifest from the connected `prismd` host
  /// summarizing version, native architecture, license, C++20 standard,
  /// runtime invariants, resource counts, and audit-chain integrity.
  public func fetchSystemManifest() async throws -> PrismSystemManifestReport {
    try await sendRequest(method: "GET", path: Self.pathSystemManifest, body: Optional<Int>.none)
  }

  /// `GET /api/v1/proxies/audit`
  /// Audits proxy relay coverage across active profiles on the connected
  /// `prismd` host as read-only companion telemetry.
  public func fetchProxyCoverageAudit() async throws -> PrismProxyCoverageAuditReport {
    try await sendRequest(method: "GET", path: Self.pathProxiesAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/scorecard`
  /// Ranks all active profiles by their 0..100 health score on the connected
  /// `prismd` host, returning average score, grade distribution, top profiles,
  /// and profiles needing attention as read-only companion telemetry.
  public func fetchFleetScorecard() async throws -> PrismFleetScorecardReport {
    try await sendRequest(method: "GET", path: Self.pathFleetScorecard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/anchors/os-summary`
  /// Summarizes built-in hardware anchors by OS family on the connected
  /// `prismd` host (counts, catalog share percentage, distinct GPU renderers,
  /// and sample anchor IDs) as read-only companion telemetry.
  public func fetchAnchorOsSummary() async throws -> PrismAnchorOsSummaryReport {
    try await sendRequest(method: "GET", path: Self.pathAnchorsOsSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/readiness-matrix`
  /// Evaluates launch preflight readiness across all active profiles on the
  /// connected `prismd` host, returning ready/blocked counts, readiness
  /// percentage, blocker and warning code histograms, and blocked profile IDs
  /// as read-only companion telemetry.
  public func fetchFleetReadinessMatrix() async throws -> PrismFleetReadinessMatrixReport {
    try await sendRequest(method: "GET", path: Self.pathFleetReadinessMatrix, body: Optional<Int>.none)
  }

  /// `GET /api/v1/audit-logs/stats`
  /// Summarizes tamper-evident audit ledger timeline statistics on the
  /// connected `prismd` host (entry count, chain validity, distinct days and
  /// event types, most frequent event, and per-day / per-event-type counts)
  /// as read-only companion telemetry.
  public func fetchAuditTimelineStats() async throws -> PrismAuditTimelineStatsReport {
    try await sendRequest(method: "GET", path: Self.pathAuditLogsStats, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/sync-status`
  /// Summarizes encrypted sync and snapshot readiness across all active
  /// profiles on the connected `prismd` host (synced/unsynced counts, sync
  /// coverage percentage, snapshot totals, and unsynced profile IDs) as
  /// read-only companion telemetry.
  public func fetchFleetSyncStatus() async throws -> PrismFleetSyncStatusReport {
    try await sendRequest(method: "GET", path: Self.pathFleetSyncStatus, body: Optional<Int>.none)
  }

  /// `GET /api/v1/anchors/gpu-summary`
  /// Summarizes built-in hardware anchors by GPU vendor and renderer on the
  /// connected `prismd` host (total catalog anchors, distinct vendor/renderer
  /// counts, per-vendor totals, and breakdown buckets) as read-only companion
  /// telemetry.
  public func fetchAnchorGpuSummary() async throws -> PrismAnchorGpuSummaryReport {
    try await sendRequest(method: "GET", path: Self.pathAnchorsGpuSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/proxies/protocol-summary`
  /// Summarizes proxy protocol distribution and relay coverage across all
  /// active profiles on the connected `prismd` host (profile proxy totals,
  /// active relays, relay coverage percentage, and per-protocol buckets) as
  /// read-only companion telemetry.
  public func fetchProxyProtocolSummary() async throws -> PrismProxyProtocolSummaryReport {
    try await sendRequest(method: "GET", path: Self.pathProxiesProtocolSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/snapshots/age-report`
  /// Reports snapshot coverage and freshness across all active profiles on
  /// the connected `prismd` host (profile snapshot totals, coverage
  /// percentage, and per-profile snapshot age entries) as read-only
  /// companion telemetry.
  public func fetchSnapshotAgeReport() async throws -> PrismSnapshotAgeReport {
    try await sendRequest(method: "GET", path: Self.pathSnapshotsAgeReport, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/engine-distribution`
  /// Summarizes browser engine distribution across all active profiles on
  /// the connected `prismd` host (profile totals, unique engines, Chromium
  /// and Gecko counts, dominant engine, and per-engine breakdown buckets) as
  /// read-only companion telemetry.
  public func fetchFleetEngineDistribution() async throws -> PrismFleetEngineDistributionReport {
    try await sendRequest(method: "GET", path: Self.pathFleetEngineDistribution, body: Optional<Int>.none)
  }

  /// `GET /api/v1/anchors/locale-summary`
  /// Summarizes built-in hardware anchors by locale and timezone on the
  /// connected `prismd` host (total catalog anchors, unique locale/timezone
  /// counts, and per-locale / per-timezone breakdown buckets) as read-only
  /// companion telemetry.
  public func fetchAnchorLocaleSummary() async throws -> PrismAnchorLocaleSummaryReport {
    try await sendRequest(method: "GET", path: Self.pathAnchorsLocaleSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/tag-summary`
  /// Summarizes profile tag usage across all active profiles on the
  /// connected `prismd` host (profile totals, tagged and untagged counts,
  /// unique tags, tag coverage percentage, and top tag breakdown buckets)
  /// as read-only companion telemetry.
  public func fetchFleetTagSummary() async throws -> PrismFleetTagSummaryReport {
    try await sendRequest(method: "GET", path: Self.pathFleetTagSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/anchors/screen-summary`
  /// Summarizes built-in hardware anchors by screen resolution and device
  /// pixel ratio (DPR) on the connected `prismd` host (total catalog
  /// anchors, unique resolution and DPR counts, and per-resolution / per-DPR
  /// breakdown buckets) as read-only companion telemetry.
  public func fetchAnchorScreenSummary() async throws -> PrismAnchorScreenSummaryReport {
    try await sendRequest(method: "GET", path: Self.pathAnchorsScreenSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/anchor-coverage`
  /// Summarizes hardware anchor coverage across all active profiles on the
  /// connected `prismd` host (total profiles, valid and missing anchor counts,
  /// unique anchors used, catalog anchor count, valid coverage percentage,
  /// and top anchor breakdown buckets) as read-only companion telemetry.
  public func fetchFleetAnchorCoverage() async throws -> PrismFleetAnchorCoverageReport {
    try await sendRequest(method: "GET", path: Self.pathFleetAnchorCoverage, body: Optional<Int>.none)
  }

  /// `GET /api/v1/audit-logs/actors`
  /// Summarizes tamper-evident audit ledger entries by actor and action on
  /// the connected `prismd` host (total events, unique actor and action
  /// counts, and per-actor / per-action breakdown buckets) as read-only
  /// companion telemetry.
  public func fetchAuditActorSummary() async throws -> PrismAuditActorSummaryReport {
    try await sendRequest(method: "GET", path: Self.pathAuditLogsActors, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/proxy-health`
  /// Summarizes proxy relay health and coverage across all active profiles on
  /// the connected `prismd` host (total profiles, proxied/direct counts,
  /// active and inactive relay counts, active relay coverage percentage, and
  /// per-profile proxy health entries) as read-only companion telemetry.
  public func fetchFleetProxyHealth() async throws -> PrismFleetProxyHealthReport {
    try await sendRequest(method: "GET", path: Self.pathFleetProxyHealth, body: Optional<Int>.none)
  }

  /// `GET /api/v1/anchors/cpu-summary`
  /// Summarizes built-in hardware anchors by CPU core count and memory size
  /// on the connected `prismd` host (total catalog anchors, unique core and
  /// memory counts, and per-core / per-memory breakdown buckets) as read-only
  /// companion telemetry.
  public func fetchAnchorCpuSummary() async throws -> PrismAnchorCpuSummaryReport {
    try await sendRequest(method: "GET", path: Self.pathAnchorsCpuSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/os-distribution`
  /// Summarizes OS family distribution across all active profiles on the
  /// connected `prismd` host (total profiles, resolved and unresolved anchor
  /// counts, unique OS families, dominant OS family, and per-OS breakdown
  /// buckets) as read-only companion telemetry.
  public func fetchFleetOsDistribution() async throws -> PrismFleetOsDistributionReport {
    try await sendRequest(method: "GET", path: Self.pathFleetOsDistribution, body: Optional<Int>.none)
  }

  /// `GET /api/v1/captures/os-breakdown`
  /// Summarizes built-in real-device capture corpus distribution by OS family
  /// on the connected `prismd` host (total built-in captures, unique OS family
  /// count, and per-OS breakdown buckets) as read-only companion telemetry.
  public func fetchCaptureOsBreakdown() async throws -> PrismCaptureOsBreakdownReport {
    try await sendRequest(method: "GET", path: Self.pathCapturesOsBreakdown, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/health-summary`
  /// Summarizes fleet-wide profile health across all active profiles on the
  /// connected `prismd` host (total, healthy, warning, and critical profile
  /// counts, average health score, overall fleet grade, and per-status
  /// breakdown buckets) as read-only companion telemetry.
  public func fetchFleetHealthSummary() async throws -> PrismFleetHealthSummaryReport {
    try await sendRequest(method: "GET", path: Self.pathFleetHealthSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/vault/key-status`
  /// Inspects zero-knowledge vault cryptographic key metadata and storage
  /// readiness on the connected `prismd` host (cipher suite, KDF, key/nonce/tag
  /// bit lengths, profile and snapshot counts, data directory readiness, and
  /// zero-knowledge enforcement status) as read-only companion telemetry.
  public func fetchVaultKeyStatus() async throws -> PrismVaultKeyStatusReport {
    try await sendRequest(method: "GET", path: Self.pathVaultKeyStatus, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/policy-audit`
  /// Audits fleet-wide profile policy compliance across all active profiles on
  /// the connected `prismd` host (total, compliant, and non-compliant profile
  /// counts, overall compliance percentage, total findings, and per-profile
  /// audit entries) as read-only companion telemetry.
  public func fetchFleetPolicyAudit() async throws -> PrismFleetPolicyAuditReport {
    try await sendRequest(method: "GET", path: Self.pathFleetPolicyAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/proxies/latency-summary`
  /// Summarizes configured proxy relay readiness and protocol breakdown across
  /// all active profiles on the connected `prismd` host (total configured,
  /// active, inactive, HTTP, and SOCKS5 relay counts, ready ratio percentage,
  /// and per-relay status items) as read-only companion telemetry.
  public func fetchRelayLatencySummary() async throws -> PrismRelayLatencySummaryReport {
    try await sendRequest(method: "GET", path: Self.pathProxiesLatencySummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/snapshot-coverage`
  /// Summarizes snapshot backup coverage across all active profiles on the
  /// connected `prismd` host (total, covered, and uncovered profile counts,
  /// total snapshots, average snapshots per profile, coverage percentage,
  /// and uncovered profile IDs) as read-only companion telemetry.
  public func fetchFleetSnapshotCoverage() async throws -> PrismFleetSnapshotCoverageReport {
    try await sendRequest(method: "GET", path: Self.pathFleetSnapshotCoverage, body: Optional<Int>.none)
  }

  /// `GET /api/v1/engines/patch-summary`
  /// Summarizes native Chromium and Gecko patch series counts and manifest
  /// presence on the connected `prismd` host as read-only companion telemetry
  /// (iOS itself uses Apple's WebKit and never runs custom C++ browser engines
  /// locally).
  public func fetchEnginePatchSummary() async throws -> PrismEnginePatchSummaryReport {
    try await sendRequest(method: "GET", path: Self.pathEnginesPatchSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fleet/audit-digest`
  /// Summarizes fleet-wide audit ledger digest and chain integrity across
  /// active profiles on the connected `prismd` host (total events, chain
  /// validity, latest hash, unique action count, unique referenced profile
  /// count, and average events per profile) as read-only companion telemetry.
  public func fetchFleetAuditDigest() async throws -> PrismFleetAuditDigestReport {
    try await sendRequest(method: "GET", path: Self.pathFleetAuditDigest, body: Optional<Int>.none)
  }

  /// `GET /api/v1/anchors/platform-matrix`
  /// Summarizes built-in hardware anchors as an OS-family by GPU-backend
  /// matrix on the connected `prismd` host (total catalog anchors, unique
  /// OS/backend pairs, and per-pair cell counts and percentages) as read-only
  /// companion telemetry.
  public func fetchAnchorPlatformMatrix() async throws -> PrismAnchorPlatformMatrixReport {
    try await sendRequest(method: "GET", path: Self.pathAnchorsPlatformMatrix, body: Optional<Int>.none)
  }

  /// `GET /api/v1/fonts/registry-status`
  /// Inspects bundled cross-OS font registry availability and isolation
  /// posture on the connected `prismd` host (font root presence, supported OS
  /// families, packs present on disk, total expected core fonts, cross-OS
  /// isolation enforcement, and registered OS font pack entries) as read-only
  /// companion telemetry.
  public func fetchBundledFontRegistryStatus() async throws -> PrismBundledFontRegistryStatusReport {
    try await sendRequest(method: "GET", path: Self.pathFontsRegistryStatus, body: Optional<Int>.none)
  }

  /// `GET /api/v1/vault/portable-key-status`
  /// Inspects portable vault key readiness and cross-device sync compatibility
  /// on the connected `prismd` host (portable key version, key derivation,
  /// cipher suite, machine-binding posture, cross-device sync compatibility,
  /// and portable profile readiness) as read-only companion telemetry.
  public func fetchPortableKeyStatus() async throws -> PrismPortableKeyStatusReport {
    try await sendRequest(method: "GET", path: Self.pathVaultPortableKeyStatus, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/rfp-isolation-status`
  /// Inspects Resist Fingerprinting (RFP) and first-party isolation posture
  /// across active profiles on the connected `prismd` host (first-party
  /// isolation enforcement, letterboxing status and step dimensions, rAF
  /// timing coarsening, cross-OS font isolation, and profile isolation
  /// coverage) as read-only companion telemetry.
  public func fetchRfpIsolationStatus() async throws -> PrismRfpIsolationStatusReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyRfpIsolationStatus, body: Optional<Int>.none)
  }

  /// `GET /api/v1/relays/pool-diagnostics`
  /// Evaluates proxy relay pool diagnostics across active profiles on the
  /// connected `prismd` host (total, proxy-bound, and direct profile counts,
  /// active relays, loopback-only bind posture, DNS leak guard enforcement,
  /// and proxy coverage percentage) as read-only companion telemetry.
  public func fetchRelayPoolDiagnostics() async throws -> PrismRelayPoolDiagnosticsReport {
    try await sendRequest(method: "GET", path: Self.pathRelaysPoolDiagnostics, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/cookie-isolation-audit`
  /// Audits per-profile cookie jar isolation across active profiles on the
  /// connected `prismd` host (per-profile database partitioning, first-party
  /// cookie jar enforcement, portable cookie key wrapping, total and isolated
  /// jar counts, and isolation compliance percentage) as read-only companion
  /// telemetry.
  public func fetchCookieIsolationAudit() async throws -> PrismCookieIsolationAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyCookieIsolationAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/vault/rotation-plan`
  /// Retrieves the zero-downtime vault key rotation plan from the connected
  /// `prismd` host (active cipher and KDF, zero-downtime support, profile and
  /// snapshot counts, recommended batch size, and estimated rotation batches)
  /// as read-only companion telemetry.
  public func fetchVaultRotationPlan() async throws -> PrismVaultRotationPlanReport {
    try await sendRequest(method: "GET", path: Self.pathVaultRotationPlan, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/dns-partition-audit`
  /// Audits per-profile DNS partitioning across active profiles on the
  /// connected `prismd` host (per-profile DNS cache isolation, proxy-tunneled
  /// DNS enforcement, host OS DNS fallback suppression, profile and active
  /// relay counts, and DNS isolation coverage percentage) as read-only
  /// companion telemetry.
  public func fetchDnsPartitionAudit() async throws -> PrismDnsPartitionAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyDnsPartitionAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/engine/shader-coherence-status`
  /// Inspects shader, canvas warmup, and WebAudio FFT coherence posture across
  /// built-in hardware anchors and active profiles on the connected `prismd`
  /// host (WebGL2 precision anchoring, deterministic canvas warmup, WebAudio
  /// FFT floor enforcement, graphics backend anchor counts, and active profile
  /// count) as read-only companion telemetry.
  public func fetchShaderCoherenceStatus() async throws -> PrismShaderCoherenceStatusReport {
    try await sendRequest(method: "GET", path: Self.pathEngineShaderCoherenceStatus, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/storage-partition-audit`
  /// Audits per-profile storage partitioning across active profiles on the
  /// connected `prismd` host (FPI storage key enforcement, BroadcastChannel,
  /// SharedWorker, and Web Locks isolation, GiB quota bucketing, profile and
  /// partitioned profile counts, and partition coverage percentage) as
  /// read-only companion telemetry.
  public func fetchStoragePartitionAudit() async throws -> PrismStoragePartitionAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyStoragePartitionAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/tls-partition-status`
  /// Inspects per-profile TLS and QUIC isolation posture across active
  /// profiles and proxy relays on the connected `prismd` host (FPI TLS session
  /// ticket isolation, OCSP cache isolation, client certificate cache
  /// isolation, QUIC coalescing isolation, active profile and relay counts,
  /// and TLS isolation coverage percentage) as read-only companion telemetry.
  public func fetchTlsPartitionStatus() async throws -> PrismTlsPartitionStatusReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyTlsPartitionStatus, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/network-header-coherence`
  /// Inspects per-profile network header coherence across active profiles on
  /// the connected `prismd` host (RFP `Accept-Language` normalization, strict
  /// `Referer` trimming, OS-coherent Client Hints, FPI WebSocket/SSE
  /// isolation, profile and coherent profile counts, and coherence coverage
  /// percentage) as read-only companion telemetry.
  public func fetchNetworkHeaderCoherence() async throws -> PrismNetworkHeaderCoherenceReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyNetworkHeaderCoherence, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/media-surface-isolation`
  /// Audits per-profile media and device surface isolation across active
  /// profiles on the connected `prismd` host (audio `sinkId` isolation,
  /// battery and vibration API suppression, Wake Lock and EyeDropper guards,
  /// WebRTC RTP order anchoring, profile and isolated profile counts, and
  /// isolation coverage percentage) as read-only companion telemetry.
  public func fetchMediaSurfaceIsolation() async throws -> PrismMediaSurfaceIsolationReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyMediaSurfaceIsolation, body: Optional<Int>.none)
  }

  /// `GET /api/v1/engine/canvas-webgpu-coherence`
  /// Inspects per-profile Canvas and WebGPU coherence posture across active
  /// profiles on the connected `prismd` host (color-space anchoring,
  /// deterministic PNG filtering, WebGPU timestamp coarsening and bucket
  /// granularity, preferred canvas format anchoring, profile and coherent
  /// profile counts, and coherence coverage percentage) as read-only companion
  /// telemetry.
  public func fetchCanvasWebGpuCoherence() async throws -> PrismCanvasWebGpuCoherenceReport {
    try await sendRequest(method: "GET", path: Self.pathEngineCanvasWebGpuCoherence, body: Optional<Int>.none)
  }

  /// `GET /api/v1/vault/zero-knowledge-audit`
  /// Audits zero-knowledge vault compliance across active profiles and
  /// snapshots on the connected `prismd` host (cipher suite, KDF, zero
  /// plaintext at rest, local key custody, AEAD tag verification, audited
  /// profile and snapshot counts, and compliance score percentage) as
  /// read-only companion telemetry.
  public func fetchVaultZeroKnowledgeAudit() async throws -> PrismVaultZeroKnowledgeAuditReport {
    try await sendRequest(method: "GET", path: Self.pathVaultZeroKnowledgeAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/webrtc-leak-audit`
  /// Audits per-profile WebRTC leak protection across active profiles and
  /// proxy relays on the connected `prismd` host (private LAN IP blocking,
  /// mDNS local host stripping, ephemeral ICE ufrag enforcement, total and
  /// proxy-protected profile counts, active relays, and leak protection
  /// percentage) as read-only companion telemetry.
  public func fetchWebRtcLeakAudit() async throws -> PrismWebRtcLeakAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyWebRtcLeakAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/locale-sensor-coherence`
  /// Inspects per-profile locale and sensor coherence posture across active
  /// profiles on the connected `prismd` host (BCP-47 timezone coherence,
  /// desktop touch-point clamping, desktop motion-sensor blocking, media
  /// device label masking, profile and coherent profile counts, and coherence
  /// coverage percentage) as read-only companion telemetry.
  public func fetchLocaleSensorCoherence() async throws -> PrismLocaleSensorCoherenceReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyLocaleSensorCoherence, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/webcodecs-peripheral-guard`
  /// Inspects per-profile WebCodecs and peripheral API guard posture across
  /// active profiles on the connected `prismd` host (WebCodecs concurrency
  /// clamping, max concurrent decoders, default peripheral API blocking,
  /// Bluetooth discovery suppression, profile and guarded profile counts, and
  /// guard coverage percentage) as read-only companion telemetry.
  public func fetchWebCodecsPeripheralGuard() async throws -> PrismWebCodecsPeripheralGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyWebCodecsPeripheralGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/fpi-network-summary`
  /// Summarizes first-party isolation (FPI) network posture across active
  /// profiles and proxy relays on the connected `prismd` host (DNS prefetch
  /// isolation, HTTP/3 GREASE coherence, CSP reporting partitioning, ad topics
  /// suppression, strict storage access, profile and active relay counts, and
  /// FPI compliance percentage) as read-only companion telemetry.
  public func fetchFpiNetworkSummary() async throws -> PrismFpiNetworkSummaryReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyFpiNetworkSummary, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/timing-precision-audit`
  /// Audits per-profile timing precision protection across active profiles on
  /// the connected `prismd` host (timer coarsening, `performance.now`
  /// resolution in microseconds, SharedArrayBuffer isolation, deterministic
  /// per-profile jitter, profile and audited profile counts, and coverage
  /// percentage) as read-only companion telemetry.
  public func fetchTimingPrecisionAudit() async throws -> PrismTimingPrecisionAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyTimingPrecisionAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/relays/circuit-isolation`
  /// Audits per-profile proxy relay circuit isolation across active profiles
  /// on the connected `prismd` host (per-profile circuit isolation, credential
  /// redaction enforcement, total, relay-backed, and direct profile counts,
  /// isolated circuit count, and isolation coverage percentage) as read-only
  /// companion telemetry.
  public func fetchRelayCircuitIsolation() async throws -> PrismRelayCircuitIsolationReport {
    try await sendRequest(method: "GET", path: Self.pathRelaysCircuitIsolation, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/chips-bounce-isolation`
  /// Audits per-profile CHIPS partitioned cookies, bounce tracking purge, and
  /// storage bucket isolation across active profiles on the connected `prismd`
  /// host (CHIPS enforcement, bounce tracking purge, storage bucket isolation,
  /// total and protected profile counts, and protection coverage percentage) as
  /// read-only companion telemetry.
  public func fetchChipsBounceIsolation() async throws -> PrismChipsBounceIsolationReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyChipsBounceIsolation, body: Optional<Int>.none)
  }

  /// `GET /api/v1/vault/kdf-integrity`
  /// Audits per-profile vault KDF integrity posture across active profiles on
  /// the connected `prismd` host (AES-256-GCM enforcement, portable profile key
  /// isolation, zero plaintext leakage, minimum KDF iterations, total and
  /// encrypted profile counts, and integrity coverage percentage) as read-only
  /// companion telemetry.
  public func fetchVaultKdfIntegrity() async throws -> PrismVaultKdfIntegrityReport {
    try await sendRequest(method: "GET", path: Self.pathVaultKdfIntegrity, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/font-subframe-coherence`
  /// Inspects per-profile font and subframe coherence posture across active
  /// profiles on the connected `prismd` host (OS-bundled font enforcement,
  /// maximum exposed font count, subframe commit coarsening, seeded
  /// OffscreenCanvas, total and coherent profile counts, and coherence
  /// percentage) as read-only companion telemetry.
  public func fetchFontSubframeCoherence() async throws -> PrismFontSubframeCoherenceReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyFontSubframeCoherence, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/network-ech-alps-status`
  /// Inspects per-profile ECH, ALPS, Early Hints (103), and NEL isolation
  /// posture across active profiles on the connected `prismd` host (partitioned
  /// ECH config, coherent TLS ALPS, isolated 103 Early Hints, suppressed NEL
  /// reporting, total and isolated profile counts, and isolation percentage) as
  /// read-only companion telemetry.
  public func fetchNetworkEchAlpsStatus() async throws -> PrismNetworkEchAlpsStatusReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyNetworkEchAlpsStatus, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/audio-webauthn-guard`
  /// Inspects per-profile audio and WebAuthn guard posture across active
  /// profiles on the connected `prismd` host (deterministic biquad filter
  /// coefficients, clamped dynamics compressor reduction, isolated WebAuthn
  /// PRF, coarsened Media Session metadata, total and guarded profile counts,
  /// and guard coverage percentage) as read-only companion telemetry.
  public func getAudioWebAuthnGuard() async throws -> PrismAudioWebAuthnGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyAudioWebAuthnGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/cookiestore-sync-isolation`
  /// Inspects per-profile CookieStore, Background Sync, Push, and DoH
  /// isolation posture across active profiles on the connected `prismd` host
  /// (CookieStore FPI enforcement, isolated Background Sync, partitioned Push
  /// subscriptions, isolated DoH bootstrap, total and isolated profile counts,
  /// and isolation coverage percentage) as read-only companion telemetry.
  public func getCookieStoreSyncIsolation() async throws -> PrismCookieStoreSyncIsolationReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyCookieStoreSyncIsolation, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/webgpu-pipeline-isolation`
  /// Inspects per-profile WebGPU pipeline isolation posture across active
  /// profiles on the connected `prismd` host (partitioned pipeline cache,
  /// deterministic WGSL f32 math, isolated shader warmup, total and isolated
  /// profile counts, and isolation percentage) as read-only companion telemetry.
  public func getWebgpuPipelineIsolation() async throws -> PrismWebgpuPipelineIsolationReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyWebgpuPipelineIsolation, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/letterbox-sctp-audit`
  /// Audits per-profile 200x100 letterboxing, container query clamping,
  /// Window Controls Overlay geometry clamping, and SCTP DataChannel guard
  /// posture across active profiles on the connected `prismd` host (total and
  /// compliant profile counts and compliance percentage) as read-only companion
  /// telemetry.
  public func getLetterboxSctpAudit() async throws -> PrismLetterboxSctpAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyLetterboxSctpAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/qpack-ticket-partition`
  /// Inspects per-profile QPACK dynamic table partitioning, FPI TLS session
  /// ticket isolation, and WebTransport MTU clamping posture across active
  /// profiles on the connected `prismd` host (total and isolated profile
  /// counts and isolation percentage) as read-only companion telemetry.
  public func getQpackTicketPartition() async throws -> PrismQpackTicketPartitionReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyQpackTicketPartition, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/bfcache-ime-guard`
  /// Inspects per-profile BFCache cross-site eviction, prerender FPI guard,
  /// IME bounds letterboxing, and VirtualKeyboard geometry clamping posture
  /// across active profiles on the connected `prismd` host (total and guarded
  /// profile counts and guard percentage) as read-only companion telemetry.
  public func getBfcacheImeGuard() async throws -> PrismBfcacheImeGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyBfcacheImeGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/svcb-grease-guard`
  /// Inspects per-profile SVCB/HTTPS ECH retry config partitioning, HTTP/3
  /// GREASE frame seeding, and Periodic Background Sync gating posture across
  /// active profiles on the connected `prismd` host (total and protected
  /// profile counts and protection percentage) as read-only companion telemetry.
  public func getSvcbGreaseGuard() async throws -> PrismSvcbGreaseGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacySvcbGreaseGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/broadcast-clipboard-guard`
  /// Inspects per-profile BroadcastChannel FPI isolation, Clipboard API custom
  /// format guarding, Canvas color space anchoring, and fullscreen letterbox
  /// clamping posture across active profiles on the connected `prismd` host
  /// (total and isolated profile counts and isolation percentage) as read-only
  /// companion telemetry.
  public func getBroadcastClipboardGuard() async throws -> PrismBroadcastClipboardGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyBroadcastClipboardGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/http2-alpn-coherence`
  /// Inspects per-profile HTTP/2 initial window anchoring, TLS ALPN protocol
  /// ordering validity, and Service Worker navigation preload FPI gating
  /// posture across active profiles on the connected `prismd` host (total and
  /// coherent profile counts and coherence percentage) as read-only companion
  /// telemetry.
  public func getHttp2AlpnCoherence() async throws -> PrismHttp2AlpnCoherenceReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyHttp2AlpnCoherence, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/pointer-viewport-guard`
  /// Inspects per-profile Pointer Lock delta coarsening, VisualViewport
  /// letterboxing, HDR dynamic-range media query anchoring, and IndexedDB FPI
  /// bucketing posture across active profiles on the connected `prismd` host
  /// (total and guarded profile counts and guard percentage) as read-only
  /// companion telemetry.
  public func getPointerViewportGuard() async throws -> PrismPointerViewportGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyPointerViewportGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/quic-grease-coherence`
  /// Inspects per-profile QUIC Initial packet padding, HTTP/3 GREASE frame and
  /// setting anchoring, and Fetch `keepalive` FPI partitioning posture across
  /// active profiles on the connected `prismd` host (total and coherent profile
  /// counts and coherence percentage) as read-only companion telemetry.
  public func getQuicGreaseCoherence() async throws -> PrismQuicGreaseCoherenceReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyQuicGreaseCoherence, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/wasm-font-visibility-guard`
  /// Inspects per-profile WebAssembly linear memory page clamping, bundled
  /// font-visibility enforcement, WebGPU storage-texture format anchoring, and
  /// `scrollend` event timing coarsening posture across active profiles on the
  /// connected `prismd` host (total and guarded profile counts and guard
  /// percentage) as read-only companion telemetry.
  public func getWasmFontVisibilityGuard() async throws -> PrismWasmFontVisibilityGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyWasmFontVisibilityGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/quic-spinbit-settings-guard`
  /// Inspects per-profile QUIC latency spin-bit zeroing, HTTP/2 `SETTINGS`
  /// frame ordering validation, and HTTP `103 Early Hints` FPI partitioning
  /// posture across active profiles on the connected `prismd` host (total and
  /// guarded profile counts and guard percentage) as read-only companion
  /// telemetry.
  public func getQuicSpinbitSettingsGuard() async throws -> PrismQuicSpinbitSettingsGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyQuicSpinbitSettingsGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/dtls-relaxed-simd-audit`
  /// Inspects per-profile WebRTC DTLS ephemeral certificate FPI isolation,
  /// WebAssembly Relaxed SIMD gating, `IntersectionObserver` timing coarsening,
  /// and Speculation Rules FPI gating posture across active profiles on the
  /// connected `prismd` host (total and audited profile counts and audit
  /// percentage) as read-only companion telemetry.
  public func getDtlsRelaxedSimdAudit() async throws -> PrismDtlsRelaxedSimdAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyDtlsRelaxedSimdAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/vault-key-rotation-audit`
  /// Inspects per-profile AES-256-GCM AEAD cipher enforcement, Argon2
  /// key-derivation hardening, and zero-knowledge passphrase isolation posture
  /// across active profiles on the connected `prismd` host (total and audited
  /// profile counts and audit percentage) as read-only companion telemetry.
  public func getVaultKeyRotationAudit() async throws -> PrismVaultKeyRotationAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyVaultKeyRotationAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/relay-dns-leak-guard`
  /// Inspects per-profile SOCKS5h remote DNS resolution enforcement,
  /// DNS-over-HTTPS (DoH) first-party isolation (FPI) circuit isolation, WebRTC
  /// local IP masking, and DNS prefetch disabling posture across active profiles
  /// on the connected `prismd` host (total and guarded profile counts and guard
  /// percentage) as read-only companion telemetry.
  public func getRelayDnsLeakGuard() async throws -> PrismRelayDnsLeakGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyRelayDnsLeakGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/tls-keyshare-weblocks-guard`
  /// Inspects per-profile TLS 1.3 `key_share` extension ordering anchoring,
  /// Web Locks API first-party isolation (FPI) partitioning, and Shared Storage
  /// API disabling posture across active profiles on the connected `prismd`
  /// host (total and guarded profile counts and guard percentage) as read-only
  /// companion telemetry.
  public func getTlsKeyshareWeblocksGuard() async throws -> PrismTlsKeyshareWeblocksGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyTlsKeyshareWeblocksGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/resize-observer-text-audit`
  /// Inspects per-profile `ResizeObserver` entry quantization, Canvas 2D
  /// `TextMetrics` quantization, CSS `font-feature-settings` anchoring, and
  /// WebRTC ICE ephemeral `ufrag` isolation posture across active profiles on
  /// the connected `prismd` host (total and audited profile counts and audit
  /// percentage) as read-only companion telemetry.
  public func getResizeObserverTextAudit() async throws -> PrismResizeObserverTextAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyResizeObserverTextAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/privacy-sandbox-fpi-guard`
  /// Inspects per-profile Topics API disabling, Fenced Frames first-party
  /// isolation (FPI) gating, and Private State / Trust Tokens API disabling
  /// posture across active profiles on the connected `prismd` host (total and
  /// guarded profile counts and guard percentage) as read-only companion
  /// telemetry.
  public func getPrivacySandboxFpiGuard() async throws -> PrismPrivacySandboxFpiGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacySandboxFpiGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/loaf-quic-datagram-audit`
  /// Inspects per-profile Long Animation Frames (LoAF) timing coarsening, QUIC
  /// `DATAGRAM` frame MTU clamping, TLS 1.3 `signature_algorithms` extension
  /// ordering anchoring, and WebGL/WebGPU texture sampler anisotropy anchoring
  /// posture across active profiles on the connected `prismd` host (total and
  /// audited profile counts and audit percentage) as read-only companion
  /// telemetry.
  public func getLoafQuicDatagramAudit() async throws -> PrismLoafQuicDatagramAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyLoafQuicDatagramAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/css-media-font-synthesis-guard`
  /// Inspects per-profile CSS `prefers-reduced-motion` media query anchoring,
  /// CSS `font-synthesis` clamping, and SVG current transformation matrix (CTM)
  /// quantization posture across active profiles on the connected `prismd`
  /// host (total and guarded profile counts and guard percentage) as read-only
  /// companion telemetry.
  public func getCssMediaFontSynthesisGuard() async throws -> PrismCssMediaFontSynthesisGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyCssMediaFontSynthesisGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/webrtc-wasm-gc-audit`
  /// Inspects per-profile WebRTC Encoded Transform timing coarsening,
  /// WebAssembly GC (WasmGC) timing clamping, Web Audio HRTF anchoring, and
  /// `Intl.DisplayNames` anchoring posture across active profiles on the
  /// connected `prismd` host (total and audited profile counts and audit
  /// percentage) as read-only companion telemetry.
  public func getWebrtcWasmGcAudit() async throws -> PrismWebrtcWasmGcAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyWebrtcWasmGcAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/svg-tls-record-guard`
  /// Inspects per-profile SVG filter timing coarsening, TLS record size limit
  /// anchoring, and SVG text bounding-box quantization posture across active
  /// profiles on the connected `prismd` host (total and guarded profile counts
  /// and guard percentage) as read-only companion telemetry.
  public func getSvgTlsRecordGuard() async throws -> PrismSvgTlsRecordGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacySvgTlsRecordGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/webgpu-subgrid-fpi-audit`
  /// Inspects per-profile WebGPU adapter limits anchoring, CSS Subgrid layout
  /// metrics quantization, and Storage Access first-party isolation (FPI)
  /// partitioning posture across active profiles on the connected `prismd` host
  /// (total and audited profile counts and audit percentage) as read-only
  /// companion telemetry.
  public func getWebGpuSubgridFpiAudit() async throws -> PrismWebGpuSubgridFpiAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyWebGpuSubgridFpiAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/vault-passphrase-hygiene`
  /// Inspects per-profile vault passphrase minimum entropy enforcement,
  /// memory-hard KDF parameter hardening, and passphrase reuse blocking posture
  /// across active profiles on the connected `prismd` host (total and compliant
  /// profile counts and hygiene percentage) as read-only companion telemetry.
  public func getVaultPassphraseHygiene() async throws -> PrismVaultPassphraseHygieneReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyVaultPassphraseHygiene, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/relay-circuit-entropy-audit`
  /// Inspects per-profile ephemeral relay circuit nonce verification, relay hop
  /// diversity anchoring, and circuit rotation interval enforcement posture
  /// across active profiles on the connected `prismd` host (total and audited
  /// profile counts and audit percentage) as read-only companion telemetry.
  public func getRelayCircuitEntropyAudit() async throws -> PrismRelayCircuitEntropyAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyRelayCircuitEntropyAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/canvas-text-metrics-guard`
  /// Inspects per-profile Canvas `measureText` quantization, font bounding-box
  /// normalization, and subpixel glyph noise bounding posture across active
  /// profiles on the connected `prismd` host (total and guarded profile counts
  /// and guard percentage) as read-only companion telemetry.
  public func getCanvasTextMetricsGuard() async throws -> PrismCanvasTextMetricsGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyCanvasTextMetricsGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/http3-qpack-entropy-audit`
  /// Inspects per-profile HTTP/3 QPACK dynamic table capping, HTTP/3 SETTINGS
  /// ordering anchoring, and QPACK blocked-stream bounding posture across
  /// active profiles on the connected `prismd` host (total and audited profile
  /// counts and audit percentage) as read-only companion telemetry.
  public func getHttp3QpackEntropyAudit() async throws -> PrismHttp3QpackEntropyAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyHttp3QpackEntropyAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/webaudio-fft-entropy-guard`
  /// Inspects per-profile WebAudio AnalyserNode FFT bin quantization, offline
  /// audio render normalization, and AudioContext sample-rate anchoring posture
  /// across active profiles on the connected `prismd` host (total and guarded
  /// profile counts and guard percentage) as read-only companion telemetry.
  public func getWebAudioFftEntropyGuard() async throws -> PrismWebAudioFftEntropyGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyWebAudioFftEntropyGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/quic-transport-order-audit`
  /// Inspects per-profile QUIC transport parameter ordering anchoring, Initial
  /// packet padding normalization, and GREASE transport parameter verification
  /// posture across active profiles on the connected `prismd` host (total and
  /// audited profile counts and audit percentage) as read-only companion telemetry.
  public func getQuicTransportOrderAudit() async throws -> PrismQuicTransportOrderAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyQuicTransportOrderAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/webgpu-workgroup-isolation-guard`
  /// Inspects per-profile WebGPU workgroup storage bucketing, coarsened
  /// `GPUBuffer.mapAsync()` timing, masked adapter feature tiers, and clamped
  /// shader uniform vector limits posture across active profiles on the
  /// connected `prismd` host (total and guarded profile counts and guard
  /// percentage) as read-only companion telemetry.
  public func getWebGpuWorkgroupIsolationGuard() async throws -> PrismWebGpuWorkgroupIsolationGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyWebGpuWorkgroupIsolationGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/fpi-tokens-locks-audit`
  /// Inspects per-profile first-party-isolated Private State Tokens
  /// partitioning, Topics API epoch isolation, storage-keyed Web Locks
  /// partitioning, and FedCM sign-in status partitioning posture across active
  /// profiles on the connected `prismd` host (total and audited profile counts
  /// and audit percentage) as read-only companion telemetry.
  public func getFpiTokensLocksAudit() async throws -> PrismFpiTokensLocksAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyFpiTokensLocksAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/webgpu-storage-alignment-guard`
  /// Inspects per-profile WebGPU storage buffer offset alignment tiering,
  /// anchored uniform buffer alignment, masked bind group layout limits, and
  /// fixed dynamic offset granularity posture across active profiles on the
  /// connected `prismd` host (total and guarded profile counts and guard
  /// percentage) as read-only companion telemetry.
  public func getWebGpuStorageAlignmentGuard() async throws -> PrismWebGpuStorageAlignmentGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyWebGpuStorageAlignmentGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/fonts-colr-palette-audit`
  /// Inspects per-profile OpenType `COLR` v1 color palette clamping, OS emoji
  /// font isolation, active bundled font registry enforcement, and
  /// canonicalized fallback font family posture across active profiles on the
  /// connected `prismd` host (total and audited profile counts and audit
  /// percentage) as read-only companion telemetry.
  public func getFontsColrPaletteAudit() async throws -> PrismFontsColrPaletteAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyFontsColrPaletteAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/scroll-timeline-privacy-guard`
  /// Inspects per-profile CSS Scroll Timeline progress coarsening, View
  /// Transitions `ready` timing quantization, deterministic `Path2D`
  /// winding-rule evaluation, and capped WebGL2 transform feedback posture
  /// across active profiles on the connected `prismd` host (total and guarded
  /// profile counts and guard percentage) as read-only companion telemetry.
  public func getScrollTimelinePrivacyGuard() async throws -> PrismScrollTimelinePrivacyGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyScrollTimelinePrivacyGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/quic-udp-payload-audit`
  /// Inspects per-profile QUIC `max_udp_payload_size` anchoring, canonical TLS
  /// ALPS codepoint ordering, anchored WebRTC SCTP maximum message size limits,
  /// and clamped WebAssembly Memory64 page ceiling posture across active
  /// profiles on the connected `prismd` host (total and audited profile counts
  /// and audit percentage) as read-only companion telemetry.
  public func getQuicUdpPayloadAudit() async throws -> PrismQuicUdpPayloadAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyQuicUdpPayloadAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/webgl2-canvas-blur-guard`
  /// Inspects per-profile deterministic Canvas 2D blur kernel evaluation,
  /// clamped WebGPU vertex buffer stride limits, anchored variable font
  /// variation-axis defaults, and clamped WebGL2 color attachment ceiling
  /// posture across active profiles on the connected `prismd` host (total and
  /// guarded profile counts and guard percentage) as read-only companion
  /// telemetry.
  public func getWebGl2CanvasBlurGuard() async throws -> PrismWebGl2CanvasBlurGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyWebGl2CanvasBlurGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/quic-ack-fpi-audit`
  /// Inspects per-profile QUIC `ack_delay_exponent` clamping, anchored TLS
  /// Delegated Credentials extension negotiation, first-party-isolated Fenced
  /// Frame URN partitioning, and coarsened Soft Navigation timing posture
  /// across active profiles on the connected `prismd` host (total and audited
  /// profile counts and audit percentage) as read-only companion telemetry.
  public func getQuicAckFpiAudit() async throws -> PrismQuicAckFpiAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyQuicAckFpiAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/webgpu-ice-jitter-guard`
  /// Inspects per-profile clamped WebGPU bind group / vertex buffer limits,
  /// coarsened WebRTC ICE RTT jitter quantum, normalized Canvas 2D image
  /// smoothing quality, and anchored optical bundled font-stretch posture.
  public func getWebGpuIceJitterGuard() async throws -> PrismWebGpuIceJitterGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyWebGpuIceJitterGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/quic-stream-fpi-audit`
  /// Inspects per-profile anchored QUIC bidirectional local stream data limits,
  /// GREASE-coherent TLS supported_versions posture, first-party-isolated
  /// SharedWorker/BroadcastChannel partitioning, and opaque-padded CacheStorage posture.
  public func getQuicStreamFpiAudit() async throws -> PrismQuicStreamFpiAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyQuicStreamFpiAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/webgpu-sampler-anisotropy-guard`
  /// Inspects per-profile clamped WebGPU sampler maxAnisotropy caps,
  /// normalized WebGL2 shader precision, anchored Canvas 2D text rendering,
  /// and anchored bundled font optical sizing posture.
  public func getWebGpuSamplerAnisotropyGuard() async throws -> PrismWebGpuSamplerAnisotropyGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyWebGpuSamplerAnisotropyGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/tls-key-update-fpi-audit`
  /// Inspects per-profile clamped TLS 1.3 KeyUpdate cadence, zeroed QUIC spin
  /// bit posture, first-party-isolated ServiceWorker scoping, and padded
  /// IndexedDB bucket posture.
  public func getTlsKeyUpdateFpiAudit() async throws -> PrismTlsKeyUpdateFpiAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyTlsKeyUpdateFpiAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/canvas-shadow-blur-guard`
  /// Inspects per-profile quantized Canvas 2D shadow blur bounds, clamped WebGPU
  /// texture format tiers, anchored small-caps font synthesis, and anchored
  /// WebGL2 draw buffers posture.
  public func getCanvasShadowBlurGuard() async throws -> PrismCanvasShadowBlurGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyCanvasShadowBlurGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/quic-idle-fpi-locks-audit`
  /// Inspects per-profile bucketed QUIC max_idle_timeout posture, zeroed TLS
  /// session ID echo, first-party-isolated Web Locks, and partitioned File
  /// System Access posture.
  public func getQuicIdleFpiLocksAudit() async throws -> PrismQuicIdleFpiLocksAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyQuicIdleFpiLocksAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/element-render-timing-guard`
  /// Inspects per-profile coarsened Element Timing render timestamps,
  /// coarsened Paint Timing subframe reporting, bucketed rAF cadence, and
  /// quantized Event Timing duration posture.
  public func getElementRenderTimingGuard() async throws -> PrismElementRenderTimingGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyElementRenderTimingGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/http3-priority-fpi-audit`
  /// Inspects per-profile normalized HTTP/3 PRIORITY_UPDATE framing, disabled
  /// TLS 1.3 0-RTT early data, first-party-isolated Service Worker scopes,
  /// and partitioned BroadcastChannel posture.
  public func getHttp3PriorityFpiAudit() async throws -> PrismHttp3PriorityFpiAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyHttp3PriorityFpiAudit, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/webgl2-uniform-block-guard`
  /// Inspects per-profile clamped WebGL2 `MAX_UNIFORM_BLOCK_SIZE` byte cap,
  /// clamped WebGPU compute workgroup invocations, anchored Canvas
  /// `ImageBitmap` color space, and anchored font-stretch family posture.
  public func getWebGl2UniformBlockGuard() async throws -> PrismWebGl2UniformBlockGuardReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyWebGl2UniformBlockGuard, body: Optional<Int>.none)
  }

  /// `GET /api/v1/privacy/wasm-multi-memory-fpi-audit`
  /// Inspects per-profile clamped Wasm multi-memory maximum count, anchored
  /// TLS ALPS codepoint order, first-party-isolated SharedWorker origin scope,
  /// and partitioned Speculation Rules posture.
  public func getWasmMultiMemoryFpiAudit() async throws -> PrismWasmMultiMemoryFpiAuditReport {
    try await sendRequest(method: "GET", path: Self.pathPrivacyWasmMultiMemoryFpiAudit, body: Optional<Int>.none)
  }

  private static func osQueryItems(_ osFamily: String?) -> [URLQueryItem]? {
    guard let raw = osFamily else {
      return nil
    }
    let trimmed = raw.trimmingCharacters(in: .whitespacesAndNewlines)
    guard !trimmed.isEmpty else {
      return nil
    }
    return [URLQueryItem(name: "os", value: trimmed)]
  }

  private static func validatePathSegment(_ raw: String, label: String) throws -> String {
    let trimmed = raw.trimmingCharacters(in: .whitespacesAndNewlines)
    guard !trimmed.isEmpty,
          !trimmed.contains("/"),
          !trimmed.contains("\\"),
          !trimmed.contains("?"),
          !trimmed.contains("#"),
          trimmed != ".",
          trimmed != ".." else {
      throw PrismDaemonCompanionError.invalidInput("\(label) must be a non-empty single path segment")
    }
    return trimmed
  }

  private func sendRequest<RequestBody: Encodable, ResponseBody: Decodable>(
    method: String,
    path: String,
    queryItems: [URLQueryItem]? = nil,
    body: RequestBody?
  ) async throws -> ResponseBody {
    guard var components = URLComponents(url: baseURL, resolvingAgainstBaseURL: false) else {
      throw PrismDaemonCompanionError.invalidBaseURL(baseURL.absoluteString)
    }
    components.path = path
    if let queryItems, !queryItems.isEmpty {
      components.queryItems = queryItems
    } else {
      components.queryItems = nil
    }
    guard let url = components.url else {
      throw PrismDaemonCompanionError.invalidBaseURL("\(baseURL.absoluteString)\(path)")
    }

    var request = URLRequest(url: url)
    request.httpMethod = method
    request.setValue("application/json", forHTTPHeaderField: "Accept")
    request.setValue(Self.clientUserAgent, forHTTPHeaderField: "X-Prism-Client")

    if let body {
      request.setValue("application/json; charset=utf-8", forHTTPHeaderField: "Content-Type")
      request.httpBody = try encoder.encode(body)
    }

    let (data, response) = try await session.data(for: request)
    guard let httpResponse = response as? HTTPURLResponse else {
      throw PrismDaemonCompanionError.invalidResponse
    }
    guard data.count <= maxResponseBytes else {
      throw PrismDaemonCompanionError.responseTooLarge(maxResponseBytes)
    }

    guard (200...299).contains(httpResponse.statusCode) else {
      let daemonMessage = try? decoder.decode(PrismDaemonErrorBody.self, from: data).error
      throw PrismDaemonCompanionError.httpError(
        statusCode: httpResponse.statusCode,
        endpoint: path,
        daemonMessage: daemonMessage
      )
    }

    do {
      return try decoder.decode(ResponseBody.self, from: data)
    } catch {
      throw PrismDaemonCompanionError.decodingError(
        endpoint: path,
        detail: error.localizedDescription
      )
    }
  }
}
