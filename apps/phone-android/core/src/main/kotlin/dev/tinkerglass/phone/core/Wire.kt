package dev.tinkerglass.phone.core

import java.nio.ByteBuffer

class WireException(message: String) : Exception(message)

class Info(val version: Long, val w: Long, val h: Long, val fps: Long, val pixfmt: Long)

class Stat(
    val deviceUs: Long,
    val intervalMs: Long,
    val inFrames: Long,
    val sent: Long,
    val dropped: Long,
    val queue: Long,
    val bytes: Long,
    val minFrame: Long,
    val maxFrame: Long,
    val keys: Long,
    val lagUs: Long,
    val writeMaxUs: Long,
)

sealed class Incoming {
    class InfoRec(val info: Info) : Incoming()
    class Frame(val ptsUs: Long, val seq: Long, val data: ByteArray, val hevc: Boolean = false) : Incoming()
    class Stamp(val seq: Long, val tapUs: Long, val doneUs: Long, val sendUs: Long) : Incoming()
    class Pong(val pcUs: Long, val deviceUs: Long) : Incoming()
    class StatRec(val stat: Stat) : Incoming()
    class Done(val reason: String) : Incoming()
}

object Wire {
    const val VERSION = 5
    const val PIXFMT_H264 = 1
    const val PIXFMT_HEVC = 3
    const val HTTP_HEVC = 2
    const val MAX_RECORD = 16 shl 20
    const val INFO_BODY = 24
    const val STAT_BODY = 52
    const val STMP_BODY = 28

    fun record(tag: String, body: ByteArray): ByteArray {
        val b = ByteBuffer.allocate(8 + body.size)
        b.putInt(4 + body.size)
        b.put(tag.toByteArray(Charsets.US_ASCII))
        b.put(body)
        return b.array()
    }

    /** [PIXFMT_HEVC] asks for whichever codec the bridge's settings choose; [PIXFMT_H264] pins DJI's liveview. */
    fun hello(nonce: Int, pixfmt: Int = PIXFMT_HEVC): ByteArray {
        val b = ByteBuffer.allocate(20)
        b.putInt(VERSION).putInt(nonce).putInt(pixfmt).putInt(0).putInt(0)
        return record("HELO", b.array())
    }

    fun ping(pcUs: Long): ByteArray = record("PING", ByteBuffer.allocate(8).putLong(pcUs).array())

    fun quit(): ByteArray = record("QUIT", ByteArray(0))
}

class Reader(nonce: Int) {
    var skipped = 0L
        private set
    private var buf = ByteArray(1 shl 16)
    private var rd = 0
    private var wr = 0
    private var synced = false
    private val magic: ByteArray = ByteBuffer.allocate(16)
        .putInt(4 + Wire.INFO_BODY).put("INFO".toByteArray(Charsets.US_ASCII))
        .putInt(Wire.VERSION).putInt(nonce).array()

    fun push(src: ByteArray, off: Int, len: Int, out: MutableList<Incoming>) {
        if (len > 0) append(src, off, len)
        if (!synced && !sync()) return
        while (wr - rd >= 8) {
            val n = u32(rd)
            if (n < 4 || n > Wire.MAX_RECORD) throw WireException("bogus record length $n")
            val total = 4 + n.toInt()
            if (wr - rd < total) break
            val tag = String(buf, rd + 4, 4, Charsets.US_ASCII)
            val body = rd + 8
            val bodyLen = total - 8
            when {
                tag == "INFO" && bodyLen >= Wire.INFO_BODY ->
                    out.add(Incoming.InfoRec(Info(u32(body), u32(body + 8), u32(body + 12), u32(body + 16), u32(body + 20))))
                tag == "FRAM" && bodyLen >= 12 ->
                    out.add(Incoming.Frame(u64(body), u32(body + 8), buf.copyOfRange(body + 12, body + bodyLen)))
                tag == "STMP" && bodyLen >= Wire.STMP_BODY ->
                    out.add(Incoming.Stamp(u32(body), u64(body + 4), u64(body + 12), u64(body + 20)))
                tag == "PONG" && bodyLen >= 16 -> out.add(Incoming.Pong(u64(body), u64(body + 8)))
                tag == "STAT" && bodyLen >= Wire.STAT_BODY -> out.add(Incoming.StatRec(Stat(
                    u64(body), u32(body + 8), u32(body + 12), u32(body + 16), u32(body + 20), u32(body + 24),
                    u32(body + 28), u32(body + 32), u32(body + 36), u32(body + 40), u32(body + 44), u32(body + 48),
                )))
                tag == "DONE" -> out.add(Incoming.Done(String(buf, body, bodyLen, Charsets.UTF_8)))
            }
            rd += total
        }
        if (rd == wr) {
            rd = 0
            wr = 0
        }
    }

