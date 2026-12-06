package dev.tinkerglass.phone.core

import org.junit.Assert.*
import org.junit.Test
import java.net.ServerSocket
import java.nio.ByteBuffer

class SourceTest {
    private val both = CodecSupport(listOf(Decoder("c2.avc", true)), listOf(Decoder("c2.hevc", true)))
    private val avcOnly = CodecSupport(listOf(Decoder("OMX.google.h264.decoder", false)), emptyList())
    private val noop = object : StreamListener {
        override fun onState(state: String) {}
        override fun onInfo(info: Info) {}
        override fun onAu(au: Au) {}
        override fun onStat(stat: Stat) {}
        override fun onRtt(ms: Double) {}
    }

    @Test fun idsRoundTrip() {
        for (s in Source.entries) assertEquals(s, Source.fromPref(Source.pref(s)))
        assertEquals(Source.AUTO, Source.fromPref(null))
        assertEquals(Source.AUTO, Source.fromPref("bogus"))
        assertEquals(listOf("liveview", "hevc"), Source.entries.mapNotNull { it.id })
    }

    @Test fun planOverTcp() {
        val auto = StreamPlan.of(Source.AUTO, false)
        assertFalse(auto.http)
        assertEquals(3, auto.pixfmt)
        assertEquals("", auto.query)
        val lv = StreamPlan.of(Source.LIVEVIEW, false)
        assertFalse(lv.http)
        assertEquals(1, lv.pixfmt)
    }

    @Test fun hevcSourceForcesHttp() {
        val p = StreamPlan.of(Source.HEVC, false)
        assertTrue(p.http)
        assertEquals("?source=hevc", p.query)
        assertEquals("?source=liveview", StreamPlan.of(Source.LIVEVIEW, true).query)
        assertEquals("", StreamPlan.of(Source.AUTO, true).query)
    }

    @Test fun fallbackWithoutHevc() {
        assertEquals(Source.LIVEVIEW, avcOnly.effective(Source.AUTO))
        assertEquals(Source.LIVEVIEW, avcOnly.effective(Source.HEVC))
        assertEquals(Source.HEVC, both.effective(Source.HEVC))
        assertEquals(Source.AUTO, both.effective(Source.AUTO))
        assertFalse(avcOnly.decodes(Source.HEVC))
        assertTrue(avcOnly.decodes(Source.LIVEVIEW))
        assertTrue(avcOnly.decodes(Source.AUTO))
        assertNull(both.fallbackNote(Source.HEVC))
        assertNull(avcOnly.fallbackNote(Source.LIVEVIEW))
        assertTrue(avcOnly.fallbackNote(Source.AUTO)!!.contains("H.264 liveview"))
        assertTrue(avcOnly.fallbackNote(Source.HEVC)!!.contains("HEVC composite"))
    }

    @Test fun codecLines() {
        assertEquals(listOf("H.264: hardware (c2.avc)", "HEVC: hardware (c2.hevc)"), both.lines())
        assertEquals(listOf("H.264: software only (OMX.google.h264.decoder)", "HEVC: no decoder"), avcOnly.lines())
    }

    @Test fun streamerAsksForTheChosenSource() {
        ServerSocket(0).use { srv ->
            val got = java.util.concurrent.LinkedBlockingQueue<ByteArray>()
            val t = Thread {
                srv.accept().use { c ->
                    val b = ByteArray(64)
                    val n = c.getInputStream().read(b)
                    got.add(b.copyOf(n))
                }
            }
            t.start()
            val st = Streamer("127.0.0.1", srv.localPort, false, noop, source = Source.LIVEVIEW)
            st.start()
            val hello = got.poll(3, java.util.concurrent.TimeUnit.SECONDS)!!
            st.stop()
            assertEquals("HELO", String(hello, 4, 4))
            assertEquals(1, ByteBuffer.wrap(hello, 16, 4).int)
        }
    }

    @Test fun streamerGetsTheHttpQuery() {
        ServerSocket(0).use { srv ->
            val got = java.util.concurrent.LinkedBlockingQueue<String>()
            val t = Thread {
                srv.accept().use { c ->
                    val b = ByteArray(256)
                    val n = c.getInputStream().read(b)
                    got.add(String(b, 0, n))
                }
            }
            t.start()
            val st = Streamer("127.0.0.1", srv.localPort, true, noop, source = Source.HEVC)
            st.start()
            val req = got.poll(3, java.util.concurrent.TimeUnit.SECONDS)!!
            st.stop()
            assertTrue(req, req.startsWith("GET /stream?source=hevc HTTP/1.1"))
        }
    }
}
