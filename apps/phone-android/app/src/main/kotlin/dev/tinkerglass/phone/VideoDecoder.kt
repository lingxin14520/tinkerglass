package dev.tinkerglass.phone

import android.media.MediaCodec
import android.media.MediaCodecInfo
import android.media.MediaCodecList
import android.media.MediaFormat
import android.os.Build
import android.os.Handler
import android.os.HandlerThread
import android.util.Log
import android.view.Surface
import dev.tinkerglass.phone.core.Au
import dev.tinkerglass.phone.core.AuQueue
import dev.tinkerglass.phone.core.LowLatency
import dev.tinkerglass.phone.core.Meter
import dev.tinkerglass.phone.core.Nal
import java.io.IOException

class VideoDecoder(
    private val surface: Surface,
    private val meter: Meter,
    private val onSize: (Int, Int) -> Unit,
    private val sink: ((ptsUs: Long, outNanos: Long, arrivalNanos: Long) -> Unit)? = null,
) {
    private val queue = AuQueue(MAX_DEPTH)
    private val lock = Any()
    private val free = ArrayDeque<Int>()
    private val sent = HashMap<Long, Long>()
    private val thread = HandlerThread("tg-codec").also { it.start() }
    private val handler = Handler(thread.looper)
    private var codec: MediaCodec? = null
    private var width = 0
    private var height = 0
    private var mime = MIME_AVC
    private var released = false

    fun submit(au: Au) {
        meter.frameIn(au.arrivalNanos, au.data.size)
        synchronized(lock) {
            if (released) return
            if (au.key) ensureCodec(au)
            if (codec == null) return
            val dropped = queue.push(au)
            if (dropped > 0) meter.dropped(au.arrivalNanos, dropped)
            drain()
            meter.queueDepth(queue.depth())
        }
    }

    fun release() {
        synchronized(lock) {
            released = true
            stopCodec()
        }
        thread.quitSafely()
    }

    private fun ensureCodec(au: Au) {
        val sps = if (au.hevc) Nal.findHevcSps(au.data) else Nal.findSps(au.data)
        if (sps == null || sps.width <= 0 || sps.height <= 0) return
        val wanted = if (au.hevc) MIME_HEVC else MIME_AVC
        if (codec != null && sps.width == width && sps.height == height && wanted == mime) return
        stopCodec()
        val c = startCodec(wanted, sps.width, sps.height) ?: return
        mime = wanted
        codec = c
        width = sps.width
        height = sps.height
        meter.size(width, height)
        onSize(width, height)
    }

    private fun stopCodec() {
        val c = codec ?: return
        codec = null
        free.clear()
        sent.clear()
        queue.reset()
        try {
            c.stop()
        } catch (_: IllegalStateException) {
        }
        c.release()
    }

    private fun candidates(mime: String): List<MediaCodecInfo> =
        MediaCodecList(MediaCodecList.REGULAR_CODECS).codecInfos
            .filter { !it.isEncoder && it.supportedTypes.any { t -> t.equals(mime, true) } }
            .sortedBy { LowLatency.rank(it.name) }

    private fun startCodec(mime: String, w: Int, h: Int): MediaCodec? {
        for (info in candidates(mime)) {
            val lowLatencyFeature = Build.VERSION.SDK_INT >= 30 && try {
                info.getCapabilitiesForType(mime).isFeatureSupported("low-latency")
            } catch (_: IllegalArgumentException) {
                false
            }
            for (attempt in 0..LowLatency.MAX_TRY) {
                val opts = LowLatency.options(info.name, Build.VERSION.SDK_INT, attempt, lowLatencyFeature, Build.MANUFACTURER)
                val fmt = MediaFormat.createVideoFormat(mime, w, h)
                for ((k, v) in opts) fmt.setInteger(k, v)
                var c: MediaCodec? = null
                try {
                    c = MediaCodec.createByCodecName(info.name)
                    c.setCallback(callback, handler)
                    c.configure(fmt, surface, null, 0)
                    c.start()
                    Log.i(TAG, "decoder ${info.name} try $attempt ${opts.keys}")
                    meter.state("decoder ${info.name}")
                    return c
                } catch (e: Exception) {
                    Log.w(TAG, "decoder ${info.name} try $attempt failed: $e")
                    try {
                        c?.release()
                    } catch (_: Exception) {
                    }
                    free.clear()
                }
            }
        }
        meter.state(if (mime == MIME_HEVC) "no HEVC decoder" else "no H.264 decoder")
        return null
    }

    private fun drain() {
        val c = codec ?: return
        while (free.isNotEmpty()) {
            val au = queue.poll() ?: return
            val idx = free.removeFirst()
            try {
                val buf = c.getInputBuffer(idx)
                if (buf == null || au.data.size > buf.capacity()) {
                    free.addFirst(idx)
                    queue.reset()
                    meter.dropped(au.arrivalNanos, 1)
                    return
                }
                buf.clear()
                buf.put(au.data)
                sent[au.ptsUs] = au.arrivalNanos
                if (sent.size > 256) sent.clear()
                c.queueInputBuffer(idx, 0, au.data.size, au.ptsUs, if (au.key) MediaCodec.BUFFER_FLAG_KEY_FRAME else 0)
            } catch (e: IllegalStateException) {
                fail(e)
                return
            }
        }
    }

    private fun fail(e: Exception) {
        Log.w(TAG, "decoder error: $e")
        meter.state("decoder error, waiting for a key frame")
        stopCodec()
    }

    private val callback = object : MediaCodec.Callback() {
        override fun onInputBufferAvailable(c: MediaCodec, index: Int) {
            synchronized(lock) {
                if (c !== codec) return
                free.addLast(index)
                drain()
                meter.queueDepth(queue.depth())
            }
        }

        override fun onOutputBufferAvailable(c: MediaCodec, index: Int, info: MediaCodec.BufferInfo) {
            val now = System.nanoTime()
            val arrival = synchronized(lock) { sent.remove(info.presentationTimeUs) }
            meter.frameOut(now, if (arrival == null) -1 else now - arrival)
            if (arrival != null) sink?.invoke(info.presentationTimeUs, now, arrival)
            try {
                c.releaseOutputBuffer(index, true)
            } catch (_: IllegalStateException) {
            }
        }

        override fun onOutputFormatChanged(c: MediaCodec, format: MediaFormat) {}

        override fun onError(c: MediaCodec, e: MediaCodec.CodecException) {
            synchronized(lock) {
                if (c === codec) fail(e)
            }
        }
    }

    private companion object {
        const val TAG = "tg-decoder"
        const val MIME_AVC = "video/avc"
        const val MIME_HEVC = "video/hevc"
        const val MAX_DEPTH = 4
    }
}
