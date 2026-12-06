package dev.tinkerglass.phone.core

class AuQueue(val maxDepth: Int) {
    private val q = ArrayDeque<Au>()
    private var needKey = true

    @Synchronized
    fun push(au: Au): Int {
        if (au.key) {
            val dropped = q.size
            q.clear()
            q.addLast(au)
            needKey = false
            return dropped
        }
        if (needKey) return 1
        if (q.size >= maxDepth) {
            val dropped = q.size + 1
            q.clear()
            needKey = true
            return dropped
        }
        q.addLast(au)
        return 0
    }

    @Synchronized
    fun poll(): Au? = q.removeFirstOrNull()

    @Synchronized
    fun depth(): Int = q.size

    @Synchronized
    fun waitingForKey(): Boolean = needKey

    @Synchronized
    fun reset() {
        q.clear()
        needKey = true
    }
}
