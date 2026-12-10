package com.techdesktop.preview

import android.app.Activity
import android.graphics.Color
import android.graphics.Typeface
import android.os.Bundle
import android.view.Gravity
import android.view.View
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView

class MainActivity : Activity() {
    private val background = Color.rgb(13, 17, 29)
    private val surface = Color.rgb(25, 32, 49)
    private val muted = Color.rgb(160, 174, 196)
    private val accent = Color.rgb(113, 190, 255)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.statusBarColor = background
        window.navigationBarColor = background
        window.decorView.systemUiVisibility = 0

        val page = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(22), dp(28), dp(22), dp(24))
            setBackgroundColor(background)
        }
        val scroll = ScrollView(this).apply { addView(page) }

        page.addView(label("techDE", 15, accent, true))
        page.addView(label("Preview", 34, Color.WHITE, true))
        page.addView(label("A Linux development environment for Android tablets.", 15, muted, false).apply {
            setPadding(0, dp(4), 0, dp(22))
        })

        val status = card()
        status.addView(label("ENVIRONMENT STATUS", 11, muted, true))
        status.addView(label("Runtime integration in progress", 19, Color.WHITE, true).apply {
            setPadding(0, dp(8), 0, dp(5))
        })
        status.addView(label(
            "This is the separate native Android app. The Linux runtime is not installed yet; no fake Start button is shown.",
            13, muted, false
        ))
        page.addView(status)

        page.addView(sectionTitle("Development environment"))
        val desktop = card()
        desktop.addView(label("Ubuntu ARM64 userspace", 17, Color.WHITE, true))
        desktop.addView(label("Planned: XFCE desktop, terminal, file manager, persistent home directory and touchscreen-friendly remote display.", 13, muted, false))
        page.addView(desktop)

        val build = card()
        build.addView(label("Build techDesktopEnvironment", 17, Color.WHITE, true))
        build.addView(label("The app will provide a build/install workflow for tDE inside the Linux environment, while retaining XFCE as a recovery desktop.", 13, muted, false))
        page.addView(build)

        page.addView(sectionTitle("Virtual machine controls"))
        val controls = card()
        controls.addView(label("Start · Pause · Resume · Shutdown · Restart", 15, Color.WHITE, true))
        controls.addView(label("A native ARM64 userspace is the preferred path on Android. Full x86 QEMU emulation would be optional, not the default.", 13, muted, false))
        page.addView(controls)

        val note = label(
            "Nothing in this preview requires root access. The runtime design must respect Android's process, storage and background-execution limits.",
            12, muted, false
        ).apply { setPadding(dp(4), dp(16), dp(4), 0) }
        page.addView(note)

        setContentView(scroll)
    }

    private fun sectionTitle(text: String) = label(text, 18, Color.WHITE, true).apply {
        setPadding(dp(2), dp(22), 0, dp(10))
    }

    private fun card() = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(17), dp(16), dp(17), dp(16))
        setBackgroundColor(surface)
        val params = LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT
        )
        params.bottomMargin = dp(10)
        layoutParams = params
    }

    private fun label(text: String, size: Int, color: Int, bold: Boolean) = TextView(this).apply {
        this.text = text
        textSize = size.toFloat()
        setTextColor(color)
        typeface = if (bold) Typeface.DEFAULT_BOLD else Typeface.DEFAULT
        gravity = Gravity.START
        setLineSpacing(dp(3).toFloat(), 1f)
    }

    private fun dp(value: Int): Int = (value * resources.displayMetrics.density).toInt()
}
