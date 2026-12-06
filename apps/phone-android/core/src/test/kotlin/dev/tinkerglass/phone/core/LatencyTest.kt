package dev.tinkerglass.phone.core

import org.junit.Assert.*
import org.junit.Test

class LatencyTest {
    @Test fun clockSyncPicksTheShortestRoundTrip() {
        val c = ClockSync()
        assertNull(c.offsetUs())
        c.add(1_000, 507_000, 13_000)
        c.add(2_000, 504_500, 7_000)
        c.add(3_000, 553_000, 63_000)
        assertEquals(500_000L, c.offsetUs())
        assertEquals(5_000L, c.minRttUs())
    }

    @Test fun seriesPercentilesAndWindow() {
        val s = Series(10_000_000_000L)
        for (i in 1..100) s.add(i * 1_000_000L, i.toDouble())
        val sum = s.summary(100_000_000L)
        assertEquals(100, sum.n)
        assertEquals(1.0, sum.min, 0.0)
        assertEquals(50.5, sum.p50, 1e-9)
        assertEquals(95.05, sum.p95, 1e-9)
        assertEquals(0, s.summary(20_000_000_000L).n)
    }

    @Test fun probeStagesAddUp() {
        val sync = ClockSync()
        sync.add(0, 1_000_000 + 4_000, 8_000)
        val offset = sync.offsetUs()!!
        assertEquals(1_000_000L, offset)
        val p = LatencyProbe(sync)
        val tap = 5_000_000L
        val done = tap + 14_000
        val send = done + 1_000
        val arrivalUs = send - offset + 3_000
        val outUs = arrivalUs + 12_000
        p.onStamp(tap, tap, done, send)
        p.onOut(tap, outUs * 1000, arrivalUs * 1000)
        val now = outUs * 1000
        assertEquals(14.0, p.encode.summary(now).p50, 1e-6)
        assertEquals(1.0, p.wait.summary(now).p50, 1e-6)
        assertEquals(3.0, p.network.summary(now).p50, 1e-6)
        assertEquals(12.0, p.decode.summary(now).p50, 1e-6)
        assertEquals(30.0, p.total.summary(now).p50, 1e-6)
        assertEquals(18.0, p.toPhone.summary(now).p50, 1e-6)
    }

    @Test fun httpStampsUnwrapTheMillisecondCounter() {
        val period = (1L shl 32) * 1000
        assertEquals(period + 5_000, LatencyProbe.unwrap(5_000, period + 9_000))
        assertEquals(5_000L, LatencyProbe.unwrap(5_000, 20_000))
        assertEquals(period - 3_000, LatencyProbe.unwrap(period - 3_000, period - 1))
        val sync = ClockSync()
        sync.add(0, 500_000, 0)
        val p = LatencyProbe(sync)
        val pts = 7_000_000L
        val arrivalUs = pts - 500_000 + 20_000
        p.onOut(pts, (arrivalUs + 10_000) * 1000, arrivalUs * 1000)
        p.onPts(pts)
        assertEquals(30.0, p.total.summary((arrivalUs + 10_000) * 1000).p50, 1e-6)
        assertEquals(0, p.encode.summary((arrivalUs + 10_000) * 1000).n)
    }
}
