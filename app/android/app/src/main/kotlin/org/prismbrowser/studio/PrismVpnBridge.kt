package org.prismbrowser.studio

import android.app.Activity
import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.net.ProxyInfo
import android.net.VpnService
import android.os.Build
import android.os.Bundle
import android.os.ParcelFileDescriptor
import android.webkit.CookieManager
import android.webkit.WebStorage
import android.webkit.WebView
import androidx.core.app.NotificationCompat
import androidx.core.content.ContextCompat
import androidx.webkit.ProfileStore
import androidx.webkit.WebViewFeature
import io.flutter.embedding.android.FlutterActivity
import io.flutter.embedding.engine.FlutterEngine
import io.flutter.plugin.common.MethodCall
import io.flutter.plugin.common.MethodChannel
import java.io.File
import java.util.concurrent.atomic.AtomicReference

class PrismMainActivity : FlutterActivity() {
    private var bridge: PrismVpnBridge? = null

    override fun onCreate(savedInstanceState: Bundle?) {
        val launchProfileId = intent?.getStringExtra(EXTRA_INITIAL_PROFILE_ID)
        if (!launchProfileId.isNullOrBlank()) {
            PrismWebViewIsolation.applyProcessSuffixIfAvailable(launchProfileId)
        }
        super.onCreate(savedInstanceState)
    }

    override fun configureFlutterEngine(flutterEngine: FlutterEngine) {
        super.configureFlutterEngine(flutterEngine)
        bridge = PrismVpnBridge(this, flutterEngine)
    }

    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        if (bridge?.handleActivityResult(requestCode, resultCode) == true) {
            return
        }
        super.onActivityResult(requestCode, resultCode, data)
    }

    override fun cleanUpFlutterEngine(flutterEngine: FlutterEngine) {
        bridge?.dispose()
        bridge = null
        super.cleanUpFlutterEngine(flutterEngine)
    }

    companion object {
        const val EXTRA_INITIAL_PROFILE_ID = "org.prismbrowser.studio.INITIAL_PROFILE_ID"
    }
}

