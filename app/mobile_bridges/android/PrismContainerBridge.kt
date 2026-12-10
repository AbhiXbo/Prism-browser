/*
 * SPDX-License-Identifier: MIT OR Apache-2.0
 * Copyright (c) 2026 Prism Browser Contributors.
 *
 * Clean-room Android container bridge for Prism Browser custom Chromium and
 * GeckoView profile isolation. Zero JavaScript injection. Zero proprietary blobs.
 */

package org.prismbrowser.mobile.android

import android.content.Context
import android.content.Intent
import android.net.Uri
import java.io.File

/**
 * Target browser runtime engine supported by Prism Browser on Android.
 *
 * Isolation is enforced strictly at the native browser profile/storage layer
 * (command-line flags, isolated profile directories, and native network/proxy
 * configuration) with zero JavaScript injection.
 */
enum class PrismEngineTarget(
    val engineId: String,
    val defaultPackageName: String,
    val defaultActivityClass: String,
) {
    /** Custom clean-room Chromium Android build with `--prism-profile` support. */
    CHROMIUM(
        engineId = "chromium",
        defaultPackageName = "org.prismbrowser.chromium",
        defaultActivityClass = "org.prismbrowser.chromium.PrismChromiumActivity",
    ),

    /** Custom clean-room GeckoView Android build with isolated GeckoRuntime profiles. */
    GECKOVIEW(
        engineId = "geckoview",
        defaultPackageName = "org.prismbrowser.gecko",
        defaultActivityClass = "org.prismbrowser.gecko.PrismGeckoActivity",
    ),
}

/**
 * Immutable launch specification for an isolated Android browser container.
 *
 * Contract fields:
 * - [profileId]: Validated container identifier passed verbatim as `--prism-profile=<profileId>`.
 * - [initialUrl]: Must use `http://` or `https://` scheme.
 * - [engine]: Target native runtime ([PrismEngineTarget.CHROMIUM] or [PrismEngineTarget.GECKOVIEW]).
 * - [proxyUri]: Optional per-profile local tunnel/proxy endpoint (e.g., `socks5://127.0.0.1:1080`).
 * - [ephemeral]: When true, container storage is marked for purge when the session closes.
 * - [syncRevision]: Optional Lamport revision number synced from Prism's zero-knowledge sync engine.
 */
data class PrismProfileLaunchSpec(
    val profileId: String,
    val initialUrl: String,
    val engine: PrismEngineTarget = PrismEngineTarget.CHROMIUM,
    val proxyUri: String? = null,
    val ephemeral: Boolean = false,
    val syncRevision: Long = 0L,
)

/**
 * Parsed result produced when an Android Activity receives a `--prism-profile` Intent.
 */
data class PrismContainerLaunchRequest(
    val profileId: String,
    val initialUrl: String,
    val engine: PrismEngineTarget,
    val profileDirectory: File,
    val commandLineArgs: List<String>,
    val proxyUri: String?,
    val ephemeral: Boolean,
    val syncRevision: Long,
)

/**
 * Android `--prism-profile` Intent and container launcher contract.
 *
 * ## Contract Overview
 * 1. **Action**: [ACTION_LAUNCH_PRISM_PROFILE] (`org.prismbrowser.action.LAUNCH_PRISM_PROFILE`).
 * 2. **Primary CLI Flag**: `--prism-profile=<profileId>` passed via [EXTRA_CLI_ARGS]
 *    and mirrored in [EXTRA_PRISM_PROFILE_ID] so both Chromium `CommandLine` and
 *    GeckoView `GeckoRuntimeSettings.Builder().arguments(...)` consume the exact same flag.
 * 3. **Storage Isolation**: Each profile receives a dedicated directory under
 *    `<appFilesDir>/prism_profiles/<engineId>/<profileId>` passed via
 *    `--user-data-dir=<dir>` (Chromium) or `-profile <dir>` (GeckoView).
 * 4. **Zero JS Injection**: This bridge never injects scripts, never mutates DOM
 *    prototypes, and never attaches content scripts to alter browser APIs.
 */
object PrismContainerBridge {

    const val ACTION_LAUNCH_PRISM_PROFILE = "org.prismbrowser.action.LAUNCH_PRISM_PROFILE"

    const val CLI_FLAG_PRISM_PROFILE = "--prism-profile"
    const val CLI_FLAG_CHROMIUM_USER_DATA_DIR = "--user-data-dir"
    const val CLI_FLAG_CHROMIUM_PROXY_SERVER = "--proxy-server"
    const val CLI_FLAG_GECKO_PROFILE_DIR = "-profile"
    const val CLI_FLAG_EPHEMERAL = "--prism-ephemeral"

