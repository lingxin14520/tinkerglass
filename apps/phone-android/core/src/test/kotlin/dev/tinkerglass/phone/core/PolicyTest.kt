package dev.tinkerglass.phone.core

import org.junit.Assert.*
import org.junit.Test

class PolicyTest {
    @Test fun waitsForKeyAtStart() {
        val q = AuQueue(3)
        assertEquals(1, q.push(Fixtures.au(false)))
        assertEquals(0, q.depth())
        assertEquals(0, q.push(Fixtures.au(true)))
        assertEquals(0, q.push(Fixtures.au(false)))
        assertEquals(2, q.depth())
        assertTrue(q.poll()!!.key)
        assertFalse(q.poll()!!.key)
        assertNull(q.poll())
    }

    @Test fun keySupersedesQueuedFrames() {
        val q = AuQueue(10)
        q.push(Fixtures.au(true))
        q.push(Fixtures.au(false))
        q.push(Fixtures.au(false))
        assertEquals(3, q.push(Fixtures.au(true)))
        assertEquals(1, q.depth())
        assertTrue(q.poll()!!.key)
    }

    @Test fun overflowDropsToNextKey() {
        val q = AuQueue(2)
        q.push(Fixtures.au(true))
        q.push(Fixtures.au(false))
        assertEquals(3, q.push(Fixtures.au(false)))
        assertEquals(0, q.depth())
        assertTrue(q.waitingForKey())
        assertEquals(1, q.push(Fixtures.au(false)))
        assertEquals(0, q.push(Fixtures.au(true)))
        assertFalse(q.waitingForKey())
        assertEquals(1, q.depth())
    }

    @Test fun resetWaitsForKey() {
        val q = AuQueue(2)
        q.push(Fixtures.au(true))
        q.reset()
        assertEquals(0, q.depth())
        assertTrue(q.waitingForKey())
    }

    @Test fun qualcommLadder() {
        val n = "c2.qti.avc.decoder"
        assertEquals(mapOf("low-latency" to 1), LowLatency.options(n, 33, 0, true, "google"))
        val t0 = LowLatency.options(n, 33, 0, false, "google")
        assertEquals(1, t0["low-latency"])
        assertEquals(1, t0["vdec-lowlatency"])
        assertEquals(Short.MAX_VALUE.toInt(), t0["operating-rate"])
        assertNull(t0["priority"])
        assertEquals(1, t0["vendor.qti-ext-dec-picture-order.enable"])
        assertEquals(1, t0["vendor.qti-ext-dec-low-latency.enable"])
        val t4 = LowLatency.options(n, 33, 4, false, "google")
        assertEquals(setOf("vendor.qti-ext-dec-low-latency.enable"), t4.keys)
        assertTrue(LowLatency.options(n, 33, 5, false, "google").isEmpty())
    }

    @Test fun otherVendors() {
        assertEquals("mtk", LowLatency.vendorOf("c2.mtk.avc.decoder"))
        assertEquals("tegra", LowLatency.vendorOf("OMX.Nvidia.h264.decode"))
        assertEquals("exynos", LowLatency.vendorOf("c2.exynos.h264.decoder"))
        val mtk = LowLatency.options("c2.mtk.avc.decoder", 33, 0, false, "oppo")
        assertEquals(setOf("low-latency", "vdec-lowlatency", "priority"), mtk.keys)
        val hisi = LowLatency.options("OMX.hisi.video.decoder.avc", 29, 0, false, "huawei")
        assertEquals(-1, hisi["vendor.hisi-ext-low-latency-video-dec.video-scene-for-low-latency-rdy"])
        assertEquals(1, LowLatency.options("c2.exynos.h264.decoder", 30, 3, false, "samsung")["vendor.rtc-ext-dec-low-latency.enable"])
        val old = LowLatency.options("c2.qti.avc.decoder", 23, 0, false, "xiaomi")
        assertNull(old["vdec-lowlatency"])
        assertNull(old["vendor.qti-ext-dec-low-latency.enable"])
        assertEquals(Short.MAX_VALUE.toInt(), old["operating-rate"])
    }

    @Test fun decoderRanking() {
        val names = listOf("c2.android.avc.decoder", "OMX.qcom.video.decoder.avc", "c2.qti.avc.decoder.low_latency", "c2.qti.avc.decoder")
        assertEquals(
            listOf("c2.qti.avc.decoder.low_latency", "c2.qti.avc.decoder", "OMX.qcom.video.decoder.avc", "c2.android.avc.decoder"),
            names.sortedBy { LowLatency.rank(it) },
        )
        assertTrue(LowLatency.isSoftware("OMX.google.h264.decoder"))
        assertFalse(LowLatency.isSoftware("c2.qti.avc.decoder"))
    }

    @Test fun discoveryParse() {
        val b = "TGD! 192.168.4.1 47800\n".toByteArray()
        val f = Discovery.parse(b, b.size)!!
        assertEquals("192.168.4.1", f.host)
        assertEquals(47800, f.port)
        for (bad in listOf("TGD? 1.2.3.4 1", "TGD! 1.2.3 47800", "TGD! 1.2.3.400 47800", "TGD! 1.2.3.4 0", "TGD! 1.2.3.4 x", "")) {
            assertNull(bad, Discovery.parse(bad.toByteArray(), bad.length))
        }
    }

    @Test fun sweepOrderNearestFirst() {
        val ip = Discovery.parseIp("192.168.1.100")!!
        val mask = Discovery.parseIp("255.255.255.0")!!
        val s = Discovery.sweep(ip, mask)
        assertEquals(253, s.size)
        assertEquals(setOf("192.168.1.99", "192.168.1.101"), setOf(Discovery.ipToString(s[0]), Discovery.ipToString(s[1])))
        assertFalse(s.contains(ip))
        assertFalse(s.contains(Discovery.parseIp("192.168.1.255")!!))
        assertEquals("192.168.1.255", Discovery.ipToString(Discovery.broadcast(ip, mask)))
    }

    @Test fun sweepCapsAt1024() {
        val ip = Discovery.parseIp("10.1.2.3")!!
        val s = Discovery.sweep(ip, Discovery.parseIp("255.255.0.0")!!)
        assertEquals(1021, s.size)
        assertTrue(s.all { Discovery.ipToString(it).startsWith("10.1.") })
    }

    @Test fun meterWindowing() {
        val m = Meter()
        val sec = 1_000_000_000L
        for (i in 0 until 50) {
            m.frameIn(sec + i * 20_000_000L, 2500)
            m.frameOut(sec + i * 20_000_000L, 8_000_000L)
        }
        m.dropped(sec + 500_000_000L, 3)
        val s = m.snapshot(2 * sec + 1)
        assertEquals(50, s.inFps)
        assertEquals(50, s.outFps)
        assertEquals(3, s.dropped)
        assertEquals(8.0, s.decodeMs, 0.01)
        assertEquals(1000, s.kbps)
        m.state("streaming")
        m.size(1920, 1080)
        assertTrue(m.snapshot(2 * sec + 2).text().startsWith("streaming  1920x1080"))
    }
}
