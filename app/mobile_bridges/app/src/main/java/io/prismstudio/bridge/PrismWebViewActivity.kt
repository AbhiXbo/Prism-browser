package io.prismstudio.bridge

import android.annotation.SuppressLint
import android.content.Context
import android.content.Intent
import android.os.Build
import android.os.Bundle
import android.view.ViewGroup
import android.webkit.ServiceWorkerClient
import android.webkit.WebResourceRequest
import android.webkit.WebResourceResponse
import android.webkit.WebSettings
import android.webkit.WebView
import android.webkit.WebViewClient
import androidx.appcompat.app.AppCompatActivity
import androidx.webkit.Profile
import androidx.webkit.ProfileStore
import androidx.webkit.WebViewCompat
import androidx.webkit.WebViewFeature
import java.lang.ref.WeakReference

class PrismWebViewActivity : AppCompatActivity() {
    private var webView: WebView? = null
    private lateinit var profileId: String

    @SuppressLint("SetJavaScriptEnabled")
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        if (!WebViewFeature.isFeatureSupported(WebViewFeature.MULTI_PROFILE)) {
            finish(); return
        }
        profileId = intent.getStringExtra(EXTRA_PROFILE_ID)?.trim().orEmpty()
        val initialUrl = intent.getStringExtra(EXTRA_INITIAL_URL)?.trim().orEmpty()
        if (profileId.isEmpty() || profileId == Profile.DEFAULT_PROFILE_NAME || initialUrl.isEmpty()) {
            finish(); return
        }
        activeRef = WeakReference(this)
        val view = WebView(this)
        val profile = ProfileStore.getInstance().getOrCreateProfile(profileId)
        WebViewCompat.setProfile(view, profile.name)
        profile.cookieManager.setAcceptCookie(true)
        profile.cookieManager.setAcceptThirdPartyCookies(view, false)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.N) {
            profile.serviceWorkerController.setServiceWorkerClient(object : ServiceWorkerClient() {
                override fun shouldInterceptRequest(request: WebResourceRequest): WebResourceResponse? = null
            })
        }
        view.settings.apply {
            javaScriptEnabled = true
            domStorageEnabled = true
            allowFileAccess = false
            allowContentAccess = false
            mixedContentMode = WebSettings.MIXED_CONTENT_NEVER_ALLOW
            intent.getStringExtra(EXTRA_USER_AGENT)?.takeIf { it.isNotBlank() }?.let { userAgentString = it }
        }
        view.webViewClient = object : WebViewClient() {
            override fun shouldOverrideUrlLoading(v: WebView, req: WebResourceRequest): Boolean {
                val s = req.url.scheme?.lowercase()
                return s != "https" && s != "http"
            }
        }
        setContentView(view)
        webView = view
        view.loadUrl(initialUrl)
    }

    override fun onDestroy() {
        if (activeRef?.get() === this) activeRef = null
        webView?.let { v ->
            (v.parent as? ViewGroup)?.removeView(v)
            v.stopLoading()
            v.loadUrl("about:blank")
            v.destroy()
        }
        webView = null
        super.onDestroy()
    }

    companion object {
        private const val EXTRA_PROFILE_ID = "io.prismstudio.extra.PROFILE_ID"
        private const val EXTRA_INITIAL_URL = "io.prismstudio.extra.INITIAL_URL"
        private const val EXTRA_USER_AGENT = "io.prismstudio.extra.USER_AGENT"
        @Volatile private var activeRef: WeakReference<PrismWebViewActivity>? = null

        fun createIntent(ctx: Context, profileId: String, initialUrl: String, ua: String? = null) =
            Intent(ctx, PrismWebViewActivity::class.java).apply {
                putExtra(EXTRA_PROFILE_ID, profileId)
                putExtra(EXTRA_INITIAL_URL, initialUrl)
                putExtra(EXTRA_USER_AGENT, ua)
            }

        fun finishActiveSession(profileId: String? = null) {
            val active = activeRef?.get() ?: return
            if (profileId == null || active.profileId == profileId) active.runOnUiThread { active.finish() }
        }
    }
}
