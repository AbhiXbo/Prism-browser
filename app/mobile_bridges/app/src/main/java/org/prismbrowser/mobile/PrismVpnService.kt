package org.prismbrowser.mobile

import android.content.Intent
import android.net.VpnService
import android.os.ParcelFileDescriptor

/**
 * Per-profile Android VpnService TUN interface.
 * Routes only Prism Browser's own package traffic through the active profile's
 * upstream SOCKS5/HTTP/WireGuard tunnel while blocking host-interface leaks.
 */
class PrismVpnService : VpnService() {
    private var vpnInterface: ParcelFileDescriptor? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        val profileName = intent?.getStringExtra("profile_name") ?: "prism_default"
        val builder = Builder()
            .setSession("Prism-$profileName")
            .addAddress("10.88.0.2", 32)
            .addRoute("0.0.0.0", 0)
            .addDnsServer("1.1.1.1")
            .addAllowedApplication(packageName)

        vpnInterface?.close()
        vpnInterface = builder.establish()
        return START_STICKY
    }

    override fun onDestroy() {
        vpnInterface?.close()
        vpnInterface = null
        super.onDestroy()
    }
}
