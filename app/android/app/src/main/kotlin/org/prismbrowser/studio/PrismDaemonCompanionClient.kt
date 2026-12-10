// Copyright (c) 2026 Prism Browser Contributors.
// SPDX-License-Identifier: MIT OR Apache-2.0

package org.prismbrowser.studio

import org.json.JSONArray
import org.json.JSONException
import org.json.JSONObject
import java.io.BufferedInputStream
import java.io.ByteArrayOutputStream
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URI
import java.net.URL
import java.net.URLEncoder
import java.nio.charset.StandardCharsets

/**
 * Clean-room, zero-third-party-dependency HTTP/1.1 companion client for the
 * native C++20 `prismd` local control plane daemon (`127.0.0.1:17777`).
 *
 * Contract parity: `prismd` `v0.1.0-alpha.88`.
 *
 * Uses only the Kotlin standard library, `java.net.HttpURLConnection`, and the
 * Android platform `org.json` parser.
 *
 * Security perimeter:
 * - Enforces loopback-only base URLs (`127.0.0.1`, `localhost`, `[::1]`) to
 *   align with `prismd`'s strict anti-DNS-rebinding `Host` validation.
 * - For USB-attached Android development against a desktop `prismd` instance,
 *   forward loopback via `adb reverse tcp:17777 tcp:17777`.
 * - Disables HTTP redirects (`instanceFollowRedirects = false`) and caps
 *   response payload size to prevent unbounded memory allocation.
 */
