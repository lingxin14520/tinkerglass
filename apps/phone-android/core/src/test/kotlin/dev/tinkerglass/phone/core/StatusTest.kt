package dev.tinkerglass.phone.core

import org.junit.Assert.*
import org.junit.Test

class StatusTest {
    private val idle = """{"schema":1,"version":"0.1.1","uptime_s":355,"source":"hevc","sources":["liveview","hevc"],"codec":"hevc","width":null,"height":null,"fps":null,"kbit_s":null,"target_kbit_s":8000,"drops":0,"stale_drops":0,"write_ms_max":0,"clients":0,"busy":false,"wifi":{"mode":null,"band":null,"channel":null,"rssi_dbm":null,"link_mbps":null,"signal_error":"no recent reading"},"https":47803}"""
    private val live = """{"schema":1,"version":"0.1.1","uptime_s":7200,"source":"liveview","sources":["liveview","hevc"],"codec":"h264","width":1920,"height":1080,"fps":50,"kbit_s":7420,"target_kbit_s":null,"drops":3,"stale_drops":1,"write_ms_max":12,"clients":1,"busy":true,"wifi":{"link":"wifi","mode":"join","band":"5","channel":36,"rssi_dbm":-58,"link_mbps":433,"signal_error":null},"https":0,"future_field":{"x":[1,2]}}"""

    @Test fun idleStatusKeepsNullsAsNull() {
        val s = BridgeStatus.parse(idle)!!
        assertEquals("0.1.1", s.version)
        assertEquals("hevc", s.source)
        assertEquals(listOf("liveview", "hevc"), s.sources)
        assertNull(s.link)
        assertNull(s.wifi!!.mode)
        assertNull(s.wifi!!.rssiDbm)
        assertEquals("no recent reading", s.wifi!!.signalError)
    }

    @Test fun liveStatusAndUnknownFieldsAreIgnored() {
        val s = BridgeStatus.parse(live)!!
        assertEquals("h264", s.codec)
        assertEquals("join", s.wifi!!.mode)
        assertEquals(-58, s.wifi!!.rssiDbm)
        assertEquals("5", s.wifi!!.band)
        assertEquals(433, s.wifi!!.linkMbps)
        assertEquals("wifi", s.link)
        assertEquals(7200L, s.uptimeS)
    }

    @Test fun bandMayBeANumber() {
        val s = BridgeStatus.parse("""{"schema":1,"wifi":{"band":2.4,"rssi_dbm":-71}}""")!!
        assertEquals("2.4", s.wifi!!.band)
        val t = BridgeStatus.parse("""{"schema":1,"wifi":{"band":5}}""")!!
        assertEquals("5", t.wifi!!.band)
    }

    @Test fun missingWifiIsNull() {
        assertNull(BridgeStatus.parse("""{"schema":1}""")!!.wifi)
    }

    @Test fun notStatusIsNull() {
        assertNull(BridgeStatus.parse(""))
        assertNull(BridgeStatus.parse("<html>"))
        assertNull(BridgeStatus.parse("[]"))
        assertNull(BridgeStatus.parse("""{"version":"x"}"""))
        assertNull(BridgeStatus.parse("""{"schema":0}"""))
        assertNull(BridgeStatus.parse("""{"schema":1,"""))
        assertNull(BridgeStatus.parse("""{"schema":1} x"""))
    }

    @Test fun jsonStringsAndEscapes() {
        val v = Json.parse("""{"a":"x\"y\u0041\n","b":[true,false,null,-1.5e1]}""") as Map<*, *>
        assertEquals("x\"yA\n", v["a"])
        assertEquals(listOf(true, false, null, -15.0), v["b"])
    }
}
