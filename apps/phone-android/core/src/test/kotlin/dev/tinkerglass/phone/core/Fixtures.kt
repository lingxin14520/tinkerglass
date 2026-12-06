package dev.tinkerglass.phone.core

import java.nio.ByteBuffer

object Fixtures {
    fun hex(s: String): ByteArray = s.replace(" ", "").chunked(2).map { it.toInt(16).toByte() }.toByteArray()

    val sps1080 = hex("67 64 00 34 ac b2 00 f0 04 4f cb 80 88 00 00 03 00 08 00 00 03 01 e0 78 c1 92 40")
    val spsBaseline = hex("67 42 c0 1e d9 00 a4 2f e2 24 c0 44 00 00 03 00 04 00 00 03 00 f0 3c 58 b9 20")
    val pps = hex("68 eb c3 cb 22 c0")
    private val start4 = byteArrayOf(0, 0, 0, 1)

    fun idr(payload: Int = 100): ByteArray =
        start4 + sps1080 + start4 + pps + start4 + byteArrayOf(0x65, -120) + ByteArray(payload) { 7 }

    fun pframe(payload: Int = 50): ByteArray = start4 + byteArrayOf(0x41, -102) + ByteArray(payload) { 9 }

    val hevcVps = hex("40 01 0c 01 ff ff 21 60 00 00 03 00 00 03 00 00 03 00 00 03 00 96 ac 0c 00 00 03 00 04 00 00 03 00 c9 40 00")
    val hevcSps1080 = hex("42 01 01 21 60 00 00 03 00 00 03 00 00 03 00 00 03 00 96 a0 03 c0 80 10 e7 fe bb b7 06 bb 13 50 10 10 10 40 00 00 03 00 40 00 00 0c 82 00")
    val hevcPps = hex("44 01 c0 73 12 24 08 90 00")

    fun hevcIdr(payload: Int = 100): ByteArray =
        start4 + hevcVps + start4 + hevcSps1080 + start4 + hevcPps + start4 + byteArrayOf(0x28, 1) + ByteArray(payload) { 7 }

    fun hevcP(payload: Int = 50): ByteArray = start4 + byteArrayOf(0x02, 1) + ByteArray(payload) { 9 }

    fun info(nonce: Int, w: Int = 1920, h: Int = 1080, fps: Int = 50): ByteArray =
        Wire.record("INFO", ByteBuffer.allocate(24).putInt(Wire.VERSION).putInt(nonce).putInt(w).putInt(h).putInt(fps).putInt(1).array())

    fun fram(pts: Long, seq: Int, au: ByteArray): ByteArray =
        Wire.record("FRAM", ByteBuffer.allocate(12 + au.size).putLong(pts).putInt(seq).put(au).array())

    fun pong(pc: Long, dev: Long): ByteArray = Wire.record("PONG", ByteBuffer.allocate(16).putLong(pc).putLong(dev).array())

    fun stat(): ByteArray {
        val b = ByteBuffer.allocate(52)
        b.putLong(5).putInt(1000)
        for (i in 1..8) b.putInt(i * 10)
        b.putInt(1234).putInt(5678)
        return Wire.record("STAT", b.array())
    }

    fun au(key: Boolean, n: Long = 0) = Au(if (key) idr() else pframe(), n, key, 0)
}