class PrismVpnBridge(
    private val activity: Activity,
    flutterEngine: FlutterEngine
) : MethodChannel.MethodCallHandler {

    private val channel = MethodChannel(flutterEngine.dartExecutor.binaryMessenger, CHANNEL_NAME)
    private var pendingVpnPermissionResult: MethodChannel.Result? = null

    init {
        channel.setMethodCallHandler(this)
    }

    override fun onMethodCall(call: MethodCall, result: MethodChannel.Result) {
        when (call.method) {
            "prepareVpn" -> handlePrepareVpn(result)
            "startProfileVpn" -> handleStartProfileVpn(call, result)
            "stopProfileVpn" -> handleStopProfileVpn(result)
            "getVpnStatus" -> result.success(PrismVpnState.snapshot())
            "configureWebViewIsolation" -> handleConfigureWebViewIsolation(call, result)
            "clearProfileWebViewData" -> handleClearProfileWebViewData(call, result)
            "listIsolatedProfiles" -> handleListIsolatedProfiles(result)
            "getPlatformCapabilities" -> handleGetPlatformCapabilities(result)
            else -> result.notImplemented()
        }
    }

    private fun handlePrepareVpn(result: MethodChannel.Result) {
        val consentIntent = VpnService.prepare(activity)
        if (consentIntent == null) {
            result.success(mapOf("granted" to true, "prompted" to false))
            return
        }
        if (pendingVpnPermissionResult != null) {
            result.error("VPN_PERMISSION_IN_FLIGHT", "A VPN permission request is already active.", null)
            return
        }
        pendingVpnPermissionResult = result
        activity.startActivityForResult(consentIntent, VPN_CONSENT_REQUEST_CODE)
    }

    fun handleActivityResult(requestCode: Int, resultCode: Int): Boolean {
        if (requestCode != VPN_CONSENT_REQUEST_CODE) return false
        val callback = pendingVpnPermissionResult ?: return true
        pendingVpnPermissionResult = null
        callback.success(
            mapOf(
                "granted" to (resultCode == Activity.RESULT_OK),
                "prompted" to true
            )
        )
        return true
    }

    private fun handleStartProfileVpn(call: MethodCall, result: MethodChannel.Result) {
        val profileId = call.argument<String>("profileId")?.trim()
        val proxyHost = call.argument<String>("proxyHost")?.trim()
        val proxyPort = call.argument<Int>("proxyPort") ?: -1
        val bypassHosts = call.argument<List<String>>("bypassHosts") ?: emptyList()
        val dnsServers = call.argument<List<String>>("dnsServers") ?: listOf("1.1.1.1", "9.9.9.9")
        val mtu = (call.argument<Int>("mtu") ?: DEFAULT_MTU).coerceIn(1280, 9000)

        if (profileId.isNullOrEmpty()) {
            result.error("INVALID_PROFILE", "profileId is required.", null)
            return
        }
        if (proxyHost.isNullOrEmpty() || proxyPort !in 1..65535) {
            result.error("INVALID_PROXY", "Valid proxyHost and proxyPort (1..65535) are required.", null)
            return
        }
        if (VpnService.prepare(activity) != null) {
            result.error("VPN_PERMISSION_REQUIRED", "Call prepareVpn before startProfileVpn.", null)
            return
        }

        val serviceIntent = Intent(activity, PrismVpnService::class.java).apply {
            action = PrismVpnService.ACTION_START
            putExtra(PrismVpnService.EXTRA_PROFILE_ID, profileId)
            putExtra(PrismVpnService.EXTRA_PROXY_HOST, proxyHost)
            putExtra(PrismVpnService.EXTRA_PROXY_PORT, proxyPort)
            putStringArrayListExtra(PrismVpnService.EXTRA_BYPASS_HOSTS, ArrayList(bypassHosts))
            putStringArrayListExtra(PrismVpnService.EXTRA_DNS_SERVERS, ArrayList(dnsServers))
            putExtra(PrismVpnService.EXTRA_MTU, mtu)
        }

        try {
            ContextCompat.startForegroundService(activity, serviceIntent)
            result.success(
                mapOf(
                    "started" to true,
                    "profileId" to profileId,
                    "proxyHost" to proxyHost,
                    "proxyPort" to proxyPort,
                    "httpProxyAttached" to (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q)
                )
            )
        } catch (e: Exception) {
            result.error("VPN_START_FAILED", e.message ?: "Unable to start PrismVpnService.", null)
        }
    }

    private fun handleStopProfileVpn(result: MethodChannel.Result) {
        val stopIntent = Intent(activity, PrismVpnService::class.java).apply {
            action = PrismVpnService.ACTION_STOP
        }
        activity.startService(stopIntent)
        result.success(mapOf("stopped" to true))
    }

    private fun handleConfigureWebViewIsolation(call: MethodCall, result: MethodChannel.Result) {
        val profileId = call.argument<String>("profileId")?.trim()
        val ephemeral = call.argument<Boolean>("ephemeral") ?: false
        if (profileId.isNullOrEmpty()) {
            result.error("INVALID_PROFILE", "profileId is required.", null)
            return
        }
        result.success(
            PrismWebViewIsolation.configureProfile(
                context = activity.applicationContext,
                profileId = profileId,
                ephemeral = ephemeral
            )
        )
    }

    private fun handleClearProfileWebViewData(call: MethodCall, result: MethodChannel.Result) {
        val profileId = call.argument<String>("profileId")?.trim()
        if (profileId.isNullOrEmpty()) {
            result.error("INVALID_PROFILE", "profileId is required.", null)
            return
        }
        result.success(
            PrismWebViewIsolation.clearProfileData(
                context = activity.applicationContext,
                profileId = profileId
            )
        )
    }

    private fun handleListIsolatedProfiles(result: MethodChannel.Result) {
        result.success(PrismWebViewIsolation.listProfiles(activity.applicationContext))
    }

    private fun handleGetPlatformCapabilities(result: MethodChannel.Result) {
        result.success(
            mapOf(
                "platform" to "android",
                "sdkInt" to Build.VERSION.SDK_INT,
                "releaseVersion" to BuildConfig.PRISM_RELEASE_VERSION,
                "httpProxyVpnSupported" to (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q),
                "dataDirectorySuffixSupported" to (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P),
                "multiProfileWebViewSupported" to WebViewFeature.isFeatureSupported(WebViewFeature.MULTI_PROFILE)
            )
        )
    }

    fun dispose() {
        channel.setMethodCallHandler(null)
        pendingVpnPermissionResult = null
    }

    companion object {
        const val CHANNEL_NAME = "org.prismbrowser.studio/native"
        private const val VPN_CONSENT_REQUEST_CODE = 9042
        private const val DEFAULT_MTU = 1500
    }
}

object PrismVpnState {
    data class ActiveTunnel(
        val active: Boolean = false,
        val profileId: String? = null,
        val proxyHost: String? = null,
        val proxyPort: Int = 0,
        val startedAtEpochMs: Long = 0L
    )

    private val current = AtomicReference(ActiveTunnel())

    fun setActive(profileId: String, proxyHost: String, proxyPort: Int) {
        current.set(
            ActiveTunnel(
                active = true,
                profileId = profileId,
                proxyHost = proxyHost,
                proxyPort = proxyPort,
                startedAtEpochMs = System.currentTimeMillis()
            )
        )
    }

    fun setInactive() {
        current.set(ActiveTunnel())
    }

