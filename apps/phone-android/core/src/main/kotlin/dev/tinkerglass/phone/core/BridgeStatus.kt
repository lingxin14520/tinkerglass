package dev.tinkerglass.phone.core

/** The goggles' Wi-Fi as `network signal` reports it; every number is null when not known. */
class WifiStatus(
    val mode: String?,
    val band: String?,
    val rssiDbm: Int?,
    val linkMbps: Int?,
    val signalError: String?,
)

/** The fields the app shows from schema 1 of the bridge's `GET /status` (mods/screencast/README.md); fields are only ever added. */
class BridgeStatus(
    val version: String?,
    val uptimeS: Long?,
    val source: String?,
    val sources: List<String>,
    val codec: String?,
    val wifi: WifiStatus?,
    /** What the source delivered over the last second while our encoder streams; null otherwise. */
    val sourceFps: Int? = null,
    /** Our encoder's frame rate and bitrate in effect (settings plus POST /control); null from bridges without control. */
    val enc: EncSettings? = null,
    /** The bridge serves POST /control. */
    val control: Boolean = false,
    /** The kind of link the `network` mod brought up ("wifi"); null from bridges that do not report it. */
    val link: String? = null,
) {
    companion object {
        /** Null when [text] is not a schema 1 or later status object. */
        fun parse(text: String): BridgeStatus? {
            val root = try {
                Json.parse(text)
            } catch (_: Json.ParseException) {
                return null
            } as? Map<*, *> ?: return null
            val schema = int(root["schema"]) ?: return null
            if (schema < 1) return null
            val wifiObj = root["wifi"] as? Map<*, *>
            val wifi = wifiObj?.let {
                WifiStatus(str(it["mode"]), band(it["band"]), int(it["rssi_dbm"]), int(it["link_mbps"]), str(it["signal_error"]))
            }
            return BridgeStatus(
                str(root["version"]), long(root["uptime_s"]), str(root["source"]),
                (root["sources"] as? List<*>)?.mapNotNull { str(it) } ?: emptyList(),
                str(root["codec"]), wifi, int(root["source_fps"]),
                enc(int(root["enc_fps"]), int(root["enc_mbit"])), root["control"] == true, str(wifiObj?.get("link")),
            )
        }

        private fun enc(fps: Int?, mbit: Int?): EncSettings? =
            if (fps != null && mbit != null && fps in EncSettings.FPS_MIN..EncSettings.FPS_MAX && mbit in EncSettings.MBIT_MIN..EncSettings.MBIT_MAX) EncSettings(fps, mbit) else null

        private fun str(v: Any?): String? = v as? String

        private fun long(v: Any?): Long? = (v as? Double)?.toLong()

        private fun int(v: Any?): Int? = (v as? Double)?.toInt()

        /** The band is a string ("5") or a number (5, 2.4) depending on the bridge's version. */
        private fun band(v: Any?): String? = when (v) {
            is String -> v
            is Double -> if (v == Math.floor(v)) v.toLong().toString() else v.toString()
            else -> null
        }
    }
}