    private fun append(src: ByteArray, off: Int, len: Int) {
        if (wr + len > buf.size) {
            val live = wr - rd
            if (live + len <= buf.size && rd > 0) {
                System.arraycopy(buf, rd, buf, 0, live)
            } else {
                val bigger = ByteArray(maxOf(buf.size * 2, live + len))
                System.arraycopy(buf, rd, bigger, 0, live)
                buf = bigger
            }
            rd = 0
            wr = live
        }
        System.arraycopy(src, off, buf, wr, len)
        wr += len
    }

    private fun sync(): Boolean {
        val m = magic
        var i = rd
        while (i + m.size <= wr) {
            var j = 0
            while (j < m.size && buf[i + j] == m[j]) j++
            if (j == m.size) {
                skipped += i - rd
                rd = i
                synced = true
                return true
            }
            i++
        }
        val keep = minOf(wr - rd, m.size - 1)
        skipped += wr - rd - keep
        rd = wr - keep
        return false
    }

    private fun u32(at: Int): Long =
        ((buf[at].toLong() and 0xff) shl 24) or ((buf[at + 1].toLong() and 0xff) shl 16) or
            ((buf[at + 2].toLong() and 0xff) shl 8) or (buf[at + 3].toLong() and 0xff)

    private fun u64(at: Int): Long = (u32(at) shl 32) or u32(at + 4)
}

class HttpAuReader {
    private var buf = ByteArray(1 shl 16)
    private var rd = 0
    private var wr = 0
    private var headDone = false

    fun push(src: ByteArray, off: Int, len: Int, out: MutableList<Incoming.Frame>) {
        if (wr + len > buf.size) {
            val live = wr - rd
            val bigger = if (live + len <= buf.size) buf else ByteArray(maxOf(buf.size * 2, live + len))
            System.arraycopy(buf, rd, bigger, 0, live)
            buf = bigger
            rd = 0
            wr = live
        }
        System.arraycopy(src, off, buf, wr, len)
        wr += len
        if (!headDone && !readHead()) return
        while (wr - rd >= HEAD) {
            val n = u32(rd)
            if (n <= 0 || n > Wire.MAX_RECORD) throw WireException("bogus access unit length $n")
            if (wr - rd < HEAD + n) break
            val ptsMs = u32(rd + 5)
            val hevc = buf[rd + 4].toInt() and Wire.HTTP_HEVC != 0
            out.add(Incoming.Frame(ptsMs * 1000, -1, buf.copyOfRange(rd + HEAD, rd + HEAD + n.toInt()), hevc))
            rd += HEAD + n.toInt()
        }
        if (rd == wr) {
            rd = 0
            wr = 0
        }
    }

    private fun readHead(): Boolean {
        for (i in rd..wr - 4) {
            if (buf[i].toInt() == 13 && buf[i + 1].toInt() == 10 && buf[i + 2].toInt() == 13 && buf[i + 3].toInt() == 10) {
                val line = String(buf, rd, i - rd, Charsets.US_ASCII).substringBefore("\r\n")
                if (!line.contains(" 200")) throw WireException("HTTP: $line")
                rd = i + 4
                headDone = true
                return true
            }
        }
        if (wr - rd > 8192) throw WireException("HTTP header too long")
        return false
    }

    private fun u32(at: Int): Long =
        ((buf[at].toLong() and 0xff) shl 24) or ((buf[at + 1].toLong() and 0xff) shl 16) or
            ((buf[at + 2].toLong() and 0xff) shl 8) or (buf[at + 3].toLong() and 0xff)

    private companion object {
        const val HEAD = 9
    }
}
