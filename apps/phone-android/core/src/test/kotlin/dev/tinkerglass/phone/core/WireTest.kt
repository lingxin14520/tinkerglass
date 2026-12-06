package dev.tinkerglass.phone.core

import org.junit.Assert.*
import org.junit.Test
import java.nio.ByteBuffer

class WireTest {
    private fun feed(r: Reader, data: ByteArray, chunk: Int): List<Incoming> {
        val out = ArrayList<Incoming>()
        var i = 0
        while (i < data.size) {
            val n = minOf(chunk, data.size - i)
            r.push(data, i, n, out)
            i += n
        }
        return out
    }

    @Test fun helloLayout() {
        val h = Wire.hello(0x01020304)
        assertEquals(28, h.size)
        val b = ByteBuffer.wrap(h)
        assertEquals(24, b.getInt())
        assertEquals("HELO", String(h, 4, 4))
        b.position(8)
        assertEquals(5, b.getInt())
        assertEquals(0x01020304, b.getInt())
        assertEquals(Wire.PIXFMT_HEVC, b.getInt())
        assertEquals(0, b.getInt())
        assertEquals(0, b.getInt())
    }

    @Test fun pingAndQuit() {
        val p = Wire.ping(0x1122334455667788)
        assertEquals(16, p.size)
        assertEquals(0x1122334455667788, ByteBuffer.wrap(p, 8, 8).getLong())
        assertArrayEquals(byteArrayOf(0, 0, 0, 4, 'Q'.code.toByte(), 'U'.code.toByte(), 'I'.code.toByte(), 'T'.code.toByte()), Wire.quit())
    }

    @Test fun skipsStaleBytesAndParsesAllRecords() {
        val au = Fixtures.idr()
        val stale = Fixtures.info(99) + Fixtures.fram(1, 1, au) + byteArrayOf(1, 2, 3)
        val data = stale + Fixtures.info(1234) + Fixtures.fram(1000, 7, au) + Fixtures.pong(5, 6) + Fixtures.stat() +
            Wire.record("DONE", "bye".toByteArray())
        for (chunk in listOf(1, 3, 7, 64, 100000)) {
            val r = Reader(1234)
            val ev = feed(r, data, chunk)
            assertEquals("chunk $chunk", 5, ev.size)
            val info = (ev[0] as Incoming.InfoRec).info
            assertEquals(1920, info.w)
            assertEquals(50, info.fps)
            val f = ev[1] as Incoming.Frame
            assertEquals(1000, f.ptsUs)
            assertEquals(7, f.seq)
            assertArrayEquals(au, f.data)
            val pong = ev[2] as Incoming.Pong
            assertEquals(5, pong.pcUs)
            assertEquals(6, pong.deviceUs)
            val st = (ev[3] as Incoming.StatRec).stat
            assertEquals(1000, st.intervalMs)
            assertEquals(40, st.queue)
            assertEquals(1234, st.lagUs)
            assertEquals(5678, st.writeMaxUs)
            assertEquals("bye", (ev[4] as Incoming.Done).reason)
            assertEquals(stale.size.toLong(), r.skipped)
        }
    }

    @Test fun bogusLengthThrows() {
        val r = Reader(1)
        val data = Fixtures.info(1) + byteArrayOf(0x7f, 0, 0, 0, 'F'.code.toByte(), 'R'.code.toByte(), 'A'.code.toByte(), 'M'.code.toByte())
        try {
            feed(r, data, 100)
            fail()
        } catch (_: WireException) {
        }
    }

    @Test fun bigFrameAcrossGrowth() {
        val au = Fixtures.idr(400_000)
        val r = Reader(5)
        val ev = feed(r, Fixtures.info(5) + Fixtures.fram(1, 1, au) + Fixtures.fram(2, 2, Fixtures.pframe()), 4096)
        assertEquals(3, ev.size)
        assertArrayEquals(au, (ev[1] as Incoming.Frame).data)
    }

    @Test fun httpRecords() {
        val head = "HTTP/1.1 200 OK\r\nContent-Type: video/x-h264\r\n\r\n".toByteArray()
        val a = Fixtures.idr()
        val b = Fixtures.pframe()
        fun rec(au: ByteArray, key: Int, ms: Int) = ByteBuffer.allocate(9 + au.size).putInt(au.size).put(key.toByte()).putInt(ms).put(au).array()
        val data = head + rec(a, 1, 40) + rec(b, 0, 60)
        for (chunk in listOf(1, 5, 1000)) {
            val r = HttpAuReader()
            val out = ArrayList<Incoming.Frame>()
            var i = 0
            while (i < data.size) {
                val n = minOf(chunk, data.size - i)
                r.push(data, i, n, out)
                i += n
            }
            assertEquals(2, out.size)
            assertEquals(40_000, out[0].ptsUs)
            assertArrayEquals(a, out[0].data)
            assertArrayEquals(b, out[1].data)
        }
    }

    @Test fun httpRecordsCarryTheCodec() {
        val head = "HTTP/1.1 200 OK\r\n\r\n".toByteArray()
        fun rec(au: ByteArray, flags: Int, ms: Int) = ByteBuffer.allocate(9 + au.size).putInt(au.size).put(flags.toByte()).putInt(ms).put(au).array()
        val r = HttpAuReader()
        val out = ArrayList<Incoming.Frame>()
        val data = head + rec(Fixtures.hevcIdr(), 3, 40) + rec(Fixtures.hevcP(), 2, 60) + rec(Fixtures.pframe(), 0, 80)
        r.push(data, 0, data.size, out)
        assertEquals(listOf(true, true, false), out.map { it.hevc })
    }

    @Test fun stampRecordsArrive() {
        val stmp = Wire.record("STMP", ByteBuffer.allocate(28).putInt(7).putLong(1_000).putLong(15_000).putLong(16_000).array())
        val ev = feed(Reader(5), Fixtures.info(5) + stmp + Fixtures.fram(1_000, 7, Fixtures.idr()), 9)
        val s = ev[1] as Incoming.Stamp
        assertEquals(listOf(7L, 1_000L, 15_000L, 16_000L), listOf(s.seq, s.tapUs, s.doneUs, s.sendUs))
        assertTrue(ev[2] is Incoming.Frame)
    }

    @Test fun httpErrorStatus() {
        try {
            HttpAuReader().push("HTTP/1.1 404 Not Found\r\n\r\n".toByteArray().let { it }, 0, 26, ArrayList())
            fail()
        } catch (_: WireException) {
        }
    }
}