class PrismDaemonCompanionClient(
    baseUrl: String = DEFAULT_BASE_URL,
    private val connectTimeoutMs: Int = DEFAULT_CONNECT_TIMEOUT_MS,
    private val readTimeoutMs: Int = DEFAULT_READ_TIMEOUT_MS,
    private val maxResponseBytes: Int = DEFAULT_MAX_RESPONSE_BYTES
) {
    val normalizedBaseUrl: String

    init {
        val trimmed = baseUrl.trim().trimEnd('/')
        val uri = try {
            URI(trimmed)
        } catch (e: Exception) {
            throw IllegalArgumentException("Invalid prismd base URL: '$baseUrl'", e)
        }
        val scheme = uri.scheme?.lowercase()
        require(scheme == "http" || scheme == "https") {
            "prismd base URL must use http or https scheme (got '$scheme')"
        }
        val host = uri.host
        require(host != null && isLoopbackHost(host)) {
            "Refusing non-loopback prismd host '$host'; prismd strictly permits loopback hosts only."
        }
        require(connectTimeoutMs > 0 && readTimeoutMs > 0) {
            "Timeouts must be positive milliseconds."
        }
        require(maxResponseBytes in 1024..64 * 1024 * 1024) {
            "maxResponseBytes must be between 1 KiB and 64 MiB."
        }
        normalizedBaseUrl = trimmed
    }

    /**
     * `GET /api/v1/health`
     * Verifies `prismd` liveness, C++20 module count, and zero-JS-injection posture.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getHealth(): DaemonHealth {
        val json = requestJson(method = "GET", path = PATH_HEALTH, body = null)
        return DaemonHealth(
            status = json.optString("status", ""),
            daemon = json.optString("daemon", ""),
            version = json.optString("version", ""),
            engineVersion = json.optString("engine_version", ""),
            cpp20Modules = json.optInt("cpp20_modules", 0),
            nativeCppOnly = json.optBoolean("native_cpp_only", false),
            jsInjection = json.optBoolean("js_injection", true),
            pythonRuntimeRequired = json.optBoolean("python_runtime_required", true),
            activeRelays = json.optInt("active_relays", 0),
            runningProfiles = json.optInt("running_profiles", 0),
            storedCaptures = json.optInt("stored_captures", 0)
        )
    }

    /**
     * `GET /api/v1/profiles`
     * Lists persisted browser profiles managed by `prismd`.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun listProfiles(): ProfileListResponse {
        val json = requestJson(method = "GET", path = PATH_PROFILES, body = null)
        return parseProfileListResponse(json)
    }

    /**
     * `GET /api/v1/profiles/by-tag?tag=...`
     * Lists persisted browser profiles matching the given tag.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun listProfilesByTag(tag: String): ProfileListResponse {
        val trimmedTag = tag.trim()
        require(trimmedTag.isNotEmpty()) { "tag must not be blank." }
        val path = "$PATH_PROFILES_BY_TAG?tag=${encodeQueryParam(trimmedTag)}"
        val json = requestJson(method = "GET", path = path, body = null)
        return parseProfileListResponse(json)
    }

    /**
     * `GET /api/v1/profiles/by-group?group=...`
     * Lists persisted browser profiles belonging to the given group.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun listProfilesByGroup(group: String): ProfileListResponse {
        val trimmedGroup = group.trim()
        require(trimmedGroup.isNotEmpty()) { "group must not be blank." }
        val path = "$PATH_PROFILES_BY_GROUP?group=${encodeQueryParam(trimmedGroup)}"
        val json = requestJson(method = "GET", path = path, body = null)
        return parseProfileListResponse(json)
    }

    /**
     * `GET /api/v1/profiles/batch-status`
     * Retrieves aggregated running/stopped status across all persisted profiles.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getBatchStatus(): ProfileBatchStatusResponse {
        val json = requestJson(method = "GET", path = PATH_PROFILES_BATCH_STATUS, body = null)
        val array = json.optJSONArray("profiles") ?: json.optJSONArray("statuses") ?: JSONArray()
        val items = ArrayList<ProfileBatchStatusItem>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                ProfileBatchStatusItem(
                    profileId = obj.optString("profile_id", obj.optString("id", "")),
                    name = obj.optString("name", ""),
                    running = obj.optBoolean("running", false),
                    pid = obj.optInt("pid", 0),
                    relayActive = obj.optBoolean("relay_active", false)
                )
            )
        }
        val totalProfiles = json.optInt("total_profiles", json.optInt("count", items.size))
        val runningCount = json.optInt(
            "running_count",
            json.optInt("running_profiles", items.count { it.running })
        )
        val stoppedCount = json.optInt(
            "stopped_count",
            (totalProfiles - runningCount).coerceAtLeast(0)
        )
        return ProfileBatchStatusResponse(
            totalProfiles = totalProfiles,
            runningCount = runningCount,
            stoppedCount = stoppedCount,
            profiles = items
        )
    }

    /**
     * `POST /api/v1/profiles`
     * Creates a new profile bound to a hardware anchor and native engine flavor.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun createProfile(
        name: String,
        anchorId: String,
        engineFlavor: String = "chromium"
    ): ProfileSummary {
        val trimmedName = name.trim()
        val trimmedAnchor = anchorId.trim()
        val trimmedFlavor = engineFlavor.trim()
        require(trimmedName.isNotEmpty()) { "Profile name must not be blank." }
        require(trimmedAnchor.isNotEmpty()) { "anchorId must not be blank." }
        require(trimmedFlavor.isNotEmpty()) { "engineFlavor must not be blank." }

        val payload = JSONObject().apply {
            put("name", trimmedName)
            put("anchor_id", trimmedAnchor)
            put("engine_flavor", trimmedFlavor)
        }
        val json = requestJson(method = "POST", path = PATH_PROFILES, body = payload)
        return parseProfileSummary(json)
    }

    /**
     * `GET /api/v1/profiles/<id>/bundle`
     * Retrieves a deterministic JSON profile bundle and its SHA-256 digest.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getProfileBundle(profileId: String): ProfileBundleResponse {
        val trimmedId = profileId.trim()
        require(trimmedId.isNotEmpty()) { "profileId must not be blank." }
        val json = requestJson(
            method = "GET",
            path = "$PATH_PROFILES/${encodePathSegment(trimmedId)}/bundle",
            body = null
        )
        val bundleObj = json.optJSONObject("bundle") ?: JSONObject()
        return ProfileBundleResponse(
            profileId = json.optString("profile_id", ""),
            sha256 = json.optString("sha256", ""),
            bundle = ProfileBundlePayload(
                id = bundleObj.optString("id", ""),
                name = bundleObj.optString("name", ""),
                anchorId = bundleObj.optString("anchor_id", ""),
                engineFlavor = bundleObj.optString("engine_flavor", ""),
                createdAt = bundleObj.optString("created_at", ""),
                groupName = bundleObj.optString("group_name", ""),
                tagsCsv = bundleObj.optString("tags_csv", ""),
                notes = bundleObj.optString("notes", "")
            )
        )
    }

    /**
     * `GET /api/v1/profiles/<pid>/snapshots/<sid>`
     * Retrieves a single profile snapshot record and its SHA-256 verification status.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getProfileSnapshot(profileId: String, snapshotId: String): ProfileSnapshotDetail {
        val trimmedProfileId = profileId.trim()
        val trimmedSnapshotId = snapshotId.trim()
        require(trimmedProfileId.isNotEmpty()) { "profileId must not be blank." }
        require(trimmedSnapshotId.isNotEmpty()) { "snapshotId must not be blank." }
        val json = requestJson(
            method = "GET",
            path = "$PATH_PROFILES/${encodePathSegment(trimmedProfileId)}/snapshots/${encodePathSegment(trimmedSnapshotId)}",
            body = null
        )
        return ProfileSnapshotDetail(
            snapshotId = json.optString("snapshot_id", ""),
            profileId = json.optString("profile_id", ""),
            label = json.optString("label", ""),
            sha256 = json.optString("sha256", ""),
            verified = json.optBoolean("verified", false)
        )
    }

    /**
     * `GET /api/v1/profiles/<pid>/validate`
     * Validates a persisted profile against built-in hardware anchors and engine constraints.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun validateProfile(profileId: String): ProfileValidationReport {
        val trimmedId = profileId.trim()
        require(trimmedId.isNotEmpty()) { "profileId must not be blank." }
        val json = requestJson(
            method = "GET",
            path = "$PATH_PROFILES/${encodePathSegment(trimmedId)}/validate",
            body = null
        )
        return ProfileValidationReport(
            valid = json.optBoolean("valid", false),
            profileId = json.optString("profile_id", ""),
            errors = parseStringList(json.optJSONArray("errors")),
            warnings = parseStringList(json.optJSONArray("warnings"))
        )
    }

    /**
     * `GET /api/v1/profiles/diff?a=...&b=...`
     * Compares two persisted profiles and returns whether they match along with changed field names.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun diffProfiles(profileA: String, profileB: String): ProfileDiffResult {
        val trimmedA = profileA.trim()
        val trimmedB = profileB.trim()
        require(trimmedA.isNotEmpty()) { "profileA must not be blank." }
        require(trimmedB.isNotEmpty()) { "profileB must not be blank." }
        val path = "$PATH_PROFILES_DIFF?a=${encodeQueryParam(trimmedA)}&b=${encodeQueryParam(trimmedB)}"
        val json = requestJson(method = "GET", path = path, body = null)
        return ProfileDiffResult(
            profileAId = json.optString("profile_a_id", ""),
            profileBId = json.optString("profile_b_id", ""),
            identical = json.optBoolean("identical", false),
            changedFields = parseStringList(json.optJSONArray("changed_fields"))
        )
    }

    /**
     * `GET /api/v1/fleet/summary`
     * Retrieves fleet-wide profile, relay, snapshot, engine-flavor, and anchor aggregations.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getFleetSummary(): FleetSummary {
        val json = requestJson(method = "GET", path = PATH_FLEET_SUMMARY, body = null)
        return FleetSummary(
            totalProfiles = json.optInt("total_profiles", 0),
            runningProfiles = json.optInt("running_profiles", 0),
            activeRelays = json.optInt("active_relays", 0),
            totalSnapshots = json.optInt("total_snapshots", 0),
            byEngineFlavor = parseIntMap(json.optJSONObject("by_engine_flavor")),
            byAnchorId = parseIntMap(json.optJSONObject("by_anchor_id"))
        )
    }

    /**
     * `GET /api/v1/engines/summary`
     * Retrieves registered native engine counts, integrity validation counts, and per-engine breakdown.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getEngineSummary(): EngineSummary {
        val json = requestJson(method = "GET", path = PATH_ENGINES_SUMMARY, body = null)
        return EngineSummary(
            totalRegistered = json.optInt("total_registered", 0),
            validCount = json.optInt("valid_count", 0),
            invalidCount = json.optInt("invalid_count", 0),
            byEngine = parseIntMap(json.optJSONObject("by_engine"))
        )
    }

    /**
     * `GET /api/v1/anchors` or `GET /api/v1/anchors?os=...`
     * Lists built-in hardware anchors, optionally filtered by OS family.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun listAnchors(osFamily: String = ""): AnchorListResponse {
        val trimmedOs = osFamily.trim()
        val path = if (trimmedOs.isEmpty()) {
            PATH_ANCHORS
        } else {
            "$PATH_ANCHORS?os=${encodeQueryParam(trimmedOs)}"
        }
        val json = requestJson(method = "GET", path = path, body = null)
        val array = json.optJSONArray("anchors") ?: JSONArray()
        val items = ArrayList<HardwareAnchorSummary>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(parseHardwareAnchor(obj))
        }
        return AnchorListResponse(
            count = json.optInt("count", items.size),
            anchors = items
        )
    }

    /**
     * `GET /api/v1/anchors/<id>`
     * Retrieves a single built-in hardware anchor by identifier.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getAnchor(anchorId: String): HardwareAnchorSummary {
        val trimmedId = anchorId.trim()
        require(trimmedId.isNotEmpty()) { "anchorId must not be blank." }
        val json = requestJson(
            method = "GET",
            path = "$PATH_ANCHORS/${encodePathSegment(trimmedId)}",
            body = null
        )
        return parseHardwareAnchor(json)
    }

    /**
     * `GET /api/v1/captures` or `GET /api/v1/captures?os=...`
     * Lists verified real-device hardware captures stored in `prismd`,
     * optionally filtered by OS family.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun listCaptures(osFamily: String = ""): CaptureListResponse {
        val trimmedOs = osFamily.trim()
        val path = if (trimmedOs.isEmpty()) {
            PATH_CAPTURES
        } else {
            "$PATH_CAPTURES?os=${encodeQueryParam(trimmedOs)}"
        }
        val json = requestJson(method = "GET", path = path, body = null)
        val array = json.optJSONArray("captures") ?: JSONArray()
        val items = ArrayList<DeviceCaptureSummary>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                DeviceCaptureSummary(
                    captureId = obj.optString("capture_id", ""),
                    osFamily = obj.optString("os_family", ""),
                    gpuRenderer = obj.optString("gpu_renderer", ""),
                    sha256 = obj.optString("sha256", "")
                )
            )
        }
        return CaptureListResponse(
            count = json.optInt("count", items.size),
            captures = items
        )
    }

    /**
     * `GET /api/v1/captures/summary`
     * Retrieves aggregated hardware capture counts, unique GPU renderer count, and OS family breakdown.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getCaptureSummary(): CaptureSummary {
        val json = requestJson(method = "GET", path = PATH_CAPTURES_SUMMARY, body = null)
        return CaptureSummary(
            totalCaptures = json.optInt("total_captures", 0),
            uniqueGpuRenderers = json.optInt("unique_gpu_renderers", 0),
            byOsFamily = parseIntMap(json.optJSONObject("by_os_family"))
        )
    }

    /**
     * `GET /api/v1/captures/<id>`
     * Retrieves full details for a stored hardware capture by identifier.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getCapture(captureId: String): DeviceCaptureDetail {
        val trimmedId = captureId.trim()
        require(trimmedId.isNotEmpty()) { "captureId must not be blank." }
        val json = requestJson(
            method = "GET",
            path = "$PATH_CAPTURES/${encodePathSegment(trimmedId)}",
            body = null
        )
        return DeviceCaptureDetail(
            captureId = json.optString("capture_id", ""),
            osFamily = json.optString("os_family", ""),
            gpuRenderer = json.optString("gpu_renderer", ""),
            userAgent = json.optString("user_agent", ""),
            timezone = json.optString("timezone", ""),
            locale = json.optString("locale", ""),
            sha256 = json.optString("sha256", "")
        )
    }

    /**
     * `GET /api/v1/audit-logs/summary`
     * Retrieves aggregated SHA-256 audit ledger counts and chain validity.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getAuditSummary(): AuditSummary {
        val json = requestJson(method = "GET", path = PATH_AUDIT_LOGS_SUMMARY, body = null)
        return AuditSummary(
            totalEntries = json.optInt("total_entries", 0),
            chainValid = json.optBoolean("chain_valid", false),
            latestHash = json.optString("latest_hash", ""),
            eventCounts = parseIntMap(json.optJSONObject("event_counts"))
        )
    }

    /**
     * `GET /api/v1/audit-logs/search?event=...`
     * Searches SHA-256 audit ledger entries matching the given event prefix.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun searchAuditLogs(eventPrefix: String): AuditLogSearchResponse {
        val trimmedPrefix = eventPrefix.trim()
        require(trimmedPrefix.isNotEmpty()) { "eventPrefix must not be blank." }
        val path = "$PATH_AUDIT_LOGS_SEARCH?event=${encodeQueryParam(trimmedPrefix)}"
        val json = requestJson(method = "GET", path = path, body = null)
        val array = json.optJSONArray("entries") ?: JSONArray()
        val items = ArrayList<AuditLogEntry>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                AuditLogEntry(
                    seq = obj.optLong("seq", 0L),
                    timestampUtc = obj.optString("timestamp_utc", ""),
                    event = obj.optString("event", ""),
                    detail = obj.optString("detail", ""),
                    hash = obj.optString("hash", "")
                )
            )
        }
        return AuditLogSearchResponse(
            count = json.optInt("count", items.size),
            eventPrefix = json.optString("event", json.optString("event_prefix", trimmedPrefix)),
            chainValid = json.optBoolean("chain_valid", true),
            entries = items
        )
    }

    /**
     * `GET /api/v1/proxies/summary`
     * Retrieves aggregated active loopback proxy relay counts and profile IDs.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getRelaySummary(): RelaySummary {
        val json = requestJson(method = "GET", path = PATH_PROXIES_SUMMARY, body = null)
        return RelaySummary(
            totalActive = json.optInt("total_active", 0),
            httpCount = json.optInt("http_count", 0),
            socks5Count = json.optInt("socks5_count", 0),
            profileIds = parseStringList(json.optJSONArray("profile_ids"))
        )
    }

    /**
     * `POST /api/v1/profiles/export-encrypted`
     * Exports all profiles as an authenticated AES-256-GCM / PBKDF2-HMAC-SHA256
     * encrypted sync bundle. Passphrase never leaves the loopback perimeter.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun exportEncryptedProfiles(passphrase: String): EncryptedProfileBundle {
        require(passphrase.isNotEmpty()) { "Passphrase must not be empty." }
        val payload = JSONObject().apply {
            put("passphrase", passphrase)
        }
        val json = requestJson(
            method = "POST",
            path = PATH_PROFILES_EXPORT_ENCRYPTED,
            body = payload
        )
        return EncryptedProfileBundle(
            alg = json.optString("alg", ""),
            kdf = json.optString("kdf", ""),
            iterations = json.optInt("iterations", 0),
            profileCount = json.optInt("profile_count", 0),
            saltHex = json.optString("salt_hex", ""),
            ivHex = json.optString("iv_hex", ""),
            tagHex = json.optString("tag_hex", ""),
            ciphertextHex = json.optString("ciphertext_hex", "")
        )
    }

    /**
     * `POST /api/v1/profiles/import-encrypted`
     * Restores an encrypted AES-256-GCM profile bundle into `prismd`.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun importEncryptedProfiles(
        bundle: EncryptedProfileBundle,
        passphrase: String
    ): ImportEncryptedResult {
        require(passphrase.isNotEmpty()) { "Passphrase must not be empty." }
        val payload = JSONObject().apply {
            put("salt_hex", bundle.saltHex)
            put("iv_hex", bundle.ivHex)
            put("tag_hex", bundle.tagHex)
            put("ciphertext_hex", bundle.ciphertextHex)
            put("passphrase", passphrase)
        }
        val json = requestJson(
            method = "POST",
            path = PATH_PROFILES_IMPORT_ENCRYPTED,
            body = payload
        )
        return ImportEncryptedResult(
            imported = json.optBoolean("imported", false),
            importedCount = json.optInt("imported_count", 0)
        )
    }

    /**
     * `GET /api/v1/export/manifest`
     * Retrieves the deterministic SHA-256 export manifest summarizing stored
     * profiles, snapshots, and device captures.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getExportManifest(): ExportManifest {
        val json = requestJson(method = "GET", path = PATH_EXPORT_MANIFEST, body = null)
        return ExportManifest(
            schemaVersion = json.optString("schema_version", ""),
            profileCount = json.optInt("profile_count", 0),
            snapshotCount = json.optInt("snapshot_count", 0),
            captureCount = json.optInt("capture_count", 0),
            manifestSha256 = json.optString("manifest_sha256", "")
        )
    }

    /**
     * `GET /api/v1/anchors/compat?anchor_id=...&engine=...`
     * Checks compatibility between a built-in hardware anchor and a native engine flavor.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun checkAnchorCompat(anchorId: String, engine: String): AnchorCompatResult {
        val trimmedAnchorId = anchorId.trim()
        val trimmedEngine = engine.trim()
        require(trimmedAnchorId.isNotEmpty()) { "anchorId must not be blank." }
        require(trimmedEngine.isNotEmpty()) { "engine must not be blank." }
        val path = "$PATH_ANCHORS_COMPAT?anchor_id=${encodeQueryParam(trimmedAnchorId)}&engine=${encodeQueryParam(trimmedEngine)}"
        val json = requestJson(method = "GET", path = path, body = null)
        return AnchorCompatResult(
            compatible = json.optBoolean("compatible", false),
            anchorFound = json.optBoolean("anchor_found", false),
            anchorId = json.optString("anchor_id", trimmedAnchorId),
            engineFlavor = json.optString("engine_flavor", trimmedEngine),
            osFamily = json.optString("os_family", ""),
            notes = json.optString("notes", "")
        )
    }

    /**
     * `GET /api/v1/profiles/check-name?name=...`
     * Validates a proposed profile name, returning its normalized form, slug, and availability.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun checkProfileName(name: String): ProfileNameCheckResult {
        val trimmedName = name.trim()
        require(trimmedName.isNotEmpty()) { "name must not be blank." }
        val path = "$PATH_PROFILES_CHECK_NAME?name=${encodeQueryParam(trimmedName)}"
        val json = requestJson(method = "GET", path = path, body = null)
        return ProfileNameCheckResult(
            valid = json.optBoolean("valid", false),
            available = json.optBoolean("available", false),
            normalizedName = json.optString("normalized_name", ""),
            slug = json.optString("slug", ""),
            reason = json.optString("reason", "")
        )
    }

    /**
     * `GET /api/v1/profiles/<pid>/snapshots/retention-plan?keep=...`
     * Computes a non-destructive snapshot retention plan for a profile, identifying
     * older snapshots eligible for pruning while keeping the latest [keep] entries.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun planSnapshotRetention(profileId: String, keep: Int = 5): SnapshotRetentionPlan {
        val trimmedId = profileId.trim()
        require(trimmedId.isNotEmpty()) { "profileId must not be blank." }
        require(keep >= 0) { "keep must be non-negative." }
        val path = "$PATH_PROFILES/${encodePathSegment(trimmedId)}/snapshots/retention-plan?keep=$keep"
        val json = requestJson(method = "GET", path = path, body = null)
        return SnapshotRetentionPlan(
            profileId = json.optString("profile_id", trimmedId),
            totalSnapshots = json.optInt("total_snapshots", 0),
            keepCount = json.optInt("keep_count", 0),
            pruneCount = json.optInt("prune_count", 0),
            pruneSnapshotIds = parseStringList(json.optJSONArray("prune_snapshot_ids"))
        )
    }

    /**
     * `GET /api/v1/anchors/recommend?os=...&gpu=...&limit=...`
     * Recommends built-in hardware anchors matching optional OS family and GPU keyword filters.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun recommendAnchors(
        osFamily: String = "",
        gpu: String = "",
        limit: Int = 5
    ): AnchorListResponse {
        require(limit > 0) { "limit must be positive." }
        val trimmedOs = osFamily.trim()
        val trimmedGpu = gpu.trim()
        val path = "$PATH_ANCHORS_RECOMMEND?os=${encodeQueryParam(trimmedOs)}&gpu=${encodeQueryParam(trimmedGpu)}&limit=$limit"
        val json = requestJson(method = "GET", path = path, body = null)
        val array = json.optJSONArray("anchors") ?: JSONArray()
        val items = ArrayList<HardwareAnchorSummary>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(parseHardwareAnchor(obj))
        }
        return AnchorListResponse(
            count = json.optInt("count", items.size),
            anchors = items
        )
    }

    /**
     * `GET /api/v1/tags/catalog`
     * Retrieves aggregated profile metadata tag and group frequency counts.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getTagsCatalog(): TagsCatalogResponse {
        val json = requestJson(method = "GET", path = PATH_TAGS_CATALOG, body = null)
        return TagsCatalogResponse(
            totalProfilesWithMeta = json.optInt("total_profiles_with_meta", 0),
            tagCounts = parseIntMap(json.optJSONObject("tag_counts")),
            groupCounts = parseIntMap(json.optJSONObject("group_counts"))
        )
    }

    /**
     * `GET /api/v1/readiness`
     * Retrieves the daemon readiness report covering audit chain integrity,
     * engine availability, stored resources, and any active readiness issues.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getReadinessReport(): ReadinessReport {
        val json = requestJson(method = "GET", path = PATH_READINESS, body = null)
        return ReadinessReport(
            ready = json.optBoolean("ready", false),
            auditChainValid = json.optBoolean("audit_chain_valid", false),
            engineCount = json.optInt("engine_count", 0),
            validEngineCount = json.optInt("valid_engine_count", 0),
            profileCount = json.optInt("profile_count", 0),
            captureCount = json.optInt("capture_count", 0),
            anchorCount = json.optInt("anchor_count", 0),
            issues = parseStringList(json.optJSONArray("issues"))
        )
    }

    /**
     * `POST /api/v1/proxies/validate`
     * Validates a proxy URL string and parses its scheme, host, port, and auth presence.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun validateProxyUrl(url: String): ProxyValidationResult {
        val trimmedUrl = url.trim()
        require(trimmedUrl.isNotEmpty()) { "url must not be blank." }
        val payload = JSONObject().apply {
            put("url", trimmedUrl)
        }
        val json = requestJson(method = "POST", path = PATH_PROXIES_VALIDATE, body = payload)
        return ProxyValidationResult(
            valid = json.optBoolean("valid", false),
            scheme = json.optString("scheme", ""),
            host = json.optString("host", ""),
            port = json.optInt("port", 0),
            hasAuth = json.optBoolean("has_auth", false),
            error = json.optString("error", "")
        )
    }

    /**
     * `GET /api/v1/anchors/stats`
     * Retrieves hardware anchor catalog statistics including total count,
     * unique timezones, and OS family breakdown.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getAnchorStats(): AnchorStats {
        val json = requestJson(method = "GET", path = PATH_ANCHORS_STATS, body = null)
        return AnchorStats(
            totalAnchors = json.optInt("total_anchors", 0),
            uniqueTimezones = json.optInt("unique_timezones", 0),
            byOsFamily = parseIntMap(json.optJSONObject("by_os_family"))
        )
    }

    /**
     * `GET /api/v1/fleet/quota`
     * Retrieves fleet profile and snapshot quota limits and current utilization.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getFleetQuota(): FleetQuotaStatus {
        val json = requestJson(method = "GET", path = PATH_FLEET_QUOTA, body = null)
        return FleetQuotaStatus(
            withinQuota = json.optBoolean("within_quota", false),
            profileCount = json.optInt("profile_count", 0),
            maxProfiles = json.optInt("max_profiles", 0),
            snapshotCount = json.optInt("snapshot_count", 0),
            maxSnapshots = json.optInt("max_snapshots", 0),
            profileUtilizationPct = json.optDouble("profile_utilization_pct", 0.0),
            snapshotUtilizationPct = json.optDouble("snapshot_utilization_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/audit-logs/export`
     * Exports the SHA-256 hash-chained audit ledger as NDJSON along with its
     * entry count, chain validity, and payload SHA-256 digest.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun exportAuditLogs(): AuditLogExportResult {
        val json = requestJson(method = "GET", path = PATH_AUDIT_LOGS_EXPORT, body = null)
        return AuditLogExportResult(
            entryCount = json.optInt("entry_count", 0),
            chainValid = json.optBoolean("chain_valid", false),
            sha256 = json.optString("sha256", ""),
            ndjson = json.optString("ndjson", "")
        )
    }

    /**
     * `GET /api/v1/profiles/drift`
     * Retrieves profile anchor and configuration drift telemetry across persisted profiles.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchProfileDrift(): ProfileDriftReport {
        val json = requestJson(method = "GET", path = PATH_PROFILES_DRIFT, body = null)
        val array = json.optJSONArray("profiles") ?: json.optJSONArray("items") ?: JSONArray()
        val items = ArrayList<ProfileDriftItem>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                ProfileDriftItem(
                    profileId = obj.optString("profile_id", obj.optString("id", "")),
                    name = obj.optString("name", ""),
                    anchorId = obj.optString("anchor_id", ""),
                    drifted = obj.optBoolean("drifted", false),
                    issues = parseStringList(obj.optJSONArray("issues"))
                )
            )
        }
        val totalProfiles = json.optInt("total_profiles", items.size)
        val driftedCount = json.optInt("drifted_count", items.count { it.drifted })
        val inSyncCount = json.optInt(
            "in_sync_count",
            (totalProfiles - driftedCount).coerceAtLeast(0)
        )
        return ProfileDriftReport(
            totalProfiles = totalProfiles,
            driftedCount = driftedCount,
            inSyncCount = inSyncCount,
            profiles = items
        )
    }

    /**
     * `GET /api/v1/proxies/rotation-plan` or `GET /api/v1/proxies/rotation-plan?threshold=...`
     * Computes a non-destructive proxy rotation plan, optionally parameterized by a threshold.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchProxyRotationPlan(threshold: Int? = null): ProxyRotationPlan {
        if (threshold != null) {
            require(threshold >= 0) { "threshold must be non-negative." }
        }
        val path = if (threshold != null) {
            "$PATH_PROXIES_ROTATION_PLAN?threshold=$threshold"
        } else {
            PATH_PROXIES_ROTATION_PLAN
        }
        val json = requestJson(method = "GET", path = path, body = null)
        val array = json.optJSONArray("candidates") ?: json.optJSONArray("rotations") ?: JSONArray()
        val candidates = ArrayList<ProxyRotationCandidate>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            candidates.add(
                ProxyRotationCandidate(
                    profileId = obj.optString("profile_id", obj.optString("id", "")),
                    proxyUrl = obj.optString("proxy_url", ""),
                    reason = obj.optString("reason", ""),
                    currentCount = obj.optInt("current_count", 0)
                )
            )
        }
        return ProxyRotationPlan(
            threshold = json.optInt("threshold", threshold ?: 0),
            totalProxies = json.optInt("total_proxies", json.optInt("total_relays", 0)),
            rotationNeededCount = json.optInt("rotation_needed_count", candidates.size),
            candidates = candidates,
            recommendedProfileIds = parseStringList(
                json.optJSONArray("recommended_profile_ids") ?: json.optJSONArray("profile_ids")
            )
        )
    }

    /**
     * `GET /api/v1/storage/budget` or `GET /api/v1/storage/budget?budget_bytes=...`
     * Computes data-directory storage usage and budget utilization, optionally
     * parameterized by a custom [budgetBytes] ceiling.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchStorageBudget(budgetBytes: Long? = null): StorageBudgetReport {
        if (budgetBytes != null) {
            require(budgetBytes >= 0L) { "budgetBytes must be non-negative." }
        }
        val path = if (budgetBytes != null) {
            "$PATH_STORAGE_BUDGET?budget_bytes=$budgetBytes"
        } else {
            PATH_STORAGE_BUDGET
        }
        val json = requestJson(method = "GET", path = path, body = null)
        return StorageBudgetReport(
            budgetBytes = json.optLong("budget_bytes", budgetBytes ?: 0L),
            totalBytes = json.optLong("total_bytes", 0L),
            profilesBytes = json.optLong("profiles_bytes", 0L),
            snapshotsBytes = json.optLong("snapshots_bytes", 0L),
            auditBytes = json.optLong("audit_bytes", 0L),
            otherBytes = json.optLong("other_bytes", 0L),
            fileCount = json.optInt("file_count", 0),
            profileCount = json.optInt("profile_count", 0),
            snapshotCount = json.optInt("snapshot_count", 0),
            utilizationPct = json.optDouble("utilization_pct", 0.0),
            overBudget = json.optBoolean("over_budget", false)
        )
    }

    /**
     * `GET /api/v1/profiles/<profileId>/preflight`
     * Runs a read-only launch preflight check for a persisted profile, reporting
     * readiness status, anchor/relay/engine state, blockers, and warnings.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchProfilePreflight(profileId: String): ProfilePreflightReport {
        val trimmedId = profileId.trim()
        require(trimmedId.isNotEmpty()) { "profileId must not be blank." }
        val json = requestJson(
            method = "GET",
            path = "$PATH_PROFILES/${encodePathSegment(trimmedId)}/preflight",
            body = null
        )
        return ProfilePreflightReport(
            profileId = json.optString("profile_id", trimmedId),
            profileName = json.optString("profile_name", ""),
            anchorId = json.optString("anchor_id", ""),
            engineFlavor = json.optString("engine_flavor", ""),
            ready = json.optBoolean("ready", false),
            anchorFound = json.optBoolean("anchor_found", false),
            relayActive = json.optBoolean("relay_active", false),
            engineRegistered = json.optBoolean("engine_registered", false),
            blockers = parsePreflightChecks(json.optJSONArray("blockers")),
            warnings = parsePreflightChecks(json.optJSONArray("warnings"))
        )
    }

    /**
     * `GET /api/v1/fleet/hygiene`
     * Retrieves the fleet hygiene score, letter grade, anchor/proxy coverage,
     * audit-chain status, and actionable recommendations across persisted profiles.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetHygiene(): FleetHygieneReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_HYGIENE, body = null)
        return FleetHygieneReport(
            score = json.optInt("score", 0),
            grade = json.optString("grade", ""),
            totalProfiles = json.optInt("total_profiles", 0),
            validAnchorProfiles = json.optInt("valid_anchor_profiles", 0),
            proxiedProfiles = json.optInt("proxied_profiles", 0),
            auditChainValid = json.optBoolean("audit_chain_valid", false),
            recommendations = parseStringList(json.optJSONArray("recommendations"))
        )
    }

    /**
     * `GET /api/v1/profiles/<profileId>/snapshots/diff?a=<snapshotA>&b=<snapshotB>`
     * Compares two persisted snapshots for a profile and returns whether they are
     * identical along with changed field names and before/after field diffs.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun diffProfileSnapshots(
        profileId: String,
        snapshotA: String,
        snapshotB: String
    ): SnapshotDiffReport {
        val trimmedProfileId = profileId.trim()
        val trimmedA = snapshotA.trim()
        val trimmedB = snapshotB.trim()
        require(trimmedProfileId.isNotEmpty()) { "profileId must not be blank." }
        require(trimmedA.isNotEmpty()) { "snapshotA must not be blank." }
        require(trimmedB.isNotEmpty()) { "snapshotB must not be blank." }
        val path = "$PATH_PROFILES/${encodePathSegment(trimmedProfileId)}/snapshots/diff" +
            "?a=${encodeQueryParam(trimmedA)}&b=${encodeQueryParam(trimmedB)}"
        val json = requestJson(method = "GET", path = path, body = null)
        return SnapshotDiffReport(
            profileId = json.optString("profile_id", trimmedProfileId),
            snapshotAId = json.optString("snapshot_a_id", trimmedA),
            snapshotBId = json.optString("snapshot_b_id", trimmedB),
            identical = json.optBoolean("identical", false),
            changedFields = parseStringList(json.optJSONArray("changed_fields")),
            changes = parseSnapshotFieldChanges(json.optJSONArray("changes"))
        )
    }

    /**
     * `GET /api/v1/anchors/matrix`
     * Retrieves the hardware anchor coverage matrix across OS families, GPU vendors,
     * and active profile bindings.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchAnchorMatrix(): AnchorCoverageMatrix {
        val json = requestJson(method = "GET", path = PATH_ANCHORS_MATRIX, body = null)
        return AnchorCoverageMatrix(
            totalAnchors = json.optInt("total_anchors", 0),
            totalActiveProfiles = json.optInt("total_active_profiles", 0),
            boundActiveProfiles = json.optInt("bound_active_profiles", 0),
            unboundActiveProfiles = json.optInt("unbound_active_profiles", 0),
            rows = parseAnchorMatrixRows(json.optJSONArray("rows"))
        )
    }

    /**
     * `GET /api/v1/audit-logs/verify`
     * Verifies the tamper-evident SHA-256 audit ledger chain and returns entry
     * counts, timestamp bounds, head hash, and per-event breakdown.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchAuditVerifyReport(): AuditVerifyReport {
        val json = requestJson(method = "GET", path = PATH_AUDIT_LOGS_VERIFY, body = null)
        return AuditVerifyReport(
            chainValid = json.optBoolean("chain_valid", false),
            totalEntries = json.optInt("total_entries", 0),
            firstTimestamp = json.optString("first_timestamp", ""),
            lastTimestamp = json.optString("last_timestamp", ""),
            headHash = json.optString("head_hash", ""),
            distinctEventTypes = json.optInt("distinct_event_types", 0),
            eventTypeCounts = parseIntMap(json.optJSONObject("event_type_counts"))
        )
    }

    /**
     * `GET /api/v1/profiles/<profileId>/clone-plan?count=<count>`
     * Computes a read-only dry-run clone plan for a persisted profile, returning
     * proposed clone names, slugs, anchor assignments, and warnings without
     * mutating the profile store.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchProfileClonePlan(profileId: String, count: Int = 3): ProfileClonePlan {
        val trimmedId = profileId.trim()
        require(trimmedId.isNotEmpty()) { "profileId must not be blank." }
        require(count > 0) { "count must be positive." }
        val path = "$PATH_PROFILES/${encodePathSegment(trimmedId)}/clone-plan?count=$count"
        val json = requestJson(method = "GET", path = path, body = null)
        val candidates = parseProfileCloneCandidates(json.optJSONArray("candidates"))
        return ProfileClonePlan(
            sourceProfileId = json.optString("source_profile_id", trimmedId),
            sourceName = json.optString("source_name", ""),
            sourceAnchorId = json.optString("source_anchor_id", ""),
            engineFlavor = json.optString("engine_flavor", ""),
            requestedCount = json.optInt("requested_count", count),
            plannedCount = json.optInt("planned_count", candidates.size),
            candidates = candidates,
            warnings = parseStringList(json.optJSONArray("warnings"))
        )
    }

    /**
     * `GET /api/v1/proxies/health`
     * Retrieves loopback proxy relay health telemetry across active relays,
     * including overall health status, per-scheme counts, per-relay entries,
     * and any detected issues.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchProxyRelayHealth(): ProxyRelayHealthReport {
        val json = requestJson(method = "GET", path = PATH_PROXIES_HEALTH, body = null)
        val relays = parseProxyRelayHealthItems(json.optJSONArray("relays"))
        return ProxyRelayHealthReport(
            healthy = json.optBoolean("healthy", true),
            totalRelays = json.optInt("total_relays", relays.size),
            healthyRelays = json.optInt("healthy_relays", 0),
            degradedRelays = json.optInt("degraded_relays", 0),
            httpRelays = json.optInt("http_relays", 0),
            socks5Relays = json.optInt("socks5_relays", 0),
            relays = relays,
            issues = parseStringList(json.optJSONArray("issues"))
        )
    }

    /**
     * `GET /api/v1/profiles/<profileId>/export-plan?include_snapshots=<bool>`
     * Computes a read-only dry-run export plan for a persisted profile,
     * reporting estimated payload size, snapshot and tag counts, cipher
     * parameters, and warnings without mutating the profile store.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchProfileExportPlan(
        profileId: String,
        includeSnapshots: Boolean = true
    ): ProfileExportPlan {
        val trimmedId = profileId.trim()
        require(trimmedId.isNotEmpty()) { "profileId must not be blank." }
        val path = "$PATH_PROFILES/${encodePathSegment(trimmedId)}/export-plan?include_snapshots=$includeSnapshots"
        val json = requestJson(method = "GET", path = path, body = null)
        return ProfileExportPlan(
            profileId = json.optString("profile_id", trimmedId),
            profileName = json.optString("profile_name", ""),
            anchorId = json.optString("anchor_id", ""),
            engineFlavor = json.optString("engine_flavor", ""),
            includeSnapshots = json.optBoolean("include_snapshots", includeSnapshots),
            snapshotCount = json.optInt("snapshot_count", 0),
            tagCount = json.optInt("tag_count", 0),
            hasActiveRelay = json.optBoolean("has_active_relay", false),
            estimatedPayloadBytes = json.optLong("estimated_payload_bytes", 0L),
            encryptionCipher = json.optString("encryption_cipher", ""),
            kdf = json.optString("kdf", ""),
            warnings = parseStringList(json.optJSONArray("warnings"))
        )
    }

    /**
     * `GET /api/v1/fleet/timeline?limit=<limit>`
     * Retrieves recent tamper-evident audit timeline events across the fleet
     * along with chain validity and event counts.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetTimeline(limit: Int = 50): FleetTimelineReport {
        require(limit > 0) { "limit must be positive." }
        val path = "$PATH_FLEET_TIMELINE?limit=$limit"
        val json = requestJson(method = "GET", path = path, body = null)
        val events = parseFleetTimelineEvents(json.optJSONArray("events"))
        return FleetTimelineReport(
            totalEvents = json.optInt("total_events", events.size),
            returnedEvents = json.optInt("returned_events", events.size),
            limit = json.optInt("limit", limit),
            chainValid = json.optBoolean("chain_valid", false),
            events = events
        )
    }

    /**
     * `GET /api/v1/profiles/<profileId>/health-score`
     * Computes a read-only 0-100 health score, letter grade, component flags,
     * and itemized scoring factors for a persisted profile without mutating
     * the profile store.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchProfileHealthScore(profileId: String): ProfileHealthScoreReport {
        val trimmedId = profileId.trim()
        require(trimmedId.isNotEmpty()) { "profileId must not be blank." }
        val path = "$PATH_PROFILES/${encodePathSegment(trimmedId)}/health-score"
        val json = requestJson(method = "GET", path = path, body = null)
        return ProfileHealthScoreReport(
            profileId = json.optString("profile_id", trimmedId),
            profileName = json.optString("profile_name", ""),
            score = json.optInt("score", 0),
            grade = json.optString("grade", ""),
            anchorValid = json.optBoolean("anchor_valid", false),
            relayActive = json.optBoolean("relay_active", false),
            hasSnapshot = json.optBoolean("has_snapshot", false),
            engineRegistered = json.optBoolean("engine_registered", false),
            factors = parseProfileHealthFactors(json.optJSONArray("factors"))
        )
    }

    /**
     * `GET /api/v1/captures/matrix`
     * Retrieves the OS-family x GPU-vendor coverage matrix across stored
     * real-device hardware captures along with aggregate counts.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchCaptureMatrix(): CaptureMatrixReport {
        val json = requestJson(method = "GET", path = PATH_CAPTURES_MATRIX, body = null)
        val cells = parseCaptureMatrixCells(json.optJSONArray("cells"))
        return CaptureMatrixReport(
            totalCaptures = json.optInt("total_captures", 0),
            osCount = json.optInt("os_count", 0),
            vendorCount = json.optInt("vendor_count", 0),
            byOs = parseIntMap(json.optJSONObject("by_os")),
            byVendor = parseIntMap(json.optJSONObject("by_vendor")),
            cells = cells
        )
    }

    /**
     * `GET /api/v1/tags/matrix`
     * Retrieves the active profile tag and group usage matrix across persisted
     * profiles along with aggregate tagged/untagged counts.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchTagMatrix(): TagMatrixReport {
        val json = requestJson(method = "GET", path = PATH_TAGS_MATRIX, body = null)
        return TagMatrixReport(
            totalActiveProfiles = json.optInt("total_active_profiles", 0),
            taggedProfiles = json.optInt("tagged_profiles", 0),
            untaggedProfiles = json.optInt("untagged_profiles", 0),
            groupCount = json.optInt("group_count", 0),
            tagCount = json.optInt("tag_count", 0),
            byGroup = parseIntMap(json.optJSONObject("by_group")),
            byTag = parseIntMap(json.optJSONObject("by_tag"))
        )
    }

    /**
     * `GET /api/v1/fleet/compliance`
     * Evaluates read-only fleet compliance checks across persisted profiles,
     * hardware anchors, active proxy relays, and audit-chain integrity.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetCompliance(): FleetComplianceReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_COMPLIANCE, body = null)
        return FleetComplianceReport(
            compliant = json.optBoolean("compliant", false),
            totalChecks = json.optInt("total_checks", 0),
            passedChecks = json.optInt("passed_checks", 0),
            failedChecks = json.optInt("failed_checks", 0),
            checks = parseComplianceCheckItems(json.optJSONArray("checks"))
        )
    }

    /**
     * `GET /api/v1/fleet/capacity` or
     * `GET /api/v1/fleet/capacity?max_profiles=<maxProfiles>&max_relays=<maxRelays>`
     * Evaluates read-only fleet capacity and headroom across active profiles,
     * proxy relays, snapshots, and hardware anchors.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetCapacity(
        maxProfiles: Int? = null,
        maxRelays: Int? = null
    ): FleetCapacityReport {
        if (maxProfiles != null) {
            require(maxProfiles >= 0) { "maxProfiles must be non-negative." }
        }
        if (maxRelays != null) {
            require(maxRelays >= 0) { "maxRelays must be non-negative." }
        }
        val params = ArrayList<String>(2)
        if (maxProfiles != null) {
            params.add("max_profiles=$maxProfiles")
        }
        if (maxRelays != null) {
            params.add("max_relays=$maxRelays")
        }
        val path = if (params.isEmpty()) {
            PATH_FLEET_CAPACITY
        } else {
            "$PATH_FLEET_CAPACITY?${params.joinToString("&")}"
        }
        val json = requestJson(method = "GET", path = path, body = null)
        return FleetCapacityReport(
            activeProfiles = json.optInt("active_profiles", 0),
            maxProfiles = json.optInt("max_profiles", maxProfiles ?: 250),
            profileHeadroom = json.optInt("profile_headroom", 0),
            activeRelays = json.optInt("active_relays", 0),
            maxRelays = json.optInt("max_relays", maxRelays ?: 100),
            relayHeadroom = json.optInt("relay_headroom", 0),
            totalSnapshots = json.optInt("total_snapshots", 0),
            totalAnchors = json.optInt("total_anchors", 0),
            unusedAnchors = json.optInt("unused_anchors", 0),
            saturated = json.optBoolean("saturated", false)
        )
    }

    /**
     * `GET /api/v1/engines/matrix`
     * Retrieves the engine-flavor-to-profile coverage matrix across active
     * profiles and registered native engine binaries.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchEngineMatrix(): EngineMatrixReport {
        val json = requestJson(method = "GET", path = PATH_ENGINES_MATRIX, body = null)
        return EngineMatrixReport(
            totalActiveProfiles = json.optInt("total_active_profiles", 0),
            totalRegisteredEngines = json.optInt("total_registered_engines", 0),
            flavors = parseEngineFlavorRows(json.optJSONArray("flavors"))
        )
    }

    /**
     * `GET /api/v1/snapshots/summary`
     * Summarizes snapshot coverage across all active profiles, including
     * aggregate counts, timestamp bounds, and per-profile snapshot counts.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchSnapshotSummary(): SnapshotSummaryReport {
        val json = requestJson(method = "GET", path = PATH_SNAPSHOTS_SUMMARY, body = null)
        return SnapshotSummaryReport(
            totalActiveProfiles = json.optInt("total_active_profiles", 0),
            profilesWithSnapshots = json.optInt("profiles_with_snapshots", 0),
            profilesWithoutSnapshots = json.optInt("profiles_without_snapshots", 0),
            totalSnapshots = json.optInt("total_snapshots", 0),
            maxSnapshotsPerProfile = json.optInt("max_snapshots_per_profile", 0),
            oldestSnapshotAt = json.optString("oldest_snapshot_at", ""),
            newestSnapshotAt = json.optString("newest_snapshot_at", ""),
            byProfile = parseIntMap(json.optJSONObject("by_profile"))
        )
    }

    /**
     * `GET /api/v1/vault/status`
     * Inspects the cryptographic vault status on the connected `prismd` host,
     * including cipher/KDF metadata, data-directory readiness, encrypted file
     * count, and total vault storage bytes.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchVaultStatus(): VaultStatusReport {
        val json = requestJson(method = "GET", path = PATH_VAULT_STATUS, body = null)
        return VaultStatusReport(
            status = json.optString("status", "uninitialized"),
            cipher = json.optString("cipher", "AES-256-GCM"),
            kdf = json.optString("kdf", "PBKDF2-HMAC-SHA256"),
            keyBits = json.optInt("key_bits", 256),
            dataDirExists = json.optBoolean("data_dir_exists", false),
            profilesDbPresent = json.optBoolean("profiles_db_present", false),
            auditLogPresent = json.optBoolean("audit_log_present", false),
            encryptedFileCount = json.optInt("encrypted_file_count", 0),
            totalVaultBytes = json.optLong("total_vault_bytes", 0L)
        )
    }

    /**
     * `GET /api/v1/profiles/<profileId>/activity?limit=<limit>`
     * Retrieves recent tamper-evident audit activity events associated with a
     * persisted profile along with matching event counts and latest timestamp.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchProfileActivity(profileId: String, limit: Int = 50): ProfileActivityReport {
        val trimmedId = profileId.trim()
        require(trimmedId.isNotEmpty()) { "profileId must not be blank." }
        require(limit > 0) { "limit must be positive." }
        val path = "$PATH_PROFILES/${encodePathSegment(trimmedId)}/activity?limit=$limit"
        val json = requestJson(method = "GET", path = path, body = null)
        val events = parseProfileActivityEvents(json.optJSONArray("events"))
        return ProfileActivityReport(
            profileId = json.optString("profile_id", trimmedId),
            profileName = json.optString("profile_name", ""),
            totalMatchingEvents = json.optInt("total_matching_events", events.size),
            returnedEvents = json.optInt("returned_events", events.size),
            limit = json.optInt("limit", limit),
            lastEventAt = json.optString("last_event_at", ""),
            events = events
        )
    }

    /**
     * `GET /api/v1/fleet/alerts`
     * Evaluates read-only operational alerts across the fleet (audit-chain
     * integrity, unknown hardware anchors, profiles without snapshots, and
     * orphaned proxy relays) along with per-severity counts.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetAlerts(): FleetAlertsReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_ALERTS, body = null)
        val alerts = parseFleetAlertItems(json.optJSONArray("alerts"))
        return FleetAlertsReport(
            status = json.optString("status", "ok"),
            totalAlerts = json.optInt("total_alerts", alerts.size),
            criticalCount = json.optInt("critical_count", 0),
            warningCount = json.optInt("warning_count", 0),
            infoCount = json.optInt("info_count", 0),
            alerts = alerts
        )
    }

    /**
     * `GET /api/v1/fleet/inventory`
     * Retrieves a consolidated read-only inventory of all active profiles
     * across the fleet, including anchor validity, engine flavor, group name,
     * snapshot count, and active relay status.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetInventory(): FleetInventoryReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_INVENTORY, body = null)
        val items = parseFleetInventoryItems(json.optJSONArray("items"))
        return FleetInventoryReport(
            totalActiveProfiles = json.optInt("total_active_profiles", items.size),
            totalSnapshots = json.optInt("total_snapshots", 0),
            totalActiveRelays = json.optInt("total_active_relays", 0),
            totalAnchors = json.optInt("total_anchors", 0),
            items = items
        )
    }

    /**
     * `GET /api/v1/anchors/diversity`
     * Evaluates hardware anchor diversity and collision metrics across active
     * profiles, including distinct anchors and OS families used, diversity
     * ratio, and any overused anchors shared by multiple profiles.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchAnchorDiversity(): AnchorDiversityReport {
        val json = requestJson(method = "GET", path = PATH_ANCHORS_DIVERSITY, body = null)
        val overusedAnchors = parseOverusedAnchors(json.optJSONArray("overused_anchors"))
        return AnchorDiversityReport(
            activeProfiles = json.optInt("active_profiles", 0),
            distinctAnchorsUsed = json.optInt("distinct_anchors_used", 0),
            distinctOsFamiliesUsed = json.optInt("distinct_os_families_used", 0),
            maxProfilesOnSameAnchor = json.optInt("max_profiles_on_same_anchor", 0),
            diversityRatio = json.optDouble("diversity_ratio", 1.0),
            collisionsDetected = json.optBoolean("collisions_detected", overusedAnchors.isNotEmpty()),
            overusedAnchors = overusedAnchors
        )
    }

    /**
     * `GET /api/v1/security/posture`
     * Evaluates the daemon's read-only security posture across loopback
     * binding, anti-DNS-rebinding, anti-CSRF enforcement, audit-chain
     * integrity, vault encryption, orphaned relays, and individual controls.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchSecurityPosture(): SecurityPostureReport {
        val json = requestJson(method = "GET", path = PATH_SECURITY_POSTURE, body = null)
        val controls = parseSecurityControlStatuses(json.optJSONArray("controls"))
        return SecurityPostureReport(
            score = json.optInt("score", 0),
            grade = json.optString("grade", ""),
            loopbackOnly = json.optBoolean("loopback_only", false),
            antiDnsRebinding = json.optBoolean("anti_dns_rebinding", false),
            antiCsrf = json.optBoolean("anti_csrf", false),
            auditChainValid = json.optBoolean("audit_chain_valid", false),
            vaultEncrypted = json.optBoolean("vault_encrypted", false),
            orphanedRelays = json.optInt("orphaned_relays", 0),
            controls = controls
        )
    }

    /**
     * `GET /api/v1/diagnostics/safety`
     * Retrieves the daemon's C++20 memory-safety and bounded-capacity audit
     * report, including RAII enforcement, `-Werror` compliance, resource
     * counts, and safety invariants.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchMemorySafetyAudit(): MemorySafetyAuditReport {
        val json = requestJson(method = "GET", path = PATH_DIAGNOSTICS_SAFETY, body = null)
        val invariants = parseSafetyInvariants(json.optJSONArray("invariants"))
        return MemorySafetyAuditReport(
            status = json.optString("status", ""),
            cppStandard = json.optString("cpp_standard", ""),
            raiiEnforced = json.optBoolean("raii_enforced", false),
            werrorClean = json.optBoolean("werror_clean", false),
            boundedLimitsOk = json.optBoolean("bounded_limits_ok", false),
            activeProfiles = json.optInt("active_profiles", 0),
            totalSnapshots = json.optInt("total_snapshots", 0),
            activeRelays = json.optInt("active_relays", 0),
            invariants = invariants
        )
    }

    /**
     * `GET /api/v1/system/manifest`
     * Retrieves the daemon's release manifest summarizing version, native
     * 2-layer architecture, license, C++20 standard, runtime invariants,
     * resource counts, and audit-chain integrity.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchSystemManifest(): SystemManifestReport {
        val json = requestJson(method = "GET", path = PATH_SYSTEM_MANIFEST, body = null)
        return SystemManifestReport(
            version = json.optString("version", ""),
            architecture = json.optString("architecture", ""),
            license = json.optString("license", ""),
            cppStandard = json.optString("cpp_standard", ""),
            pythonRuntimeDependency = json.optBoolean("python_runtime_dependency", false),
            jsInjectionEnabled = json.optBoolean("js_injection_enabled", false),
            activeProfiles = json.optInt("active_profiles", 0),
            totalSnapshots = json.optInt("total_snapshots", 0),
            activeRelays = json.optInt("active_relays", 0),
            builtinAnchors = json.optInt("builtin_anchors", 0),
            auditChainValid = json.optBoolean("audit_chain_valid", false)
        )
    }

    /**
     * `GET /api/v1/proxies/audit`
     * Audits proxy relay coverage across active profiles, reporting proxied
     * vs. direct profile counts, coverage percentage, authenticated vs.
     * unauthenticated relays, and unprotected profile IDs.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchProxyCoverageAudit(): ProxyCoverageAuditReport {
        val json = requestJson(method = "GET", path = PATH_PROXIES_AUDIT, body = null)
        return ProxyCoverageAuditReport(
            totalActiveProfiles = json.optInt("total_active_profiles", 0),
            proxiedProfiles = json.optInt("proxied_profiles", 0),
            directProfiles = json.optInt("direct_profiles", 0),
            coveragePct = json.optDouble("coverage_pct", 0.0),
            authenticatedRelays = json.optInt("authenticated_relays", 0),
            unauthenticatedRelays = json.optInt("unauthenticated_relays", 0),
            unprotectedProfileIds = parseStringList(json.optJSONArray("unprotected_profile_ids"))
        )
    }

    /**
     * `GET /api/v1/fleet/scorecard`
     * Ranks all active profiles by their 0..100 health score, returning the
     * fleet average score, grade distribution, highest-scoring profiles, and
     * profiles needing attention.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetScorecard(): FleetScorecardReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_SCORECARD, body = null)
        return FleetScorecardReport(
            totalActiveProfiles = json.optInt("total_active_profiles", 0),
            averageScore = json.optDouble("average_score", 100.0),
            gradeDistribution = parseIntMap(json.optJSONObject("grade_distribution")),
            topProfiles = parseScorecardEntries(json.optJSONArray("top_profiles")),
            needsAttention = parseScorecardEntries(json.optJSONArray("needs_attention"))
        )
    }

    /**
     * `GET /api/v1/anchors/os-summary`
     * Summarizes built-in hardware anchors by operating system family,
     * reporting total catalog anchors alongside per-OS family counts,
     * percentage share, distinct GPU renderer counts, and sample anchor IDs.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchAnchorOsSummary(): AnchorOsSummaryReport {
        val json = requestJson(method = "GET", path = PATH_ANCHORS_OS_SUMMARY, body = null)
        val osFamilies = parseAnchorOsBuckets(json.optJSONArray("os_families"))
        return AnchorOsSummaryReport(
            totalAnchors = json.optInt("total_anchors", 0),
            osFamilies = osFamilies
        )
    }

    /**
     * `GET /api/v1/fleet/readiness-matrix`
     * Evaluates launch preflight readiness across all active profiles,
     * returning ready/blocked counts, readiness percentage, aggregated
     * blocker and warning code counts, and blocked profile IDs.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetReadinessMatrix(): FleetReadinessMatrixReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_READINESS_MATRIX, body = null)
        return FleetReadinessMatrixReport(
            totalActiveProfiles = json.optInt("total_active_profiles", 0),
            readyProfiles = json.optInt("ready_profiles", 0),
            blockedProfiles = json.optInt("blocked_profiles", 0),
            readinessPct = json.optDouble("readiness_pct", 100.0),
            blockerCounts = parseIntMap(json.optJSONObject("blocker_counts")),
            warningCounts = parseIntMap(json.optJSONObject("warning_counts")),
            blockedProfileIds = parseStringList(json.optJSONArray("blocked_profile_ids"))
        )
    }

    /**
     * `GET /api/v1/audit-logs/stats`
     * Summarizes tamper-evident audit ledger timeline statistics, including
     * total entries, chain validity, distinct UTC days and event types, the
     * most frequent event, and per-day and per-event-type counts.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchAuditTimelineStats(): AuditTimelineStatsReport {
        val json = requestJson(method = "GET", path = PATH_AUDIT_LOGS_STATS, body = null)
        return AuditTimelineStatsReport(
            totalEntries = json.optInt("total_entries", 0),
            chainValid = json.optBoolean("chain_valid", false),
            distinctDays = json.optInt("distinct_days", 0),
            distinctEventTypes = json.optInt("distinct_event_types", 0),
            mostFrequentEvent = json.optString("most_frequent_event", ""),
            byDay = parseIntMap(json.optJSONObject("by_day")),
            byEventType = parseIntMap(json.optJSONObject("by_event_type"))
        )
    }

    /**
     * `GET /api/v1/fleet/sync-status`
     * Summarizes encrypted sync and snapshot readiness across all active
     * profiles, returning synced/unsynced counts, sync coverage percentage,
     * snapshot totals, and unsynced profile IDs.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetSyncStatus(): FleetSyncStatusReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_SYNC_STATUS, body = null)
        return FleetSyncStatusReport(
            totalActiveProfiles = json.optInt("total_active_profiles", 0),
            syncedProfiles = json.optInt("synced_profiles", 0),
            unsyncedProfiles = json.optInt("unsynced_profiles", 0),
            syncCoveragePct = json.optDouble("sync_coverage_pct", 100.0),
            totalSnapshots = json.optInt("total_snapshots", 0),
            profilesWithSnapshots = json.optInt("profiles_with_snapshots", 0),
            latestSnapshotProfileIds = parseStringList(json.optJSONArray("latest_snapshot_profile_ids")),
            unsyncedProfileIds = parseStringList(json.optJSONArray("unsynced_profile_ids"))
        )
    }

    /**
     * `GET /api/v1/anchors/gpu-summary`
     * Summarizes built-in hardware anchors by GPU vendor and renderer,
     * reporting total catalog anchors, distinct vendor and renderer counts,
     * per-vendor totals, and per-vendor breakdown buckets.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchAnchorGpuSummary(): AnchorGpuSummaryReport {
        val json = requestJson(method = "GET", path = PATH_ANCHORS_GPU_SUMMARY, body = null)
        return AnchorGpuSummaryReport(
            totalAnchors = json.optInt("total_anchors", 0),
            distinctVendors = json.optInt("distinct_vendors", 0),
            distinctRenderers = json.optInt("distinct_renderers", 0),
            byVendor = parseIntMap(json.optJSONObject("by_vendor")),
            gpuVendors = parseAnchorGpuBuckets(json.optJSONArray("gpu_vendors"))
        )
    }

    /**
     * `GET /api/v1/proxies/protocol-summary`
     * Summarizes proxy protocol distribution and relay coverage across all
     * active profiles, reporting profile proxy totals, active relays, relay
     * coverage percentage, and per-protocol breakdown buckets.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchProxyProtocolSummary(): ProxyProtocolSummaryReport {
        val json = requestJson(method = "GET", path = PATH_PROXIES_PROTOCOL_SUMMARY, body = null)
        return ProxyProtocolSummaryReport(
            totalProfiles = json.optInt("total_profiles", 0),
            profilesWithProxy = json.optInt("profiles_with_proxy", 0),
            profilesWithoutProxy = json.optInt("profiles_without_proxy", 0),
            activeRelays = json.optInt("active_relays", 0),
            relayCoveragePct = json.optDouble("relay_coverage_pct", 0.0),
            byProtocol = parseProxyProtocolBuckets(json.optJSONArray("by_protocol"))
        )
    }

    /**
     * `GET /api/v1/snapshots/age-report`
     * Reports snapshot coverage and freshness across all active profiles,
     * returning profile snapshot totals, coverage percentage, and per-profile
     * snapshot age entries.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchSnapshotAgeReport(): SnapshotAgeReport {
        val json = requestJson(method = "GET", path = PATH_SNAPSHOTS_AGE_REPORT, body = null)
        return SnapshotAgeReport(
            totalProfiles = json.optInt("total_profiles", 0),
            profilesWithSnapshots = json.optInt("profiles_with_snapshots", 0),
            profilesWithoutSnapshots = json.optInt("profiles_without_snapshots", 0),
            totalSnapshots = json.optInt("total_snapshots", 0),
            coveragePct = json.optDouble("coverage_pct", 0.0),
            profiles = parseProfileSnapshotAgeEntries(json.optJSONArray("profiles"))
        )
    }

    /**
     * `GET /api/v1/fleet/engine-distribution`
     * Summarizes browser engine distribution across all active profiles,
     * reporting profile totals, unique engines, Chromium and Gecko counts,
     * dominant engine, and per-engine breakdown buckets.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetEngineDistribution(): FleetEngineDistributionReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_ENGINE_DISTRIBUTION, body = null)
        return FleetEngineDistributionReport(
            totalProfiles = json.optInt("total_profiles", 0),
            uniqueEngines = json.optInt("unique_engines", 0),
            chromiumCount = json.optInt("chromium_count", 0),
            geckoCount = json.optInt("gecko_count", 0),
            dominantEngine = json.optString("dominant_engine", ""),
            byEngine = parseEngineDistributionBuckets(json.optJSONArray("by_engine"))
        )
    }

    /**
     * `GET /api/v1/anchors/locale-summary`
     * Summarizes built-in hardware anchors by locale and timezone, reporting
     * total catalog anchors, unique locale and timezone counts, and
     * per-locale / per-timezone breakdown buckets.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchAnchorLocaleSummary(): AnchorLocaleSummaryReport {
        val json = requestJson(method = "GET", path = PATH_ANCHORS_LOCALE_SUMMARY, body = null)
        return AnchorLocaleSummaryReport(
            totalAnchors = json.optInt("total_anchors", 0),
            uniqueLocales = json.optInt("unique_locales", 0),
            uniqueTimezones = json.optInt("unique_timezones", 0),
            byLocale = parseAnchorLocaleBuckets(json.optJSONArray("by_locale")),
            byTimezone = parseAnchorLocaleBuckets(json.optJSONArray("by_timezone"))
        )
    }

    /**
     * `GET /api/v1/fleet/tag-summary`
     * Summarizes profile tag usage across all active profiles, reporting
     * profile totals, tagged and untagged counts, unique tags, tag coverage
     * percentage, and top tag breakdown buckets.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetTagSummary(): FleetTagSummaryReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_TAG_SUMMARY, body = null)
        return FleetTagSummaryReport(
            totalProfiles = json.optInt("total_profiles", 0),
            taggedProfiles = json.optInt("tagged_profiles", 0),
            untaggedProfiles = json.optInt("untagged_profiles", 0),
            uniqueTags = json.optInt("unique_tags", 0),
            tagCoveragePct = json.optDouble("tag_coverage_pct", 0.0),
            topTags = parseFleetTagBuckets(json.optJSONArray("top_tags"))
        )
    }

    /**
     * `GET /api/v1/anchors/screen-summary`
     * Summarizes built-in hardware anchors by screen resolution and device
     * pixel ratio (DPR), reporting total catalog anchors, unique resolution
     * and DPR counts, and per-resolution / per-DPR breakdown buckets.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchAnchorScreenSummary(): AnchorScreenSummaryReport {
        val json = requestJson(method = "GET", path = PATH_ANCHORS_SCREEN_SUMMARY, body = null)
        return AnchorScreenSummaryReport(
            totalAnchors = json.optInt("total_anchors", 0),
            uniqueResolutions = json.optInt("unique_resolutions", 0),
            uniqueDprs = json.optInt("unique_dprs", 0),
            byResolution = parseAnchorScreenBuckets(json.optJSONArray("by_resolution")),
            byDpr = parseAnchorScreenBuckets(json.optJSONArray("by_dpr"))
        )
    }

    /**
     * `GET /api/v1/fleet/anchor-coverage`
     * Summarizes hardware anchor coverage across all active profiles, reporting
     * total profiles, valid and missing anchor counts, unique anchors used,
     * catalog anchor count, valid coverage percentage, and top anchor breakdown
     * buckets.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetAnchorCoverage(): FleetAnchorCoverageReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_ANCHOR_COVERAGE, body = null)
        return FleetAnchorCoverageReport(
            totalProfiles = json.optInt("total_profiles", 0),
            profilesWithValidAnchor = json.optInt("profiles_with_valid_anchor", 0),
            profilesWithMissingAnchor = json.optInt("profiles_with_missing_anchor", 0),
            uniqueAnchorsUsed = json.optInt("unique_anchors_used", 0),
            catalogAnchorCount = json.optInt("catalog_anchor_count", 0),
            validCoveragePct = json.optDouble("valid_coverage_pct", 0.0),
            topAnchors = parseFleetAnchorBuckets(json.optJSONArray("top_anchors"))
        )
    }

    /**
     * `GET /api/v1/audit-logs/actors`
     * Summarizes tamper-evident audit ledger entries by actor and action,
     * reporting total events, unique actor and action counts, and per-actor /
     * per-action breakdown buckets.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchAuditActorSummary(): AuditActorSummaryReport {
        val json = requestJson(method = "GET", path = PATH_AUDIT_LOGS_ACTORS, body = null)
        return AuditActorSummaryReport(
            totalEvents = json.optInt("total_events", 0),
            uniqueActors = json.optInt("unique_actors", 0),
            uniqueActions = json.optInt("unique_actions", 0),
            byActor = parseAuditActorBuckets(json.optJSONArray("by_actor")),
            byAction = parseAuditActorBuckets(json.optJSONArray("by_action"))
        )
    }

    /**
     * `GET /api/v1/fleet/proxy-health`
     * Summarizes proxy relay health and coverage across all active profiles,
     * reporting total profiles, proxied/direct counts, active and inactive
     * relay counts, active relay coverage percentage, and per-profile proxy
     * health entries.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetProxyHealth(): FleetProxyHealthReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_PROXY_HEALTH, body = null)
        return FleetProxyHealthReport(
            totalProfiles = json.optInt("total_profiles", 0),
            profilesWithProxy = json.optInt("profiles_with_proxy", 0),
            profilesWithActiveRelay = json.optInt("profiles_with_active_relay", 0),
            profilesWithInactiveRelay = json.optInt("profiles_with_inactive_relay", 0),
            directProfiles = json.optInt("direct_profiles", 0),
            activeRelayCoveragePct = json.optDouble("active_relay_coverage_pct", 0.0),
            profiles = parseProfileProxyHealthEntries(json.optJSONArray("profiles"))
        )
    }

    /**
     * `GET /api/v1/anchors/cpu-summary`
     * Summarizes built-in hardware anchors by CPU core count and memory size,
     * reporting total anchors, unique core and memory counts, and per-core /
     * per-memory breakdown buckets.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchAnchorCpuSummary(): AnchorCpuSummaryReport {
        val json = requestJson(method = "GET", path = PATH_ANCHORS_CPU_SUMMARY, body = null)
        return AnchorCpuSummaryReport(
            totalAnchors = json.optInt("total_anchors", 0),
            uniqueCoreCounts = json.optInt("unique_core_counts", 0),
            uniqueMemoryGb = json.optInt("unique_memory_gb", 0),
            byCores = parseAnchorCpuBuckets(json.optJSONArray("by_cores")),
            byMemoryGb = parseAnchorCpuBuckets(json.optJSONArray("by_memory_gb"))
        )
    }

    /**
     * `GET /api/v1/fleet/os-distribution`
     * Summarizes OS family distribution across all active profiles, reporting
     * total profiles, resolved and unresolved anchor counts, unique OS
     * families, dominant OS family, and per-OS breakdown buckets.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetOsDistribution(): FleetOsDistributionReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_OS_DISTRIBUTION, body = null)
        return FleetOsDistributionReport(
            totalProfiles = json.optInt("total_profiles", 0),
            resolvedProfiles = json.optInt("resolved_profiles", 0),
            unresolvedProfiles = json.optInt("unresolved_profiles", 0),
            uniqueOsFamilies = json.optInt("unique_os_families", 0),
            dominantOs = json.optString("dominant_os", ""),
            byOs = parseFleetOsBuckets(json.optJSONArray("by_os"))
        )
    }

    /**
     * `GET /api/v1/captures/os-breakdown`
     * Summarizes built-in real-device capture corpus distribution by OS family,
     * reporting total built-in captures, unique OS family count, and per-OS
     * breakdown buckets.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchCaptureOsBreakdown(): CaptureOsBreakdownReport {
        val json = requestJson(method = "GET", path = PATH_CAPTURES_OS_BREAKDOWN, body = null)
        return CaptureOsBreakdownReport(
            totalBuiltinCaptures = json.optInt("total_builtin_captures", 0),
            uniqueOsFamilies = json.optInt("unique_os_families", 0),
            byOs = parseCaptureOsBuckets(json.optJSONArray("by_os"))
        )
    }

    /**
     * `GET /api/v1/fleet/health-summary`
     * Summarizes fleet-wide profile health across all active profiles,
     * reporting total, healthy, warning, and critical profile counts, average
     * health score, overall fleet grade, and per-status breakdown buckets.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetHealthSummary(): FleetHealthSummaryReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_HEALTH_SUMMARY, body = null)
        return FleetHealthSummaryReport(
            totalProfiles = json.optInt("total_profiles", 0),
            healthyProfiles = json.optInt("healthy_profiles", 0),
            warningProfiles = json.optInt("warning_profiles", 0),
            criticalProfiles = json.optInt("critical_profiles", 0),
            averageHealthScore = json.optDouble("average_health_score", 0.0),
            fleetGrade = json.optString("fleet_grade", ""),
            statusBuckets = parseFleetHealthBuckets(json.optJSONArray("status_buckets"))
        )
    }

    /**
     * `GET /api/v1/vault/key-status`
     * Inspects zero-knowledge vault cryptographic key metadata and storage
     * readiness, reporting cipher suite, KDF, key/nonce/tag bit lengths,
     * profile and snapshot counts, data directory readiness, and zero-knowledge
     * enforcement status.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchVaultKeyStatus(): VaultKeyStatusReport {
        val json = requestJson(method = "GET", path = PATH_VAULT_KEY_STATUS, body = null)
        return VaultKeyStatusReport(
            cipherSuite = json.optString("cipher_suite", ""),
            kdf = json.optString("kdf", ""),
            keyBits = json.optInt("key_bits", 0),
            nonceBits = json.optInt("nonce_bits", 0),
            tagBits = json.optInt("tag_bits", 0),
            profileCount = json.optInt("profile_count", 0),
            snapshotCount = json.optInt("snapshot_count", 0),
            dataDirReady = json.optBoolean("data_dir_ready", false),
            zeroKnowledgeEnforced = json.optBoolean("zero_knowledge_enforced", false)
        )
    }

    /**
     * `GET /api/v1/fleet/policy-audit`
     * Audits fleet-wide profile policy compliance across all active profiles,
     * reporting total, compliant, and non-compliant profile counts, overall
     * compliance percentage, total findings, and per-profile audit entries.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetPolicyAudit(): FleetPolicyAuditReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_POLICY_AUDIT, body = null)
        return FleetPolicyAuditReport(
            totalProfiles = json.optInt("total_profiles", 0),
            compliantProfiles = json.optInt("compliant_profiles", 0),
            nonCompliantProfiles = json.optInt("non_compliant_profiles", 0),
            compliancePct = json.optDouble("compliance_pct", 0.0),
            totalFindings = json.optInt("total_findings", 0),
            profiles = parseProfilePolicyAuditEntries(json.optJSONArray("profiles"))
        )
    }

    /**
     * `GET /api/v1/proxies/latency-summary`
     * Summarizes configured proxy relay readiness and protocol breakdown across
     * all active profiles, reporting total configured, active, inactive, HTTP,
     * and SOCKS5 relay counts, ready ratio percentage, and per-relay status
     * items.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchRelayLatencySummary(): RelayLatencySummaryReport {
        val json = requestJson(method = "GET", path = PATH_PROXIES_LATENCY_SUMMARY, body = null)
        return RelayLatencySummaryReport(
            totalConfiguredRelays = json.optInt("total_configured_relays", 0),
            activeRelays = json.optInt("active_relays", 0),
            inactiveRelays = json.optInt("inactive_relays", 0),
            httpRelays = json.optInt("http_relays", 0),
            socks5Relays = json.optInt("socks5_relays", 0),
            readyRatioPct = json.optDouble("ready_ratio_pct", 0.0),
            relays = parseRelayStatusItems(json.optJSONArray("relays"))
        )
    }

    /**
     * `GET /api/v1/fleet/snapshot-coverage`
     * Summarizes snapshot backup coverage across all active profiles, reporting
     * total, covered, and uncovered profile counts, total snapshots, average
     * snapshots per profile, coverage percentage, and uncovered profile IDs.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetSnapshotCoverage(): FleetSnapshotCoverageReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_SNAPSHOT_COVERAGE, body = null)
        return FleetSnapshotCoverageReport(
            totalProfiles = json.optInt("total_profiles", 0),
            coveredProfiles = json.optInt("covered_profiles", 0),
            uncoveredProfiles = json.optInt("uncovered_profiles", 0),
            totalSnapshots = json.optInt("total_snapshots", 0),
            avgSnapshotsPerProfile = json.optDouble("avg_snapshots_per_profile", 0.0),
            coveragePct = json.optDouble("coverage_pct", 0.0),
            uncoveredProfileIds = parseStringList(json.optJSONArray("uncovered_profile_ids"))
        )
    }

    /**
     * `GET /api/v1/engines/patch-summary`
     * Summarizes native Chromium and Gecko patch series counts and manifest
     * presence on the connected `prismd` host.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchEnginePatchSummary(): EnginePatchSummaryReport {
        val json = requestJson(method = "GET", path = PATH_ENGINES_PATCH_SUMMARY, body = null)
        return EnginePatchSummaryReport(
            chromiumPatches = json.optInt("chromium_patches", 0),
            geckoPatches = json.optInt("gecko_patches", 0),
            totalPatches = json.optInt("total_patches", 0),
            chromiumSeriesPresent = json.optBoolean("chromium_series_present", false),
            geckoSeriesPresent = json.optBoolean("gecko_series_present", false)
        )
    }

    /**
     * `GET /api/v1/fleet/audit-digest`
     * Summarizes fleet-wide audit ledger digest and chain integrity across
     * active profiles, reporting total events, chain validity, latest hash,
     * unique action count, unique referenced profile count, and average events
     * per profile.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFleetAuditDigest(): FleetAuditDigestReport {
        val json = requestJson(method = "GET", path = PATH_FLEET_AUDIT_DIGEST, body = null)
        return FleetAuditDigestReport(
            totalEvents = json.optInt("total_events", 0),
            chainValid = json.optBoolean("chain_valid", true),
            latestHash = json.optString("latest_hash", ""),
            uniqueActions = json.optInt("unique_actions", 0),
            uniqueProfilesReferenced = json.optInt("unique_profiles_referenced", 0),
            eventsPerProfileAvg = json.optDouble("events_per_profile_avg", 0.0)
        )
    }

    /**
     * `GET /api/v1/anchors/platform-matrix`
     * Summarizes built-in hardware anchors as an OS-family by GPU-backend
     * matrix, reporting total anchors, unique OS/backend pairs, and per-pair
     * cell counts and percentages.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchAnchorPlatformMatrix(): AnchorPlatformMatrixReport {
        val json = requestJson(method = "GET", path = PATH_ANCHORS_PLATFORM_MATRIX, body = null)
        return AnchorPlatformMatrixReport(
            totalAnchors = json.optInt("total_anchors", 0),
            uniquePairs = json.optInt("unique_pairs", 0),
            cells = parseAnchorPlatformCells(json.optJSONArray("cells"))
        )
    }

    /**
     * `GET /api/v1/fonts/registry-status`
     * Inspects bundled cross-OS font registry availability and isolation posture,
     * reporting font root presence, supported OS families, packs present on disk,
     * total expected core fonts, cross-OS isolation enforcement, and registered
     * OS font pack entries.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchBundledFontRegistryStatus(): BundledFontRegistryStatusReport {
        val json = requestJson(method = "GET", path = PATH_FONTS_REGISTRY_STATUS, body = null)
        return BundledFontRegistryStatusReport(
            fontRootPresent = json.optBoolean("font_root_present", false),
            osFamiliesSupported = json.optInt("os_families_supported", 0),
            packsPresentOnDisk = json.optInt("packs_present_on_disk", 0),
            totalExpectedFonts = json.optInt("total_expected_fonts", 0),
            crossOsIsolationEnforced = json.optBoolean("cross_os_isolation_enforced", true),
            registeredPacks = parseOsFontPackEntries(json.optJSONArray("registered_packs"))
        )
    }

    /**
     * `GET /api/v1/vault/portable-key-status`
     * Inspects portable vault key readiness and cross-device sync compatibility,
     * reporting key format version, key derivation, cipher suite, machine-binding
     * posture, cross-device sync compatibility, and portable profile readiness.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchPortableKeyStatus(): PortableKeyStatusReport {
        val json = requestJson(method = "GET", path = PATH_VAULT_PORTABLE_KEY_STATUS, body = null)
        return PortableKeyStatusReport(
            portableKeyVersion = json.optString("portable_key_version", ""),
            keyDerivation = json.optString("key_derivation", ""),
            cipher = json.optString("cipher", ""),
            machineBindingDisabled = json.optBoolean("machine_binding_disabled", true),
            crossDeviceSyncCompatible = json.optBoolean("cross_device_sync_compatible", true),
            totalProfiles = json.optInt("total_profiles", 0),
            portableReadyProfiles = json.optInt("portable_ready_profiles", 0),
            portableReadinessPct = json.optDouble("portable_readiness_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/rfp-isolation-status`
     * Inspects Resist Fingerprinting (RFP) and First-Party Isolation posture,
     * reporting first-party isolation enforcement, viewport letterboxing steps,
     * requestAnimationFrame timing coarsening, cross-OS font isolation, and
     * per-profile isolation coverage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchRfpIsolationStatus(): RfpIsolationStatusReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_RFP_ISOLATION_STATUS, body = null)
        return RfpIsolationStatusReport(
            firstPartyIsolationEnforced = json.optBoolean("first_party_isolation_enforced", true),
            letterboxingEnabled = json.optBoolean("letterboxing_enabled", true),
            letterboxStepX = json.optInt("letterbox_step_x", 0),
            letterboxStepY = json.optInt("letterbox_step_y", 0),
            rafTimingCoarsened = json.optBoolean("raf_timing_coarsened", true),
            crossOsFontIsolation = json.optBoolean("cross_os_font_isolation", true),
            totalProfiles = json.optInt("total_profiles", 0),
            isolatedProfiles = json.optInt("isolated_profiles", 0),
            isolationCoveragePct = json.optDouble("isolation_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/relays/pool-diagnostics`
     * Evaluates proxy relay pool diagnostics across persisted profiles,
     * reporting proxy-bound and direct profile counts, active relay count,
     * loopback-only bind posture, DNS leak guard enforcement, and proxy coverage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchRelayPoolDiagnostics(): RelayPoolDiagnosticsReport {
        val json = requestJson(method = "GET", path = PATH_RELAYS_POOL_DIAGNOSTICS, body = null)
        return RelayPoolDiagnosticsReport(
            totalProfiles = json.optInt("total_profiles", 0),
            proxyBoundProfiles = json.optInt("proxy_bound_profiles", 0),
            directProfiles = json.optInt("direct_profiles", 0),
            activeRelays = json.optInt("active_relays", 0),
            loopbackOnlyBind = json.optBoolean("loopback_only_bind", true),
            dnsLeakGuardEnforced = json.optBoolean("dns_leak_guard_enforced", true),
            proxyCoveragePct = json.optDouble("proxy_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/cookie-isolation-audit`
     * Audits per-profile cookie jar isolation posture, reporting database
     * partitioning, first-party cookie jar enforcement, portable cookie key
     * wrapping, isolated jar counts, and isolation compliance percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchCookieIsolationAudit(): CookieIsolationAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_COOKIE_ISOLATION_AUDIT, body = null)
        return CookieIsolationAuditReport(
            perProfileDbPartitioned = json.optBoolean("per_profile_db_partitioned", true),
            firstPartyCookieJarEnforced = json.optBoolean("first_party_cookie_jar_enforced", true),
            portableCookieKeyWrapped = json.optBoolean("portable_cookie_key_wrapped", true),
            totalProfiles = json.optInt("total_profiles", 0),
            isolatedCookieJars = json.optInt("isolated_cookie_jars", 0),
            isolationCompliancePct = json.optDouble("isolation_compliance_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/vault/rotation-plan`
     * Computes a zero-downtime vault key rotation plan, reporting active cipher
     * and KDF parameters, zero-downtime support, profile and snapshot counts,
     * recommended batch size, and estimated rotation batches.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchVaultRotationPlan(): VaultRotationPlanReport {
        val json = requestJson(method = "GET", path = PATH_VAULT_ROTATION_PLAN, body = null)
        return VaultRotationPlanReport(
            activeCipher = json.optString("active_cipher", ""),
            activeKdf = json.optString("active_kdf", ""),
            zeroDowntimeSupported = json.optBoolean("zero_downtime_supported", true),
            totalProfiles = json.optInt("total_profiles", 0),
            totalSnapshots = json.optInt("total_snapshots", 0),
            recommendedBatchSize = json.optInt("recommended_batch_size", 0),
            estimatedBatches = json.optInt("estimated_batches", 0)
        )
    }

    /**
     * `GET /api/v1/privacy/dns-partition-audit`
     * Audits per-profile DNS cache partitioning and proxy tunnel DNS posture,
     * reporting cache isolation, proxy tunnel enforcement, host OS fallback
     * suppression, tunneled profile and relay counts, and coverage percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchDnsPartitionAudit(): DnsPartitionAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_DNS_PARTITION_AUDIT, body = null)
        return DnsPartitionAuditReport(
            perProfileDnsCacheIsolated = json.optBoolean("per_profile_dns_cache_isolated", true),
            proxyTunnelDnsEnforced = json.optBoolean("proxy_tunnel_dns_enforced", true),
            hostOsDnsFallbackDisabled = json.optBoolean("host_os_dns_fallback_disabled", true),
            totalProfiles = json.optInt("total_profiles", 0),
            proxyTunneledProfiles = json.optInt("proxy_tunneled_profiles", 0),
            activeRelays = json.optInt("active_relays", 0),
            dnsIsolationCoveragePct = json.optDouble("dns_isolation_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/engine/shader-coherence-status`
     * Inspects shader, canvas, and WebAudio coherence posture across hardware
     * anchors, reporting WebGL2 precision anchoring, deterministic canvas
     * warmup, WebAudio FFT floor enforcement, per-backend anchor counts, and
     * total profile count.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchShaderCoherenceStatus(): ShaderCoherenceStatusReport {
        val json = requestJson(method = "GET", path = PATH_ENGINE_SHADER_COHERENCE_STATUS, body = null)
        return ShaderCoherenceStatusReport(
            webgl2PrecisionAnchored = json.optBoolean("webgl2_precision_anchored", true),
            canvasWarmupDeterministic = json.optBoolean("canvas_warmup_deterministic", true),
            webaudioFftFloorEnforced = json.optBoolean("webaudio_fft_floor_enforced", true),
            totalAnchors = json.optInt("total_anchors", 0),
            d3d11Anchors = json.optInt("d3d11_anchors", 0),
            metalAnchors = json.optInt("metal_anchors", 0),
            vulkanAnchors = json.optInt("vulkan_anchors", 0),
            openglAnchors = json.optInt("opengl_anchors", 0),
            totalProfiles = json.optInt("total_profiles", 0)
        )
    }

    /**
     * `GET /api/v1/privacy/storage-partition-audit`
     * Audits per-profile storage partitioning posture, reporting first-party
     * storage key enforcement, BroadcastChannel, SharedWorker, and Web Locks
     * isolation, GiB quota bucketing, partitioned profile counts, and coverage
     * percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchStoragePartitionAudit(): StoragePartitionAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_STORAGE_PARTITION_AUDIT, body = null)
        return StoragePartitionAuditReport(
            fpiStorageKeyEnforced = json.optBoolean("fpi_storage_key_enforced", true),
            broadcastChannelIsolated = json.optBoolean("broadcast_channel_isolated", true),
            sharedWorkerIsolated = json.optBoolean("shared_worker_isolated", true),
            webLocksIsolated = json.optBoolean("web_locks_isolated", true),
            quotaGibBucketingEnabled = json.optBoolean("quota_gib_bucketing_enabled", true),
            totalProfiles = json.optInt("total_profiles", 0),
            partitionedProfiles = json.optInt("partitioned_profiles", 0),
            partitionCoveragePct = json.optDouble("partition_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/tls-partition-status`
     * Inspects per-profile TLS and QUIC isolation posture, reporting session
     * ticket FPI isolation, OCSP and client certificate cache isolation, QUIC
     * coalescing isolation, profile and active relay counts, and coverage
     * percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchTlsPartitionStatus(): TlsPartitionStatusReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_TLS_PARTITION_STATUS, body = null)
        return TlsPartitionStatusReport(
            sessionTicketFpiIsolated = json.optBoolean("session_ticket_fpi_isolated", true),
            ocspCacheIsolated = json.optBoolean("ocsp_cache_isolated", true),
            clientCertCacheIsolated = json.optBoolean("client_cert_cache_isolated", true),
            quicCoalescingIsolated = json.optBoolean("quic_coalescing_isolated", true),
            totalProfiles = json.optInt("total_profiles", 0),
            activeRelays = json.optInt("active_relays", 0),
            tlsIsolationCoveragePct = json.optDouble("tls_isolation_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/network-header-coherence`
     * Inspects per-profile network header coherence posture, reporting
     * Accept-Language RFP normalization, strict Referer trimming, OS-coherent
     * Client Hints, WebSocket/SSE FPI isolation, profile counts, and coverage
     * percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchNetworkHeaderCoherence(): NetworkHeaderCoherenceReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_NETWORK_HEADER_COHERENCE, body = null)
        return NetworkHeaderCoherenceReport(
            acceptLanguageRfpNormalized = json.optBoolean("accept_language_rfp_normalized", true),
            refererStrictTrimmed = json.optBoolean("referer_strict_trimmed", true),
            clientHintsOsCoherent = json.optBoolean("client_hints_os_coherent", true),
            websocketSseFpiIsolated = json.optBoolean("websocket_sse_fpi_isolated", true),
            totalProfiles = json.optInt("total_profiles", 0),
            coherentProfiles = json.optInt("coherent_profiles", 0),
            coherenceCoveragePct = json.optDouble("coherence_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/media-surface-isolation`
     * Audits per-profile media and device surface isolation posture, reporting
     * audio sinkId isolation, Battery/Vibration API suppression, WakeLock and
     * EyeDropper guarding, WebRTC RTP codec order anchoring, isolated profile
     * counts, and coverage percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchMediaSurfaceIsolation(): MediaSurfaceIsolationReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_MEDIA_SURFACE_ISOLATION, body = null)
        return MediaSurfaceIsolationReport(
            audioSinkidIsolated = json.optBoolean("audio_sinkid_isolated", true),
            batteryVibrationSuppressed = json.optBoolean("battery_vibration_suppressed", true),
            wakeLockEyedropperGuarded = json.optBoolean("wake_lock_eyedropper_guarded", true),
            webrtcRtpOrderAnchored = json.optBoolean("webrtc_rtp_order_anchored", true),
            totalProfiles = json.optInt("total_profiles", 0),
            isolatedProfiles = json.optInt("isolated_profiles", 0),
            isolationCoveragePct = json.optDouble("isolation_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/engine/canvas-webgpu-coherence`
     * Inspects per-profile Canvas and WebGPU coherence posture, reporting color
     * space anchoring, deterministic PNG filter selection, WebGPU timestamp
     * coarsening and bucket size, preferred canvas format anchoring, profile
     * counts, and coverage percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchCanvasWebGpuCoherence(): CanvasWebGpuCoherenceReport {
        val json = requestJson(method = "GET", path = PATH_ENGINE_CANVAS_WEBGPU_COHERENCE, body = null)
        return CanvasWebGpuCoherenceReport(
            colorSpaceAnchored = json.optBoolean("color_space_anchored", true),
            pngFilterDeterministic = json.optBoolean("png_filter_deterministic", true),
            webgpuTimestampCoarsened = json.optBoolean("webgpu_timestamp_coarsened", true),
            webgpuTimestampBucketUs = json.optInt("webgpu_timestamp_bucket_us", 100),
            preferredCanvasFormatAnchored = json.optBoolean("preferred_canvas_format_anchored", true),
            totalProfiles = json.optInt("total_profiles", 0),
            coherentProfiles = json.optInt("coherent_profiles", 0),
            coherenceCoveragePct = json.optDouble("coherence_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/vault/zero-knowledge-audit`
     * Audits zero-knowledge vault compliance posture, reporting active cipher
     * and KDF, zero-plaintext-at-rest enforcement, local key custody, AEAD tag
     * verification, audited profile and snapshot counts, and compliance score
     * percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchVaultZeroKnowledgeAudit(): VaultZeroKnowledgeAuditReport {
        val json = requestJson(method = "GET", path = PATH_VAULT_ZERO_KNOWLEDGE_AUDIT, body = null)
        return VaultZeroKnowledgeAuditReport(
            cipher = json.optString("cipher", ""),
            kdf = json.optString("kdf", ""),
            zeroPlaintextAtRest = json.optBoolean("zero_plaintext_at_rest", true),
            localKeyCustodyOnly = json.optBoolean("local_key_custody_only", true),
            aeadTagVerified = json.optBoolean("aead_tag_verified", true),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditedSnapshots = json.optInt("audited_snapshots", 0),
            complianceScorePct = json.optDouble("compliance_score_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/webrtc-leak-audit`
     * Audits per-profile WebRTC leak protection posture, reporting private LAN
     * IP blocking, mDNS `.local` host stripping, ephemeral ICE ufrag
     * enforcement, profile and proxy-protected profile counts, active relays,
     * and leak protection percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchWebRtcLeakAudit(): WebRtcLeakAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_WEBRTC_LEAK_AUDIT, body = null)
        return WebRtcLeakAuditReport(
            privateLanIpBlocked = json.optBoolean("private_lan_ip_blocked", true),
            mdnsLocalHostStripped = json.optBoolean("mdns_local_host_stripped", true),
            ephemeralIceUfragEnforced = json.optBoolean("ephemeral_ice_ufrag_enforced", true),
            totalProfiles = json.optInt("total_profiles", 0),
            proxyProtectedProfiles = json.optInt("proxy_protected_profiles", 0),
            activeRelays = json.optInt("active_relays", 0),
            leakProtectionPct = json.optDouble("leak_protection_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/locale-sensor-coherence`
     * Inspects per-profile locale and sensor coherence posture, reporting
     * BCP-47 timezone alignment, desktop touch-point clamping, desktop motion
     * sensor blocking, media device label masking, profile counts, and
     * coherence coverage percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchLocaleSensorCoherence(): LocaleSensorCoherenceReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_LOCALE_SENSOR_COHERENCE, body = null)
        return LocaleSensorCoherenceReport(
            bcp47TimezoneCoherent = json.optBoolean("bcp47_timezone_coherent", true),
            desktopTouchPointsClamped = json.optBoolean("desktop_touch_points_clamped", true),
            desktopMotionSensorsBlocked = json.optBoolean("desktop_motion_sensors_blocked", true),
            mediaDeviceLabelsMasked = json.optBoolean("media_device_labels_masked", true),
            totalProfiles = json.optInt("total_profiles", 0),
            coherentProfiles = json.optInt("coherent_profiles", 0),
            coherenceCoveragePct = json.optDouble("coherence_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/webcodecs-peripheral-guard`
     * Inspects per-profile WebCodecs and peripheral API guard posture, reporting
     * WebCodecs concurrency clamping, maximum concurrent decoders, default
     * peripheral API blocking, Bluetooth discovery suppression, profile counts,
     * and guard coverage percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchWebCodecsPeripheralGuard(): WebCodecsPeripheralGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_WEBCODECS_PERIPHERAL_GUARD, body = null)
        return WebCodecsPeripheralGuardReport(
            webcodecsConcurrencyClamped = json.optBoolean("webcodecs_concurrency_clamped", true),
            maxConcurrentDecoders = json.optInt("max_concurrent_decoders", 4),
            peripheralApisBlockedByDefault = json.optBoolean("peripheral_apis_blocked_by_default", true),
            bluetoothDiscoverySuppressed = json.optBoolean("bluetooth_discovery_suppressed", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardCoveragePct = json.optDouble("guard_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/fpi-network-summary`
     * Summarizes per-profile First-Party Isolation network posture, reporting
     * DNS prefetch isolation, HTTP/3 GREASE coherence, CSP report partitioning,
     * ad topics suppression, strict Storage Access enforcement, profile and
     * active relay counts, and FPI compliance percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFpiNetworkSummary(): FpiNetworkSummaryReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_FPI_NETWORK_SUMMARY, body = null)
        return FpiNetworkSummaryReport(
            dnsPrefetchIsolated = json.optBoolean("dns_prefetch_isolated", true),
            http3GreaseCoherent = json.optBoolean("http3_grease_coherent", true),
            cspReportingPartitioned = json.optBoolean("csp_reporting_partitioned", true),
            adTopicsSuppressed = json.optBoolean("ad_topics_suppressed", true),
            storageAccessStrict = json.optBoolean("storage_access_strict", true),
            totalProfiles = json.optInt("total_profiles", 0),
            activeRelays = json.optInt("active_relays", 0),
            fpiCompliancePct = json.optDouble("fpi_compliance_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/timing-precision-audit`
     * Audits per-profile timing precision hardening posture, reporting timer
     * coarsening status, `performance.now()` resolution in microseconds,
     * SharedArrayBuffer isolation, deterministic per-profile jitter, profile
     * counts, and audit coverage percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchTimingPrecisionAudit(): TimingPrecisionAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_TIMING_PRECISION_AUDIT, body = null)
        return TimingPrecisionAuditReport(
            timerCoarseningEnabled = json.optBoolean("timer_coarsening_enabled", true),
            performanceNowResolutionUs = json.optInt("performance_now_resolution_us", 100),
            sharedArrayBufferIsolated = json.optBoolean("shared_array_buffer_isolated", true),
            deterministicJitterPerProfile = json.optBoolean("deterministic_jitter_per_profile", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            coveragePct = json.optDouble("coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/relays/circuit-isolation`
     * Audits per-profile relay circuit isolation posture, reporting per-profile
     * circuit isolation, credential redaction enforcement, total, relay-backed,
     * and direct profile counts, isolated circuit count, and isolation coverage
     * percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchRelayCircuitIsolation(): RelayCircuitIsolationReport {
        val json = requestJson(method = "GET", path = PATH_RELAYS_CIRCUIT_ISOLATION, body = null)
        return RelayCircuitIsolationReport(
            perProfileCircuitIsolation = json.optBoolean("per_profile_circuit_isolation", true),
            credentialRedactionEnforced = json.optBoolean("credential_redaction_enforced", true),
            totalProfiles = json.optInt("total_profiles", 0),
            relayBackedProfiles = json.optInt("relay_backed_profiles", 0),
            directProfiles = json.optInt("direct_profiles", 0),
            isolatedCircuits = json.optInt("isolated_circuits", 0),
            isolationCoveragePct = json.optDouble("isolation_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/chips-bounce-isolation`
     * Audits per-profile CHIPS partitioned cookies, bounce tracking purge,
     * and storage bucket isolation posture, reporting profile counts and
     * protection coverage percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchChipsBounceIsolation(): ChipsBounceIsolationReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_CHIPS_BOUNCE_ISOLATION, body = null)
        return ChipsBounceIsolationReport(
            chipsPartitionedCookiesEnforced = json.optBoolean("chips_partitioned_cookies_enforced", true),
            bounceTrackingPurgeEnabled = json.optBoolean("bounce_tracking_purge_enabled", true),
            storageBucketsIsolated = json.optBoolean("storage_buckets_isolated", true),
            totalProfiles = json.optInt("total_profiles", 0),
            protectedProfiles = json.optInt("protected_profiles", 0),
            protectionCoveragePct = json.optDouble("protection_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/vault/kdf-integrity`
     * Audits per-profile vault KDF integrity posture, reporting AES-256-GCM
     * enforcement, portable profile key isolation, zero plaintext leakage,
     * minimum KDF iterations, encrypted profile counts, and integrity
     * coverage percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchVaultKdfIntegrity(): VaultKdfIntegrityReport {
        val json = requestJson(method = "GET", path = PATH_VAULT_KDF_INTEGRITY, body = null)
        return VaultKdfIntegrityReport(
            aes256GcmEnforced = json.optBoolean("aes_256_gcm_enforced", true),
            portableProfileKeyIsolated = json.optBoolean("portable_profile_key_isolated", true),
            zeroPlaintextLeakage = json.optBoolean("zero_plaintext_leakage", true),
            kdfMinIterations = json.optInt("kdf_min_iterations", 200000),
            totalProfiles = json.optInt("total_profiles", 0),
            encryptedProfiles = json.optInt("encrypted_profiles", 0),
            integrityCoveragePct = json.optDouble("integrity_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/font-subframe-coherence`
     * Audits per-profile font and subframe coherence posture, reporting
     * OS-bundled font enforcement, maximum exposed fonts, subframe commit
     * coarsening, OffscreenCanvas seeding, coherent profile counts, and
     * coherence percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchFontSubframeCoherence(): FontSubframeCoherenceReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_FONT_SUBFRAME_COHERENCE, body = null)
        return FontSubframeCoherenceReport(
            osBundledFontsEnforced = json.optBoolean("os_bundled_fonts_enforced", true),
            maxExposedFonts = json.optInt("max_exposed_fonts", 64),
            subframeCommitCoarsened = json.optBoolean("subframe_commit_coarsened", true),
            offscreenCanvasSeeded = json.optBoolean("offscreen_canvas_seeded", true),
            totalProfiles = json.optInt("total_profiles", 0),
            coherentProfiles = json.optInt("coherent_profiles", 0),
            coherencePct = json.optDouble("coherence_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/network-ech-alps-status`
     * Audits per-profile ECH configuration partitioning, TLS ALPS coherence,
     * 103 Early Hints isolation, and NEL reporting suppression posture,
     * reporting isolated profile counts and isolation percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun fetchNetworkEchAlpsStatus(): NetworkEchAlpsStatusReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_NETWORK_ECH_ALPS_STATUS, body = null)
        return NetworkEchAlpsStatusReport(
            echConfigPartitioned = json.optBoolean("ech_config_partitioned", true),
            tlsAlpsCoherent = json.optBoolean("tls_alps_coherent", true),
            earlyHints103Isolated = json.optBoolean("early_hints_103_isolated", true),
            nelReportingSuppressed = json.optBoolean("nel_reporting_suppressed", true),
            totalProfiles = json.optInt("total_profiles", 0),
            isolatedProfiles = json.optInt("isolated_profiles", 0),
            isolationPct = json.optDouble("isolation_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/audio-webauthn-guard`
     * Audits per-profile AudioContext biquad coefficient determinism,
     * DynamicsCompressor reduction clamping, WebAuthn PRF isolation, and
     * MediaSession coarsening posture, reporting guarded profile counts and
     * guard coverage percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getAudioWebAuthnGuard(): AudioWebAuthnGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_AUDIO_WEBAUTHN_GUARD, body = null)
        return AudioWebAuthnGuardReport(
            biquadCoeffDeterministic = json.optBoolean("biquad_coeff_deterministic", true),
            compressorReductionClamped = json.optBoolean("compressor_reduction_clamped", true),
            webauthnPrfIsolated = json.optBoolean("webauthn_prf_isolated", true),
            mediaSessionCoarsened = json.optBoolean("media_session_coarsened", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardCoveragePct = json.optDouble("guard_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/cookiestore-sync-isolation`
     * Audits per-profile CookieStore first-party isolation, Background Sync
     * isolation, Push subscription partitioning, and DoH bootstrap isolation
     * posture, reporting isolated profile counts and isolation coverage
     * percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getCookieStoreSyncIsolation(): CookieStoreSyncIsolationReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_COOKIESTORE_SYNC_ISOLATION, body = null)
        return CookieStoreSyncIsolationReport(
            cookieStoreFpiEnforced = json.optBoolean("cookie_store_fpi_enforced", true),
            backgroundSyncIsolated = json.optBoolean("background_sync_isolated", true),
            pushSubscriptionPartitioned = json.optBoolean("push_subscription_partitioned", true),
            dohBootstrapIsolated = json.optBoolean("doh_bootstrap_isolated", true),
            totalProfiles = json.optInt("total_profiles", 0),
            isolatedProfiles = json.optInt("isolated_profiles", 0),
            isolationCoveragePct = json.optDouble("isolation_coverage_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/webgpu-pipeline-isolation`
     * Audits per-profile WebGPU pipeline cache partitioning, WGSL f32
     * determinism, and shader warmup isolation posture, reporting isolated
     * profile counts and isolation percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getWebgpuPipelineIsolation(): WebgpuPipelineIsolationReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_WEBGPU_PIPELINE_ISOLATION, body = null)
        return WebgpuPipelineIsolationReport(
            pipelineCachePartitioned = json.optBoolean("pipeline_cache_partitioned", true),
            wgslF32Deterministic = json.optBoolean("wgsl_f32_deterministic", true),
            shaderWarmupIsolated = json.optBoolean("shader_warmup_isolated", true),
            totalProfiles = json.optInt("total_profiles", 0),
            isolatedProfiles = json.optInt("isolated_profiles", 0),
            isolationPct = json.optDouble("isolation_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/letterbox-sctp-audit`
     * Audits per-profile 200x100 viewport letterboxing, CSS container query
     * clamping, Window Controls Overlay geometry clamping, and WebRTC SCTP
     * DataChannel guard posture, reporting compliant profile counts and
     * compliance percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getLetterboxSctpAudit(): LetterboxSctpAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_LETTERBOX_SCTP_AUDIT, body = null)
        return LetterboxSctpAuditReport(
            letterbox200x100Enforced = json.optBoolean("letterbox_200x100_enforced", true),
            containerQueryClamped = json.optBoolean("container_query_clamped", true),
            wcoGeometryClamped = json.optBoolean("wco_geometry_clamped", true),
            sctpDatachannelGuarded = json.optBoolean("sctp_datachannel_guarded", true),
            totalProfiles = json.optInt("total_profiles", 0),
            compliantProfiles = json.optInt("compliant_profiles", 0),
            compliancePct = json.optDouble("compliance_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/qpack-ticket-partition`
     * Reports per-profile HTTP/3 QPACK dynamic table partitioning, TLS
     * session ticket first-party isolation (FPI), and WebTransport MTU
     * clamping posture, reporting isolated profile counts and isolation
     * percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getQpackTicketPartition(): QpackTicketPartitionReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_QPACK_TICKET_PARTITION, body = null)
        return QpackTicketPartitionReport(
            qpackTablePartitioned = json.optBoolean("qpack_table_partitioned", true),
            tlsTicketFpiIsolated = json.optBoolean("tls_ticket_fpi_isolated", true),
            webtransportMtuClamped = json.optBoolean("webtransport_mtu_clamped", true),
            totalProfiles = json.optInt("total_profiles", 0),
            isolatedProfiles = json.optInt("isolated_profiles", 0),
            isolationPct = json.optDouble("isolation_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/bfcache-ime-guard`
     * Audits per-profile Back/Forward Cache (BFCache) cross-site eviction,
     * speculative prerender first-party isolation (FPI) guarding, Input
     * Method Editor (IME) bounds letterboxing, and VirtualKeyboard geometry
     * clamping posture, reporting guarded profile counts and guard
     * percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getBfcacheImeGuard(): BfcacheImeGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_BFCACHE_IME_GUARD, body = null)
        return BfcacheImeGuardReport(
            bfcacheCrossSiteEvicted = json.optBoolean("bfcache_cross_site_evicted", true),
            prerenderFpiGuarded = json.optBoolean("prerender_fpi_guarded", true),
            imeBoundsLetterboxed = json.optBoolean("ime_bounds_letterboxed", true),
            virtualKeyboardClamped = json.optBoolean("virtual_keyboard_clamped", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/svcb-grease-guard`
     * Reports per-profile DNS SVCB/HTTPS Encrypted Client Hello (ECH) retry
     * partitioning, HTTP/3 GREASE deterministic seeding, and Periodic
     * Background Sync gating posture, reporting protected profile counts and
     * protection percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getSvcbGreaseGuard(): SvcbGreaseGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_SVCB_GREASE_GUARD, body = null)
        return SvcbGreaseGuardReport(
            svcbEchRetryPartitioned = json.optBoolean("svcb_ech_retry_partitioned", true),
            http3GreaseSeeded = json.optBoolean("http3_grease_seeded", true),
            periodicBgSyncGated = json.optBoolean("periodic_bg_sync_gated", true),
            totalProfiles = json.optInt("total_profiles", 0),
            protectedProfiles = json.optInt("protected_profiles", 0),
            protectionPct = json.optDouble("protection_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/broadcast-clipboard-guard`
     * Audits per-profile BroadcastChannel first-party isolation (FPI), Async
     * Clipboard custom-format guarding, Canvas color-space anchoring, and
     * Fullscreen viewport letterbox clamping posture, reporting isolated
     * profile counts and isolation percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getBroadcastClipboardGuard(): BroadcastClipboardGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_BROADCAST_CLIPBOARD_GUARD, body = null)
        return BroadcastClipboardGuardReport(
            broadcastChannelFpiIsolated = json.optBoolean("broadcast_channel_fpi_isolated", true),
            clipboardCustomFormatGuarded = json.optBoolean("clipboard_custom_format_guarded", true),
            canvasColorspaceAnchored = json.optBoolean("canvas_colorspace_anchored", true),
            fullscreenLetterboxClamped = json.optBoolean("fullscreen_letterbox_clamped", true),
            totalProfiles = json.optInt("total_profiles", 0),
            isolatedProfiles = json.optInt("isolated_profiles", 0),
            isolationPct = json.optDouble("isolation_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/http2-alpn-coherence`
     * Reports per-profile HTTP/2 initial window-size anchoring, TLS ALPN
     * protocol-order validation, and Service Worker navigation-preload
     * first-party isolation (FPI) gating posture, reporting coherent profile
     * counts and coherence percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getHttp2AlpnCoherence(): Http2AlpnCoherenceReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_HTTP2_ALPN_COHERENCE, body = null)
        return Http2AlpnCoherenceReport(
            http2WindowAnchored = json.optBoolean("http2_window_anchored", true),
            tlsAlpnOrderValid = json.optBoolean("tls_alpn_order_valid", true),
            swNavPreloadFpiGated = json.optBoolean("sw_nav_preload_fpi_gated", true),
            totalProfiles = json.optInt("total_profiles", 0),
            coherentProfiles = json.optInt("coherent_profiles", 0),
            coherencePct = json.optDouble("coherence_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/pointer-viewport-guard`
     * Audits per-profile Pointer Lock movement coarsening, VisualViewport
     * letterbox clamping, HDR dynamic-range anchoring, and IndexedDB
     * first-party isolation (FPI) storage bucketing posture, reporting guarded
     * profile counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getPointerViewportGuard(): PointerViewportGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_POINTER_VIEWPORT_GUARD, body = null)
        return PointerViewportGuardReport(
            pointerLockCoarsened = json.optBoolean("pointer_lock_coarsened", true),
            visualViewportLetterboxed = json.optBoolean("visual_viewport_letterboxed", true),
            hdrDynamicRangeAnchored = json.optBoolean("hdr_dynamic_range_anchored", true),
            indexeddbFpiBucketed = json.optBoolean("indexeddb_fpi_bucketed", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/quic-grease-coherence`
     * Reports per-profile QUIC Initial packet padding, HTTP/3 GREASE anchoring,
     * and Fetch keepalive first-party isolation (FPI) partitioning posture,
     * reporting coherent profile counts and coherence percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getQuicGreaseCoherence(): QuicGreaseCoherenceReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_QUIC_GREASE_COHERENCE, body = null)
        return QuicGreaseCoherenceReport(
            quicInitialPadded = json.optBoolean("quic_initial_padded", true),
            http3GreaseAnchored = json.optBoolean("http3_grease_anchored", true),
            fetchKeepaliveFpiPartitioned = json.optBoolean("fetch_keepalive_fpi_partitioned", true),
            totalProfiles = json.optInt("total_profiles", 0),
            coherentProfiles = json.optInt("coherent_profiles", 0),
            coherencePct = json.optDouble("coherence_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/wasm-font-visibility-guard`
     * Audits per-profile WebAssembly memory-page clamping, bundled font
     * visibility enforcement, WebGPU storage-texture format anchoring, and
     * scrollend timing coarsening posture, reporting guarded profile counts and
     * guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getWasmFontVisibilityGuard(): WasmFontVisibilityGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_WASM_FONT_VISIBILITY_GUARD, body = null)
        return WasmFontVisibilityGuardReport(
            wasmMemoryPagesClamped = json.optBoolean("wasm_memory_pages_clamped", true),
            bundledFontVisibilityEnforced = json.optBoolean("bundled_font_visibility_enforced", true),
            storageTextureFormatAnchored = json.optBoolean("storage_texture_format_anchored", true),
            scrollendTimingCoarsened = json.optBoolean("scrollend_timing_coarsened", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/quic-spinbit-settings-guard`
     * Audits per-profile QUIC spin-bit zeroing, HTTP/2 SETTINGS frame-order
     * validation, and Early Hints first-party isolation (FPI) partitioning
     * posture, reporting guarded profile counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getQuicSpinbitSettingsGuard(): QuicSpinbitSettingsGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_QUIC_SPINBIT_SETTINGS_GUARD, body = null)
        return QuicSpinbitSettingsGuardReport(
            quicSpinBitZeroed = json.optBoolean("quic_spin_bit_zeroed", true),
            http2SettingsOrderValid = json.optBoolean("http2_settings_order_valid", true),
            earlyHintsFpiPartitioned = json.optBoolean("early_hints_fpi_partitioned", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/dtls-relaxed-simd-audit`
     * Audits per-profile DTLS ephemeral first-party isolation (FPI) keying,
     * WebAssembly relaxed SIMD gating, IntersectionObserver timing coarsening,
     * and Speculation Rules FPI gating posture, reporting audited profile
     * counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getDtlsRelaxedSimdAudit(): DtlsRelaxedSimdAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_DTLS_RELAXED_SIMD_AUDIT, body = null)
        return DtlsRelaxedSimdAuditReport(
            dtlsEphemeralPerFpi = json.optBoolean("dtls_ephemeral_per_fpi", true),
            wasmRelaxedSimdGated = json.optBoolean("wasm_relaxed_simd_gated", true),
            intersectionTimingCoarsened = json.optBoolean("intersection_timing_coarsened", true),
            speculationRulesFpiGated = json.optBoolean("speculation_rules_fpi_gated", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/webgpu-ice-jitter-guard`
     * Audits per-profile clamped WebGPU bind group / vertex buffer limits,
     * coarsened WebRTC ICE RTT jitter quantum, normalized Canvas 2D image
     * smoothing quality, and anchored optical bundled font-stretch posture,
     * reporting guarded profile counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getWebGpuIceJitterGuard(): WebGpuIceJitterGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_WEBGPU_ICE_JITTER_GUARD, body = null)
        return WebGpuIceJitterGuardReport(
            webgpuBindGroupsVertexBuffersClamped = json.optBoolean("webgpu_bind_groups_vertex_buffers_clamped", true),
            webgpuBindGroupsVertexBuffersTier = json.optInt("webgpu_bind_groups_vertex_buffers_tier", 1),
            webrtcIceRttJitterCoarsened = json.optBoolean("webrtc_ice_rtt_jitter_coarsened", true),
            webrtcIceJitterQuantumMs = json.optDouble("webrtc_ice_jitter_quantum_ms", 1.0),
            canvasImageSmoothingQualityNormalized = json.optBoolean("canvas_image_smoothing_quality_normalized", true),
            bundledFontStretchOpticalAnchored = json.optBoolean("bundled_font_stretch_optical_anchored", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/quic-stream-fpi-audit`
     * Audits per-profile anchored QUIC bidirectional local stream data
     * limits, GREASE-coherent TLS supported_versions posture, first-party-
     * isolated SharedWorker/BroadcastChannel partitioning, and opaque-padded
     * CacheStorage posture, reporting audited profile counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getQuicStreamFpiAudit(): QuicStreamFpiAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_QUIC_STREAM_FPI_AUDIT, body = null)
        return QuicStreamFpiAuditReport(
            quicBidiLocalStreamDataAnchored = json.optBoolean("quic_bidi_local_stream_data_anchored", true),
            tlsSupportedVersionsGreaseCoherent = json.optBoolean("tls_supported_versions_grease_coherent", true),
            fpiSharedWorkerBroadcastPartitioned = json.optBoolean("fpi_shared_worker_broadcast_partitioned", true),
            fpiCacheStorageOpaquePadded = json.optBoolean("fpi_cache_storage_opaque_padded", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/webgpu-sampler-anisotropy-guard`
     * Reports per-profile clamped WebGPU sampler anisotropy posture, active
     * `maxAnisotropy` cap, normalized WebGL2 shader precision, anchored
     * Canvas 2D text rendering, and anchored bundled font optical sizing,
     * reporting guarded profile counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getWebGpuSamplerAnisotropyGuard(): WebGpuSamplerAnisotropyGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_WEBGPU_SAMPLER_ANISOTROPY_GUARD, body = null)
        return WebGpuSamplerAnisotropyGuardReport(
            webgpuSamplerAnisotropyClamped = json.optBoolean("webgpu_sampler_anisotropy_clamped", true),
            webgpuMaxAnisotropyCap = json.optInt("webgpu_max_anisotropy_cap", 4),
            webgl2ShaderPrecisionNormalized = json.optBoolean("webgl2_shader_precision_normalized", true),
            canvasTextRenderingAnchored = json.optBoolean("canvas_text_rendering_anchored", true),
            bundledFontOpticalSizingAnchored = json.optBoolean("bundled_font_optical_sizing_anchored", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/tls-key-update-fpi-audit`
     * Audits per-profile clamped TLS 1.3 KeyUpdate cadence, zeroed QUIC
     * latency spin bit, first-party-isolated ServiceWorker scoping, and
     * opaque-padded IndexedDB bucket posture, reporting audited profile
     * counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getTlsKeyUpdateFpiAudit(): TlsKeyUpdateFpiAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_TLS_KEY_UPDATE_FPI_AUDIT, body = null)
        return TlsKeyUpdateFpiAuditReport(
            tlsKeyUpdateCadenceClamped = json.optBoolean("tls_key_update_cadence_clamped", true),
            quicSpinBitZeroed = json.optBoolean("quic_spin_bit_zeroed", true),
            fpiServiceWorkerScoped = json.optBoolean("fpi_service_worker_scoped", true),
            fpiIndexeddbBucketPadded = json.optBoolean("fpi_indexeddb_bucket_padded", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/canvas-shadow-blur-guard`
     * Reports per-profile quantized Canvas 2D shadow blur posture, active
     * `canvas_shadow_blur_max_px` cap, clamped WebGPU texture format tier,
     * anchored `font-synthesis-small-caps`, and anchored WebGL2 draw buffers,
     * reporting guarded profile counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getCanvasShadowBlurGuard(): CanvasShadowBlurGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_CANVAS_SHADOW_BLUR_GUARD, body = null)
        return CanvasShadowBlurGuardReport(
            canvasShadowBlurQuantized = json.optBoolean("canvas_shadow_blur_quantized", true),
            canvasShadowBlurMaxPx = json.optDouble("canvas_shadow_blur_max_px", 64.0),
            webgpuTextureFormatTierClamped = json.optBoolean("webgpu_texture_format_tier_clamped", true),
            fontSynthesisSmallCapsAnchored = json.optBoolean("font_synthesis_small_caps_anchored", true),
            webgl2DrawBuffersAnchored = json.optBoolean("webgl2_draw_buffers_anchored", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/quic-idle-fpi-locks-audit`
     * Audits per-profile bucketed QUIC `max_idle_timeout`, zeroed TLS 1.3
     * legacy session ID echo, first-party-isolated Web Locks API scoping, and
     * partitioned File System Access storage posture, reporting audited profile
     * counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getQuicIdleFpiLocksAudit(): QuicIdleFpiLocksAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_QUIC_IDLE_FPI_LOCKS_AUDIT, body = null)
        return QuicIdleFpiLocksAuditReport(
            quicMaxIdleTimeoutBucketed = json.optBoolean("quic_max_idle_timeout_bucketed", true),
            tlsSessionIdEchoZeroed = json.optBoolean("tls_session_id_echo_zeroed", true),
            fpiWebLocksIsolated = json.optBoolean("fpi_web_locks_isolated", true),
            fpiFsAccessPartitioned = json.optBoolean("fpi_fs_access_partitioned", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/element-render-timing-guard`
     * Reports per-profile coarsened Element Timing `renderTime` posture, active
     * `element_render_time_quantum_ms` step, coarsened Paint Timing subframes,
     * bucketed `requestAnimationFrame` cadence, and quantized Event Timing
     * durations, reporting guarded profile counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getElementRenderTimingGuard(): ElementRenderTimingGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_ELEMENT_RENDER_TIMING_GUARD, body = null)
        return ElementRenderTimingGuardReport(
            elementRenderTimeCoarsened = json.optBoolean("element_render_time_coarsened", true),
            elementRenderTimeQuantumMs = json.optDouble("element_render_time_quantum_ms", 100.0),
            paintTimingSubframeCoarsened = json.optBoolean("paint_timing_subframe_coarsened", true),
            rafCadenceBucketed = json.optBoolean("raf_cadence_bucketed", true),
            eventTimingDurationQuantized = json.optBoolean("event_timing_duration_quantized", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/http3-priority-fpi-audit`
     * Audits per-profile normalized HTTP/3 `PRIORITY_UPDATE` frame posture,
     * disabled TLS 1.3 0-RTT early data, first-party-isolated Service Worker
     * scope isolation, and partitioned `BroadcastChannel` posture, reporting
     * audited profile counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getHttp3PriorityFpiAudit(): Http3PriorityFpiAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_HTTP3_PRIORITY_FPI_AUDIT, body = null)
        return Http3PriorityFpiAuditReport(
            http3PriorityUpdateNormalized = json.optBoolean("http3_priority_update_normalized", true),
            tlsEarlyDataZeroRttDisabled = json.optBoolean("tls_early_data_zero_rtt_disabled", true),
            fpiServiceWorkerScopeIsolated = json.optBoolean("fpi_service_worker_scope_isolated", true),
            fpiBroadcastChannelPartitioned = json.optBoolean("fpi_broadcast_channel_partitioned", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/webgl2-uniform-block-guard`
     * Reports per-profile clamped WebGL2 `MAX_UNIFORM_BLOCK_SIZE` byte cap,
     * clamped WebGPU compute workgroup invocations, anchored Canvas
     * `ImageBitmap` color space, and anchored font-stretch family posture,
     * reporting guarded profile counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getWebGl2UniformBlockGuard(): WebGl2UniformBlockGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_WEBGL2_UNIFORM_BLOCK_GUARD, body = null)
        return WebGl2UniformBlockGuardReport(
            webgl2MaxUniformBlockSizeBytes = json.optInt("webgl2_max_uniform_block_size_bytes", 65536),
            webgpuComputeWorkgroupInvocationsClamped = json.optBoolean("webgpu_compute_workgroup_invocations_clamped", true),
            canvasImageBitmapColorSpaceAnchored = json.optBoolean("canvas_image_bitmap_color_space_anchored", true),
            fontStretchFamilyAnchored = json.optBoolean("font_stretch_family_anchored", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/wasm-multi-memory-fpi-audit`
     * Audits per-profile clamped Wasm multi-memory maximum count, anchored
     * TLS ALPS codepoint order, first-party-isolated SharedWorker origin
     * scope, and partitioned Speculation Rules posture, reporting audited
     * profile counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getWasmMultiMemoryFpiAudit(): WasmMultiMemoryFpiAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_WASM_MULTI_MEMORY_FPI_AUDIT, body = null)
        return WasmMultiMemoryFpiAuditReport(
            wasmMultiMemoryMaxCount = json.optInt("wasm_multi_memory_max_count", 4),
            tlsAlpsCodepointOrderAnchored = json.optBoolean("tls_alps_codepoint_order_anchored", true),
            fpiSharedWorkerOriginIsolated = json.optBoolean("fpi_shared_worker_origin_isolated", true),
            fpiSpeculationRulesPartitioned = json.optBoolean("fpi_speculation_rules_partitioned", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/vault-key-rotation-audit`
     * Audits per-profile AES-256-GCM AEAD cipher enforcement, Argon2
     * key-derivation hardening, and zero-knowledge passphrase isolation
     * posture, reporting audited profile counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getVaultKeyRotationAudit(): VaultKeyRotationAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_VAULT_KEY_ROTATION_AUDIT, body = null)
        return VaultKeyRotationAuditReport(
            aeadCipherAes256Gcm = json.optBoolean("aead_cipher_aes256_gcm", true),
            argon2KdfHardened = json.optBoolean("argon2_kdf_hardened", true),
            zeroKnowledgePassphraseIsolated = json.optBoolean("zero_knowledge_passphrase_isolated", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/relay-dns-leak-guard`
     * Audits per-profile SOCKS5h remote DNS resolution enforcement,
     * DNS-over-HTTPS (DoH) first-party isolation (FPI) circuit isolation,
     * WebRTC local IP masking, and DNS prefetch disabling posture, reporting
     * guarded profile counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getRelayDnsLeakGuard(): RelayDnsLeakGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_RELAY_DNS_LEAK_GUARD, body = null)
        return RelayDnsLeakGuardReport(
            socks5hRemoteDnsEnforced = json.optBoolean("socks5h_remote_dns_enforced", true),
            dohFpiCircuitIsolated = json.optBoolean("doh_fpi_circuit_isolated", true),
            webrtcLocalIpMasked = json.optBoolean("webrtc_local_ip_masked", true),
            dnsPrefetchDisabled = json.optBoolean("dns_prefetch_disabled", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/tls-keyshare-weblocks-guard`
     * Audits per-profile TLS 1.3 `key_share` extension ordering anchoring,
     * Web Locks API first-party isolation (FPI) partitioning, and Shared
     * Storage API disabling posture, reporting guarded profile counts and
     * guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getTlsKeyshareWeblocksGuard(): TlsKeyshareWeblocksGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_TLS_KEYSHARE_WEBLOCKS_GUARD, body = null)
        return TlsKeyshareWeblocksGuardReport(
            tlsKeyShareOrderAnchored = json.optBoolean("tls_key_share_order_anchored", true),
            webLocksFpiPartitioned = json.optBoolean("web_locks_fpi_partitioned", true),
            sharedStorageDisabled = json.optBoolean("shared_storage_disabled", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/resize-observer-text-audit`
     * Audits per-profile `ResizeObserver` geometry quantization, Canvas
     * `TextMetrics` quantization, CSS `font-feature-settings` anchoring, and
     * WebRTC ICE ephemeral `ufrag` isolation posture, reporting audited
     * profile counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getResizeObserverTextAudit(): ResizeObserverTextAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_RESIZE_OBSERVER_TEXT_AUDIT, body = null)
        return ResizeObserverTextAuditReport(
            resizeObserverQuantized = json.optBoolean("resize_observer_quantized", true),
            canvasTextMetricsQuantized = json.optBoolean("canvas_text_metrics_quantized", true),
            fontFeatureSettingsAnchored = json.optBoolean("font_feature_settings_anchored", true),
            iceEphemeralUfragIsolated = json.optBoolean("ice_ephemeral_ufrag_isolated", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/privacy-sandbox-fpi-guard`
     * Audits per-profile Topics API disabling, Fenced Frames first-party
     * isolation (FPI) gating, and Private State / Trust Tokens API disabling
     * posture, reporting guarded profile counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getPrivacySandboxFpiGuard(): PrivacySandboxFpiGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_PRIVACY_SANDBOX_FPI_GUARD, body = null)
        return PrivacySandboxFpiGuardReport(
            topicsApiDisabled = json.optBoolean("topics_api_disabled", true),
            fencedFramesFpiGated = json.optBoolean("fenced_frames_fpi_gated", true),
            trustTokensDisabled = json.optBoolean("trust_tokens_disabled", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/loaf-quic-datagram-audit`
     * Audits per-profile Long Animation Frames (LoAF) timing coarsening,
     * QUIC `DATAGRAM` frame MTU clamping, TLS 1.3 `signature_algorithms`
     * extension ordering anchoring, and texture sampler anisotropy anchoring
     * posture, reporting audited profile counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getLoafQuicDatagramAudit(): LoafQuicDatagramAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_LOAF_QUIC_DATAGRAM_AUDIT, body = null)
        return LoafQuicDatagramAuditReport(
            loafTimingCoarsened = json.optBoolean("loaf_timing_coarsened", true),
            quicDatagramMtuClamped = json.optBoolean("quic_datagram_mtu_clamped", true),
            tlsSigalgsOrderAnchored = json.optBoolean("tls_sigalgs_order_anchored", true),
            samplerAnisotropyAnchored = json.optBoolean("sampler_anisotropy_anchored", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/css-media-font-synthesis-guard`
     * Audits per-profile CSS `prefers-reduced-motion` media query anchoring,
     * CSS `font-synthesis` clamping, and SVG current transformation matrix
     * (CTM) quantization posture, reporting guarded profile counts and guard
     * percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getCssMediaFontSynthesisGuard(): CssMediaFontSynthesisGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_CSS_MEDIA_FONT_SYNTHESIS_GUARD, body = null)
        return CssMediaFontSynthesisGuardReport(
            prefersReducedMotionAnchored = json.optBoolean("prefers_reduced_motion_anchored", true),
            fontSynthesisClamped = json.optBoolean("font_synthesis_clamped", true),
            svgCtmQuantized = json.optBoolean("svg_ctm_quantized", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/webrtc-wasm-gc-audit`
     * Audits per-profile WebRTC Encoded Transform timing coarsening,
     * WebAssembly GC (WasmGC) timing clamping, Web Audio HRTF anchoring, and
     * `Intl.DisplayNames` anchoring posture, reporting audited profile counts
     * and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getWebrtcWasmGcAudit(): WebRtcWasmGcAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_WEBRTC_WASM_GC_AUDIT, body = null)
        return WebRtcWasmGcAuditReport(
            webrtcEncodedTransformCoarsened = json.optBoolean("webrtc_encoded_transform_coarsened", true),
            wasmGcTimingClamped = json.optBoolean("wasm_gc_timing_clamped", true),
            webaudioHrtfAnchored = json.optBoolean("webaudio_hrtf_anchored", true),
            intlDisplayNamesAnchored = json.optBoolean("intl_display_names_anchored", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/svg-tls-record-guard`
     * Audits per-profile SVG bounding-box quantization, TLS record size limit
     * anchoring, and SVG filter timing coarsening posture, reporting guarded
     * profile counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getSvgTlsRecordGuard(): SvgTlsRecordGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_SVG_TLS_RECORD_GUARD, body = null)
        return SvgTlsRecordGuardReport(
            svgBboxQuantized = json.optBoolean("svg_bbox_quantized", true),
            tlsRecordSizeLimitAnchored = json.optBoolean("tls_record_size_limit_anchored", true),
            svgFilterTimingCoarsened = json.optBoolean("svg_filter_timing_coarsened", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/webgpu-subgrid-fpi-audit`
     * Audits per-profile WebGPU subgroup size anchoring, CSS subgrid metrics
     * quantization, and first-party isolation (FPI) storage partitioning
     * posture, reporting audited profile counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getWebGpuSubgridFpiAudit(): WebGpuSubgridFpiAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_WEBGPU_SUBGRID_FPI_AUDIT, body = null)
        return WebGpuSubgridFpiAuditReport(
            webgpuSubgroupSizeAnchored = json.optBoolean("webgpu_subgroup_size_anchored", true),
            cssSubgridMetricsQuantized = json.optBoolean("css_subgrid_metrics_quantized", true),
            fpiStoragePartitioned = json.optBoolean("fpi_storage_partitioned", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/vault-passphrase-hygiene`
     * Audits per-profile vault passphrase minimum-length enforcement, Argon2id
     * memory hardening, and zero-plaintext passphrase logging posture,
     * reporting audited profile counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getVaultPassphraseHygiene(): VaultPassphraseHygieneReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_VAULT_PASSPHRASE_HYGIENE, body = null)
        return VaultPassphraseHygieneReport(
            minPassphraseLengthEnforced = json.optBoolean("min_passphrase_length_enforced", true),
            argon2idMemoryHardened = json.optBoolean("argon2id_memory_hardened", true),
            zeroPlaintextPassphraseLogged = json.optBoolean("zero_plaintext_passphrase_logged", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/relay-circuit-entropy-audit`
     * Audits per-profile relay circuit nonce entropy sufficiency, per-profile
     * circuit isolation, and fail-closed relay enforcement posture, reporting
     * audited profile counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getRelayCircuitEntropyAudit(): RelayCircuitEntropyAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_RELAY_CIRCUIT_ENTROPY_AUDIT, body = null)
        return RelayCircuitEntropyAuditReport(
            circuitNonceEntropySufficient = json.optBoolean("circuit_nonce_entropy_sufficient", true),
            perProfileCircuitIsolated = json.optBoolean("per_profile_circuit_isolated", true),
            relayFailClosedEnforced = json.optBoolean("relay_fail_closed_enforced", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/canvas-text-metrics-guard`
     * Audits per-profile Canvas `measureText` quantization, font bounding-box
     * normalization, and subpixel glyph noise bounding posture, reporting
     * guarded profile counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getCanvasTextMetricsGuard(): CanvasTextMetricsGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_CANVAS_TEXT_METRICS_GUARD, body = null)
        return CanvasTextMetricsGuardReport(
            canvasMeasureTextQuantized = json.optBoolean("canvas_measure_text_quantized", true),
            fontBoundingBoxNormalized = json.optBoolean("font_bounding_box_normalized", true),
            subpixelGlyphNoiseBounded = json.optBoolean("subpixel_glyph_noise_bounded", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/http3-qpack-entropy-audit`
     * Audits per-profile HTTP/3 QPACK dynamic table capping, HTTP/3 SETTINGS
     * ordering anchoring, and QPACK blocked-stream bounding posture, reporting
     * audited profile counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getHttp3QpackEntropyAudit(): Http3QpackEntropyAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_HTTP3_QPACK_ENTROPY_AUDIT, body = null)
        return Http3QpackEntropyAuditReport(
            qpackDynamicTableCapped = json.optBoolean("qpack_dynamic_table_capped", true),
            http3SettingsOrderAnchored = json.optBoolean("http3_settings_order_anchored", true),
            qpackBlockedStreamsBounded = json.optBoolean("qpack_blocked_streams_bounded", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/webaudio-fft-entropy-guard`
     * Audits per-profile WebAudio AnalyserNode FFT bin quantization, offline
     * audio render normalization, and AudioContext sample-rate anchoring
     * posture, reporting guarded profile counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getWebAudioFftEntropyGuard(): WebAudioFftEntropyGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_WEBAUDIO_FFT_ENTROPY_GUARD, body = null)
        return WebAudioFftEntropyGuardReport(
            analyserFftBinsQuantized = json.optBoolean("analyser_fft_bins_quantized", true),
            offlineAudioRenderNormalized = json.optBoolean("offline_audio_render_normalized", true),
            audioContextSampleRateAnchored = json.optBoolean("audio_context_sample_rate_anchored", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/quic-transport-order-audit`
     * Audits per-profile QUIC transport parameter ordering anchoring, Initial
     * packet padding normalization, and GREASE transport parameter verification
     * posture, reporting audited profile counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getQuicTransportOrderAudit(): QuicTransportOrderAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_QUIC_TRANSPORT_ORDER_AUDIT, body = null)
        return QuicTransportOrderAuditReport(
            transportParamOrderAnchored = json.optBoolean("transport_param_order_anchored", true),
            quicInitialPaddingNormalized = json.optBoolean("quic_initial_padding_normalized", true),
            greaseTransportParamVerified = json.optBoolean("grease_transport_param_verified", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/webgpu-workgroup-isolation-guard`
     * Audits per-profile WebGPU workgroup storage bucketing, coarsened
     * `GPUBuffer.mapAsync()` timing, masked adapter feature tiers, and clamped
     * shader uniform vector posture, reporting guarded profile counts and guard
     * percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getWebGpuWorkgroupIsolationGuard(): WebGpuWorkgroupIsolationGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_WEBGPU_WORKGROUP_ISOLATION_GUARD, body = null)
        return WebGpuWorkgroupIsolationGuardReport(
            workgroupStorageBucketed = json.optBoolean("workgroup_storage_bucketed", true),
            bufferMapAsyncCoarsened = json.optBoolean("buffer_map_async_coarsened", true),
            adapterFeatureTierMasked = json.optBoolean("adapter_feature_tier_masked", true),
            shaderUniformVectorsClamped = json.optBoolean("shader_uniform_vectors_clamped", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/fpi-tokens-locks-audit`
     * Audits per-profile first-party-isolated Private State Tokens partitioning,
     * Topics API epoch isolation, storage-keyed Web Locks partitioning, and
     * FedCM sign-in status partitioning posture, reporting audited profile
     * counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getFpiTokensLocksAudit(): FpiTokensLocksAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_FPI_TOKENS_LOCKS_AUDIT, body = null)
        return FpiTokensLocksAuditReport(
            privateStateTokensPartitioned = json.optBoolean("private_state_tokens_partitioned", true),
            topicsApiEpochIsolated = json.optBoolean("topics_api_epoch_isolated", true),
            webLocksStorageKeyed = json.optBoolean("web_locks_storage_keyed", true),
            fedcmSigninStatusPartitioned = json.optBoolean("fedcm_signin_status_partitioned", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/webgpu-storage-alignment-guard`
     * Audits per-profile WebGPU storage buffer offset alignment tiering,
     * anchored uniform buffer alignment, masked bind group layout limits, and
     * fixed dynamic offset granularity posture, reporting guarded profile
     * counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getWebGpuStorageAlignmentGuard(): WebGpuStorageAlignmentGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_WEBGPU_STORAGE_ALIGNMENT_GUARD, body = null)
        return WebGpuStorageAlignmentGuardReport(
            storageBufferAlignmentTiered = json.optBoolean("storage_buffer_alignment_tiered", true),
            uniformBufferAlignmentAnchored = json.optBoolean("uniform_buffer_alignment_anchored", true),
            bindGroupLayoutMasked = json.optBoolean("bind_group_layout_masked", true),
            dynamicOffsetGranularityFixed = json.optBoolean("dynamic_offset_granularity_fixed", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/fonts-colr-palette-audit`
     * Audits per-profile OpenType `COLR` v1 palette clamping, OS emoji font
     * isolation, active bundled font registry enforcement, and canonicalized
     * fallback font family posture, reporting audited profile counts and audit
     * percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getFontsColrPaletteAudit(): FontsColrPaletteAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_FONTS_COLR_PALETTE_AUDIT, body = null)
        return FontsColrPaletteAuditReport(
            colrV1PaletteClamped = json.optBoolean("colr_v1_palette_clamped", true),
            osEmojiFontIsolated = json.optBoolean("os_emoji_font_isolated", true),
            bundledFontRegistryActive = json.optBoolean("bundled_font_registry_active", true),
            fallbackFamilyCanonicalized = json.optBoolean("fallback_family_canonicalized", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/scroll-timeline-privacy-guard`
     * Audits per-profile CSS Scroll Timeline progress coarsening, View
     * Transitions `ready` timing quantization, deterministic `Path2D`
     * winding-rule evaluation, and capped WebGL2 transform feedback posture,
     * reporting guarded profile counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getScrollTimelinePrivacyGuard(): ScrollTimelinePrivacyGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_SCROLL_TIMELINE_PRIVACY_GUARD, body = null)
        return ScrollTimelinePrivacyGuardReport(
            scrollTimelineProgressCoarsened = json.optBoolean("scroll_timeline_progress_coarsened", true),
            viewTransitionReadyQuantized = json.optBoolean("view_transition_ready_quantized", true),
            path2dWindingRuleDeterministic = json.optBoolean("path2d_winding_rule_deterministic", true),
            webgl2TransformFeedbackCapped = json.optBoolean("webgl2_transform_feedback_capped", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/quic-udp-payload-audit`
     * Audits per-profile QUIC `max_udp_payload_size` anchoring, canonical TLS
     * ALPS codepoint ordering, anchored WebRTC SCTP maximum message size, and
     * clamped WebAssembly Memory64 page ceiling posture, reporting audited
     * profile counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getQuicUdpPayloadAudit(): QuicUdpPayloadAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_QUIC_UDP_PAYLOAD_AUDIT, body = null)
        return QuicUdpPayloadAuditReport(
            quicMaxUdpPayloadAnchored = json.optBoolean("quic_max_udp_payload_anchored", true),
            tlsAlpsCodepointOrdered = json.optBoolean("tls_alps_codepoint_ordered", true),
            webrtcSctpMaxMessageAnchored = json.optBoolean("webrtc_sctp_max_message_anchored", true),
            wasmMemory64PagesClamped = json.optBoolean("wasm_memory64_pages_clamped", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/webgl2-canvas-blur-guard`
     * Audits per-profile deterministic Canvas 2D blur kernel evaluation,
     * clamped WebGPU vertex buffer stride limits, anchored variable font
     * variation-axis defaults, and clamped WebGL2 color attachment posture,
     * reporting guarded profile counts and guard percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getWebGl2CanvasBlurGuard(): WebGl2CanvasBlurGuardReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_WEBGL2_CANVAS_BLUR_GUARD, body = null)
        return WebGl2CanvasBlurGuardReport(
            canvasBlurKernelDeterministic = json.optBoolean("canvas_blur_kernel_deterministic", true),
            webgpuVertexStrideClamped = json.optBoolean("webgpu_vertex_stride_clamped", true),
            variableFontAxisAnchored = json.optBoolean("variable_font_axis_anchored", true),
            webgl2ColorAttachmentsClamped = json.optBoolean("webgl2_color_attachments_clamped", true),
            totalProfiles = json.optInt("total_profiles", 0),
            guardedProfiles = json.optInt("guarded_profiles", 0),
            guardPct = json.optDouble("guard_pct", 0.0)
        )
    }

    /**
     * `GET /api/v1/privacy/quic-ack-fpi-audit`
     * Audits per-profile QUIC `ack_delay_exponent` clamping, anchored TLS
     * Delegated Credentials negotiation, first-party-isolated Fenced Frame
     * URN partitioning, and coarsened Soft Navigation timing posture,
     * reporting audited profile counts and audit percentage.
     */
    @Throws(PrismDaemonException::class, IOException::class)
    fun getQuicAckFpiAudit(): QuicAckFpiAuditReport {
        val json = requestJson(method = "GET", path = PATH_PRIVACY_QUIC_ACK_FPI_AUDIT, body = null)
        return QuicAckFpiAuditReport(
            quicAckDelayExponentClamped = json.optBoolean("quic_ack_delay_exponent_clamped", true),
            tlsDelegatedCredentialsAnchored = json.optBoolean("tls_delegated_credentials_anchored", true),
            fencedFrameUrnPartitioned = json.optBoolean("fenced_frame_urn_partitioned", true),
            softNavigationTimingCoarsened = json.optBoolean("soft_navigation_timing_coarsened", true),
            totalProfiles = json.optInt("total_profiles", 0),
            auditedProfiles = json.optInt("audited_profiles", 0),
            auditPct = json.optDouble("audit_pct", 0.0)
        )
    }

    private fun parseProfileListResponse(json: JSONObject): ProfileListResponse {
        val array = json.optJSONArray("profiles") ?: JSONArray()
        val items = ArrayList<ProfileSummary>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(parseProfileSummary(obj))
        }
        return ProfileListResponse(
            count = json.optInt("count", items.size),
            profiles = items
        )
    }

    private fun parseProfileSummary(obj: JSONObject): ProfileSummary =
        ProfileSummary(
            id = obj.optString("id", ""),
            name = obj.optString("name", ""),
            anchorId = obj.optString("anchor_id", ""),
            engineFlavor = obj.optString("engine_flavor", ""),
            createdAt = obj.optString("created_at", "")
        )

    private fun parseHardwareAnchor(obj: JSONObject): HardwareAnchorSummary =
        HardwareAnchorSummary(
            anchorId = obj.optString("anchor_id", ""),
            osFamily = obj.optString("os_family", ""),
            gpuRenderer = obj.optString("gpu_renderer", ""),
            timezone = obj.optString("timezone", "")
        )

    private fun parseIntMap(obj: JSONObject?): Map<String, Int> {
        val result = LinkedHashMap<String, Int>()
        if (obj != null) {
            val keys = obj.keys()
            while (keys.hasNext()) {
                val key = keys.next()
                result[key] = obj.optInt(key, 0)
            }
        }
        return result
    }

    private fun parseStringList(array: JSONArray?): List<String> {
        if (array == null) return emptyList()
        val items = ArrayList<String>(array.length())
        for (i in 0 until array.length()) {
            val item = array.optString(i, "")
            if (item.isNotEmpty()) {
                items.add(item)
            }
        }
        return items
    }

    private fun parsePreflightChecks(array: JSONArray?): List<PreflightCheckItem> {
        if (array == null) return emptyList()
        val items = ArrayList<PreflightCheckItem>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                PreflightCheckItem(
                    code = obj.optString("code", ""),
                    severity = obj.optString("severity", ""),
                    message = obj.optString("message", "")
                )
            )
        }
        return items
    }

    private fun parseSnapshotFieldChanges(array: JSONArray?): List<SnapshotFieldChange> {
        if (array == null) return emptyList()
        val items = ArrayList<SnapshotFieldChange>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                SnapshotFieldChange(
                    field = obj.optString("field", ""),
                    beforeValue = obj.optString("before_value", ""),
                    afterValue = obj.optString("after_value", "")
                )
            )
        }
        return items
    }

    private fun parseAnchorMatrixRows(array: JSONArray?): List<AnchorMatrixRow> {
        if (array == null) return emptyList()
        val items = ArrayList<AnchorMatrixRow>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                AnchorMatrixRow(
                    osFamily = obj.optString("os_family", ""),
                    availableAnchors = obj.optInt("available_anchors", 0),
                    boundProfiles = obj.optInt("bound_profiles", 0),
                    byGpuVendor = parseIntMap(obj.optJSONObject("by_gpu_vendor"))
                )
            )
        }
        return items
    }

    private fun parseProfileCloneCandidates(array: JSONArray?): List<ProfileCloneCandidate> {
        if (array == null) return emptyList()
        val items = ArrayList<ProfileCloneCandidate>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                ProfileCloneCandidate(
                    cloneIndex = obj.optInt("clone_index", i + 1),
                    proposedName = obj.optString("proposed_name", ""),
                    proposedSlug = obj.optString("proposed_slug", ""),
                    anchorId = obj.optString("anchor_id", ""),
                    engineFlavor = obj.optString("engine_flavor", "")
                )
            )
        }
        return items
    }

    private fun parseProxyRelayHealthItems(array: JSONArray?): List<ProxyRelayHealthItem> {
        if (array == null) return emptyList()
        val items = ArrayList<ProxyRelayHealthItem>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                ProxyRelayHealthItem(
                    profileId = obj.optString("profile_id", ""),
                    scheme = obj.optString("scheme", ""),
                    listenPort = obj.optInt("listen_port", 0),
                    healthy = obj.optBoolean("healthy", false),
                    status = obj.optString("status", "")
                )
            )
        }
        return items
    }

    private fun parseFleetTimelineEvents(array: JSONArray?): List<FleetTimelineEvent> {
        if (array == null) return emptyList()
        val items = ArrayList<FleetTimelineEvent>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                FleetTimelineEvent(
                    index = obj.optInt("index", 0),
                    timestamp = obj.optString("timestamp", ""),
                    eventType = obj.optString("event_type", ""),
                    detail = obj.optString("detail", ""),
                    hashPrefix = obj.optString("hash_prefix", "")
                )
            )
        }
        return items
    }

    private fun parseProfileHealthFactors(array: JSONArray?): List<ProfileHealthFactor> {
        if (array == null) return emptyList()
        val items = ArrayList<ProfileHealthFactor>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                ProfileHealthFactor(
                    code = obj.optString("code", ""),
                    delta = obj.optInt("delta", 0),
                    detail = obj.optString("detail", "")
                )
            )
        }
        return items
    }

    private fun parseCaptureMatrixCells(array: JSONArray?): List<CaptureMatrixCell> {
        if (array == null) return emptyList()
        val items = ArrayList<CaptureMatrixCell>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                CaptureMatrixCell(
                    osFamily = obj.optString("os_family", ""),
                    gpuVendor = obj.optString("gpu_vendor", ""),
                    count = obj.optInt("count", 0)
                )
            )
        }
        return items
    }

    private fun parseComplianceCheckItems(array: JSONArray?): List<ComplianceCheckItem> {
        if (array == null) return emptyList()
        val items = ArrayList<ComplianceCheckItem>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                ComplianceCheckItem(
                    id = obj.optString("id", ""),
                    passed = obj.optBoolean("passed", false),
                    detail = obj.optString("detail", "")
                )
            )
        }
        return items
    }

    private fun parseEngineFlavorRows(array: JSONArray?): List<EngineFlavorRow> {
        if (array == null) return emptyList()
        val items = ArrayList<EngineFlavorRow>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                EngineFlavorRow(
                    engineFlavor = obj.optString("engine_flavor", ""),
                    profileCount = obj.optInt("profile_count", 0),
                    registeredBinaries = obj.optInt("registered_binaries", 0),
                    hasValidBinary = obj.optBoolean("has_valid_binary", false)
                )
            )
        }
        return items
    }

    private fun parseProfileActivityEvents(array: JSONArray?): List<ProfileActivityEvent> {
        if (array == null) return emptyList()
        val items = ArrayList<ProfileActivityEvent>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                ProfileActivityEvent(
                    timestamp = obj.optString("timestamp", ""),
                    eventType = obj.optString("event_type", ""),
                    detail = obj.optString("detail", ""),
                    hashPrefix = obj.optString("hash_prefix", "")
                )
            )
        }
        return items
    }

    private fun parseFleetAlertItems(array: JSONArray?): List<FleetAlertItem> {
        if (array == null) return emptyList()
        val items = ArrayList<FleetAlertItem>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                FleetAlertItem(
                    severity = obj.optString("severity", ""),
                    code = obj.optString("code", ""),
                    message = obj.optString("message", ""),
                    profileId = obj.optString("profile_id", "")
                )
            )
        }
        return items
    }

    private fun parseFleetInventoryItems(array: JSONArray?): List<FleetInventoryItem> {
        if (array == null) return emptyList()
        val items = ArrayList<FleetInventoryItem>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                FleetInventoryItem(
                    profileId = obj.optString("profile_id", ""),
                    name = obj.optString("name", ""),
                    anchorId = obj.optString("anchor_id", ""),
                    anchorValid = obj.optBoolean("anchor_valid", false),
                    engineFlavor = obj.optString("engine_flavor", ""),
                    groupName = obj.optString("group_name", ""),
                    snapshotCount = obj.optInt("snapshot_count", 0),
                    relayActive = obj.optBoolean("relay_active", false)
                )
            )
        }
        return items
    }

    private fun parseOverusedAnchors(array: JSONArray?): List<OverusedAnchor> {
        if (array == null) return emptyList()
        val items = ArrayList<OverusedAnchor>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                OverusedAnchor(
                    anchorId = obj.optString("anchor_id", ""),
                    profileCount = obj.optInt("profile_count", 0)
                )
            )
        }
        return items
    }

    private fun parseSecurityControlStatuses(array: JSONArray?): List<SecurityControlStatus> {
        if (array == null) return emptyList()
        val items = ArrayList<SecurityControlStatus>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                SecurityControlStatus(
                    id = obj.optString("id", ""),
                    passed = obj.optBoolean("passed", false),
                    detail = obj.optString("detail", "")
                )
            )
        }
        return items
    }

    private fun parseSafetyInvariants(array: JSONArray?): List<SafetyInvariant> {
        if (array == null) return emptyList()
        val items = ArrayList<SafetyInvariant>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                SafetyInvariant(
                    id = obj.optString("id", ""),
                    satisfied = obj.optBoolean("satisfied", false),
                    detail = obj.optString("detail", "")
                )
            )
        }
        return items
    }

    private fun parseScorecardEntries(array: JSONArray?): List<FleetScorecardEntry> {
        if (array == null) return emptyList()
        val items = ArrayList<FleetScorecardEntry>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                FleetScorecardEntry(
                    profileId = obj.optString("profile_id", ""),
                    name = obj.optString("name", ""),
                    score = obj.optInt("score", 0),
                    grade = obj.optString("grade", "")
                )
            )
        }
        return items
    }

    private fun parseAnchorOsBuckets(array: JSONArray?): List<AnchorOsBucket> {
        if (array == null) return emptyList()
        val items = ArrayList<AnchorOsBucket>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                AnchorOsBucket(
                    osFamily = obj.optString("os_family", ""),
                    anchorCount = obj.optInt("anchor_count", 0),
                    sharePct = obj.optDouble("share_pct", 0.0),
                    distinctGpuRenderers = obj.optInt("distinct_gpu_renderers", 0),
                    sampleAnchorId = obj.optString("sample_anchor_id", "")
                )
            )
        }
        return items
    }

    private fun parseAnchorGpuBuckets(array: JSONArray?): List<AnchorGpuBucket> {
        if (array == null) return emptyList()
        val items = ArrayList<AnchorGpuBucket>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                AnchorGpuBucket(
                    gpuVendor = obj.optString("gpu_vendor", ""),
                    anchorCount = obj.optInt("anchor_count", 0),
                    sharePct = obj.optDouble("share_pct", 0.0),
                    distinctOsFamilies = obj.optInt("distinct_os_families", 0),
                    sampleRenderer = obj.optString("sample_renderer", ""),
                    sampleAnchorId = obj.optString("sample_anchor_id", "")
                )
            )
        }
        return items
    }

    private fun parseProxyProtocolBuckets(array: JSONArray?): List<ProxyProtocolBucket> {
        if (array == null) return emptyList()
        val items = ArrayList<ProxyProtocolBucket>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                ProxyProtocolBucket(
                    protocol = obj.optString("protocol", ""),
                    count = obj.optInt("count", 0),
                    percentage = obj.optDouble("percentage", 0.0)
                )
            )
        }
        return items
    }

    private fun parseProfileSnapshotAgeEntries(array: JSONArray?): List<ProfileSnapshotAgeEntry> {
        if (array == null) return emptyList()
        val items = ArrayList<ProfileSnapshotAgeEntry>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                ProfileSnapshotAgeEntry(
                    profileId = obj.optString("profile_id", ""),
                    name = obj.optString("name", ""),
                    snapshotCount = obj.optInt("snapshot_count", 0),
                    latestSnapshotId = obj.optString("latest_snapshot_id", ""),
                    status = obj.optString("status", "")
                )
            )
        }
        return items
    }

    private fun parseEngineDistributionBuckets(array: JSONArray?): List<EngineDistributionBucket> {
        if (array == null) return emptyList()
        val items = ArrayList<EngineDistributionBucket>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                EngineDistributionBucket(
                    engine = obj.optString("engine", ""),
                    count = obj.optInt("count", 0),
                    percentage = obj.optDouble("percentage", 0.0)
                )
            )
        }
        return items
    }

    private fun parseAnchorLocaleBuckets(array: JSONArray?): List<AnchorLocaleBucket> {
        if (array == null) return emptyList()
        val items = ArrayList<AnchorLocaleBucket>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                AnchorLocaleBucket(
                    name = obj.optString("name", ""),
                    count = obj.optInt("count", 0),
                    percentage = obj.optDouble("percentage", 0.0)
                )
            )
        }
        return items
    }

    private fun parseFleetTagBuckets(array: JSONArray?): List<FleetTagBucket> {
        if (array == null) return emptyList()
        val items = ArrayList<FleetTagBucket>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                FleetTagBucket(
                    tag = obj.optString("tag", ""),
                    count = obj.optInt("count", 0),
                    percentage = obj.optDouble("percentage", 0.0)
                )
            )
        }
        return items
    }

    private fun parseAnchorScreenBuckets(array: JSONArray?): List<AnchorScreenBucket> {
        if (array == null) return emptyList()
        val items = ArrayList<AnchorScreenBucket>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                AnchorScreenBucket(
                    label = obj.optString("label", ""),
                    count = obj.optInt("count", 0),
                    percentage = obj.optDouble("percentage", 0.0)
                )
            )
        }
        return items
    }

    private fun parseFleetAnchorBuckets(array: JSONArray?): List<FleetAnchorBucket> {
        if (array == null) return emptyList()
        val items = ArrayList<FleetAnchorBucket>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                FleetAnchorBucket(
                    anchorId = obj.optString("anchor_id", ""),
                    count = obj.optInt("count", 0),
                    percentage = obj.optDouble("percentage", 0.0)
                )
            )
        }
        return items
    }

    private fun parseAuditActorBuckets(array: JSONArray?): List<AuditActorBucket> {
        if (array == null) return emptyList()
        val items = ArrayList<AuditActorBucket>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                AuditActorBucket(
                    name = obj.optString("name", ""),
                    count = obj.optInt("count", 0),
                    percentage = obj.optDouble("percentage", 0.0)
                )
            )
        }
        return items
    }

    private fun parseProfileProxyHealthEntries(array: JSONArray?): List<ProfileProxyHealthEntry> {
        if (array == null) return emptyList()
        val items = ArrayList<ProfileProxyHealthEntry>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                ProfileProxyHealthEntry(
                    profileId = obj.optString("profile_id", ""),
                    name = obj.optString("name", ""),
                    hasProxy = obj.optBoolean("has_proxy", false),
                    relayActive = obj.optBoolean("relay_active", false),
                    status = obj.optString("status", "")
                )
            )
        }
        return items
    }

    private fun parseAnchorCpuBuckets(array: JSONArray?): List<AnchorCpuBucket> {
        if (array == null) return emptyList()
        val items = ArrayList<AnchorCpuBucket>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                AnchorCpuBucket(
                    label = obj.optString("label", ""),
                    count = obj.optInt("count", 0),
                    percentage = obj.optDouble("percentage", 0.0)
                )
            )
        }
        return items
    }

    private fun parseFleetOsBuckets(array: JSONArray?): List<FleetOsBucket> {
        if (array == null) return emptyList()
        val items = ArrayList<FleetOsBucket>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                FleetOsBucket(
                    osFamily = obj.optString("os_family", ""),
                    count = obj.optInt("count", 0),
                    percentage = obj.optDouble("percentage", 0.0)
                )
            )
        }
        return items
    }

    private fun parseCaptureOsBuckets(array: JSONArray?): List<CaptureOsBucket> {
        if (array == null) return emptyList()
        val items = ArrayList<CaptureOsBucket>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                CaptureOsBucket(
                    osFamily = obj.optString("os_family", ""),
                    count = obj.optInt("count", 0),
                    percentage = obj.optDouble("percentage", 0.0)
                )
            )
        }
        return items
    }

    private fun parseFleetHealthBuckets(array: JSONArray?): List<FleetHealthBucket> {
        if (array == null) return emptyList()
        val items = ArrayList<FleetHealthBucket>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                FleetHealthBucket(
                    status = obj.optString("status", ""),
                    count = obj.optInt("count", 0),
                    percentage = obj.optDouble("percentage", 0.0)
                )
            )
        }
        return items
    }

    private fun parseProfilePolicyAuditEntries(array: JSONArray?): List<ProfilePolicyAuditEntry> {
        if (array == null) return emptyList()
        val items = ArrayList<ProfilePolicyAuditEntry>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                ProfilePolicyAuditEntry(
                    profileId = obj.optString("profile_id", ""),
                    name = obj.optString("name", ""),
                    compliant = obj.optBoolean("compliant", true),
                    findingCount = obj.optInt("finding_count", 0),
                    findings = parseStringList(obj.optJSONArray("findings"))
                )
            )
        }
        return items
    }

    private fun parseRelayStatusItems(array: JSONArray?): List<RelayStatusItem> {
        if (array == null) return emptyList()
        val items = ArrayList<RelayStatusItem>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                RelayStatusItem(
                    profileId = obj.optString("profile_id", ""),
                    scheme = obj.optString("scheme", ""),
                    active = obj.optBoolean("active", false)
                )
            )
        }
        return items
    }

    private fun parseAnchorPlatformCells(array: JSONArray?): List<AnchorPlatformCell> {
        if (array == null) return emptyList()
        val items = ArrayList<AnchorPlatformCell>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                AnchorPlatformCell(
                    osFamily = obj.optString("os_family", ""),
                    backend = obj.optString("backend", ""),
                    count = obj.optInt("count", 0),
                    percentage = obj.optDouble("percentage", 0.0)
                )
            )
        }
        return items
    }

    private fun parseOsFontPackEntries(array: JSONArray?): List<OsFontPackEntry> {
        if (array == null) return emptyList()
        val items = ArrayList<OsFontPackEntry>(array.length())
        for (i in 0 until array.length()) {
            val obj = array.optJSONObject(i) ?: continue
            items.add(
                OsFontPackEntry(
                    osFamily = obj.optString("os_family", ""),
                    packName = obj.optString("pack_name", ""),
                    expectedCoreFonts = obj.optInt("expected_core_fonts", 0),
                    presentOnDisk = obj.optBoolean("present_on_disk", false),
                    status = obj.optString("status", "")
                )
            )
        }
        return items
    }

    private fun encodeQueryParam(value: String): String =
        URLEncoder.encode(value, StandardCharsets.UTF_8.name())

    private fun encodePathSegment(value: String): String =
        URLEncoder.encode(value, StandardCharsets.UTF_8.name()).replace("+", "%20")

    private fun requestJson(method: String, path: String, body: JSONObject?): JSONObject {
        val endpointUrl = URL("$normalizedBaseUrl$path")
        val conn = (endpointUrl.openConnection() as HttpURLConnection).apply {
            requestMethod = method
            connectTimeout = connectTimeoutMs
            readTimeout = readTimeoutMs
            instanceFollowRedirects = false
            useCaches = false
            setRequestProperty("Accept", "application/json")
            setRequestProperty("X-Prism-Client", CLIENT_USER_AGENT)
            if (body != null) {
                doOutput = true
                setRequestProperty("Content-Type", "application/json; charset=utf-8")
            }
        }

        try {
            if (body != null) {
                val payloadBytes = body.toString().toByteArray(StandardCharsets.UTF_8)
                conn.setFixedLengthStreamingMode(payloadBytes.size)
                conn.outputStream.use { out ->
                    out.write(payloadBytes)
                    out.flush()
                }
            }

            val statusCode = conn.responseCode
            val stream = if (statusCode in 200..299) conn.inputStream else conn.errorStream
            val rawBody = if (stream != null) readBoundedUtf8(stream) else ""

            if (statusCode !in 200..299) {
                val daemonError = tryParseErrorField(rawBody)
                throw PrismDaemonException(
                    statusCode = statusCode,
                    endpoint = path,
                    daemonError = daemonError,
                    message = "prismd $method $path failed with HTTP $statusCode" +
                        if (daemonError != null) ": $daemonError" else ""
                )
            }

            return try {
                JSONObject(rawBody)
            } catch (e: JSONException) {
                throw PrismDaemonException(
                    statusCode = statusCode,
                    endpoint = path,
                    daemonError = "Malformed JSON response from prismd",
                    message = "Malformed JSON from prismd $method $path",
                    cause = e
                )
            }
        } finally {
            conn.disconnect()
        }
    }

    private fun readBoundedUtf8(input: java.io.InputStream): String {
        BufferedInputStream(input).use { buffered ->
            val out = ByteArrayOutputStream()
            val buffer = ByteArray(8192)
            var total = 0
            while (true) {
                val read = buffered.read(buffer)
                if (read == -1) break
                total += read
                if (total > maxResponseBytes) {
                    throw IOException("prismd response exceeded maxResponseBytes ($maxResponseBytes)")
                }
                out.write(buffer, 0, read)
            }
            return out.toString(StandardCharsets.UTF_8.name())
        }
    }

    private fun tryParseErrorField(rawBody: String): String? {
        if (rawBody.isBlank()) return null
        return try {
            val obj = JSONObject(rawBody)
            obj.optString("error").takeIf { it.isNotBlank() }
        } catch (_: JSONException) {
            rawBody.trim().take(256)
        }
    }

    companion object {
        const val DEFAULT_BASE_URL = "http://127.0.0.1:17777"
        const val DEFAULT_CONNECT_TIMEOUT_MS = 5_000
        const val DEFAULT_READ_TIMEOUT_MS = 10_000
        const val DEFAULT_MAX_RESPONSE_BYTES = 16 * 1024 * 1024
        const val CONTRACT_PARITY_VERSION = "v0.1.0-alpha.88"
        const val CLIENT_USER_AGENT = "prism-android-companion/0.1.0-alpha.35"

        const val PATH_HEALTH = "/api/v1/health"
        const val PATH_PROFILES = "/api/v1/profiles"
        const val PATH_PROFILES_BY_TAG = "/api/v1/profiles/by-tag"
        const val PATH_PROFILES_BY_GROUP = "/api/v1/profiles/by-group"
        const val PATH_PROFILES_BATCH_STATUS = "/api/v1/profiles/batch-status"
        const val PATH_PROFILES_DIFF = "/api/v1/profiles/diff"
        const val PATH_FLEET_SUMMARY = "/api/v1/fleet/summary"
        const val PATH_ENGINES_SUMMARY = "/api/v1/engines/summary"
        const val PATH_ANCHORS = "/api/v1/anchors"
        const val PATH_CAPTURES = "/api/v1/captures"
        const val PATH_CAPTURES_SUMMARY = "/api/v1/captures/summary"
        const val PATH_AUDIT_LOGS_SUMMARY = "/api/v1/audit-logs/summary"
        const val PATH_AUDIT_LOGS_SEARCH = "/api/v1/audit-logs/search"
        const val PATH_PROXIES_SUMMARY = "/api/v1/proxies/summary"
        const val PATH_PROFILES_EXPORT_ENCRYPTED = "/api/v1/profiles/export-encrypted"
        const val PATH_PROFILES_IMPORT_ENCRYPTED = "/api/v1/profiles/import-encrypted"
        const val PATH_EXPORT_MANIFEST = "/api/v1/export/manifest"
        const val PATH_ANCHORS_COMPAT = "/api/v1/anchors/compat"
        const val PATH_PROFILES_CHECK_NAME = "/api/v1/profiles/check-name"
        const val PATH_ANCHORS_RECOMMEND = "/api/v1/anchors/recommend"
        const val PATH_TAGS_CATALOG = "/api/v1/tags/catalog"
        const val PATH_READINESS = "/api/v1/readiness"
        const val PATH_PROXIES_VALIDATE = "/api/v1/proxies/validate"
        const val PATH_ANCHORS_STATS = "/api/v1/anchors/stats"
        const val PATH_FLEET_QUOTA = "/api/v1/fleet/quota"
        const val PATH_AUDIT_LOGS_EXPORT = "/api/v1/audit-logs/export"
        const val PATH_PROFILES_DRIFT = "/api/v1/profiles/drift"
        const val PATH_PROXIES_ROTATION_PLAN = "/api/v1/proxies/rotation-plan"
        const val PATH_STORAGE_BUDGET = "/api/v1/storage/budget"
        const val PATH_FLEET_HYGIENE = "/api/v1/fleet/hygiene"
        const val PATH_ANCHORS_MATRIX = "/api/v1/anchors/matrix"
        const val PATH_AUDIT_LOGS_VERIFY = "/api/v1/audit-logs/verify"
        const val PATH_PROXIES_HEALTH = "/api/v1/proxies/health"
        const val PATH_FLEET_TIMELINE = "/api/v1/fleet/timeline"
        const val PATH_CAPTURES_MATRIX = "/api/v1/captures/matrix"
        const val PATH_TAGS_MATRIX = "/api/v1/tags/matrix"
        const val PATH_FLEET_COMPLIANCE = "/api/v1/fleet/compliance"
        const val PATH_FLEET_CAPACITY = "/api/v1/fleet/capacity"
        const val PATH_ENGINES_MATRIX = "/api/v1/engines/matrix"
        const val PATH_SNAPSHOTS_SUMMARY = "/api/v1/snapshots/summary"
        const val PATH_VAULT_STATUS = "/api/v1/vault/status"
        const val PATH_FLEET_ALERTS = "/api/v1/fleet/alerts"
        const val PATH_FLEET_INVENTORY = "/api/v1/fleet/inventory"
        const val PATH_ANCHORS_DIVERSITY = "/api/v1/anchors/diversity"
        const val PATH_SECURITY_POSTURE = "/api/v1/security/posture"
        const val PATH_DIAGNOSTICS_SAFETY = "/api/v1/diagnostics/safety"
        const val PATH_SYSTEM_MANIFEST = "/api/v1/system/manifest"
        const val PATH_PROXIES_AUDIT = "/api/v1/proxies/audit"
        const val PATH_FLEET_SCORECARD = "/api/v1/fleet/scorecard"
        const val PATH_ANCHORS_OS_SUMMARY = "/api/v1/anchors/os-summary"
        const val PATH_FLEET_READINESS_MATRIX = "/api/v1/fleet/readiness-matrix"
        const val PATH_AUDIT_LOGS_STATS = "/api/v1/audit-logs/stats"
        const val PATH_FLEET_SYNC_STATUS = "/api/v1/fleet/sync-status"
        const val PATH_ANCHORS_GPU_SUMMARY = "/api/v1/anchors/gpu-summary"
        const val PATH_PROXIES_PROTOCOL_SUMMARY = "/api/v1/proxies/protocol-summary"
        const val PATH_SNAPSHOTS_AGE_REPORT = "/api/v1/snapshots/age-report"
        const val PATH_FLEET_ENGINE_DISTRIBUTION = "/api/v1/fleet/engine-distribution"
        const val PATH_ANCHORS_LOCALE_SUMMARY = "/api/v1/anchors/locale-summary"
        const val PATH_FLEET_TAG_SUMMARY = "/api/v1/fleet/tag-summary"
        const val PATH_ANCHORS_SCREEN_SUMMARY = "/api/v1/anchors/screen-summary"
        const val PATH_FLEET_ANCHOR_COVERAGE = "/api/v1/fleet/anchor-coverage"
        const val PATH_AUDIT_LOGS_ACTORS = "/api/v1/audit-logs/actors"
        const val PATH_FLEET_PROXY_HEALTH = "/api/v1/fleet/proxy-health"
        const val PATH_ANCHORS_CPU_SUMMARY = "/api/v1/anchors/cpu-summary"
        const val PATH_FLEET_OS_DISTRIBUTION = "/api/v1/fleet/os-distribution"
        const val PATH_CAPTURES_OS_BREAKDOWN = "/api/v1/captures/os-breakdown"
        const val PATH_FLEET_HEALTH_SUMMARY = "/api/v1/fleet/health-summary"
        const val PATH_VAULT_KEY_STATUS = "/api/v1/vault/key-status"
        const val PATH_FLEET_POLICY_AUDIT = "/api/v1/fleet/policy-audit"
        const val PATH_PROXIES_LATENCY_SUMMARY = "/api/v1/proxies/latency-summary"
        const val PATH_FLEET_SNAPSHOT_COVERAGE = "/api/v1/fleet/snapshot-coverage"
        const val PATH_ENGINES_PATCH_SUMMARY = "/api/v1/engines/patch-summary"
        const val PATH_FLEET_AUDIT_DIGEST = "/api/v1/fleet/audit-digest"
        const val PATH_ANCHORS_PLATFORM_MATRIX = "/api/v1/anchors/platform-matrix"
        const val PATH_FONTS_REGISTRY_STATUS = "/api/v1/fonts/registry-status"
        const val PATH_VAULT_PORTABLE_KEY_STATUS = "/api/v1/vault/portable-key-status"
        const val PATH_PRIVACY_RFP_ISOLATION_STATUS = "/api/v1/privacy/rfp-isolation-status"
        const val PATH_RELAYS_POOL_DIAGNOSTICS = "/api/v1/relays/pool-diagnostics"
        const val PATH_PRIVACY_COOKIE_ISOLATION_AUDIT = "/api/v1/privacy/cookie-isolation-audit"
        const val PATH_VAULT_ROTATION_PLAN = "/api/v1/vault/rotation-plan"
        const val PATH_PRIVACY_DNS_PARTITION_AUDIT = "/api/v1/privacy/dns-partition-audit"
        const val PATH_ENGINE_SHADER_COHERENCE_STATUS = "/api/v1/engine/shader-coherence-status"
        const val PATH_PRIVACY_STORAGE_PARTITION_AUDIT = "/api/v1/privacy/storage-partition-audit"
        const val PATH_PRIVACY_TLS_PARTITION_STATUS = "/api/v1/privacy/tls-partition-status"
        const val PATH_PRIVACY_NETWORK_HEADER_COHERENCE = "/api/v1/privacy/network-header-coherence"
        const val PATH_PRIVACY_MEDIA_SURFACE_ISOLATION = "/api/v1/privacy/media-surface-isolation"
        const val PATH_ENGINE_CANVAS_WEBGPU_COHERENCE = "/api/v1/engine/canvas-webgpu-coherence"
        const val PATH_VAULT_ZERO_KNOWLEDGE_AUDIT = "/api/v1/vault/zero-knowledge-audit"
        const val PATH_PRIVACY_WEBRTC_LEAK_AUDIT = "/api/v1/privacy/webrtc-leak-audit"
        const val PATH_PRIVACY_LOCALE_SENSOR_COHERENCE = "/api/v1/privacy/locale-sensor-coherence"
        const val PATH_PRIVACY_WEBCODECS_PERIPHERAL_GUARD = "/api/v1/privacy/webcodecs-peripheral-guard"
        const val PATH_PRIVACY_FPI_NETWORK_SUMMARY = "/api/v1/privacy/fpi-network-summary"
        const val PATH_PRIVACY_TIMING_PRECISION_AUDIT = "/api/v1/privacy/timing-precision-audit"
        const val PATH_RELAYS_CIRCUIT_ISOLATION = "/api/v1/relays/circuit-isolation"
        const val PATH_PRIVACY_CHIPS_BOUNCE_ISOLATION = "/api/v1/privacy/chips-bounce-isolation"
        const val PATH_VAULT_KDF_INTEGRITY = "/api/v1/vault/kdf-integrity"
        const val PATH_PRIVACY_FONT_SUBFRAME_COHERENCE = "/api/v1/privacy/font-subframe-coherence"
        const val PATH_PRIVACY_NETWORK_ECH_ALPS_STATUS = "/api/v1/privacy/network-ech-alps-status"
        const val PATH_PRIVACY_AUDIO_WEBAUTHN_GUARD = "/api/v1/privacy/audio-webauthn-guard"
        const val PATH_PRIVACY_COOKIESTORE_SYNC_ISOLATION = "/api/v1/privacy/cookiestore-sync-isolation"
        const val PATH_PRIVACY_WEBGPU_PIPELINE_ISOLATION = "/api/v1/privacy/webgpu-pipeline-isolation"
        const val PATH_PRIVACY_LETTERBOX_SCTP_AUDIT = "/api/v1/privacy/letterbox-sctp-audit"
        const val PATH_PRIVACY_QPACK_TICKET_PARTITION = "/api/v1/privacy/qpack-ticket-partition"
        const val PATH_PRIVACY_BFCACHE_IME_GUARD = "/api/v1/privacy/bfcache-ime-guard"
        const val PATH_PRIVACY_SVCB_GREASE_GUARD = "/api/v1/privacy/svcb-grease-guard"
        const val PATH_PRIVACY_BROADCAST_CLIPBOARD_GUARD = "/api/v1/privacy/broadcast-clipboard-guard"
        const val PATH_PRIVACY_HTTP2_ALPN_COHERENCE = "/api/v1/privacy/http2-alpn-coherence"
        const val PATH_PRIVACY_POINTER_VIEWPORT_GUARD = "/api/v1/privacy/pointer-viewport-guard"
        const val PATH_PRIVACY_QUIC_GREASE_COHERENCE = "/api/v1/privacy/quic-grease-coherence"
        const val PATH_PRIVACY_WASM_FONT_VISIBILITY_GUARD = "/api/v1/privacy/wasm-font-visibility-guard"
        const val PATH_PRIVACY_QUIC_SPINBIT_SETTINGS_GUARD = "/api/v1/privacy/quic-spinbit-settings-guard"
        const val PATH_PRIVACY_DTLS_RELAXED_SIMD_AUDIT = "/api/v1/privacy/dtls-relaxed-simd-audit"
        const val PATH_PRIVACY_VAULT_KEY_ROTATION_AUDIT = "/api/v1/privacy/vault-key-rotation-audit"
        const val PATH_PRIVACY_RELAY_DNS_LEAK_GUARD = "/api/v1/privacy/relay-dns-leak-guard"
        const val PATH_PRIVACY_TLS_KEYSHARE_WEBLOCKS_GUARD = "/api/v1/privacy/tls-keyshare-weblocks-guard"
        const val PATH_PRIVACY_RESIZE_OBSERVER_TEXT_AUDIT = "/api/v1/privacy/resize-observer-text-audit"
        const val PATH_PRIVACY_PRIVACY_SANDBOX_FPI_GUARD = "/api/v1/privacy/privacy-sandbox-fpi-guard"
        const val PATH_PRIVACY_LOAF_QUIC_DATAGRAM_AUDIT = "/api/v1/privacy/loaf-quic-datagram-audit"
        const val PATH_PRIVACY_CSS_MEDIA_FONT_SYNTHESIS_GUARD = "/api/v1/privacy/css-media-font-synthesis-guard"
        const val PATH_PRIVACY_WEBRTC_WASM_GC_AUDIT = "/api/v1/privacy/webrtc-wasm-gc-audit"
        const val PATH_PRIVACY_SVG_TLS_RECORD_GUARD = "/api/v1/privacy/svg-tls-record-guard"
        const val PATH_PRIVACY_WEBGPU_SUBGRID_FPI_AUDIT = "/api/v1/privacy/webgpu-subgrid-fpi-audit"
        const val PATH_PRIVACY_VAULT_PASSPHRASE_HYGIENE = "/api/v1/privacy/vault-passphrase-hygiene"
        const val PATH_PRIVACY_RELAY_CIRCUIT_ENTROPY_AUDIT = "/api/v1/privacy/relay-circuit-entropy-audit"
        const val PATH_PRIVACY_CANVAS_TEXT_METRICS_GUARD = "/api/v1/privacy/canvas-text-metrics-guard"
        const val PATH_PRIVACY_HTTP3_QPACK_ENTROPY_AUDIT = "/api/v1/privacy/http3-qpack-entropy-audit"
        const val PATH_PRIVACY_WEBAUDIO_FFT_ENTROPY_GUARD = "/api/v1/privacy/webaudio-fft-entropy-guard"
        const val PATH_PRIVACY_QUIC_TRANSPORT_ORDER_AUDIT = "/api/v1/privacy/quic-transport-order-audit"
        const val PATH_PRIVACY_WEBGPU_WORKGROUP_ISOLATION_GUARD = "/api/v1/privacy/webgpu-workgroup-isolation-guard"
        const val PATH_PRIVACY_FPI_TOKENS_LOCKS_AUDIT = "/api/v1/privacy/fpi-tokens-locks-audit"
        const val PATH_PRIVACY_WEBGPU_STORAGE_ALIGNMENT_GUARD = "/api/v1/privacy/webgpu-storage-alignment-guard"
        const val PATH_PRIVACY_FONTS_COLR_PALETTE_AUDIT = "/api/v1/privacy/fonts-colr-palette-audit"
        const val PATH_PRIVACY_SCROLL_TIMELINE_PRIVACY_GUARD = "/api/v1/privacy/scroll-timeline-privacy-guard"
        const val PATH_PRIVACY_QUIC_UDP_PAYLOAD_AUDIT = "/api/v1/privacy/quic-udp-payload-audit"
        const val PATH_PRIVACY_WEBGL2_CANVAS_BLUR_GUARD = "/api/v1/privacy/webgl2-canvas-blur-guard"
        const val PATH_PRIVACY_QUIC_ACK_FPI_AUDIT = "/api/v1/privacy/quic-ack-fpi-audit"
        const val PATH_PRIVACY_WEBGPU_ICE_JITTER_GUARD = "/api/v1/privacy/webgpu-ice-jitter-guard"
        const val PATH_PRIVACY_QUIC_STREAM_FPI_AUDIT = "/api/v1/privacy/quic-stream-fpi-audit"
        const val PATH_PRIVACY_WEBGPU_SAMPLER_ANISOTROPY_GUARD = "/api/v1/privacy/webgpu-sampler-anisotropy-guard"
        const val PATH_PRIVACY_TLS_KEY_UPDATE_FPI_AUDIT = "/api/v1/privacy/tls-key-update-fpi-audit"
        const val PATH_PRIVACY_CANVAS_SHADOW_BLUR_GUARD = "/api/v1/privacy/canvas-shadow-blur-guard"
        const val PATH_PRIVACY_QUIC_IDLE_FPI_LOCKS_AUDIT = "/api/v1/privacy/quic-idle-fpi-locks-audit"
        const val PATH_PRIVACY_ELEMENT_RENDER_TIMING_GUARD = "/api/v1/privacy/element-render-timing-guard"
        const val PATH_PRIVACY_HTTP3_PRIORITY_FPI_AUDIT = "/api/v1/privacy/http3-priority-fpi-audit"
        const val PATH_PRIVACY_WEBGL2_UNIFORM_BLOCK_GUARD = "/api/v1/privacy/webgl2-uniform-block-guard"
        const val PATH_PRIVACY_WASM_MULTI_MEMORY_FPI_AUDIT = "/api/v1/privacy/wasm-multi-memory-fpi-audit"

        private val ALLOWED_LOOPBACK_HOSTS = setOf("127.0.0.1", "localhost", "::1")

        /**
         * Returns `true` if [host] is an allowed `prismd` loopback host
         * (`127.0.0.1`, `localhost`, `::1`, or bracketed `[::1]`).
         */
        @JvmStatic
        fun isLoopbackHost(host: String): Boolean {
            val normalized = host.trim().lowercase()
            if (normalized == "[::1]") return true
            return normalized in ALLOWED_LOOPBACK_HOSTS
        }
    }
}

