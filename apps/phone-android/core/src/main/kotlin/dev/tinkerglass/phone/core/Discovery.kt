package dev.tinkerglass.phone.core

object Discovery {
    const val PORT = 47801
    const val BRIDGE_PORT = 47800
    const val AP_ADDRESS = "192.168.4.1"
    val request: ByteArray = "TGD?".toByteArray(Charsets.US_ASCII)

    class Found(val host: String, val port: Int)

    fun parse(reply: ByteArray, len: Int): Found? {
        val s = String(reply, 0, len, Charsets.US_ASCII).trim()
        val p = s.split(' ')
        if (p.size != 3 || p[0] != "TGD!") return null
        val port = p[2].toIntOrNull() ?: return null
        if (port !in 1..65535) return null
        val octets = p[1].split('.')
        if (octets.size != 4 || octets.any { (it.toIntOrNull() ?: -1) !in 0..255 }) return null
        return Found(p[1], port)
    }

    fun ipToString(ip: Int): String =
        "${ip ushr 24 and 0xff}.${ip ushr 16 and 0xff}.${ip ushr 8 and 0xff}.${ip and 0xff}"

    fun parseIp(s: String): Int? {
        val o = s.trim().split('.')
        if (o.size != 4) return null
        var ip = 0
        for (x in o) {
            val v = x.toIntOrNull() ?: return null
            if (v !in 0..255) return null
            ip = (ip shl 8) or v
        }
        return ip
    }

    fun broadcast(ip: Int, mask: Int): Int = ip or mask.inv()

    fun sweep(ip: Int, mask: Int, limit: Int = 1024): List<Int> {
        var m = mask
        val hostBits = Integer.numberOfTrailingZeros(m).let { if (m == 0) 32 else it }
        val wanted = 32 - Integer.numberOfLeadingZeros(limit - 1)
        if (hostBits > wanted) m = -1 shl wanted
        val net = ip and m
        val bc = net or m.inv()
        val out = ArrayList<Int>()
        var a = net + 1
        while (Integer.compareUnsigned(a, bc) < 0) {
            if (a != ip) out.add(a)
            a++
        }
        out.sortBy { Math.abs((it.toLong() and 0xffffffffL) - (ip.toLong() and 0xffffffffL)) }
        return out
    }
}
