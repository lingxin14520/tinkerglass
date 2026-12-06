package dev.tinkerglass.phone.core

import org.junit.Assert.*
import org.junit.Test

class HostsTest {
    @Test fun parse() {
        val a = Endpoint.parse(" 192.168.4.1 ").endpoint!!
        assertEquals("192.168.4.1", a.host)
        assertNull(a.port)
        val b = Endpoint.parse("goggles.local:47802").endpoint!!
        assertEquals(47802, b.port)
        assertEquals("goggles.local:47802", b.text())
    }

    @Test fun parseErrorsAreSentences() {
        for (bad in listOf("", "  ", "a b", "http://x", ":47800", "host:", "host:0", "host:70000", "host:abc")) {
            val p = Endpoint.parse(bad)
            assertNull(bad, p.endpoint)
            assertTrue(bad, p.error!!.length > 10)
        }
    }

    @Test fun ports() {
        val plain = Endpoint("h", null)
        assertEquals(47800, plain.portFor(StreamPlan.of(Source.AUTO, false), false))
        assertEquals(47802, plain.portFor(StreamPlan.of(Source.HEVC, false), false))
        assertEquals(47802, plain.portFor(StreamPlan.of(Source.AUTO, true), true))
        val custom = Endpoint("h", 9000)
        assertEquals(9000, custom.portFor(StreamPlan.of(Source.AUTO, false), false))
        assertEquals(47802, custom.portFor(StreamPlan.of(Source.HEVC, false), false))
        assertEquals(47802, custom.statusPort(false))
        assertEquals(9000, custom.statusPort(true))
    }

    @Test fun recentHostsMostRecentFirstNoDuplicates() {
        var l = emptyList<String>()
        for (h in listOf("a", "b", "c", "a", "d", "e", "f", "g")) l = RecentHosts.add(l, h)
        assertEquals(listOf("g", "f", "e", "d", "a", "c"), l)
        assertEquals(l, RecentHosts.add(l, "  "))
        assertEquals(listOf("g", "f", "e", "d", "c"), RecentHosts.remove(l, "a"))
    }

    @Test fun recentHostsEncoding() {
        val l = listOf("192.168.4.1", "10.0.0.5:47802")
        assertEquals(l, RecentHosts.decode(RecentHosts.encode(l)))
        assertEquals(emptyList<String>(), RecentHosts.decode(null))
        assertEquals(listOf("a"), RecentHosts.decode("a\n\n a \n"))
    }
}
