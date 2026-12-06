package dev.tinkerglass.phone.core

import org.junit.Assert.*
import org.junit.Test

class FormatTest {
    @Test fun bitrate() {
        assertEquals("7420 kbit/s", Fmt.kbit(7420))
        assertEquals("n/a", Fmt.kbit(null))
    }

    @Test fun milliseconds() {
        assertEquals("3.4 ms", Fmt.ms(3.44))
        assertEquals("43 ms", Fmt.ms(43.2))
        assertEquals("n/a", Fmt.ms(null))
        assertEquals("n/a", Fmt.ms(Double.NaN))
        assertEquals("n/a", Fmt.ms(-1.0))
    }

    @Test fun picture() {
        assertEquals("1920x1080", Fmt.resolution(1920, 1080))
        assertEquals("n/a", Fmt.resolution(0, 0))
        assertEquals("n/a", Fmt.resolution(null, 1080))
        assertEquals("H.264", Fmt.codec("h264"))
        assertEquals("HEVC", Fmt.codec("hevc"))
        assertEquals("HEVC", Fmt.codec("video/hevc"))
        assertEquals("n/a", Fmt.codec(null))
    }

    @Test fun wifi() {
        assertEquals("-58 dBm", Fmt.dbm(-58))
        assertEquals("n/a", Fmt.dbm(null))
        assertEquals("5 GHz", Fmt.band("5"))
        assertEquals("2.4 GHz", Fmt.band("2.4"))
        assertEquals("n/a", Fmt.band(null))
    }

    @Test fun uptime() {
        assertEquals("42 s", Fmt.uptime(42))
        assertEquals("5 min 55 s", Fmt.uptime(355))
        assertEquals("2 h 0 min", Fmt.uptime(7200))
        assertEquals("n/a", Fmt.uptime(null))
    }

    @Test fun latency() {
        assertEquals("measuring", Fmt.latency(null))
        assertEquals("measuring", Fmt.latency(Summary(0, 0.0, 0.0, 0.0, 0.0, 0.0)))
        assertEquals("p50 43 ms, p95 131 ms", Fmt.latency(Summary(10, 30.0, 43.2, 131.4, 190.0, 50.0)))
    }

    @Test fun healthRows() {
        val snap = Snapshot(50, 49, 8000, 1, 2, 13.8, 0.0, 0.0, 1920, 1080, "streaming", 7)
        val rows = Health.rows(snap, true, Summary(5, 1.0, 40.0, 90.0, 100.0, 50.0)).associate { it.label to it.value }
        assertEquals("HEVC", rows["Codec"])
        assertEquals("1920x1080", rows["Resolution"])
        assertEquals("49 fps shown, 50 in", rows["Frame rate"])
        assertEquals("8000 kbit/s", rows["Bitrate"])
        assertEquals("7 (queue 2)", rows["Dropped"])
        assertEquals("14 ms", rows["Decode"])
        assertEquals("p50 40 ms, p95 90 ms", rows["Latency"])
        assertEquals("n/a", Health.rows(snap, null, null).first { it.label == "Codec" }.value)
    }

    @Test fun noDashesInUserText() {
        val all = listOf(
            Fmt.kbit(null), Fmt.uptime(null), Fmt.latency(null), Problems.NO_WIFI, Signal.warning("Phone", -80) ?: "",
        ) + Source.entries.flatMap { listOf(it.label, it.detail) } +
            CodecSupport(emptyList(), emptyList()).lines() +
            listOf("connection refused", "timed out", "bridge: x", "no data for 3 s", "closed by the goggles", "", "no HEVC decoder")
                .flatMap { s -> listOf(false, true).map { w -> Problems.explain(s, "a:1", w) } }
                .flatMap { listOf(it.title, it.hint ?: "") }
        for (t in all) assertFalse("em or en dash in: $t", t.contains('\u2014') || t.contains('\u2013'))
    }
}