data class DaemonHealth(
    val status: String,
    val daemon: String,
    val version: String,
    val engineVersion: String,
    val cpp20Modules: Int,
    val nativeCppOnly: Boolean,
    val jsInjection: Boolean,
    val pythonRuntimeRequired: Boolean,
    val activeRelays: Int,
    val runningProfiles: Int,
    val storedCaptures: Int
)

data class ProfileSummary(
    val id: String,
    val name: String,
    val anchorId: String,
    val engineFlavor: String,
    val createdAt: String
)

data class ProfileListResponse(
    val count: Int,
    val profiles: List<ProfileSummary>
)

data class ProfileBatchStatusItem(
    val profileId: String,
    val name: String,
    val running: Boolean,
    val pid: Int,
    val relayActive: Boolean
)

data class ProfileBatchStatusResponse(
    val totalProfiles: Int,
    val runningCount: Int,
    val stoppedCount: Int,
    val profiles: List<ProfileBatchStatusItem>
)

data class ProfileBundlePayload(
    val id: String,
    val name: String,
    val anchorId: String,
    val engineFlavor: String,
    val createdAt: String,
    val groupName: String,
    val tagsCsv: String,
    val notes: String
)

data class ProfileBundleResponse(
    val profileId: String,
    val sha256: String,
    val bundle: ProfileBundlePayload
)

