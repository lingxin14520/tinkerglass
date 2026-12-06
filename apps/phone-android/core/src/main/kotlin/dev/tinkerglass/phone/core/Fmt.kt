package dev.tinkerglass.phone.core

import java.util.Locale

/** User-visible number formatting. No dashes as placeholders: an unknown value reads "n/a". */
object Fmt {
    const val NA = "n/a"

    fun kbit(kbit: Int?): String = if (kbit == null || kbit < 0) NA else "$kbit kbit/s"

    fun ms(ms: Double?): String = when {
        ms == null || ms.isNaN() || ms < 0 -> NA
        ms < 10 -> String.format(Locale.ROOT, "%.1f ms", ms)
        else -> String.format(Locale.ROOT, "%.0f ms", ms)
    }

    fun resolution(w: Int?, h: Int?): String = if (w == null || h == null || w <= 0 || h <= 0) NA else "${w}x$h"

    fun codec(codec: String?): String = when (codec?.lowercase(Locale.ROOT)) {
        "h264", "avc", "video/avc" -> "H.264"
        "hevc", "h265", "video/hevc" -> "HEVC"
        null, "" -> NA
        else -> codec
    }

    fun dbm(rssi: Int?): String = if (rssi == null) NA else "$rssi dBm"

    fun band(band: String?): String = when (band) {
        null, "" -> NA
        "2.4", "5", "6" -> "$band GHz"
        else -> band
    }

    fun uptime(seconds: Long?): String {
        if (seconds == null || seconds < 0) return NA
        val h = seconds / 3600
        val m = seconds % 3600 / 60
        return when {
            h > 0 -> "${h} h ${m} min"
            m > 0 -> "${m} min ${seconds % 60} s"
            else -> "$seconds s"
        }
    }

    /** "p50 43 ms, p95 131 ms", or "measuring" until the clock sync and the first frames have joined. */
    fun latency(s: Summary?): String =
        if (s == null || s.n == 0) "measuring" else "p50 ${ms(s.p50)}, p95 ${ms(s.p95)}"
}
