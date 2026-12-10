package io.prismstudio.bridge

import android.app.NotificationChannel
import android.app.NotificationManager
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.net.VpnService
import android.os.Build
import android.os.ParcelFileDescriptor
import androidx.core.app.NotificationCompat

class PrismVpnService : VpnService() {
    @Volatile private var tunInterface: ParcelFileDescriptor? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        if (intent?.action == ACTION_STOP) {
            tunInterface?.close(); tunInterface = null; stopSelf(); return START_NOT_STICKY
        }
        val profileId = intent?.getStringExtra(EXTRA_PROFILE_ID) ?: return START_NOT_STICKY
        promoteToForeground(profileId)
        tunInterface?.close()
        val builder = Builder()
            .setSession("Prism-$profileId")
            .setMtu(1500)
            .addAddress("10.215.0.2", 32)
            .addRoute("0.0.0.0", 0)
            .addAddress("fd00:cafe:400::2", 128)
            .addRoute("::", 0)
            .addDnsServer("10.215.0.1")
            .setBlocking(true)
        builder.addAllowedApplication(packageName)
        tunInterface = builder.establish()
        return START_REDELIVER_INTENT
    }

    /** CRITICAL: Upstream proxy sockets MUST call protect(fd) before connect() to avoid TUN routing loops. */
    fun protectSocketFd(fd: Int): Boolean = protect(fd)

    override fun onRevoke() { tunInterface?.close(); tunInterface = null; stopSelf(); super.onRevoke() }
    override fun onDestroy() { tunInterface?.close(); tunInterface = null; super.onDestroy() }

    private fun promoteToForeground(profileId: String) {
        val mgr = getSystemService(NotificationManager::class.java)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O && mgr.getNotificationChannel(CHANNEL_ID) == null) {
            mgr.createNotificationChannel(NotificationChannel(CHANNEL_ID, "Prism Tunnel", NotificationManager.IMPORTANCE_LOW))
        }
        val notif = NotificationCompat.Builder(this, CHANNEL_ID)
            .setSmallIcon(android.R.drawable.ic_lock_lock)
            .setContentTitle("Prism Browser Tunnel Active")
            .setContentText("Routing profile '$profileId'")
            .setOngoing(true)
            .build()
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            startForeground(4002, notif, ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE)
        } else {
            startForeground(4002, notif)
        }
    }

    companion object {
        private const val CHANNEL_ID = "prism_vpn_channel"
        private const val ACTION_START = "io.prismstudio.vpn.START"
        private const val ACTION_STOP = "io.prismstudio.vpn.STOP"
        private const val EXTRA_PROFILE_ID = "profile_id"
        private const val EXTRA_PROXY_HOST = "proxy_host"
        private const val EXTRA_PROXY_PORT = "proxy_port"

        fun startIntent(ctx: Context, profileId: String, host: String, port: Int) =
            Intent(ctx, PrismVpnService::class.java).apply {
                action = ACTION_START
                putExtra(EXTRA_PROFILE_ID, profileId)
                putExtra(EXTRA_PROXY_HOST, host)
                putExtra(EXTRA_PROXY_PORT, port)
            }

        fun stopIntent(ctx: Context) = Intent(ctx, PrismVpnService::class.java).apply { action = ACTION_STOP }
    }
}