data class ProfileSnapshotDetail(
    val snapshotId: String,
    val profileId: String,
    val label: String,
    val sha256: String,
    val verified: Boolean
)

data class ProfileValidationReport(
    val valid: Boolean,
    val profileId: String,
    val errors: List<String>,
    val warnings: List<String>
)

data class ProfileDiffResult(
    val profileAId: String,
    val profileBId: String,
    val identical: Boolean,
    val changedFields: List<String>
)

data class FleetSummary(
    val totalProfiles: Int,
    val runningProfiles: Int,
    val activeRelays: Int,
    val totalSnapshots: Int,
    val byEngineFlavor: Map<String, Int>,
    val byAnchorId: Map<String, Int>
)

data class EngineSummary(
    val totalRegistered: Int,
    val validCount: Int,
    val invalidCount: Int,
    val byEngine: Map<String, Int>
)

data class HardwareAnchorSummary(
    val anchorId: String,
    val osFamily: String,
    val gpuRenderer: String,
    val timezone: String
)

data class AnchorListResponse(
    val count: Int,
    val anchors: List<HardwareAnchorSummary>
)

data class DeviceCaptureSummary(
    val captureId: String,
    val osFamily: String,
    val gpuRenderer: String,
    val sha256: String
)

data class DeviceCaptureDetail(
    val captureId: String,
    val osFamily: String,
    val gpuRenderer: String,
    val userAgent: String,
    val timezone: String,
    val locale: String,
    val sha256: String
)

