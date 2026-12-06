package dev.tinkerglass.phone.core

class Decoder(val name: String, val hardware: Boolean)

/** The decoders this phone has for the two codecs the goggles send (filled from MediaCodecList by the app). */
class CodecSupport(val avc: List<Decoder>, val hevc: List<Decoder>) {
    val decodesHevc: Boolean get() = hevc.isNotEmpty()

    fun decodes(source: Source): Boolean = when (source.mime) {
        MIME_HEVC -> decodesHevc
        MIME_AVC -> avc.isNotEmpty()
        else -> true
    }

    /** The source actually requested: without an HEVC decoder everything falls back to DJI's H.264 liveview. */
    fun effective(source: Source): Source = if (!decodesHevc && source != Source.LIVEVIEW) Source.LIVEVIEW else source

    /** Why [source] is not played as chosen, or null when it is. */
    fun fallbackNote(source: Source): String? = when {
        decodesHevc || source == Source.LIVEVIEW -> null
        source == Source.AUTO -> "This phone has no HEVC decoder, so Auto asks for the H.264 liveview. " +
            "The goggles' HEVC sources are unavailable."
        else -> "This phone has no HEVC decoder, so it plays the H.264 liveview instead of ${source.label}."
    }

    fun summary(codec: String, list: List<Decoder>): String =
        if (list.isEmpty()) "$codec: no decoder" else {
            val hw = list.firstOrNull { it.hardware }
            "$codec: " + if (hw != null) "hardware (${hw.name})" else "software only (${list.first().name})"
        }

    fun lines(): List<String> = listOf(summary("H.264", avc), summary("HEVC", hevc))
}
