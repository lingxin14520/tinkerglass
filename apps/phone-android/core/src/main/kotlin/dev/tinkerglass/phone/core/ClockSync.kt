package dev.tinkerglass.phone.core

class ClockSync(private val window: Int = 32) {
    private val offsets = LongArray(window)
    private val rtts = LongArray(window)
    private var n = 0
    private var next = 0

    @Synchronized
    fun add(pcUs: Long, deviceUs: Long, nowUs: Long) {
        val rtt = nowUs - pcUs
        if (rtt < 0) return
        offsets[next] = deviceUs - (pcUs + nowUs) / 2
        rtts[next] = rtt
        next = (next + 1) % window
        if (n < window) n++
    }

    @Synchronized
    private fun best(): Int {
        var b = -1
        for (i in 0 until n) if (b < 0 || rtts[i] < rtts[b]) b = i
        return b
    }

    @Synchronized
    fun offsetUs(): Long? = best().let { if (it < 0) null else offsets[it] }

    @Synchronized
    fun minRttUs(): Long? = best().let { if (it < 0) null else rtts[it] }
}