data class CaptureListResponse(
    val count: Int,
    val captures: List<DeviceCaptureSummary>
)

data class CaptureSummary(
    val totalCaptures: Int,
    val uniqueGpuRenderers: Int,
    val byOsFamily: Map<String, Int>
)

data class AuditSummary(
    val totalEntries: Int,
    val chainValid: Boolean,
    val latestHash: String,
    val eventCounts: Map<String, Int>
)

data class AuditLogEntry(
    val seq: Long,
    val timestampUtc: String,
    val event: String,
    val detail: String,
    val hash: String
)

data class AuditLogSearchResponse(
    val count: Int,
    val eventPrefix: String,
    val chainValid: Boolean,
    val entries: List<AuditLogEntry>
)

data class RelaySummary(
    val totalActive: Int,
    val httpCount: Int,
    val socks5Count: Int,
    val profileIds: List<String>
)

data class EncryptedProfileBundle(
    val alg: String,
    val kdf: String,
    val iterations: Int,
    val profileCount: Int,
    val saltHex: String,
    val ivHex: String,
    val tagHex: String,
    val ciphertextHex: String
)

data class ImportEncryptedResult(
    val imported: Boolean,
    val importedCount: Int
)

data class ExportManifest(
    val schemaVersion: String,
    val profileCount: Int,
    val snapshotCount: Int,
    val captureCount: Int,
    val manifestSha256: String
)

