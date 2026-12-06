package dev.tinkerglass.phone.core

import java.util.Locale

class Summary(val n: Int, val min: Double, val p50: Double, val p95: Double, val max: Double, val mean: Double) {
    fun text(): String =
        if (n == 0) "n=0" else String.format(Locale.ROOT, "n=%d min %.1f  p50 %.1f  p95 %.1f  max %.1f  mean %.1f", n, min, p50, p95, max, mean)
}

class Series(private val windowNanos: Long) {
    private val times = ArrayDeque<Long>()
    private val values = ArrayDeque<Double>()

    @Synchronized
    fun add(nanos: Long, value: Double) {
        times.addLast(nanos)
        values.addLast(value)
        prune(nanos)
    }

    @Synchronized
    fun summary(nanos: Long): Summary {
        prune(nanos)
        if (values.isEmpty()) return Summary(0, 0.0, 0.0, 0.0, 0.0, 0.0)
        val v = values.toDoubleArray()
        v.sort()
        return Summary(v.size, v[0], quantile(v, 0.5), quantile(v, 0.95), v[v.size - 1], v.average())
    }

    private fun prune(nanos: Long) {
        while (times.isNotEmpty() && nanos - times.first() > windowNanos) {
            times.removeFirst()
            values.removeFirst()
        }
    }

    companion object {
        fun quantile(sorted: DoubleArray, q: Double): Double {
            val pos = q * (sorted.size - 1)
            val lo = pos.toInt()
            val hi = minOf(lo + 1, sorted.size - 1)
            return sorted[lo] + (sorted[hi] - sorted[lo]) * (pos - lo)
        }
    }
}
