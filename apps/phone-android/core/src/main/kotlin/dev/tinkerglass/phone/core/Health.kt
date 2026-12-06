package dev.tinkerglass.phone.core

class Row(val label: String, val value: String)

/** The overlay's stream-health rows, from the meter, the codec seen on the wire and the latency series. */
object Health {
    fun rows(s: Snapshot, hevc: Boolean?, latency: Summary?): List<Row> = listOf(
        Row("Codec", Fmt.codec(when (hevc) { true -> "hevc"; false -> "h264"; null -> null })),
        Row("Resolution", Fmt.resolution(s.width, s.height)),
        Row("Frame rate", "${s.outFps} fps shown, ${s.inFps} in"),
        Row("Bitrate", Fmt.kbit(s.kbps)),
        Row("Dropped", "${s.droppedTotal} (queue ${s.queue})"),
        Row("Decode", Fmt.ms(s.decodeMs)),
        Row("Latency", Fmt.latency(latency)),
    )
}