data class AnchorCompatResult(
    val compatible: Boolean,
    val anchorFound: Boolean,
    val anchorId: String,
    val engineFlavor: String,
    val osFamily: String,
    val notes: String
)

data class ProfileNameCheckResult(
    val valid: Boolean,
    val available: Boolean,
    val normalizedName: String,
    val slug: String,
    val reason: String
)

data class SnapshotRetentionPlan(
    val profileId: String,
    val totalSnapshots: Int,
    val keepCount: Int,
    val pruneCount: Int,
    val pruneSnapshotIds: List<String>
)

data class TagsCatalogResponse(
    val totalProfilesWithMeta: Int,
    val tagCounts: Map<String, Int>,
    val groupCounts: Map<String, Int>
)

data class ReadinessReport(
    val ready: Boolean,
    val auditChainValid: Boolean,
    val engineCount: Int,
    val validEngineCount: Int,
    val profileCount: Int,
    val captureCount: Int,
    val anchorCount: Int,
    val issues: List<String>
)

data class ProxyValidationResult(
    val valid: Boolean,
    val scheme: String,
    val host: String,
    val port: Int,
    val hasAuth: Boolean,
    val error: String
)

data class AnchorStats(
    val totalAnchors: Int,
    val uniqueTimezones: Int,
    val byOsFamily: Map<String, Int>
)

