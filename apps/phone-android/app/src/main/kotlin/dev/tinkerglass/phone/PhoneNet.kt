package dev.tinkerglass.phone

import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.media.MediaCodecInfo
import android.media.MediaCodecList
import android.net.ConnectivityManager
import android.net.Network
import android.net.NetworkCapabilities
import android.net.wifi.WifiManager
import android.os.BatteryManager
import android.os.Build
import dev.tinkerglass.phone.core.CodecSupport
import dev.tinkerglass.phone.core.Decoder
import dev.tinkerglass.phone.core.MIME_AVC
import dev.tinkerglass.phone.core.MIME_HEVC
import dev.tinkerglass.phone.core.Signal

/** The first Wi-Fi or Ethernet network: the only kinds that can reach the goggles. */
@Suppress("DEPRECATION")
fun ConnectivityManager.localNetwork(): Network? = allNetworks.firstOrNull { n ->
    getNetworkCapabilities(n)?.let { it.hasTransport(NetworkCapabilities.TRANSPORT_WIFI) || it.hasTransport(NetworkCapabilities.TRANSPORT_ETHERNET) } == true
}

/** The phone's own link state. [rssiDbm] is null when Android gives no reading. */
class PhoneNet(val wifi: Boolean, val rssiDbm: Int?, val band: String?, val usbPlugged: Boolean) {
    companion object {
        @Suppress("DEPRECATION")
        fun read(ctx: Context): PhoneNet {
            val cm = ctx.getSystemService(Context.CONNECTIVITY_SERVICE) as ConnectivityManager
            val onWifi = cm.localNetwork() != null
            var rssi: Int? = null
            var band: String? = null
            if (onWifi) {
                try {
                    val wm = ctx.applicationContext.getSystemService(Context.WIFI_SERVICE) as WifiManager
                    val info = wm.connectionInfo
                    if (info != null) {
                        rssi = Signal.valid(info.rssi)
                        val f = info.frequency
                        band = when {
                            f <= 0 -> null
                            f < 3000 -> "2.4"
                            f < 5925 -> "5"
                            else -> "6"
                        }
                    }
                } catch (_: SecurityException) {
                }
            }
            val batt = ctx.registerReceiver(null, IntentFilter(Intent.ACTION_BATTERY_CHANGED))
            val usb = (batt?.getIntExtra(BatteryManager.EXTRA_PLUGGED, 0) ?: 0) and BatteryManager.BATTERY_PLUGGED_USB != 0
            return PhoneNet(onWifi, rssi, band, usb)
        }
    }
}

object CodecProbe {
    fun detect(): CodecSupport {
        val infos = MediaCodecList(MediaCodecList.REGULAR_CODECS).codecInfos.filter { !it.isEncoder }
        fun decoders(mime: String) = infos.filter { i -> i.supportedTypes.any { it.equals(mime, true) } }
            .map { Decoder(it.name, hardware(it)) }
            .sortedByDescending { it.hardware }
        return CodecSupport(decoders(MIME_AVC), decoders(MIME_HEVC))
    }

    private fun hardware(i: MediaCodecInfo): Boolean =
        if (Build.VERSION.SDK_INT >= 29) i.isHardwareAccelerated
        else !i.name.startsWith("OMX.google.") && !i.name.startsWith("c2.android.")
}