    const val EXTRA_PRISM_PROFILE_ID = "org.prismbrowser.extra.PRISM_PROFILE_ID"
    const val EXTRA_ENGINE_TARGET = "org.prismbrowser.extra.ENGINE_TARGET"
    const val EXTRA_PROFILE_DIR = "org.prismbrowser.extra.PROFILE_DIR"
    const val EXTRA_CLI_ARGS = "org.prismbrowser.extra.CLI_ARGS"
    const val EXTRA_PROXY_URI = "org.prismbrowser.extra.PROXY_URI"
    const val EXTRA_EPHEMERAL = "org.prismbrowser.extra.EPHEMERAL"
    const val EXTRA_SYNC_REVISION = "org.prismbrowser.extra.SYNC_REVISION"
    const val EXTRA_ZERO_JS_INJECTION = "org.prismbrowser.extra.ZERO_JS_INJECTION"

    private const val PROFILES_ROOT_DIR = "prism_profiles"
    private const val RESERVED_DEFAULT_PROFILE = "Default"
    private val VALID_PROFILE_ID_REGEX = Regex("^[A-Za-z0-9][A-Za-z0-9._-]{0,63}$")
    private val ALLOWED_URL_SCHEMES = setOf("http", "https")
    private val ALLOWED_PROXY_SCHEMES = setOf("http", "https", "socks5", "socks5h")

    /**
     * Validates a profile identifier against path traversal and reserved names.
     */
    fun validateProfileId(profileId: String): String {
        val trimmed = profileId.trim()
        require(trimmed.isNotEmpty()) { "Prism profileId must not be blank" }
        require(trimmed != RESERVED_DEFAULT_PROFILE && trimmed != "." && trimmed != "..") {
            "Prism profileId '$trimmed' is reserved and cannot be used for container isolation"
        }
        require(!trimmed.contains("..")) {
            "Prism profileId '$trimmed' must not contain path traversal segments"
        }
        require(VALID_PROFILE_ID_REGEX.matches(trimmed)) {
            "Prism profileId '$trimmed' must match ${VALID_PROFILE_ID_REGEX.pattern}"
        }
        return trimmed
    }

    /**
     * Validates that the initial URL uses an allowed web scheme (`http` or `https`).
     */
    fun validateInitialUrl(rawUrl: String): Uri {
        val uri = Uri.parse(rawUrl.trim())
        val scheme = uri.scheme?.lowercase()
        require(scheme in ALLOWED_URL_SCHEMES && !uri.host.isNullOrBlank()) {
            "Initial URL must be a valid http(s) URL: '$rawUrl'"
        }
        return uri
    }

    /**
     * Validates an optional proxy URI (`http`, `https`, `socks5`, `socks5h`).
     */
    fun validateProxyUri(proxyUri: String?): String? {
        if (proxyUri.isNullOrBlank()) return null
        val trimmed = proxyUri.trim()
        val uri = Uri.parse(trimmed)
        val scheme = uri.scheme?.lowercase()
        require(scheme in ALLOWED_PROXY_SCHEMES && !uri.host.isNullOrBlank()) {
            "Unsupported proxy URI scheme or missing host: '$trimmed'"
        }
        return trimmed
    }

    /**
     * Resolves (and creates if needed) the isolated profile storage directory for
     * the specified [engine] and [profileId].
     */
    fun resolveProfileDirectory(
        context: Context,
        engine: PrismEngineTarget,
        profileId: String,
    ): File {
        val safeId = validateProfileId(profileId)
        val root = File(context.filesDir, PROFILES_ROOT_DIR)
        val engineDir = File(root, engine.engineId)
        val profileDir = File(engineDir, safeId)

        val canonicalEngine = engineDir.canonicalFile
        val canonicalProfile = profileDir.canonicalFile
        require(canonicalProfile.parentFile == canonicalEngine) {
            "Resolved profile directory escaped engine container root"
        }

        if (!canonicalProfile.exists()) {
            canonicalProfile.mkdirs()
        }
        return canonicalProfile
    }

    /**
     * Builds the native engine command-line argument vector, always leading with
     * `--prism-profile=<profileId>` and isolated profile storage flags.
     */
    fun buildEngineCommandLineArgs(
        spec: PrismProfileLaunchSpec,
        profileDir: File,
    ): List<String> {
        val safeId = validateProfileId(spec.profileId)
        val safeProxy = validateProxyUri(spec.proxyUri)

        val args = mutableListOf<String>()
        args.add("$CLI_FLAG_PRISM_PROFILE=$safeId")

        when (spec.engine) {
            PrismEngineTarget.CHROMIUM -> {
                args.add("$CLI_FLAG_CHROMIUM_USER_DATA_DIR=${profileDir.absolutePath}")
                if (safeProxy != null) {
                    args.add("$CLI_FLAG_CHROMIUM_PROXY_SERVER=$safeProxy")
                }
            }
            PrismEngineTarget.GECKOVIEW -> {
                args.add(CLI_FLAG_GECKO_PROFILE_DIR)
                args.add(profileDir.absolutePath)
                if (safeProxy != null) {
                    args.add("--prism-proxy=$safeProxy")
                }
            }
        }

        if (spec.ephemeral) {
            args.add(CLI_FLAG_EPHEMERAL)
        }
        return args.toList()
    }

