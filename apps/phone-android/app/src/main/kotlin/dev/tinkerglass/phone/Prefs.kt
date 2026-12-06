package dev.tinkerglass.phone

import android.content.Context
import dev.tinkerglass.phone.core.EncSettings
import dev.tinkerglass.phone.core.RecentHosts
import dev.tinkerglass.phone.core.Source

class Prefs(context: Context) {
    private val p = context.getSharedPreferences("tg", Context.MODE_PRIVATE)

    var host: String
        get() = p.getString("host", "") ?: ""
        set(v) = p.edit().putString("host", v).apply()

    var http: Boolean
        get() = p.getBoolean("http", false)
        set(v) = p.edit().putBoolean("http", v).apply()

    var source: Source
        get() = Source.fromPref(p.getString("source", "auto"))
        set(v) = p.edit().putString("source", Source.pref(v)).apply()

    /** Whether the app was streaming when it was last left: it reconnects itself only then. */
    var streaming: Boolean
        get() = p.getBoolean("streaming", host.isNotEmpty())
        set(v) = p.edit().putBoolean("streaming", v).apply()

    /** The frame rate and bitrate last chosen here; null: the goggles' own settings. */
    var enc: EncSettings?
        get() = EncSettings.decode(p.getString("enc", null))
        set(v) = p.edit().putString("enc", v?.let { EncSettings.encode(it) }).apply()

    var recent: List<String>
        get() = RecentHosts.decode(p.getString("recent", null)).ifEmpty { listOfNotNull(host.ifEmpty { null }) }
        set(v) = p.edit().putString("recent", RecentHosts.encode(v)).apply()
}
