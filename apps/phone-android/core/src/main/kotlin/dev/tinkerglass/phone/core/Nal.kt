package dev.tinkerglass.phone.core

class SpsInfo(val profile: Int, val level: Int, val width: Int, val height: Int)

object Nal {
    const val SLICE = 1
    const val IDR = 5
    const val SPS = 7
    const val PPS = 8

    fun forEachNal(d: ByteArray, visit: (type: Int, start: Int, end: Int) -> Boolean) {
        var i = startCode(d, 0)
        while (i >= 0) {
            val start = i + 3
            if (start >= d.size) return
            val next = startCode(d, start)
            var end = if (next < 0) d.size else next
            while (end > start + 1 && d[end - 1].toInt() == 0) end--
            if (!visit(d[start].toInt() and 0x1f, start, end)) return
            i = next
        }
    }

    private fun startCode(d: ByteArray, from: Int): Int {
        var i = from
        val last = d.size - 3
        while (i <= last) {
            if (d[i + 2].toInt() > 1) {
                i += 3
            } else if (d[i].toInt() == 0 && d[i + 1].toInt() == 0 && d[i + 2].toInt() == 1) {
                return i
            } else {
                i++
            }
        }
        return -1
    }

    fun isKey(d: ByteArray): Boolean {
        var key = false
        forEachNal(d) { type, _, _ ->
            when (type) {
                SPS, IDR -> { key = true; false }
                SLICE -> false
                else -> true
            }
        }
        return key
    }

    const val HEVC_VPS = 32
    const val HEVC_SPS = 33
    const val HEVC_PPS = 34

    /** The NAL units of an HEVC access unit: the type is bits 1 to 6 of the first header byte. */
    fun forEachNalHevc(d: ByteArray, visit: (type: Int, start: Int, end: Int) -> Boolean) =
        forEachNal(d) { _, start, end -> visit((d[start].toInt() shr 1) and 0x3f, start, end) }

    /** Parameter sets or an IRAP picture (types 16 to 21) before any other slice: a decoder can start here. */
    fun isKeyHevc(d: ByteArray): Boolean {
        var key = false
        forEachNalHevc(d) { type, _, _ ->
            when {
                type in HEVC_VPS..HEVC_PPS || type in 16..21 -> { key = true; false }
                type < 10 -> false
                else -> true
            }
        }
        return key
    }

    /** The picture size (conformance window applied) from the SPS of an HEVC access unit. */
    fun findHevcSps(d: ByteArray): SpsInfo? {
        var out: SpsInfo? = null
        forEachNalHevc(d) { type, start, end ->
            if (type == HEVC_SPS) {
                out = try {
                    parseHevcRbsp(unescape(d, start + 2, end))
                } catch (_: IndexOutOfBoundsException) {
                    null
                }
                false
            } else {
                type < 16 || type > 21
            }
        }
        return out
    }

    private fun parseHevcRbsp(r: ByteArray): SpsInfo {
        val b = Bits(r)
        b.u(4)
        val maxSub = b.u(3)
        b.u(1)
        b.u(2)
        b.u(1)
        val profile = b.u(5)
        b.u(32)
        b.u(32)
        b.u(16)
        val level = b.u(8)
        val subProfile = BooleanArray(maxSub)
        val subLevel = BooleanArray(maxSub)
        for (i in 0 until maxSub) {
            subProfile[i] = b.u(1) == 1
            subLevel[i] = b.u(1) == 1
        }
        if (maxSub > 0) for (i in maxSub until 8) b.u(2)
        for (i in 0 until maxSub) {
            if (subProfile[i]) {
                b.u(32)
                b.u(32)
                b.u(24)
            }
            if (subLevel[i]) b.u(8)
        }
        b.ue()
        val chroma = b.ue()
        if (chroma == 3) b.u(1)
        var w = b.ue()
        var h = b.ue()
        if (b.u(1) == 1) {
            val l = b.ue()
            val rr = b.ue()
            val t = b.ue()
            val bt = b.ue()
            val subW = if (chroma == 1 || chroma == 2) 2 else 1
            val subH = if (chroma == 1) 2 else 1
            w -= subW * (l + rr)
            h -= subH * (t + bt)
        }
        return SpsInfo(profile, level, w, h)
    }

