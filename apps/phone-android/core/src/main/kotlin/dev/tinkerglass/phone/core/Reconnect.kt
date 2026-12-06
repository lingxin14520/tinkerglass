package dev.tinkerglass.phone.core

/**
 * When the stream retries after a lost or failed connection. A session that delivered video resets the count; after
 * [maxTries] failures in a row it gives up and the screen offers Reconnect. A phone that reconnected without limit
 * once made 570 connections in 33 s while the drone flew (docs/interference.md), hence the small bound and the backoff.
 */
class ReconnectPolicy(
    val maxTries: Int = 3,
    private val firstDelayMs: Long = 1000,
    private val maxDelayMs: Long = 4000,
) {
    private var failures = 0

    /** The wait before the next try after a session that streamed ([got]) or not; null: give up. */
    fun next(got: Boolean): Long? {
        failures = if (got) 1 else failures + 1
        if (failures > maxTries) return null
        return minOf(firstDelayMs shl (failures - 1), maxDelayMs)
    }

    /** Tries made since the last session that streamed. */
    val tries: Int get() = failures
}
