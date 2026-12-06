package dev.tinkerglass.phone.core

class Au(
    val data: ByteArray,
    val ptsUs: Long,
    val key: Boolean,
    val arrivalNanos: Long,
    val seq: Long = -1,
    val hevc: Boolean = false,
)