    fun findSps(d: ByteArray): SpsInfo? {
        var out: SpsInfo? = null
        forEachNal(d) { type, start, end ->
            if (type == SPS) {
                out = parseSps(d, start, end)
                false
            } else {
                type != SLICE && type != IDR
            }
        }
        return out
    }

    fun parseSps(d: ByteArray, nalStart: Int, nalEnd: Int): SpsInfo? {
        if (nalEnd - nalStart < 5) return null
        return try {
            parseRbsp(unescape(d, nalStart + 1, nalEnd))
        } catch (_: IndexOutOfBoundsException) {
            null
        }
    }

    private fun unescape(d: ByteArray, from: Int, to: Int): ByteArray {
        val out = ByteArray(to - from)
        var n = 0
        var zeros = 0
        for (i in from until to) {
            val b = d[i].toInt() and 0xff
            if (zeros >= 2 && b == 3) {
                zeros = 0
                continue
            }
            out[n++] = b.toByte()
            zeros = if (b == 0) zeros + 1 else 0
        }
        return out.copyOf(n)
    }

    private val highProfiles = setOf(100, 110, 122, 244, 44, 83, 86, 118, 128, 138, 139, 134, 135)

    private fun parseRbsp(r: ByteArray): SpsInfo {
        val b = Bits(r)
        val profile = b.u(8)
        b.u(8)
        val level = b.u(8)
        b.ue()
        var chroma = 1
        if (profile in highProfiles) {
            chroma = b.ue()
            if (chroma == 3) b.u(1)
            b.ue()
            b.ue()
            b.u(1)
            if (b.u(1) == 1) {
                for (i in 0 until (if (chroma != 3) 8 else 12)) {
                    if (b.u(1) == 1) skipScalingList(b, if (i < 6) 16 else 64)
                }
            }
        }
        b.ue()
        when (b.ue()) {
            0 -> b.ue()
            1 -> {
                b.u(1)
                b.se()
                b.se()
                val n = b.ue()
                repeat(n) { b.se() }
            }
        }
        b.ue()
        b.u(1)
        val wMbs = b.ue() + 1
        val hMapUnits = b.ue() + 1
        val frameMbsOnly = b.u(1)
        if (frameMbsOnly == 0) b.u(1)
        b.u(1)
        var cl = 0
        var cr = 0
        var ct = 0
        var cb = 0
        if (b.u(1) == 1) {
            cl = b.ue()
            cr = b.ue()
            ct = b.ue()
            cb = b.ue()
        }
        val subW = if (chroma == 1 || chroma == 2) 2 else 1
        val subH = if (chroma == 1) 2 else 1
        val cropX = subW
        val cropY = subH * (2 - frameMbsOnly)
        val w = wMbs * 16 - cropX * (cl + cr)
        val h = (2 - frameMbsOnly) * hMapUnits * 16 - cropY * (ct + cb)
        return SpsInfo(profile, level, w, h)
    }

    private fun skipScalingList(b: Bits, size: Int) {
        var last = 8
        var next = 8
        for (j in 0 until size) {
            if (next != 0) next = (last + b.se() + 256) % 256
            if (next != 0) last = next
        }
    }

    private class Bits(val d: ByteArray) {
        var pos = 0

        fun u(n: Int): Int {
            var v = 0
            repeat(n) {
                val byte = d[pos shr 3].toInt() and 0xff
                v = (v shl 1) or ((byte shr (7 - (pos and 7))) and 1)
                pos++
            }
            return v
        }

        fun ue(): Int {
            var zeros = 0
            while (u(1) == 0) {
                zeros++
                if (zeros > 31) throw IndexOutOfBoundsException()
            }
            return if (zeros == 0) 0 else ((1 shl zeros) - 1 + u(zeros))
        }

        fun se(): Int {
            val k = ue()
            return if (k and 1 == 1) (k + 1) / 2 else -(k / 2)
        }
    }
}
