package dev.tinkerglass.phone.core

/** A goggles address as typed: a host and an optional port. */
class Endpoint(val host: String, val port: Int?) {
    fun text(): String = if (port == null) host else "$host:$port"

    companion object {
        const val HTTP_PORT = 47802

        class Parsed(val endpoint: Endpoint?, val error: String?)

        fun parse(input: String): Parsed {
            val text = input.trim()
            if (text.isEmpty()) return Parsed(null, "Enter the goggles' address, for example 192.168.4.1")
            if (text.any { it.isWhitespace() || it == '/' }) return Parsed(null, "The address must be a host name or an IP, with an optional port")
            val i = text.lastIndexOf(':')
            if (i < 0) return Parsed(Endpoint(text, null), null)
            val host = text.substring(0, i)
            val port = text.substring(i + 1).toIntOrNull()
            if (host.isEmpty()) return Parsed(null, "The address has no host before the colon")
            if (port == null || port !in 1..65535) return Parsed(null, "The port must be a number from 1 to 65535")
            return Parsed(Endpoint(host, port), null)
        }
    }

    /** An explicit port belongs to the transport the user chose; a transport forced by the source uses its default. */
    fun portFor(plan: StreamPlan, httpPreferred: Boolean): Int =
        if (port != null && plan.http == httpPreferred) port else if (plan.http) HTTP_PORT else Discovery.BRIDGE_PORT

    /** /status is served by the HTTP side only. */
    fun statusPort(httpPreferred: Boolean): Int = if (port != null && httpPreferred) port else HTTP_PORT
}

/** Most recent first, no duplicates, at most [max]. Stored as one host per line. */
object RecentHosts {
    const val MAX = 6

    fun add(list: List<String>, host: String, max: Int = MAX): List<String> {
        val h = host.trim()
        if (h.isEmpty()) return list
        return (listOf(h) + list.filter { it != h }).take(max)
    }

    fun remove(list: List<String>, host: String): List<String> = list.filter { it != host }

    fun encode(list: List<String>): String = list.joinToString("\n")

    fun decode(text: String?): List<String> = text?.lines()?.map { it.trim() }?.filter { it.isNotEmpty() }?.distinct()?.take(MAX) ?: emptyList()
}
