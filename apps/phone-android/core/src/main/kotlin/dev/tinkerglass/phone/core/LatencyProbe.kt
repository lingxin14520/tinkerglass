package dev.tinkerglass.phone.core

import java.util.Locale

/**
 * Latency from the bridge's own stamps: the time the picture reached the bridge (tap), the encoder finished it
 * (done) and the bridge began to send it (send), all in the bridge's clock, against this phone's clock through [sync].
 * TCP gives all three (the STMP record); HTTP only the tap, as the record's pts in milliseconds modulo 2^32.
 */
class LatencyProbe(
    private val sync: ClockSync,
    windowNanos: Long = 30_000_000_000L,
    private val csv: ((String) -> Unit)? = null,
) {
    private class StampRec(val tapUs: Long, val doneUs: Long, val sendUs: Long, val wrapped: Boolean)
    private class OutRec(val outNanos: Long, val arrivalNanos: Long)

    private val stamps = HashMap<Long, StampRec>()
    private val outs = HashMap<Long, OutRec>()
    val total = Series(windowNanos)
    val encode = Series(windowNanos)
    val wait = Series(windowNanos)
    val network = Series(windowNanos)
    val toPhone = Series(windowNanos)
    val decode = Series(windowNanos)
    @Volatile var joined = 0L
        private set
    @Volatile var unsynced = 0L
        private set

    @Synchronized
    fun onStamp(ptsUs: Long, tapUs: Long, doneUs: Long, sendUs: Long) {
        stamps[ptsUs] = StampRec(tapUs, doneUs, sendUs, false)
        join(ptsUs)
    }

    /** HTTP: the pts is the tap in milliseconds modulo 2^32, as microseconds. */
    @Synchronized
    fun onPts(ptsUs: Long) {
        stamps[ptsUs] = StampRec(ptsUs, -1, -1, true)
        join(ptsUs)
    }

    @Synchronized
    fun onOut(ptsUs: Long, outNanos: Long, arrivalNanos: Long) {
        outs[ptsUs] = OutRec(outNanos, arrivalNanos)
        join(ptsUs)
    }

    private fun join(ptsUs: Long) {
        val s = stamps[ptsUs] ?: return
        val o = outs[ptsUs] ?: return
        stamps.remove(ptsUs)
        outs.remove(ptsUs)
        if (stamps.size > 512) stamps.clear()
        if (outs.size > 512) outs.clear()
        val offset = sync.offsetUs()
        if (offset == null) {
            unsynced++
            return
        }
        val arrivalUs = o.arrivalNanos / 1000
        val outUs = o.outNanos / 1000
        val tapUs = if (s.wrapped) unwrap(s.tapUs, arrivalUs + offset) else s.tapUs
        val tot = (outUs - (tapUs - offset)) / 1000.0
        val tp = (arrivalUs - (tapUs - offset)) / 1000.0
        val dec = (outUs - arrivalUs) / 1000.0
        total.add(o.outNanos, tot)
        toPhone.add(o.outNanos, tp)
        decode.add(o.outNanos, dec)
        var enc = -1.0
        var wt = -1.0
        var net = -1.0
        if (s.doneUs >= 0) {
            enc = (s.doneUs - tapUs) / 1000.0
            wt = (s.sendUs - s.doneUs) / 1000.0
            net = (arrivalUs - (s.sendUs - offset)) / 1000.0
            encode.add(o.outNanos, enc)
            wait.add(o.outNanos, wt)
            network.add(o.outNanos, net)
        }
        joined++
        csv?.invoke(String.format(Locale.ROOT, "%d,%d,%d,%d,%d,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f", ptsUs, tapUs, arrivalUs, outUs, offset,
            sync.minRttUs() ?: -1, enc, wt, net, tp, dec, tot))
    }

    fun liveText(nanos: Long): String {
        val t = total.summary(nanos)
        val rtt = sync.minRttUs()
        return if (t.n == 0) "tap-to-phone: waiting (clock ${if (rtt == null) "unsynced" else "ok"})"
        else String.format(Locale.ROOT, "tap->decoded p50 %.0f ms  p95 %.0f ms  (n=%d, rtt %s ms)", t.p50, t.p95, t.n, rtt?.let { String.format(Locale.ROOT, "%.1f", it / 1000.0) } ?: "-")
    }

    fun report(nanos: Long): String {
        val rtt = sync.minRttUs()
        val sb = StringBuilder()
        sb.append(String.format(Locale.ROOT, "window 30 s  clock offset %s us  min rtt %s us  joined %d  unsynced %d\n",
            sync.offsetUs() ?: "-", rtt ?: "-", joined, unsynced))
        sb.append("total    ms ").append(total.summary(nanos).text()).append('\n')
        sb.append("encode   ms ").append(encode.summary(nanos).text()).append('\n')
        sb.append("bridge q ms ").append(wait.summary(nanos).text()).append('\n')
        sb.append("network  ms ").append(network.summary(nanos).text()).append('\n')
        sb.append("to phone ms ").append(toPhone.summary(nanos).text()).append('\n')
        sb.append("decode   ms ").append(decode.summary(nanos).text())
        return sb.toString()
    }

    companion object {
        private const val WRAP_US = (1L shl 32) * 1000

        /** The value congruent to [ptsUs] modulo 2^32 ms that lies closest to [nearUs]. */
        fun unwrap(ptsUs: Long, nearUs: Long): Long = ptsUs + Math.round((nearUs - ptsUs).toDouble() / WRAP_US) * WRAP_US
    }
}