    fun snapshot(): Map<String, Any?> {
        val state = current.get()
        return mapOf(
            "active" to state.active,
            "profileId" to state.profileId,
            "proxyHost" to state.proxyHost,
            "proxyPort" to state.proxyPort,
            "startedAtEpochMs" to state.startedAtEpochMs
        )
    }
}

class PrismVpnService : VpnService() {
    private var tunInterface: ParcelFileDescriptor? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        when (intent?.action) {
            ACTION_STOP -> {
                tearDownTunnel()
                stopForeground(STOP_FOREGROUND_REMOVE)
                stopSelf()
                return START_NOT_STICKY
            }
            ACTION_START -> {
                val profileId = intent.getStringExtra(EXTRA_PROFILE_ID) ?: return START_NOT_STICKY
                val proxyHost = intent.getStringExtra(EXTRA_PROXY_HOST) ?: return START_NOT_STICKY
                val proxyPort = intent.getIntExtra(EXTRA_PROXY_PORT, -1)
                val bypassHosts = intent.getStringArrayListExtra(EXTRA_BYPASS_HOSTS) ?: arrayListOf()
                val dnsServers = intent.getStringArrayListExtra(EXTRA_DNS_SERVERS) ?: arrayListOf("1.1.1.1")
                val mtu = intent.getIntExtra(EXTRA_MTU, 1500)

                if (proxyPort !in 1..65535) {
                    stopSelf()
                    return START_NOT_STICKY
                }

                startForegroundWithNotification(profileId, proxyHost, proxyPort)
                establishTunnel(profileId, proxyHost, proxyPort, bypassHosts, dnsServers, mtu)
                return START_STICKY
            }
            else -> return START_NOT_STICKY
        }
    }

    private fun establishTunnel(
        profileId: String,
        proxyHost: String,
        proxyPort: Int,
        bypassHosts: List<String>,
        dnsServers: List<String>,
        mtu: Int
    ) {
        tearDownTunnel()

        val builder = Builder()
            .setSession("Prism Profile: $profileId")
            .setMtu(mtu)
            .addAddress(TUN_LOCAL_IPV4, 32)
            .addRoute("0.0.0.0", 0)
            .setBlocking(false)

        for (dns in dnsServers) {
            if (dns.isNotBlank()) {
                builder.addDnsServer(dns.trim())
            }
        }

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            val proxyInfo = ProxyInfo.buildDirectProxy(proxyHost, proxyPort, bypassHosts)
            builder.setHttpProxy(proxyInfo)
            builder.setMetered(false)
        }

        val established = builder.establish()
        if (established != null) {
            tunInterface = established
            PrismVpnState.setActive(profileId, proxyHost, proxyPort)
        } else {
            PrismVpnState.setInactive()
            stopForeground(STOP_FOREGROUND_REMOVE)
            stopSelf()
        }
    }

    private fun startForegroundWithNotification(profileId: String, proxyHost: String, proxyPort: Int) {
        val manager = getSystemService(NotificationManager::class.java)
        val channel = NotificationChannel(
            NOTIFICATION_CHANNEL_ID,
            "Prism Profile Proxy Tunnel",
            NotificationManager.IMPORTANCE_LOW
        ).apply {
            description = "Active per-profile network isolation tunnel for Prism Browser"
            setShowBadge(false)
        }
        manager.createNotificationChannel(channel)

        val openAppIntent = Intent(this, PrismMainActivity::class.java).apply {
            flags = Intent.FLAG_ACTIVITY_SINGLE_TOP or Intent.FLAG_ACTIVITY_CLEAR_TOP
        }
        val pendingIntent = PendingIntent.getActivity(
            this,
            0,
            openAppIntent,
            PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
        )

        val notification: Notification = NotificationCompat.Builder(this, NOTIFICATION_CHANNEL_ID)
            .setContentTitle("Prism Isolation Active")
            .setContentText("Profile '$profileId' routed via $proxyHost:$proxyPort")
            .setSmallIcon(android.R.drawable.ic_lock_lock)
            .setOngoing(true)
            .setCategory(NotificationCompat.CATEGORY_SERVICE)
            .setContentIntent(pendingIntent)
            .build()

        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            startForeground(
                NOTIFICATION_ID,
                notification,
                ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE
            )
        } else {
            startForeground(NOTIFICATION_ID, notification)
        }
    }

    private fun tearDownTunnel() {
        try {
            tunInterface?.close()
        } catch (_: Exception) {
        } finally {
            tunInterface = null
            PrismVpnState.setInactive()
        }
    }

    override fun onRevoke() {
        tearDownTunnel()
        stopForeground(STOP_FOREGROUND_REMOVE)
        stopSelf()
        super.onRevoke()
    }

    override fun onDestroy() {
        tearDownTunnel()
        super.onDestroy()
    }

    companion object {
        const val ACTION_START = "org.prismbrowser.studio.vpn.START"
        const val ACTION_STOP = "org.prismbrowser.studio.vpn.STOP"
        const val EXTRA_PROFILE_ID = "profile_id"
        const val EXTRA_PROXY_HOST = "proxy_host"
        const val EXTRA_PROXY_PORT = "proxy_port"
        const val EXTRA_BYPASS_HOSTS = "bypass_hosts"
        const val EXTRA_DNS_SERVERS = "dns_servers"
        const val EXTRA_MTU = "mtu"

        private const val TUN_LOCAL_IPV4 = "10.214.0.2"
        private const val NOTIFICATION_CHANNEL_ID = "prism_vpn_isolation"
        private const val NOTIFICATION_ID = 9001
    }
}

