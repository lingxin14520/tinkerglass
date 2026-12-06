package dev.tinkerglass.phone.core

import org.junit.Assert.*
import org.junit.Test
import java.net.ServerSocket
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicInteger

class StreamerTest {
    private class Rec : StreamListener {
        val aus = java.util.concurrent.CopyOnWriteArrayList<Au>()
        val states = java.util.concurrent.CopyOnWriteArrayList<String>()
        @Volatile var info: Info? = null
        @Volatile var stat: Stat? = null
        @Volatile var rtt = -1.0
        override fun onState(state: String) { states.add(state) }
        override fun onInfo(info: Info) { this.info = info }
        override fun onAu(au: Au) { aus.add(au) }
        override fun onStat(stat: Stat) { this.stat = stat }
        override fun onRtt(ms: Double) { rtt = ms }
        val gaveUp = CountDownLatch(1)
        @Volatile var reason = ""
        override fun onGaveUp(reason: String) { this.reason = reason; gaveUp.countDown() }
    }

    private fun readHelo(s: java.net.Socket): Int {
        val inp = s.getInputStream()
        val b = ByteArray(28)
        var n = 0
        while (n < 28) n += inp.read(b, n, 28 - n)
        return java.nio.ByteBuffer.wrap(b, 12, 4).getInt()
    }

    @Test fun connectsParsesAndReconnectsAfterDone() {
        val srv = ServerSocket(0)
        val sessions = AtomicInteger()
        val server = Thread {
            while (!srv.isClosed) {
                val s = try { srv.accept() } catch (_: Exception) { return@Thread }
                val nonce = readHelo(s)
                val out = s.getOutputStream()
                out.write(byteArrayOf(9, 9, 9))
                out.write(Fixtures.info(nonce))
                out.write(Fixtures.fram(10_000, 0, Fixtures.idr()))
                out.write(Fixtures.fram(30_000, 1, Fixtures.pframe()))
                out.write(Fixtures.stat())
                if (sessions.incrementAndGet() == 1) {
                    out.write(Wire.record("DONE", "test over".toByteArray()))
                    out.flush()
                    s.close()
                } else {
                    out.flush()
                    val inp = s.getInputStream()
                    val buf = ByteArray(64)
                    val r = inp.read(buf)
                    if (r >= 8 && String(buf, 4, 4) == "PING") {
                        val pc = java.nio.ByteBuffer.wrap(buf, 8, 8).getLong()
                        out.write(Fixtures.pong(pc, 1))
                        out.flush()
                    }
                    try { while (inp.read(buf) >= 0) {} } catch (_: Exception) {}
                }
            }
        }
        server.isDaemon = true
        server.start()
        val rec = Rec()
        val st = Streamer("127.0.0.1", srv.localPort, false, rec)
        st.start()
        val deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(10)
        while (System.nanoTime() < deadline && (rec.aus.size < 4 || rec.rtt < 0)) Thread.sleep(20)
        st.stop()
        srv.close()
        assertTrue("sessions ${sessions.get()}", sessions.get() >= 2)
        assertTrue(rec.aus.size >= 4)
        assertTrue(rec.aus[0].key)
        assertFalse(rec.aus[1].key)
        assertEquals(10_000, rec.aus[0].ptsUs)
        assertEquals(1920, rec.info!!.w)
        assertEquals(5678, rec.stat!!.writeMaxUs)
        assertTrue(rec.rtt >= 0)
        assertTrue(rec.states.any { it.contains("test over") })
        assertTrue(rec.states.contains("streaming"))
    }

    @Test fun httpMode() {
        val srv = ServerSocket(0)
        val latch = CountDownLatch(1)
        val server = Thread {
            val s = srv.accept()
            val inp = s.getInputStream()
            val req = StringBuilder()
            while (!req.endsWith("\r\n\r\n")) req.append(inp.read().toChar())
            val au = Fixtures.idr()
            val out = s.getOutputStream()
            out.write("HTTP/1.1 200 OK\r\nContent-Type: video/x-h264\r\n\r\n".toByteArray())
            out.write(java.nio.ByteBuffer.allocate(9 + au.size).putInt(au.size).put(1).putInt(77).put(au).array())
            out.flush()
            assertTrue(req.startsWith("GET /stream "))
            latch.await(5, TimeUnit.SECONDS)
            s.close()
        }
        server.isDaemon = true
        server.start()
        val rec = Rec()
        val st = Streamer("127.0.0.1", srv.localPort, true, rec)
        st.start()
        val deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(10)
        while (System.nanoTime() < deadline && rec.aus.isEmpty()) Thread.sleep(20)
        latch.countDown()
        st.stop()
        srv.close()
        assertEquals(1, rec.aus.size)
        assertTrue(rec.aus[0].key)
        assertEquals(77_000, rec.aus[0].ptsUs)
    }

    @Test fun givesUpAfterThreeTriesAndSaysWhy() {
        val srv = ServerSocket(0)
        val conns = AtomicInteger()
        val server = Thread {
            while (!srv.isClosed) {
                val s = try { srv.accept() } catch (_: Exception) { return@Thread }
                conns.incrementAndGet()
                readHelo(s)
                s.close()
            }
        }
        server.isDaemon = true
        server.start()
        val rec = Rec()
        val st = Streamer("127.0.0.1", srv.localPort, false, rec, policy = ReconnectPolicy(3, 10, 40))
        st.start()
        assertTrue(rec.gaveUp.await(10, TimeUnit.SECONDS))
        Thread.sleep(200)
        st.stop()
        srv.close()
        assertEquals(4, conns.get())
        assertEquals("closed by the goggles", rec.reason)
        assertTrue(rec.states.any { it.endsWith("retrying (3 of 3)") })
    }

    @Test fun noRetryAfterStop() {
        val srv = ServerSocket(0)
        val conns = AtomicInteger()
        val server = Thread {
            while (!srv.isClosed) {
                val s = try { srv.accept() } catch (_: Exception) { return@Thread }
                conns.incrementAndGet()
                readHelo(s)
                s.close()
            }
        }
        server.isDaemon = true
        server.start()
        val rec = Rec()
        val st = Streamer("127.0.0.1", srv.localPort, false, rec, policy = ReconnectPolicy(3, 300, 300))
        st.start()
        val deadline = System.nanoTime() + TimeUnit.SECONDS.toNanos(5)
        while (System.nanoTime() < deadline && conns.get() < 1) Thread.sleep(10)
        st.stop()
        val after = conns.get()
        Thread.sleep(1000)
        srv.close()
        assertEquals(after, conns.get())
        assertEquals(1L, rec.gaveUp.count)
    }
}
