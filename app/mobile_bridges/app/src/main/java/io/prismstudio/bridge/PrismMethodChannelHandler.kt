package io.prismstudio.bridge

import android.app.Activity
import android.content.Context
import android.content.Intent
import android.net.VpnService
import androidx.core.content.ContextCompat
import androidx.webkit.Profile
import androidx.webkit.ProfileStore
import androidx.webkit.WebViewFeature
import io.flutter.plugin.common.BinaryMessenger
import io.flutter.plugin.common.MethodCall
import io.flutter.plugin.common.MethodChannel
import io.flutter.plugin.common.PluginRegistry

class PrismMethodChannelHandler(
    private val appContext: Context,
) : MethodChannel.MethodCallHandler, PluginRegistry.ActivityResultListener {

    private var channel: MethodChannel? = null
    private var activity: Activity? = null
    private var pendingVpnResult: MethodChannel.Result? = null

    fun attach(messenger: BinaryMessenger, hostActivity: Activity) {
        activity = hostActivity
        channel = MethodChannel(messenger, CHANNEL_NAME).also { it.setMethodCallHandler(this) }
    }

    fun detach() {
        channel?.setMethodCallHandler(null)
        channel = null
        pendingVpnResult = null
        activity = null
    }

    override fun onMethodCall(call: MethodCall, result: MethodChannel.Result) {
        when (call.method) {
            "prepareVpn" -> {
                val host = activity ?: return result.error("NO_ACTIVITY", "Activity required", null)
                val consent = VpnService.prepare(host)
                if (consent == null) result.success(true)
                else {
                    pendingVpnResult = result
                    @Suppress("DEPRECATION")
                    host.startActivityForResult(consent, REQ_VPN_PREPARE)
                }
            }
            "startProfileSession" -> {
                val host = activity ?: return result.error("NO_ACTIVITY", "Activity required", null)
                if (!WebViewFeature.isFeatureSupported(WebViewFeature.MULTI_PROFILE)) {
                    return result.error("MULTI_PROFILE_UNSUPPORTED", "System WebView lacks MULTI_PROFILE", null)
                }
                val profileId = call.argument<String>("profileId")?.trim().orEmpty()
                val initialUrl = call.argument<String>("initialUrl")?.trim().orEmpty()
                if (profileId.isEmpty() || profileId == Profile.DEFAULT_PROFILE_NAME || initialUrl.isEmpty()) {
                    return result.error("INVALID_ARGS", "Valid profileId and initialUrl required", null)
                }
                val proxyHost = call.argument<String>("proxyHost")
                val proxyPort = call.argument<Int>("proxyPort")
                if (!proxyHost.isNullOrBlank() && proxyPort != null) {
                    ContextCompat.startForegroundService(
                        appContext,
                        PrismVpnService.startIntent(appContext, profileId, proxyHost, proxyPort),
                    )
                }
                host.startActivity(
                    PrismWebViewActivity.createIntent(host, profileId, initialUrl, call.argument<String>("userAgent"))
                )
                result.success(mapOf("status" to "started", "profileId" to profileId))
            }
            "stopProfileSession" -> {
                PrismWebViewActivity.finishActiveSession(call.argument<String>("profileId"))
                appContext.startService(PrismVpnService.stopIntent(appContext))
                result.success(mapOf("status" to "stopped"))
            }
            "clearProfileStorage" -> {
                val profileId = call.argument<String>("profileId")?.trim().orEmpty()
                if (profileId.isEmpty() || profileId == Profile.DEFAULT_PROFILE_NAME) {
                    return result.error("INVALID_PROFILE_ID", "Cannot clear default/blank profile", null)
                }
                val store = ProfileStore.getInstance()
                val profile = store.getProfile(profileId) ?: return result.success(false)
                profile.webStorage.deleteAllData()
                profile.geolocationPermissions.clearAll()
                profile.cookieManager.removeAllCookies {
                    profile.cookieManager.flush()
                    result.success(store.deleteProfile(profileId))
                }
            }
            else -> result.notImplemented()
        }
    }

    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?): Boolean {
        if (requestCode != REQ_VPN_PREPARE) return false
        pendingVpnResult?.success(resultCode == Activity.RESULT_OK)
        pendingVpnResult = null
        return true
    }

    companion object {
        const val CHANNEL_NAME = "io.prismstudio/engine"
        private const val REQ_VPN_PREPARE = 4001
    }
}