data class FleetQuotaStatus(
    val withinQuota: Boolean,
    val profileCount: Int,
    val maxProfiles: Int,
    val snapshotCount: Int,
    val maxSnapshots: Int,
    val profileUtilizationPct: Double,
    val snapshotUtilizationPct: Double
)

data class AuditLogExportResult(
    val entryCount: Int,
    val chainValid: Boolean,
    val sha256: String,
    val ndjson: String
)

data class ProfileDriftItem(
    val profileId: String,
    val name: String,
    val anchorId: String,
    val drifted: Boolean,
    val issues: List<String>
)

data class ProfileDriftReport(
    val totalProfiles: Int,
    val driftedCount: Int,
    val inSyncCount: Int,
    val profiles: List<ProfileDriftItem>
)

data class ProxyRotationCandidate(
    val profileId: String,
    val proxyUrl: String,
    val reason: String,
    val currentCount: Int
)

data class ProxyRotationPlan(
    val threshold: Int,
    val totalProxies: Int,
    val rotationNeededCount: Int,
    val candidates: List<ProxyRotationCandidate>,
    val recommendedProfileIds: List<String>
)

data class StorageBudgetReport(
    val budgetBytes: Long,
    val totalBytes: Long,
    val profilesBytes: Long,
    val snapshotsBytes: Long,
    val auditBytes: Long,
    val otherBytes: Long,
    val fileCount: Int,
    val profileCount: Int,
    val snapshotCount: Int,
    val utilizationPct: Double,
    val overBudget: Boolean
)

data class PreflightCheckItem(
    val code: String,
    val severity: String,
    val message: String
)

data class ProfilePreflightReport(
    val profileId: String,
    val profileName: String,
    val anchorId: String,
    val engineFlavor: String,
    val ready: Boolean,
    val anchorFound: Boolean,
    val relayActive: Boolean,
    val engineRegistered: Boolean,
    val blockers: List<PreflightCheckItem>,
    val warnings: List<PreflightCheckItem>
)

data class FleetHygieneReport(
    val score: Int,
    val grade: String,
    val totalProfiles: Int,
    val validAnchorProfiles: Int,
    val proxiedProfiles: Int,
    val auditChainValid: Boolean,
    val recommendations: List<String>
)

data class SnapshotFieldChange(
    val field: String,
    val beforeValue: String,
    val afterValue: String
)

data class SnapshotDiffReport(
    val profileId: String,
    val snapshotAId: String,
    val snapshotBId: String,
    val identical: Boolean,
    val changedFields: List<String>,
    val changes: List<SnapshotFieldChange>
)

data class AnchorMatrixRow(
    val osFamily: String,
    val availableAnchors: Int,
    val boundProfiles: Int,
    val byGpuVendor: Map<String, Int>
)

data class AnchorCoverageMatrix(
    val totalAnchors: Int,
    val totalActiveProfiles: Int,
    val boundActiveProfiles: Int,
    val unboundActiveProfiles: Int,
    val rows: List<AnchorMatrixRow>
)

data class AuditVerifyReport(
    val chainValid: Boolean,
    val totalEntries: Int,
    val firstTimestamp: String,
    val lastTimestamp: String,
    val headHash: String,
    val distinctEventTypes: Int,
    val eventTypeCounts: Map<String, Int>
)

data class ProfileCloneCandidate(
    val cloneIndex: Int,
    val proposedName: String,
    val proposedSlug: String,
    val anchorId: String,
    val engineFlavor: String
)

data class ProfileClonePlan(
    val sourceProfileId: String,
    val sourceName: String,
    val sourceAnchorId: String,
    val engineFlavor: String,
    val requestedCount: Int,
    val plannedCount: Int,
    val candidates: List<ProfileCloneCandidate>,
    val warnings: List<String>
)

data class ProxyRelayHealthItem(
    val profileId: String,
    val scheme: String,
    val listenPort: Int,
    val healthy: Boolean,
    val status: String
)

data class ProxyRelayHealthReport(
    val healthy: Boolean,
    val totalRelays: Int,
    val healthyRelays: Int,
    val degradedRelays: Int,
    val httpRelays: Int,
    val socks5Relays: Int,
    val relays: List<ProxyRelayHealthItem>,
    val issues: List<String>
)

data class ProfileExportPlan(
    val profileId: String,
    val profileName: String,
    val anchorId: String,
    val engineFlavor: String,
    val includeSnapshots: Boolean,
    val snapshotCount: Int,
    val tagCount: Int,
    val hasActiveRelay: Boolean,
    val estimatedPayloadBytes: Long,
    val encryptionCipher: String,
    val kdf: String,
    val warnings: List<String>
)

data class FleetTimelineEvent(
    val index: Int,
    val timestamp: String,
    val eventType: String,
    val detail: String,
    val hashPrefix: String
)

data class FleetTimelineReport(
    val totalEvents: Int,
    val returnedEvents: Int,
    val limit: Int,
    val chainValid: Boolean,
    val events: List<FleetTimelineEvent>
)

data class ProfileHealthFactor(
    val code: String,
    val delta: Int,
    val detail: String
)

data class ProfileHealthScoreReport(
    val profileId: String,
    val profileName: String,
    val score: Int,
    val grade: String,
    val anchorValid: Boolean,
    val relayActive: Boolean,
    val hasSnapshot: Boolean,
    val engineRegistered: Boolean,
    val factors: List<ProfileHealthFactor>
)

data class CaptureMatrixCell(
    val osFamily: String,
    val gpuVendor: String,
    val count: Int
)

data class CaptureMatrixReport(
    val totalCaptures: Int,
    val osCount: Int,
    val vendorCount: Int,
    val byOs: Map<String, Int>,
    val byVendor: Map<String, Int>,
    val cells: List<CaptureMatrixCell>
)

data class TagMatrixReport(
    val totalActiveProfiles: Int,
    val taggedProfiles: Int,
    val untaggedProfiles: Int,
    val groupCount: Int,
    val tagCount: Int,
    val byGroup: Map<String, Int>,
    val byTag: Map<String, Int>
)

data class ComplianceCheckItem(
    val id: String,
    val passed: Boolean,
    val detail: String
)

data class FleetComplianceReport(
    val compliant: Boolean,
    val totalChecks: Int,
    val passedChecks: Int,
    val failedChecks: Int,
    val checks: List<ComplianceCheckItem>
)

data class FleetCapacityReport(
    val activeProfiles: Int,
    val maxProfiles: Int,
    val profileHeadroom: Int,
    val activeRelays: Int,
    val maxRelays: Int,
    val relayHeadroom: Int,
    val totalSnapshots: Int,
    val totalAnchors: Int,
    val unusedAnchors: Int,
    val saturated: Boolean
)

data class EngineFlavorRow(
    val engineFlavor: String,
    val profileCount: Int,
    val registeredBinaries: Int,
    val hasValidBinary: Boolean
)

data class EngineMatrixReport(
    val totalActiveProfiles: Int,
    val totalRegisteredEngines: Int,
    val flavors: List<EngineFlavorRow>
)

data class SnapshotSummaryReport(
    val totalActiveProfiles: Int,
    val profilesWithSnapshots: Int,
    val profilesWithoutSnapshots: Int,
    val totalSnapshots: Int,
    val maxSnapshotsPerProfile: Int,
    val oldestSnapshotAt: String,
    val newestSnapshotAt: String,
    val byProfile: Map<String, Int>
)

data class VaultStatusReport(
    val status: String,
    val cipher: String,
    val kdf: String,
    val keyBits: Int,
    val dataDirExists: Boolean,
    val profilesDbPresent: Boolean,
    val auditLogPresent: Boolean,
    val encryptedFileCount: Int,
    val totalVaultBytes: Long
)

data class ProfileActivityEvent(
    val timestamp: String,
    val eventType: String,
    val detail: String,
    val hashPrefix: String
)

data class ProfileActivityReport(
    val profileId: String,
    val profileName: String,
    val totalMatchingEvents: Int,
    val returnedEvents: Int,
    val limit: Int,
    val lastEventAt: String,
    val events: List<ProfileActivityEvent>
)

data class FleetAlertItem(
    val severity: String,
    val code: String,
    val message: String,
    val profileId: String
)

data class FleetAlertsReport(
    val status: String,
    val totalAlerts: Int,
    val criticalCount: Int,
    val warningCount: Int,
    val infoCount: Int,
    val alerts: List<FleetAlertItem>
)

data class FleetInventoryItem(
    val profileId: String,
    val name: String,
    val anchorId: String,
    val anchorValid: Boolean,
    val engineFlavor: String,
    val groupName: String,
    val snapshotCount: Int,
    val relayActive: Boolean
)

data class FleetInventoryReport(
    val totalActiveProfiles: Int,
    val totalSnapshots: Int,
    val totalActiveRelays: Int,
    val totalAnchors: Int,
    val items: List<FleetInventoryItem>
)

data class OverusedAnchor(
    val anchorId: String,
    val profileCount: Int
)

data class AnchorDiversityReport(
    val activeProfiles: Int,
    val distinctAnchorsUsed: Int,
    val distinctOsFamiliesUsed: Int,
    val maxProfilesOnSameAnchor: Int,
    val diversityRatio: Double,
    val collisionsDetected: Boolean,
    val overusedAnchors: List<OverusedAnchor>
)

data class SecurityControlStatus(
    val id: String,
    val passed: Boolean,
    val detail: String
)

data class SecurityPostureReport(
    val score: Int,
    val grade: String,
    val loopbackOnly: Boolean,
    val antiDnsRebinding: Boolean,
    val antiCsrf: Boolean,
    val auditChainValid: Boolean,
    val vaultEncrypted: Boolean,
    val orphanedRelays: Int,
    val controls: List<SecurityControlStatus>
)

data class SafetyInvariant(
    val id: String,
    val satisfied: Boolean,
    val detail: String
)

data class MemorySafetyAuditReport(
    val status: String,
    val cppStandard: String,
    val raiiEnforced: Boolean,
    val werrorClean: Boolean,
    val boundedLimitsOk: Boolean,
    val activeProfiles: Int,
    val totalSnapshots: Int,
    val activeRelays: Int,
    val invariants: List<SafetyInvariant>
)

data class SystemManifestReport(
    val version: String,
    val architecture: String,
    val license: String,
    val cppStandard: String,
    val pythonRuntimeDependency: Boolean,
    val jsInjectionEnabled: Boolean,
    val activeProfiles: Int,
    val totalSnapshots: Int,
    val activeRelays: Int,
    val builtinAnchors: Int,
    val auditChainValid: Boolean
)

data class ProxyCoverageAuditReport(
    val totalActiveProfiles: Int,
    val proxiedProfiles: Int,
    val directProfiles: Int,
    val coveragePct: Double,
    val authenticatedRelays: Int,
    val unauthenticatedRelays: Int,
    val unprotectedProfileIds: List<String>
)

data class FleetScorecardEntry(
    val profileId: String,
    val name: String,
    val score: Int,
    val grade: String
)

data class FleetScorecardReport(
    val totalActiveProfiles: Int,
    val averageScore: Double,
    val gradeDistribution: Map<String, Int>,
    val topProfiles: List<FleetScorecardEntry>,
    val needsAttention: List<FleetScorecardEntry>
)

data class AnchorOsBucket(
    val osFamily: String,
    val anchorCount: Int,
    val sharePct: Double,
    val distinctGpuRenderers: Int,
    val sampleAnchorId: String
)

data class AnchorOsSummaryReport(
    val totalAnchors: Int,
    val osFamilies: List<AnchorOsBucket>
)

data class FleetReadinessMatrixReport(
    val totalActiveProfiles: Int,
    val readyProfiles: Int,
    val blockedProfiles: Int,
    val readinessPct: Double,
    val blockerCounts: Map<String, Int>,
    val warningCounts: Map<String, Int>,
    val blockedProfileIds: List<String>
)

data class AuditTimelineStatsReport(
    val totalEntries: Int,
    val chainValid: Boolean,
    val distinctDays: Int,
    val distinctEventTypes: Int,
    val mostFrequentEvent: String,
    val byDay: Map<String, Int>,
    val byEventType: Map<String, Int>
)

data class FleetSyncStatusReport(
    val totalActiveProfiles: Int,
    val syncedProfiles: Int,
    val unsyncedProfiles: Int,
    val syncCoveragePct: Double,
    val totalSnapshots: Int,
    val profilesWithSnapshots: Int,
    val latestSnapshotProfileIds: List<String>,
    val unsyncedProfileIds: List<String>
)

