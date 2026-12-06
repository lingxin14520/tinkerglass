package dev.tinkerglass.phone.core

import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL

/**
 * The encoder settings the phone asks for: frame rate and bitrate of the goggles' own HEVC encoder (POST /control,
 * mods/screencast/bridge/control.h). DJI's H.264 liveview has neither. No picture size: the goggles' encoder only
 * crops (measured), so the stream is always the source's 1920x1080.
 */
data class EncSettings(val fps: Int, val mbit: Int) {
    init {
        require(fps in FPS_MIN..FPS_MAX) { "fps $fps" }
        require(mbit in MBIT_MIN..MBIT_MAX) { "mbit $mbit" }
    }

    fun query(): String = "fps=$fps&mbit=$mbit"

    /** What the goggles deliver: never more frames than the source makes. */
    fun deliveredFps(sourceFps: Int): Int = minOf(fps, sourceFps)

    /** What a weak link gets (24 fps, 2 Mbit/s, or less if already lower), or null when nothing is lower. */
    fun lower(): EncSettings? {
        val f = if (fps > WEAK_FPS) WEAK_FPS else fps
        val m = if (mbit > MBIT_MIN) MBIT_MIN else mbit
        return if (f == fps && m == mbit) null else EncSettings(f, m)
    }

    companion object {
        const val FPS_MIN = 5
        const val FPS_MAX = 60
        const val MBIT_MIN = 2
        const val MBIT_MAX = 20
        /** The goggles' composited picture runs at 50 fps (measured), so 60 delivers 50. */
        const val SOURCE_FPS = 50
        const val WEAK_FPS = 24
        val FPS_CHOICES = listOf(15, 24, 30, 50, 60)
        val MBIT_CHOICES = listOf(2, 4, 8, 12, 20)
        val DEFAULT = EncSettings(50, 4)

        /** From preferences ("fps,mbit"); null when unset or invalid. */
        fun decode(s: String?): EncSettings? {
            val p = s?.split(',') ?: return null
            if (p.size != 2) return null
            val f = p[0].toIntOrNull() ?: return null
            val m = p[1].toIntOrNull() ?: return null
            return if (f in FPS_MIN..FPS_MAX && m in MBIT_MIN..MBIT_MAX) EncSettings(f, m) else null
        }

        fun encode(e: EncSettings): String = "${e.fps},${e.mbit}"
    }
}

/** The answer to a POST /control. */
class ControlResult(val ok: Boolean, val code: Int, val body: String)

/** POST /control on the bridge's viewer port. Blocking: call it off the UI thread. */
object Control {
    fun settings(host: String, port: Int, e: EncSettings, timeoutMs: Int = 1500): ControlResult = post(host, port, e.query(), timeoutMs)

    /** Ends every stream and the bridge, and takes the goggles' network link down. */
    fun stop(host: String, port: Int, timeoutMs: Int = 1500): ControlResult = post(host, port, STOP_QUERY, timeoutMs)

    const val STOP_QUERY = "stop=1&network=down"

    fun post(host: String, port: Int, query: String, timeoutMs: Int): ControlResult = try {
        val c = URL("http://$host:$port/control?$query").openConnection() as HttpURLConnection
        c.requestMethod = "POST"
        c.connectTimeout = timeoutMs
        c.readTimeout = timeoutMs
        c.doOutput = true
        c.setFixedLengthStreamingMode(0)
        try {
            c.outputStream.close()
            val code = c.responseCode
            val body = (if (code in 200..299) c.inputStream else c.errorStream)?.use { it.readBytes() }?.toString(Charsets.UTF_8) ?: ""
            ControlResult(code == 200, code, body.trim())
        } finally {
            c.disconnect()
        }
    } catch (e: IOException) {
        ControlResult(false, 0, e.message ?: e.javaClass.simpleName)
    }
}

/** A weak link held for [holdNanos]: then the stream is lowered once and Stop is offered. */
class WeakLink(private val thresholdDbm: Int = Signal.WARN_DBM, private val holdNanos: Long = 5_000_000_000L) {
    private var since = 0L

    /** The weakest of the readings (null: unknown) at [now]; true once weak for the hold time. */
    fun update(now: Long, vararg rssiDbm: Int?): Boolean {
        val worst = rssiDbm.filterNotNull().minOrNull()
        if (worst == null || worst >= thresholdDbm) {
            since = 0L
            return false
        }
        if (since == 0L) since = now
        return now - since >= holdNanos
    }

    fun reset() {
        since = 0L
    }
}
