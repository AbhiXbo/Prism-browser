package org.prismbrowser.mobile

import android.os.Bundle
import android.webkit.WebView
import android.webkit.WebViewClient
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.compose.foundation.layout.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.webkit.ProfileStore
import androidx.webkit.WebViewCompat
import androidx.webkit.WebViewFeature

/**
 * Prism Browser Mobile — Open-Source Android Companion & Isolated Multi-Profile Browser.
 * Uses Jetpack Webkit ProfileStore (androidx.webkit 1.9+) so every profile gets
 * isolated cookies, WebStorage, ServiceWorkers, and cache without sharing state.
 */
class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            MaterialTheme(colorScheme = darkColorScheme()) {
                PrismMobileScreen()
            }
        }
    }
}

@Composable
fun PrismMobileScreen() {
    var activeProfile by remember { mutableStateOf("prism_default") }
    var currentUrl by remember { mutableStateOf("https://browserleaks.com/") }
    val profiles = remember { mutableStateListOf("prism_default", "prism_research_us", "prism_ephemeral") }

    Column(modifier = Modifier.fillMaxSize().padding(8.dp)) {
        Row(modifier = Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            profiles.forEach { name ->
                FilterChip(
                    selected = activeProfile == name,
                    onClick = { activeProfile = name },
                    label = { Text(name) }
                )
            }
        }
        Spacer(modifier = Modifier.height(8.dp))
        AndroidView(
            modifier = Modifier.fillMaxSize(),
            factory = { ctx ->
                WebView(ctx).apply {
                    settings.javaScriptEnabled = true
                    settings.domStorageEnabled = true
                    webViewClient = WebViewClient()
                    if (WebViewFeature.isFeatureSupported(WebViewFeature.MULTI_PROFILE)) {
                        ProfileStore.getInstance().getOrCreateProfile(activeProfile)
                        WebViewCompat.setProfile(this, activeProfile)
                    }
                    loadUrl(currentUrl)
                }
            },
            update = { webView ->
                if (WebViewFeature.isFeatureSupported(WebViewFeature.MULTI_PROFILE)) {
                    ProfileStore.getInstance().getOrCreateProfile(activeProfile)
                    WebViewCompat.setProfile(webView, activeProfile)
                }
            }
        )
    }
}
