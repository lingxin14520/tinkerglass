package dev.tinkerglass.phone.core

/** Maps a Wi-Fi RSSI in dBm to bars. At or above [WARN_DBM] the link is fine; below it video starts to stall. */
object Signal {
    const val WARN_DBM = -70
    const val MAX_BARS = 4

    fun bars(rssiDbm: Int?): Int = when {
        rssiDbm == null -> 0
        rssiDbm >= -55 -> 4
        rssiDbm >= -62 -> 3
        rssiDbm >= WARN_DBM -> 2
        rssiDbm >= -80 -> 1
        else -> 0
    }

    fun isWeak(rssiDbm: Int?): Boolean = rssiDbm != null && rssiDbm < WARN_DBM

    /** Android reports -127 or 0x7fffffff style placeholders when it has no reading. */
    fun valid(rssiDbm: Int?): Int? = if (rssiDbm == null || rssiDbm >= 0 || rssiDbm < -120) null else rssiDbm

    /** One line for the overlay, or null when the stream is fine. */
    fun warning(who: String, rssiDbm: Int?): String? =
        if (isWeak(rssiDbm)) "$who Wi-Fi is weak ($rssiDbm dBm). Move closer or switch band; video may stall." else null
}
