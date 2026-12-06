package dev.tinkerglass.phone.core

import org.junit.Assert.*
import org.junit.Test

class SignalTest {
    @Test fun barsAtTheEdges() {
        assertEquals(4, Signal.bars(-30))
        assertEquals(4, Signal.bars(-55))
        assertEquals(3, Signal.bars(-56))
        assertEquals(3, Signal.bars(-62))
        assertEquals(2, Signal.bars(-63))
        assertEquals(2, Signal.bars(-70))
        assertEquals(1, Signal.bars(-71))
        assertEquals(1, Signal.bars(-80))
        assertEquals(0, Signal.bars(-81))
        assertEquals(0, Signal.bars(null))
    }

    @Test fun warningIsBelowMinus70() {
        assertFalse(Signal.isWeak(-70))
        assertTrue(Signal.isWeak(-71))
        assertFalse(Signal.isWeak(null))
        assertNull(Signal.warning("Goggles", -70))
        assertTrue(Signal.warning("Goggles", -75)!!.startsWith("Goggles Wi-Fi is weak (-75 dBm)"))
        assertNull(Signal.warning("Goggles", null))
    }

    @Test fun placeholderReadingsAreNotSignals() {
        assertNull(Signal.valid(-127))
        assertNull(Signal.valid(0))
        assertNull(Signal.valid(Int.MAX_VALUE))
        assertNull(Signal.valid(null))
        assertEquals(-60, Signal.valid(-60))
    }
}