    /**
     * Builds an explicit Android [Intent] implementing the `--prism-profile`
     * container launch contract for custom Chromium or GeckoView Activities.
     */
    fun buildContainerIntent(
        context: Context,
        spec: PrismProfileLaunchSpec,
        targetPackage: String = spec.engine.defaultPackageName,
        targetActivityClass: String = spec.engine.defaultActivityClass,
    ): Intent {
        val safeId = validateProfileId(spec.profileId)
        val safeUri = validateInitialUrl(spec.initialUrl)
        val safeProxy = validateProxyUri(spec.proxyUri)
        val profileDir = resolveProfileDirectory(context, spec.engine, safeId)
        val cliArgs = buildEngineCommandLineArgs(spec, profileDir)

        return Intent(ACTION_LAUNCH_PRISM_PROFILE, safeUri).apply {
            setClassName(targetPackage, targetActivityClass)
            putExtra(EXTRA_PRISM_PROFILE_ID, safeId)
            putExtra(EXTRA_ENGINE_TARGET, spec.engine.engineId)
            putExtra(EXTRA_PROFILE_DIR, profileDir.absolutePath)
            putStringArrayListExtra(EXTRA_CLI_ARGS, ArrayList(cliArgs))
            if (safeProxy != null) {
                putExtra(EXTRA_PROXY_URI, safeProxy)
            }
            putExtra(EXTRA_EPHEMERAL, spec.ephemeral)
            putExtra(EXTRA_SYNC_REVISION, spec.syncRevision)
            // Contract attestation: container isolation never relies on JS injection.
            putExtra(EXTRA_ZERO_JS_INJECTION, true)
        }
    }

    /**
     * Parses and validates an incoming `--prism-profile` container launch [Intent]
     * inside a custom Chromium or GeckoView host Activity.
     */
    fun parseLaunchIntent(
        context: Context,
        intent: Intent,
    ): PrismContainerLaunchRequest {
        require(intent.action == ACTION_LAUNCH_PRISM_PROFILE) {
            "Unexpected Intent action: ${intent.action}"
        }
        val rawProfileId = intent.getStringExtra(EXTRA_PRISM_PROFILE_ID)
            ?: throw IllegalArgumentException("Missing $EXTRA_PRISM_PROFILE_ID extra")
        val safeId = validateProfileId(rawProfileId)

        val rawUrl = intent.dataString
            ?: throw IllegalArgumentException("Missing target URL in Intent data")
        val safeUri = validateInitialUrl(rawUrl)

        val engineId = intent.getStringExtra(EXTRA_ENGINE_TARGET) ?: PrismEngineTarget.CHROMIUM.engineId
        val engine = PrismEngineTarget.values().firstOrNull { it.engineId == engineId }
            ?: throw IllegalArgumentException("Unsupported engine target: '$engineId'")

        val proxyUri = validateProxyUri(intent.getStringExtra(EXTRA_PROXY_URI))
        val ephemeral = intent.getBooleanExtra(EXTRA_EPHEMERAL, false)
        val syncRevision = intent.getLongExtra(EXTRA_SYNC_REVISION, 0L)
        val profileDir = resolveProfileDirectory(context, engine, safeId)

        val spec = PrismProfileLaunchSpec(
            profileId = safeId,
            initialUrl = safeUri.toString(),
            engine = engine,
            proxyUri = proxyUri,
            ephemeral = ephemeral,
            syncRevision = syncRevision,
        )
        val args = buildEngineCommandLineArgs(spec, profileDir)

        return PrismContainerLaunchRequest(
            profileId = safeId,
            initialUrl = safeUri.toString(),
            engine = engine,
            profileDirectory = profileDir,
            commandLineArgs = args,
            proxyUri = proxyUri,
            ephemeral = ephemeral,
            syncRevision = syncRevision,
        )
    }

    /**
     * Purges an ephemeral container's isolated storage directory upon session close.
     */
    fun purgeEphemeralProfile(
        context: Context,
        engine: PrismEngineTarget,
        profileId: String,
    ): Boolean {
        val dir = resolveProfileDirectory(context, engine, profileId)
        return if (dir.exists()) dir.deleteRecursively() else true
    }
}
