package dev.tinkerglass.phone.core

object LowLatency {
    const val MAX_TRY = 5

    private val qualcomm = listOf("omx.qcom", "c2.qti")
    private val kirin = listOf("omx.hisi", "c2.hisi")
    private val exynos = listOf("omx.exynos", "c2.exynos")
    private val amlogic = listOf("omx.amlogic", "c2.amlogic")
    private val mediatek = listOf("omx.mtk", "c2.mtk")
    private val tegra = listOf("omx.nvidia", "c2.nvidia")

    fun isSoftware(decoder: String): Boolean {
        val n = decoder.lowercase()
        return n.startsWith("omx.google") || n.startsWith("c2.android") || n.startsWith("omx.ffmpeg") ||
            n.contains(".sw.") || n.endsWith(".sw") || n.contains("swdec")
    }

    fun vendorOf(decoder: String): String {
        val n = decoder.lowercase()
        return when {
            qualcomm.any { n.startsWith(it) } -> "qti"
            kirin.any { n.startsWith(it) } -> "hisi"
            exynos.any { n.startsWith(it) } -> "exynos"
            amlogic.any { n.startsWith(it) } -> "amlogic"
            mediatek.any { n.startsWith(it) } -> "mtk"
            tegra.any { n.startsWith(it) } -> "tegra"
            else -> "other"
        }
    }

    fun rank(decoder: String): Int {
        val n = decoder.lowercase()
        return when {
            isSoftware(n) -> 9
            n.contains("low_latency") -> 0
            n.startsWith("c2.") -> 1
            else -> 2
        }
    }

    fun options(decoder: String, sdk: Int, tryNumber: Int, featureLowLatency: Boolean, manufacturer: String): Map<String, Int> {
        val out = LinkedHashMap<String, Int>()
        if (tryNumber < 1) {
            out["low-latency"] = 1
            if (featureLowLatency) return out
        }
        val vendor = vendorOf(decoder)
        if (tryNumber < 2 && (!manufacturer.equals("xiaomi", ignoreCase = true) || sdk > 23)) {
            out["vdec-lowlatency"] = 1
        }
        if (tryNumber < 3) {
            if (sdk >= 23) {
                if (vendor == "qti") out["operating-rate"] = Short.MAX_VALUE.toInt() else out["priority"] = 0
            }
        }
        if (sdk >= 26) {
            when (vendor) {
                "qti" -> {
                    if (tryNumber < 4) out["vendor.qti-ext-dec-picture-order.enable"] = 1
                    if (tryNumber < 5) out["vendor.qti-ext-dec-low-latency.enable"] = 1
                }
                "hisi" -> if (tryNumber < 4) {
                    out["vendor.hisi-ext-low-latency-video-dec.video-scene-for-low-latency-req"] = 1
                    out["vendor.hisi-ext-low-latency-video-dec.video-scene-for-low-latency-rdy"] = -1
                }
                "exynos" -> if (tryNumber < 4) out["vendor.rtc-ext-dec-low-latency.enable"] = 1
                "amlogic" -> if (tryNumber < 4) out["vendor.low-latency.enable"] = 1
            }
        }
        return out
    }
}
