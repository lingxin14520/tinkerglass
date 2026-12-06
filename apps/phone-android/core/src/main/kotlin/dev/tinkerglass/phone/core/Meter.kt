package dev.tinkerglass.phone.core

import java.util.Locale

class Snapshot(
    val inFps: Int,
    val outFps: Int,
    val kbps: Int,
    val dropped: Int,
    val queue: Int,
    val decodeMs: Double,
    val bridgeLagMs: Double,
    val rttMs: Double,
    val width: Int,
    val height: Int,
    val state: String,
    val droppedTotal: Int = 0,
) {
    fun text(): String {
        val sb = StringBuilder()
        sb.append(state)
        if (width > 0) sb.append("  ").append(width).append('x').append(height)
        sb.append('\n')
        sb.append(String.format(Locale.ROOT, "in %d  out %d fps  %.1f Mbit/s", inFps, outFps, kbps / 1000.0))
        sb.append('\n')
        sb.append(String.format(Locale.ROOT, "decode %.1f ms  bridge %.1f ms  rtt %.1f ms", decodeMs, bridgeLagMs, rttMs))
        sb.append('\n')
        sb.append("queue ").append(queue).append("  dropped ").append(dropped)
        return sb.toString()
    }
}

class Meter(private val windowNanos: Long = 1_000_000_000L) {
    private var winStart = 0L
    private var inCount = 0
    private var outCount = 0
    private var bytes = 0L
    private var dropCount = 0
    private var dropTotal = 0
    private var decodeSum = 0.0
    private var decodeN = 0
    private var last = Snapshot(0, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0, 0, "")
    private var bridgeLagMs = 0.0
    private var rttMs = 0.0
    private var width = 0
    private var height = 0
    private var queue = 0
    private var state = ""

    @Synchronized
    fun frameIn(nanos: Long, size: Int) {
        roll(nanos)
        inCount++
        bytes += size
    }

    @Synchronized
    fun frameOut(nanos: Long, decodeNanos: Long) {
        roll(nanos)
        outCount++
        if (decodeNanos >= 0) {
            decodeSum += decodeNanos / 1e6
            decodeN++
        }
    }

    @Synchronized
    fun dropped(nanos: Long, n: Int) {
        roll(nanos)
        dropCount += n
        dropTotal += n
    }

    @Synchronized
    fun bridgeLag(us: Long) {
        bridgeLagMs = us / 1000.0
    }

    @Synchronized
    fun rtt(ms: Double) {
        rttMs = ms
    }

    @Synchronized
    fun size(w: Int, h: Int) {
        width = w
        height = h
    }

    @Synchronized
    fun queueDepth(n: Int) {
        queue = n
    }

    @Synchronized
    fun state(s: String) {
        state = s
    }

    @Synchronized
    fun snapshot(nanos: Long): Snapshot {
        roll(nanos)
        return Snapshot(last.inFps, last.outFps, last.kbps, last.dropped, queue, last.decodeMs, bridgeLagMs, rttMs, width, height, state, dropTotal)
    }

    private fun roll(nanos: Long) {
        if (winStart == 0L) winStart = nanos
        val dt = nanos - winStart
        if (dt < windowNanos) return
        val secs = dt / 1e9
        last = Snapshot(
            Math.round(inCount / secs).toInt(), Math.round(outCount / secs).toInt(),
            Math.round(bytes * 8 / secs / 1000.0).toInt(), dropCount, 0,
            if (decodeN > 0) decodeSum / decodeN else 0.0, 0.0, 0.0, 0, 0, "",
        )
        winStart = nanos
        inCount = 0
        outCount = 0
        bytes = 0
        dropCount = 0
        decodeSum = 0.0
        decodeN = 0
    }
}
