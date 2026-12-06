package dev.tinkerglass.phone

import android.content.Context
import android.content.res.ColorStateList
import android.graphics.Canvas
import android.graphics.Paint
import android.graphics.RectF
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.graphics.drawable.RippleDrawable
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.LinearLayout
import android.widget.TextView
import dev.tinkerglass.phone.core.Signal

/** Material 3 dark baseline tokens, drawn by hand: the app uses the platform widgets only (no androidx). */
object M3 {
    const val SURFACE = 0xFF141218.toInt()
    const val CONTAINER = 0xFF211F26.toInt()
    const val CONTAINER_HIGH = 0xFF2B2930.toInt()
    const val ON_SURFACE = 0xFFE6E0E9.toInt()
    const val ON_VARIANT = 0xFFCAC4D0.toInt()
    const val OUTLINE = 0xFF938F99.toInt()
    const val OUTLINE_VARIANT = 0xFF49454F.toInt()
    const val PRIMARY = 0xFFD0BCFF.toInt()
    const val ON_PRIMARY = 0xFF381E72.toInt()
    const val SECONDARY_CONTAINER = 0xFF4A4458.toInt()
    const val ON_SECONDARY_CONTAINER = 0xFFE8DEF8.toInt()
    const val ERROR = 0xFFF2B8B5.toInt()
    const val ERROR_CONTAINER = 0xFF601410.toInt()
    const val ON_ERROR_CONTAINER = 0xFFF9DEDC.toInt()
    const val OK = 0xFF81C995.toInt()
    const val WARN = 0xFFFFB74D.toInt()
    const val WARN_CONTAINER = 0xFF4A3300.toInt()
    const val SCRIM = 0xAA000000.toInt()
    /** The stop action: a strong red, readable in sunlight, unlike the dark error container. */
    const val DANGER = 0xFFD32F2F.toInt()
    const val ON_DANGER = 0xFFFFFFFF.toInt()
    const val MIN_TARGET_DP = 56
}

fun Context.dp(v: Int): Int = (v * resources.displayMetrics.density + 0.5f).toInt()

fun Context.dpf(v: Float): Float = v * resources.displayMetrics.density

fun Context.round(color: Int, radiusDp: Int, strokeColor: Int = 0, strokeDp: Int = 0): GradientDrawable = GradientDrawable().apply {
    setColor(color)
    cornerRadius = dpf(radiusDp.toFloat())
    if (strokeDp > 0) setStroke(dp(strokeDp), strokeColor)
}

fun Context.label(text: CharSequence, sp: Float = 14f, color: Int = M3.ON_SURFACE, bold: Boolean = false): TextView = TextView(this).apply {
    this.text = text
    textSize = sp
    setTextColor(color)
    if (bold) typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
    includeFontPadding = false
}

private fun ripple(bg: GradientDrawable, rippleColor: Int): RippleDrawable =
    RippleDrawable(ColorStateList.valueOf(rippleColor and 0x00ffffff or 0x33000000), bg, null)

enum class ButtonStyle { FILLED, TONAL, OUTLINED, TEXT, DANGER }

fun Context.button(text: CharSequence, style: ButtonStyle = ButtonStyle.FILLED, onClick: () -> Unit): TextView = TextView(this).apply {
    this.text = text
    textSize = 15f
    gravity = Gravity.CENTER
    minHeight = dp(M3.MIN_TARGET_DP)
    minWidth = dp(M3.MIN_TARGET_DP)
    setPadding(dp(24), 0, dp(24), 0)
    isClickable = true
    isFocusable = true
    typeface = Typeface.create(Typeface.DEFAULT, Typeface.BOLD)
    val (bg, fg) = when (style) {
        ButtonStyle.FILLED -> round(M3.PRIMARY, 28) to M3.ON_PRIMARY
        ButtonStyle.TONAL -> round(M3.SECONDARY_CONTAINER, 28) to M3.ON_SECONDARY_CONTAINER
        ButtonStyle.OUTLINED -> round(0, 28, M3.OUTLINE, 1) to M3.PRIMARY
        ButtonStyle.TEXT -> round(0, 28) to M3.PRIMARY
        ButtonStyle.DANGER -> round(M3.DANGER, 28) to M3.ON_DANGER
    }
    setTextColor(fg)
    background = ripple(bg, fg)
    setOnClickListener { onClick() }
}

fun Context.card(): LinearLayout = LinearLayout(this).apply {
    orientation = LinearLayout.VERTICAL
    background = round(M3.CONTAINER, 20)
    setPadding(dp(20), dp(16), dp(20), dp(16))
}

fun lp(w: Int = ViewGroup.LayoutParams.MATCH_PARENT, h: Int = ViewGroup.LayoutParams.WRAP_CONTENT) = LinearLayout.LayoutParams(w, h)

fun LinearLayout.LayoutParams.margins(l: Int, t: Int, r: Int, b: Int): LinearLayout.LayoutParams {
    setMargins(l, t, r, b)
    return this
}

/** Wi-Fi bars. Colour follows the weak-signal threshold, so a warning and an amber bar always agree. */
class BarsView(context: Context) : View(context) {
    private val on = Paint(Paint.ANTI_ALIAS_FLAG)
    private val off = Paint(Paint.ANTI_ALIAS_FLAG).apply { color = M3.OUTLINE_VARIANT }
    private val rect = RectF()
    private var bars = 0
    private var weak = false

    fun set(rssiDbm: Int?) {
        val b = Signal.bars(rssiDbm)
        val w = Signal.isWeak(rssiDbm)
        if (b == bars && w == weak) return
        bars = b
        weak = w
        invalidate()
    }

    override fun onMeasure(wSpec: Int, hSpec: Int) = setMeasuredDimension(context.dp(36), context.dp(28))

    override fun onDraw(c: Canvas) {
        on.color = if (weak) M3.WARN else M3.OK
        val gap = width / 17f
        val bw = (width - gap * (Signal.MAX_BARS - 1)) / Signal.MAX_BARS
        for (i in 0 until Signal.MAX_BARS) {
            val h = height * (i + 1) / Signal.MAX_BARS.toFloat()
            val left = i * (bw + gap)
            rect.set(left, height - h, left + bw, height.toFloat())
            c.drawRoundRect(rect, bw / 3, bw / 3, if (i < bars) on else off)
        }
    }
}

fun Context.dot(color: Int): View = View(this).apply {
    background = GradientDrawable().apply {
        shape = GradientDrawable.OVAL
        setColor(color)
    }
    layoutParams = LinearLayout.LayoutParams(dp(12), dp(12))
}
