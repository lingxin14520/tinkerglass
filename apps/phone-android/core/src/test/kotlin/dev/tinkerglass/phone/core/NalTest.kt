package dev.tinkerglass.phone.core

import org.junit.Assert.*
import org.junit.Test

class NalTest {
    @Test fun spsHigh1080() {
        val s = Nal.findSps(Fixtures.idr())!!
        assertEquals(100, s.profile)
        assertEquals(52, s.level)
        assertEquals(1920, s.width)
        assertEquals(1080, s.height)
    }

    @Test fun spsBaselineCropped() {
        val d = byteArrayOf(0, 0, 0, 1) + Fixtures.spsBaseline
        val s = Nal.findSps(d)!!
        assertEquals(66, s.profile)
        assertEquals(642, s.width)
        assertEquals(362, s.height)
    }

    @Test fun truncatedSpsIsNull() {
        val d = byteArrayOf(0, 0, 1) + Fixtures.sps1080.copyOf(8)
        assertNull(Nal.findSps(d))
    }

    @Test fun keyDetection() {
        assertTrue(Nal.isKey(Fixtures.idr()))
        assertFalse(Nal.isKey(Fixtures.pframe()))
        assertTrue(Nal.isKey(byteArrayOf(0, 0, 1, 0x65, 1, 2, 3)))
        assertFalse(Nal.isKey(byteArrayOf(1, 2, 3)))
        assertFalse(Nal.isKey(ByteArray(0)))
    }

    @Test fun hevcKeyAndSize() {
        assertTrue(Nal.isKeyHevc(Fixtures.hevcIdr()))
        assertFalse(Nal.isKeyHevc(Fixtures.hevcP()))
        assertTrue(Nal.isKeyHevc(byteArrayOf(0, 0, 1, 0x26, 1, 2, 3)))
        assertFalse(Nal.isKeyHevc(ByteArray(0)))
        val s = Nal.findHevcSps(Fixtures.hevcIdr())!!
        assertEquals(1920, s.width)
        assertEquals(1080, s.height)
        assertEquals(1, s.profile)
        assertEquals(150, s.level)
        assertNull(Nal.findHevcSps(Fixtures.hevcP()))
    }

    @Test fun nalBoundariesTrimTrailingZeros() {
        val d = byteArrayOf(0, 0, 0, 1, 0x09, 0x10, 0, 0, 0, 1, 0x41, 5, 6, 0, 0, 1, 0x06, 1)
        val got = ArrayList<Triple<Int, Int, Int>>()
        Nal.forEachNal(d) { t, s, e -> got.add(Triple(t, s, e)); true }
        assertEquals(listOf(Triple(9, 4, 6), Triple(1, 10, 13), Triple(6, 16, 18)), got)
    }
}
