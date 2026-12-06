package dev.tinkerglass.phone

import android.os.Handler
import android.os.HandlerThread
import dev.tinkerglass.phone.core.BridgeStatus
import java.net.HttpURLConnection
import java.net.URL

/** Polls the bridge's `GET /status`. Fast while the overlay is open, slow otherwise; [onResult] runs on the poller's thread. */
class StatusPoller(
    private val host: String,
    private val port: Int,
    private val onResult: (BridgeStatus?) -> Unit,
) {
    @Volatile var fast = false
    @Volatile private var stopped = false
    private val thread = HandlerThread("tg-status").also { it.start() }
    private val handler = Handler(thread.looper)

    private val poll = object : Runnable {
        override fun run() {
            if (stopped) return
            onResult(fetch())
            if (!stopped) handler.postDelayed(this, if (fast) FAST_MS else SLOW_MS)
        }
    }

    fun start() {
        handler.post(poll)
    }

    /** Poll now instead of waiting for the slow interval (the overlay was just opened). */
    fun kick() {
        handler.removeCallbacks(poll)
        handler.post(poll)
    }

    fun stop() {
        stopped = true
        handler.removeCallbacksAndMessages(null)
        thread.quitSafely()
    }

    private fun fetch(): BridgeStatus? = try {
        val c = URL("http://$host:$port/status").openConnection() as HttpURLConnection
        c.connectTimeout = 1500
        c.readTimeout = 1500
        try {
            if (c.responseCode == 200) BridgeStatus.parse(c.inputStream.use { it.readBytes() }.toString(Charsets.UTF_8)) else null
        } finally {
            c.disconnect()
        }
    } catch (_: java.io.IOException) {
        null
    }

    private companion object {
        const val FAST_MS = 2000L
        const val SLOW_MS = 10_000L
    }
}