object PrismWebViewIsolation {
    private val sanitizedPattern = Regex("[^a-zA-Z0-9._-]")
    private val appliedProcessSuffix = AtomicReference<String?>(null)

    fun buildSuffix(profileId: String): String {
        val cleaned = sanitizedPattern.replace(profileId.trim(), "_").take(48)
        return "prism_profile_${cleaned.ifEmpty { "default" }}"
    }

    fun applyProcessSuffixIfAvailable(profileId: String): Boolean {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.P) return false
        val suffix = buildSuffix(profileId)
        if (appliedProcessSuffix.get() == suffix) return true
        return try {
            WebView.setDataDirectorySuffix(suffix)
            appliedProcessSuffix.set(suffix)
            true
        } catch (_: IllegalStateException) {
            false
        }
    }

    fun configureProfile(context: Context, profileId: String, ephemeral: Boolean): Map<String, Any?> {
        val suffix = buildSuffix(profileId)
        val suffixApplied = applyProcessSuffixIfAvailable(profileId)
        val multiProfileSupported = WebViewFeature.isFeatureSupported(WebViewFeature.MULTI_PROFILE)

        if (multiProfileSupported) {
            val profile = ProfileStore.getInstance().getOrCreateProfile(suffix)
            if (ephemeral) {
                profile.cookieManager.removeAllCookies(null)
                profile.cookieManager.flush()
                profile.webStorage.deleteAllData()
            }
        } else if (ephemeral) {
            CookieManager.getInstance().removeAllCookies(null)
            CookieManager.getInstance().flush()
            WebStorage.getInstance().deleteAllData()
        }

        val dataDir = File(context.dataDir, "app_webview_$suffix")
        return mapOf(
            "profileId" to profileId,
            "dataDirectorySuffix" to suffix,
            "processSuffixApplied" to suffixApplied,
            "activeProcessSuffix" to appliedProcessSuffix.get(),
            "multiProfileSupported" to multiProfileSupported,
            "ephemeral" to ephemeral,
            "storagePath" to dataDir.absolutePath
        )
    }

    fun clearProfileData(context: Context, profileId: String): Map<String, Any?> {
        val suffix = buildSuffix(profileId)
        var multiProfileDeleted = false

        if (WebViewFeature.isFeatureSupported(WebViewFeature.MULTI_PROFILE)) {
            val store = ProfileStore.getInstance()
            val profile = store.getProfile(suffix)
            if (profile != null) {
                profile.cookieManager.removeAllCookies(null)
                profile.cookieManager.flush()
                profile.webStorage.deleteAllData()
            }
            multiProfileDeleted = store.deleteProfile(suffix)
        }

        if (appliedProcessSuffix.get() == suffix) {
            CookieManager.getInstance().removeAllCookies(null)
            CookieManager.getInstance().flush()
            WebStorage.getInstance().deleteAllData()
        }

        val webViewDir = File(context.dataDir, "app_webview_$suffix")
        val directoryDeleted = if (webViewDir.exists() && appliedProcessSuffix.get() != suffix) {
            webViewDir.deleteRecursively()
        } else {
            false
        }

        return mapOf(
            "profileId" to profileId,
            "dataDirectorySuffix" to suffix,
            "multiProfileDeleted" to multiProfileDeleted,
            "directoryDeleted" to directoryDeleted
        )
    }

    fun listProfiles(context: Context): Map<String, Any?> {
        val multiProfiles = if (WebViewFeature.isFeatureSupported(WebViewFeature.MULTI_PROFILE)) {
            ProfileStore.getInstance().allProfileNames
        } else {
            emptyList()
        }
        val diskDirs = context.dataDir.listFiles()
            ?.filter { it.isDirectory && it.name.startsWith("app_webview_prism_profile_") }
            ?.map { it.name.removePrefix("app_webview_") }
            ?: emptyList()

        return mapOf(
            "activeProcessSuffix" to appliedProcessSuffix.get(),
            "multiProfiles" to multiProfiles,
            "diskContainers" to diskDirs
        )
    }
}
