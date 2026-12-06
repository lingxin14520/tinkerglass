package dev.tinkerglass.phone

import android.net.wifi.WifiManager
import dev.tinkerglass.phone.core.Discovery
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.InetAddress
import java.net.SocketTimeoutException

class Discoverer(private val wifi: WifiManager, private val onResult: (Discovery.Found?) -> Unit) {
    @Volatile private var stopped = false
    private var thread: Thread? = null

    fun start() {
        val t = Thread(::run, "tg-discover")
        thread = t
        t.start()
    }

    fun stop() {
        stopped = true
        thread?.interrupt()
    }

    @Suppress("DEPRECATION")
    private fun run() {
        var found: Discovery.Found? = null
        try {
            val dhcp = wifi.dhcpInfo
            val ip = Integer.reverseBytes(dhcp.ipAddress)
            val mask = Integer.reverseBytes(dhcp.netmask)
            val gateway = Integer.reverseBytes(dhcp.gateway)
            val direct = LinkedHashSet<String>()
            direct.add("255.255.255.255")
            direct.add(Discovery.AP_ADDRESS)
            if (ip != 0 && mask != 0) direct.add(Discovery.ipToString(Discovery.broadcast(ip, mask)))
            if (gateway != 0) direct.add(Discovery.ipToString(gateway))
            val sweep = if (ip != 0 && mask != 0) Discovery.sweep(ip, mask) else emptyList()
            var sweepAt = 0
            DatagramSocket().use { s ->
                s.broadcast = true
                s.soTimeout = 50
                val started = System.nanoTime()
                val buf = ByteArray(256)
                var nextTick = 0L
                while (!stopped && found == null && System.nanoTime() - started < TIMEOUT_NANOS) {
                    val now = System.nanoTime()
                    if (now >= nextTick) {
                        nextTick = now + TICK_NANOS
                        for (d in direct) send(s, d)
                        if (now - started > SWEEP_AFTER_NANOS) {
                            val end = minOf(sweepAt + SWEEP_PER_TICK, sweep.size)
                            while (sweepAt < end) send(s, Discovery.ipToString(sweep[sweepAt++]))
                        }
                    }
                    val p = DatagramPacket(buf, buf.size)
                    try {
                        s.receive(p)
                        found = Discovery.parse(buf, p.length)
                    } catch (_: SocketTimeoutException) {
                    }
                }
            }
        } catch (_: InterruptedException) {
        } catch (_: java.io.IOException) {
        }
        if (!stopped) onResult(found)
    }

    private fun send(s: DatagramSocket, host: String) {
        try {
            s.send(DatagramPacket(Discovery.request, Discovery.request.size, InetAddress.getByName(host), Discovery.PORT))
        } catch (_: java.io.IOException) {
        }
    }

    private companion object {
        const val TIMEOUT_NANOS = 20_000_000_000L
        const val SWEEP_AFTER_NANOS = 1_000_000_000L
        const val TICK_NANOS = 250_000_000L
        const val SWEEP_PER_TICK = 40
    }
}