data class AnchorGpuBucket(
    val gpuVendor: String,
    val anchorCount: Int,
    val sharePct: Double,
    val distinctOsFamilies: Int,
    val sampleRenderer: String,
    val sampleAnchorId: String
)

data class AnchorGpuSummaryReport(
    val totalAnchors: Int,
    val distinctVendors: Int,
    val distinctRenderers: Int,
    val byVendor: Map<String, Int>,
    val gpuVendors: List<AnchorGpuBucket>
)

data class ProxyProtocolBucket(
    val protocol: String,
    val count: Int,
    val percentage: Double
)

data class ProxyProtocolSummaryReport(
    val totalProfiles: Int,
    val profilesWithProxy: Int,
    val profilesWithoutProxy: Int,
    val activeRelays: Int,
    val relayCoveragePct: Double,
    val byProtocol: List<ProxyProtocolBucket>
)

data class ProfileSnapshotAgeEntry(
    val profileId: String,
    val name: String,
    val snapshotCount: Int,
    val latestSnapshotId: String,
    val status: String
)

data class SnapshotAgeReport(
    val totalProfiles: Int,
    val profilesWithSnapshots: Int,
    val profilesWithoutSnapshots: Int,
    val totalSnapshots: Int,
    val coveragePct: Double,
    val profiles: List<ProfileSnapshotAgeEntry>
)

data class EngineDistributionBucket(
    val engine: String,
    val count: Int,
    val percentage: Double
)

data class FleetEngineDistributionReport(
    val totalProfiles: Int,
    val uniqueEngines: Int,
    val chromiumCount: Int,
    val geckoCount: Int,
    val dominantEngine: String,
    val byEngine: List<EngineDistributionBucket>
)

data class AnchorLocaleBucket(
    val name: String,
    val count: Int,
    val percentage: Double
)

data class AnchorLocaleSummaryReport(
    val totalAnchors: Int,
    val uniqueLocales: Int,
    val uniqueTimezones: Int,
    val byLocale: List<AnchorLocaleBucket>,
    val byTimezone: List<AnchorLocaleBucket>
)

data class FleetTagBucket(
    val tag: String,
    val count: Int,
    val percentage: Double
)

data class FleetTagSummaryReport(
    val totalProfiles: Int,
    val taggedProfiles: Int,
    val untaggedProfiles: Int,
    val uniqueTags: Int,
    val tagCoveragePct: Double,
    val topTags: List<FleetTagBucket>
)

data class AnchorScreenBucket(
    val label: String,
    val count: Int,
    val percentage: Double
)

data class AnchorScreenSummaryReport(
    val totalAnchors: Int,
    val uniqueResolutions: Int,
    val uniqueDprs: Int,
    val byResolution: List<AnchorScreenBucket>,
    val byDpr: List<AnchorScreenBucket>
)

data class FleetAnchorBucket(
    val anchorId: String,
    val count: Int,
    val percentage: Double
)

data class FleetAnchorCoverageReport(
    val totalProfiles: Int,
    val profilesWithValidAnchor: Int,
    val profilesWithMissingAnchor: Int,
    val uniqueAnchorsUsed: Int,
    val catalogAnchorCount: Int,
    val validCoveragePct: Double,
    val topAnchors: List<FleetAnchorBucket>
)

data class AuditActorBucket(
    val name: String,
    val count: Int,
    val percentage: Double
)

data class AuditActorSummaryReport(
    val totalEvents: Int,
    val uniqueActors: Int,
    val uniqueActions: Int,
    val byActor: List<AuditActorBucket>,
    val byAction: List<AuditActorBucket>
)

data class ProfileProxyHealthEntry(
    val profileId: String,
    val name: String,
    val hasProxy: Boolean,
    val relayActive: Boolean,
    val status: String
)

data class FleetProxyHealthReport(
    val totalProfiles: Int,
    val profilesWithProxy: Int,
    val profilesWithActiveRelay: Int,
    val profilesWithInactiveRelay: Int,
    val directProfiles: Int,
    val activeRelayCoveragePct: Double,
    val profiles: List<ProfileProxyHealthEntry>
)

data class AnchorCpuBucket(
    val label: String,
    val count: Int,
    val percentage: Double
)

data class AnchorCpuSummaryReport(
    val totalAnchors: Int,
    val uniqueCoreCounts: Int,
    val uniqueMemoryGb: Int,
    val byCores: List<AnchorCpuBucket>,
    val byMemoryGb: List<AnchorCpuBucket>
)

data class FleetOsBucket(
    val osFamily: String,
    val count: Int,
    val percentage: Double
)

data class FleetOsDistributionReport(
    val totalProfiles: Int,
    val resolvedProfiles: Int,
    val unresolvedProfiles: Int,
    val uniqueOsFamilies: Int,
    val dominantOs: String,
    val byOs: List<FleetOsBucket>
)

data class CaptureOsBucket(
    val osFamily: String,
    val count: Int,
    val percentage: Double
)

data class CaptureOsBreakdownReport(
    val totalBuiltinCaptures: Int,
    val uniqueOsFamilies: Int,
    val byOs: List<CaptureOsBucket>
)

data class FleetHealthBucket(
    val status: String,
    val count: Int,
    val percentage: Double
)

data class FleetHealthSummaryReport(
    val totalProfiles: Int,
    val healthyProfiles: Int,
    val warningProfiles: Int,
    val criticalProfiles: Int,
    val averageHealthScore: Double,
    val fleetGrade: String,
    val statusBuckets: List<FleetHealthBucket>
)

data class VaultKeyStatusReport(
    val cipherSuite: String,
    val kdf: String,
    val keyBits: Int,
    val nonceBits: Int,
    val tagBits: Int,
    val profileCount: Int,
    val snapshotCount: Int,
    val dataDirReady: Boolean,
    val zeroKnowledgeEnforced: Boolean
)

data class ProfilePolicyAuditEntry(
    val profileId: String,
    val name: String,
    val compliant: Boolean,
    val findingCount: Int,
    val findings: List<String>
)

data class FleetPolicyAuditReport(
    val totalProfiles: Int,
    val compliantProfiles: Int,
    val nonCompliantProfiles: Int,
    val compliancePct: Double,
    val totalFindings: Int,
    val profiles: List<ProfilePolicyAuditEntry>
)

data class RelayStatusItem(
    val profileId: String,
    val scheme: String,
    val active: Boolean
)

data class RelayLatencySummaryReport(
    val totalConfiguredRelays: Int,
    val activeRelays: Int,
    val inactiveRelays: Int,
    val httpRelays: Int,
    val socks5Relays: Int,
    val readyRatioPct: Double,
    val relays: List<RelayStatusItem>
)

data class FleetSnapshotCoverageReport(
    val totalProfiles: Int,
    val coveredProfiles: Int,
    val uncoveredProfiles: Int,
    val totalSnapshots: Int,
    val avgSnapshotsPerProfile: Double,
    val coveragePct: Double,
    val uncoveredProfileIds: List<String>
)

data class EnginePatchSummaryReport(
    val chromiumPatches: Int,
    val geckoPatches: Int,
    val totalPatches: Int,
    val chromiumSeriesPresent: Boolean,
    val geckoSeriesPresent: Boolean
)

data class FleetAuditDigestReport(
    val totalEvents: Int,
    val chainValid: Boolean,
    val latestHash: String,
    val uniqueActions: Int,
    val uniqueProfilesReferenced: Int,
    val eventsPerProfileAvg: Double
)

data class AnchorPlatformCell(
    val osFamily: String,
    val backend: String,
    val count: Int,
    val percentage: Double
)

data class AnchorPlatformMatrixReport(
    val totalAnchors: Int,
    val uniquePairs: Int,
    val cells: List<AnchorPlatformCell>
)

data class OsFontPackEntry(
    val osFamily: String,
    val packName: String,
    val expectedCoreFonts: Int,
    val presentOnDisk: Boolean,
    val status: String
)

data class BundledFontRegistryStatusReport(
    val fontRootPresent: Boolean,
    val osFamiliesSupported: Int,
    val packsPresentOnDisk: Int,
    val totalExpectedFonts: Int,
    val crossOsIsolationEnforced: Boolean,
    val registeredPacks: List<OsFontPackEntry>
)

data class PortableKeyStatusReport(
    val portableKeyVersion: String,
    val keyDerivation: String,
    val cipher: String,
    val machineBindingDisabled: Boolean,
    val crossDeviceSyncCompatible: Boolean,
    val totalProfiles: Int,
    val portableReadyProfiles: Int,
    val portableReadinessPct: Double
)

data class RfpIsolationStatusReport(
    val firstPartyIsolationEnforced: Boolean,
    val letterboxingEnabled: Boolean,
    val letterboxStepX: Int,
    val letterboxStepY: Int,
    val rafTimingCoarsened: Boolean,
    val crossOsFontIsolation: Boolean,
    val totalProfiles: Int,
    val isolatedProfiles: Int,
    val isolationCoveragePct: Double
)

data class RelayPoolDiagnosticsReport(
    val totalProfiles: Int,
    val proxyBoundProfiles: Int,
    val directProfiles: Int,
    val activeRelays: Int,
    val loopbackOnlyBind: Boolean,
    val dnsLeakGuardEnforced: Boolean,
    val proxyCoveragePct: Double
)

data class CookieIsolationAuditReport(
    val perProfileDbPartitioned: Boolean,
    val firstPartyCookieJarEnforced: Boolean,
    val portableCookieKeyWrapped: Boolean,
    val totalProfiles: Int,
    val isolatedCookieJars: Int,
    val isolationCompliancePct: Double
)

data class VaultRotationPlanReport(
    val activeCipher: String,
    val activeKdf: String,
    val zeroDowntimeSupported: Boolean,
    val totalProfiles: Int,
    val totalSnapshots: Int,
    val recommendedBatchSize: Int,
    val estimatedBatches: Int
)

data class DnsPartitionAuditReport(
    val perProfileDnsCacheIsolated: Boolean,
    val proxyTunnelDnsEnforced: Boolean,
    val hostOsDnsFallbackDisabled: Boolean,
    val totalProfiles: Int,
    val proxyTunneledProfiles: Int,
    val activeRelays: Int,
    val dnsIsolationCoveragePct: Double
)

data class ShaderCoherenceStatusReport(
    val webgl2PrecisionAnchored: Boolean,
    val canvasWarmupDeterministic: Boolean,
    val webaudioFftFloorEnforced: Boolean,
    val totalAnchors: Int,
    val d3d11Anchors: Int,
    val metalAnchors: Int,
    val vulkanAnchors: Int,
    val openglAnchors: Int,
    val totalProfiles: Int
)

data class StoragePartitionAuditReport(
    val fpiStorageKeyEnforced: Boolean,
    val broadcastChannelIsolated: Boolean,
    val sharedWorkerIsolated: Boolean,
    val webLocksIsolated: Boolean,
    val quotaGibBucketingEnabled: Boolean,
    val totalProfiles: Int,
    val partitionedProfiles: Int,
    val partitionCoveragePct: Double
)

data class TlsPartitionStatusReport(
    val sessionTicketFpiIsolated: Boolean,
    val ocspCacheIsolated: Boolean,
    val clientCertCacheIsolated: Boolean,
    val quicCoalescingIsolated: Boolean,
    val totalProfiles: Int,
    val activeRelays: Int,
    val tlsIsolationCoveragePct: Double
)

data class NetworkHeaderCoherenceReport(
    val acceptLanguageRfpNormalized: Boolean,
    val refererStrictTrimmed: Boolean,
    val clientHintsOsCoherent: Boolean,
    val websocketSseFpiIsolated: Boolean,
    val totalProfiles: Int,
    val coherentProfiles: Int,
    val coherenceCoveragePct: Double
)

data class MediaSurfaceIsolationReport(
    val audioSinkidIsolated: Boolean,
    val batteryVibrationSuppressed: Boolean,
    val wakeLockEyedropperGuarded: Boolean,
    val webrtcRtpOrderAnchored: Boolean,
    val totalProfiles: Int,
    val isolatedProfiles: Int,
    val isolationCoveragePct: Double
)

data class CanvasWebGpuCoherenceReport(
    val colorSpaceAnchored: Boolean,
    val pngFilterDeterministic: Boolean,
    val webgpuTimestampCoarsened: Boolean,
    val webgpuTimestampBucketUs: Int,
    val preferredCanvasFormatAnchored: Boolean,
    val totalProfiles: Int,
    val coherentProfiles: Int,
    val coherenceCoveragePct: Double
)

data class VaultZeroKnowledgeAuditReport(
    val cipher: String,
    val kdf: String,
    val zeroPlaintextAtRest: Boolean,
    val localKeyCustodyOnly: Boolean,
    val aeadTagVerified: Boolean,
    val auditedProfiles: Int,
    val auditedSnapshots: Int,
    val complianceScorePct: Double
)

data class WebRtcLeakAuditReport(
    val privateLanIpBlocked: Boolean,
    val mdnsLocalHostStripped: Boolean,
    val ephemeralIceUfragEnforced: Boolean,
    val totalProfiles: Int,
    val proxyProtectedProfiles: Int,
    val activeRelays: Int,
    val leakProtectionPct: Double
)

data class LocaleSensorCoherenceReport(
    val bcp47TimezoneCoherent: Boolean,
    val desktopTouchPointsClamped: Boolean,
    val desktopMotionSensorsBlocked: Boolean,
    val mediaDeviceLabelsMasked: Boolean,
    val totalProfiles: Int,
    val coherentProfiles: Int,
    val coherenceCoveragePct: Double
)

data class WebCodecsPeripheralGuardReport(
    val webcodecsConcurrencyClamped: Boolean,
    val maxConcurrentDecoders: Int,
    val peripheralApisBlockedByDefault: Boolean,
    val bluetoothDiscoverySuppressed: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardCoveragePct: Double
)

data class FpiNetworkSummaryReport(
    val dnsPrefetchIsolated: Boolean,
    val http3GreaseCoherent: Boolean,
    val cspReportingPartitioned: Boolean,
    val adTopicsSuppressed: Boolean,
    val storageAccessStrict: Boolean,
    val totalProfiles: Int,
    val activeRelays: Int,
    val fpiCompliancePct: Double
)

data class TimingPrecisionAuditReport(
    val timerCoarseningEnabled: Boolean,
    val performanceNowResolutionUs: Int,
    val sharedArrayBufferIsolated: Boolean,
    val deterministicJitterPerProfile: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val coveragePct: Double
)

data class RelayCircuitIsolationReport(
    val perProfileCircuitIsolation: Boolean,
    val credentialRedactionEnforced: Boolean,
    val totalProfiles: Int,
    val relayBackedProfiles: Int,
    val directProfiles: Int,
    val isolatedCircuits: Int,
    val isolationCoveragePct: Double
)

data class ChipsBounceIsolationReport(
    val chipsPartitionedCookiesEnforced: Boolean,
    val bounceTrackingPurgeEnabled: Boolean,
    val storageBucketsIsolated: Boolean,
    val totalProfiles: Int,
    val protectedProfiles: Int,
    val protectionCoveragePct: Double
)

data class VaultKdfIntegrityReport(
    val aes256GcmEnforced: Boolean,
    val portableProfileKeyIsolated: Boolean,
    val zeroPlaintextLeakage: Boolean,
    val kdfMinIterations: Int,
    val totalProfiles: Int,
    val encryptedProfiles: Int,
    val integrityCoveragePct: Double
)

data class FontSubframeCoherenceReport(
    val osBundledFontsEnforced: Boolean,
    val maxExposedFonts: Int,
    val subframeCommitCoarsened: Boolean,
    val offscreenCanvasSeeded: Boolean,
    val totalProfiles: Int,
    val coherentProfiles: Int,
    val coherencePct: Double
)

data class NetworkEchAlpsStatusReport(
    val echConfigPartitioned: Boolean,
    val tlsAlpsCoherent: Boolean,
    val earlyHints103Isolated: Boolean,
    val nelReportingSuppressed: Boolean,
    val totalProfiles: Int,
    val isolatedProfiles: Int,
    val isolationPct: Double
)

data class AudioWebAuthnGuardReport(
    val biquadCoeffDeterministic: Boolean,
    val compressorReductionClamped: Boolean,
    val webauthnPrfIsolated: Boolean,
    val mediaSessionCoarsened: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardCoveragePct: Double
)

data class CookieStoreSyncIsolationReport(
    val cookieStoreFpiEnforced: Boolean,
    val backgroundSyncIsolated: Boolean,
    val pushSubscriptionPartitioned: Boolean,
    val dohBootstrapIsolated: Boolean,
    val totalProfiles: Int,
    val isolatedProfiles: Int,
    val isolationCoveragePct: Double
)

data class WebgpuPipelineIsolationReport(
    val pipelineCachePartitioned: Boolean,
    val wgslF32Deterministic: Boolean,
    val shaderWarmupIsolated: Boolean,
    val totalProfiles: Int,
    val isolatedProfiles: Int,
    val isolationPct: Double
)

data class LetterboxSctpAuditReport(
    val letterbox200x100Enforced: Boolean,
    val containerQueryClamped: Boolean,
    val wcoGeometryClamped: Boolean,
    val sctpDatachannelGuarded: Boolean,
    val totalProfiles: Int,
    val compliantProfiles: Int,
    val compliancePct: Double
)

data class QpackTicketPartitionReport(
    val qpackTablePartitioned: Boolean,
    val tlsTicketFpiIsolated: Boolean,
    val webtransportMtuClamped: Boolean,
    val totalProfiles: Int,
    val isolatedProfiles: Int,
    val isolationPct: Double
)

data class BfcacheImeGuardReport(
    val bfcacheCrossSiteEvicted: Boolean,
    val prerenderFpiGuarded: Boolean,
    val imeBoundsLetterboxed: Boolean,
    val virtualKeyboardClamped: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class SvcbGreaseGuardReport(
    val svcbEchRetryPartitioned: Boolean,
    val http3GreaseSeeded: Boolean,
    val periodicBgSyncGated: Boolean,
    val totalProfiles: Int,
    val protectedProfiles: Int,
    val protectionPct: Double
)

data class BroadcastClipboardGuardReport(
    val broadcastChannelFpiIsolated: Boolean,
    val clipboardCustomFormatGuarded: Boolean,
    val canvasColorspaceAnchored: Boolean,
    val fullscreenLetterboxClamped: Boolean,
    val totalProfiles: Int,
    val isolatedProfiles: Int,
    val isolationPct: Double
)

data class Http2AlpnCoherenceReport(
    val http2WindowAnchored: Boolean,
    val tlsAlpnOrderValid: Boolean,
    val swNavPreloadFpiGated: Boolean,
    val totalProfiles: Int,
    val coherentProfiles: Int,
    val coherencePct: Double
)

data class PointerViewportGuardReport(
    val pointerLockCoarsened: Boolean,
    val visualViewportLetterboxed: Boolean,
    val hdrDynamicRangeAnchored: Boolean,
    val indexeddbFpiBucketed: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class QuicGreaseCoherenceReport(
    val quicInitialPadded: Boolean,
    val http3GreaseAnchored: Boolean,
    val fetchKeepaliveFpiPartitioned: Boolean,
    val totalProfiles: Int,
    val coherentProfiles: Int,
    val coherencePct: Double
)

data class WasmFontVisibilityGuardReport(
    val wasmMemoryPagesClamped: Boolean,
    val bundledFontVisibilityEnforced: Boolean,
    val storageTextureFormatAnchored: Boolean,
    val scrollendTimingCoarsened: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class QuicSpinbitSettingsGuardReport(
    val quicSpinBitZeroed: Boolean,
    val http2SettingsOrderValid: Boolean,
    val earlyHintsFpiPartitioned: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class DtlsRelaxedSimdAuditReport(
    val dtlsEphemeralPerFpi: Boolean,
    val wasmRelaxedSimdGated: Boolean,
    val intersectionTimingCoarsened: Boolean,
    val speculationRulesFpiGated: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class VaultKeyRotationAuditReport(
    val aeadCipherAes256Gcm: Boolean,
    val argon2KdfHardened: Boolean,
    val zeroKnowledgePassphraseIsolated: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class RelayDnsLeakGuardReport(
    val socks5hRemoteDnsEnforced: Boolean,
    val dohFpiCircuitIsolated: Boolean,
    val webrtcLocalIpMasked: Boolean,
    val dnsPrefetchDisabled: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class TlsKeyshareWeblocksGuardReport(
    val tlsKeyShareOrderAnchored: Boolean,
    val webLocksFpiPartitioned: Boolean,
    val sharedStorageDisabled: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class ResizeObserverTextAuditReport(
    val resizeObserverQuantized: Boolean,
    val canvasTextMetricsQuantized: Boolean,
    val fontFeatureSettingsAnchored: Boolean,
    val iceEphemeralUfragIsolated: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class PrivacySandboxFpiGuardReport(
    val topicsApiDisabled: Boolean,
    val fencedFramesFpiGated: Boolean,
    val trustTokensDisabled: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class LoafQuicDatagramAuditReport(
    val loafTimingCoarsened: Boolean,
    val quicDatagramMtuClamped: Boolean,
    val tlsSigalgsOrderAnchored: Boolean,
    val samplerAnisotropyAnchored: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class CssMediaFontSynthesisGuardReport(
    val prefersReducedMotionAnchored: Boolean,
    val fontSynthesisClamped: Boolean,
    val svgCtmQuantized: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class WebRtcWasmGcAuditReport(
    val webrtcEncodedTransformCoarsened: Boolean,
    val wasmGcTimingClamped: Boolean,
    val webaudioHrtfAnchored: Boolean,
    val intlDisplayNamesAnchored: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class SvgTlsRecordGuardReport(
    val svgBboxQuantized: Boolean,
    val tlsRecordSizeLimitAnchored: Boolean,
    val svgFilterTimingCoarsened: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class WebGpuSubgridFpiAuditReport(
    val webgpuSubgroupSizeAnchored: Boolean,
    val cssSubgridMetricsQuantized: Boolean,
    val fpiStoragePartitioned: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class VaultPassphraseHygieneReport(
    val minPassphraseLengthEnforced: Boolean,
    val argon2idMemoryHardened: Boolean,
    val zeroPlaintextPassphraseLogged: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class RelayCircuitEntropyAuditReport(
    val circuitNonceEntropySufficient: Boolean,
    val perProfileCircuitIsolated: Boolean,
    val relayFailClosedEnforced: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class CanvasTextMetricsGuardReport(
    val canvasMeasureTextQuantized: Boolean,
    val fontBoundingBoxNormalized: Boolean,
    val subpixelGlyphNoiseBounded: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class Http3QpackEntropyAuditReport(
    val qpackDynamicTableCapped: Boolean,
    val http3SettingsOrderAnchored: Boolean,
    val qpackBlockedStreamsBounded: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class WebAudioFftEntropyGuardReport(
    val analyserFftBinsQuantized: Boolean,
    val offlineAudioRenderNormalized: Boolean,
    val audioContextSampleRateAnchored: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class QuicTransportOrderAuditReport(
    val transportParamOrderAnchored: Boolean,
    val quicInitialPaddingNormalized: Boolean,
    val greaseTransportParamVerified: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class WebGpuWorkgroupIsolationGuardReport(
    val workgroupStorageBucketed: Boolean,
    val bufferMapAsyncCoarsened: Boolean,
    val adapterFeatureTierMasked: Boolean,
    val shaderUniformVectorsClamped: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class FpiTokensLocksAuditReport(
    val privateStateTokensPartitioned: Boolean,
    val topicsApiEpochIsolated: Boolean,
    val webLocksStorageKeyed: Boolean,
    val fedcmSigninStatusPartitioned: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class WebGpuStorageAlignmentGuardReport(
    val storageBufferAlignmentTiered: Boolean,
    val uniformBufferAlignmentAnchored: Boolean,
    val bindGroupLayoutMasked: Boolean,
    val dynamicOffsetGranularityFixed: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class FontsColrPaletteAuditReport(
    val colrV1PaletteClamped: Boolean,
    val osEmojiFontIsolated: Boolean,
    val bundledFontRegistryActive: Boolean,
    val fallbackFamilyCanonicalized: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class ScrollTimelinePrivacyGuardReport(
    val scrollTimelineProgressCoarsened: Boolean,
    val viewTransitionReadyQuantized: Boolean,
    val path2dWindingRuleDeterministic: Boolean,
    val webgl2TransformFeedbackCapped: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class QuicUdpPayloadAuditReport(
    val quicMaxUdpPayloadAnchored: Boolean,
    val tlsAlpsCodepointOrdered: Boolean,
    val webrtcSctpMaxMessageAnchored: Boolean,
    val wasmMemory64PagesClamped: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class WebGl2CanvasBlurGuardReport(
    val canvasBlurKernelDeterministic: Boolean,
    val webgpuVertexStrideClamped: Boolean,
    val variableFontAxisAnchored: Boolean,
    val webgl2ColorAttachmentsClamped: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class QuicAckFpiAuditReport(
    val quicAckDelayExponentClamped: Boolean,
    val tlsDelegatedCredentialsAnchored: Boolean,
    val fencedFrameUrnPartitioned: Boolean,
    val softNavigationTimingCoarsened: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class WebGpuIceJitterGuardReport(
    val webgpuBindGroupsVertexBuffersClamped: Boolean,
    val webgpuBindGroupsVertexBuffersTier: Int,
    val webrtcIceRttJitterCoarsened: Boolean,
    val webrtcIceJitterQuantumMs: Double,
    val canvasImageSmoothingQualityNormalized: Boolean,
    val bundledFontStretchOpticalAnchored: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class QuicStreamFpiAuditReport(
    val quicBidiLocalStreamDataAnchored: Boolean,
    val tlsSupportedVersionsGreaseCoherent: Boolean,
    val fpiSharedWorkerBroadcastPartitioned: Boolean,
    val fpiCacheStorageOpaquePadded: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class WebGpuSamplerAnisotropyGuardReport(
    val webgpuSamplerAnisotropyClamped: Boolean,
    val webgpuMaxAnisotropyCap: Int,
    val webgl2ShaderPrecisionNormalized: Boolean,
    val canvasTextRenderingAnchored: Boolean,
    val bundledFontOpticalSizingAnchored: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class TlsKeyUpdateFpiAuditReport(
    val tlsKeyUpdateCadenceClamped: Boolean,
    val quicSpinBitZeroed: Boolean,
    val fpiServiceWorkerScoped: Boolean,
    val fpiIndexeddbBucketPadded: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class CanvasShadowBlurGuardReport(
    val canvasShadowBlurQuantized: Boolean,
    val canvasShadowBlurMaxPx: Double,
    val webgpuTextureFormatTierClamped: Boolean,
    val fontSynthesisSmallCapsAnchored: Boolean,
    val webgl2DrawBuffersAnchored: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class QuicIdleFpiLocksAuditReport(
    val quicMaxIdleTimeoutBucketed: Boolean,
    val tlsSessionIdEchoZeroed: Boolean,
    val fpiWebLocksIsolated: Boolean,
    val fpiFsAccessPartitioned: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class ElementRenderTimingGuardReport(
    val elementRenderTimeCoarsened: Boolean,
    val elementRenderTimeQuantumMs: Double,
    val paintTimingSubframeCoarsened: Boolean,
    val rafCadenceBucketed: Boolean,
    val eventTimingDurationQuantized: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class Http3PriorityFpiAuditReport(
    val http3PriorityUpdateNormalized: Boolean,
    val tlsEarlyDataZeroRttDisabled: Boolean,
    val fpiServiceWorkerScopeIsolated: Boolean,
    val fpiBroadcastChannelPartitioned: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

data class WebGl2UniformBlockGuardReport(
    val webgl2MaxUniformBlockSizeBytes: Int,
    val webgpuComputeWorkgroupInvocationsClamped: Boolean,
    val canvasImageBitmapColorSpaceAnchored: Boolean,
    val fontStretchFamilyAnchored: Boolean,
    val totalProfiles: Int,
    val guardedProfiles: Int,
    val guardPct: Double
)

data class WasmMultiMemoryFpiAuditReport(
    val wasmMultiMemoryMaxCount: Int,
    val tlsAlpsCodepointOrderAnchored: Boolean,
    val fpiSharedWorkerOriginIsolated: Boolean,
    val fpiSpeculationRulesPartitioned: Boolean,
    val totalProfiles: Int,
    val auditedProfiles: Int,
    val auditPct: Double
)

class PrismDaemonException(
    val statusCode: Int,
    val endpoint: String,
    val daemonError: String?,
    message: String,
    cause: Throwable? = null
) : IOException(message, cause)
