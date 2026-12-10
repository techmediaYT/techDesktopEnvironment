package com.techdesktop.preview

import android.app.Activity
import android.graphics.Color
import android.graphics.Typeface
import android.os.Bundle
import android.view.Gravity
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView

class MainActivity : Activity() {
    private val backgroundColor = Color.rgb(13, 17, 29)
    private val surfaceColor = Color.rgb(25, 32, 49)
    private val muted = Color.rgb(160, 174, 196)
    private val accent = Color.rgb(113, 190, 255)
    private val warning = Color.rgb(255, 190, 110)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.statusBarColor = backgroundColor
        window.navigationBarColor = backgroundColor
        window.decorView.systemUiVisibility = 0

        val page = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(22), dp(28), dp(22), dp(24))
            setBackgroundColor(backgroundColor)
        }
        val scroll = ScrollView(this).apply { addView(page) }

        page.addView(label("techDE", 15, accent, true))
        page.addView(label("Preview", 34, Color.WHITE, true))
        page.addView(label(
            "A full x86_64 PC running tDE, emulated on your Android tablet.",
            15, muted, false
        ).apply { setPadding(0, dp(4), 0, dp(22)) })

        val status = card()
        status.addView(label("EMULATOR STATUS", 11, muted, true))
        status.addView(label("QEMU runtime not installed", 19, warning, true).apply {
            setPadding(0, dp(8), 0, dp(5))
        })
        status.addView(label(
            "This build is the native Android launcher shell. It does not yet include QEMU, a PC firmware image, or a Linux guest disk. The Start control will appear only when the emulator runtime is packaged and verified.",
            13, muted, false
        ))
        page.addView(status)

        page.addView(sectionTitle("The machine we are building"))
        val machine = card()
        machine.addView(label("x86_64 PC · QEMU system emulation", 17, Color.WHITE, true))
        machine.addView(label(
            "A real x86_64 Linux guest with an emulated PC motherboard, CPU, RAM, UEFI firmware, virtual disk and network adapter. This is not PRoot, a container, or an ARM Linux desktop.",
            13, muted, false
        ))
        page.addView(machine)

        val guest = card()
        guest.addView(label("Ubuntu x86_64 guest", 17, Color.WHITE, true))
        guest.addView(label(
            "The guest will boot its own Linux kernel and systemd. XFCE is the initial development and recovery desktop; install and select tDE through SDDM once the native tDE build is ready.",
            13, muted, false
        ))
        page.addView(guest)

        page.addView(sectionTitle("Display and controls"))
        val display = card()
        display.addView(label("QEMU framebuffer → local display", 17, Color.WHITE, true))
        display.addView(label(
            "The planned first display path is QEMU VNC bound to localhost, rendered inside this app with touch, hardware-keyboard and mouse input. The guest starts with software rendering; accelerated wlroots graphics are not promised.",
            13, muted, false
        ))
        page.addView(display)

        page.addView(sectionTitle("What to expect"))
        val performance = card()
        performance.addView(label("CPU translation is required", 17, Color.WHITE, true))
        performance.addView(label(
            "Your tablet uses an ARM64 processor while the guest is x86_64, so QEMU TCG must translate guest instructions. Expect substantially slower performance than a native PC, especially during builds. No root access or privileged host driver is intended.",
            13, muted, false
        ))
        page.addView(performance)

        val persistence = card()
        persistence.addView(label("Persistent virtual disk", 17, Color.WHITE, true))
        persistence.addView(label(
            "The guest disk and user data will live in app-private storage and survive app restarts and updates. The large guest image is intended to be downloaded or created during setup rather than bundled into the APK.",
            13, muted, false
        ))
        page.addView(persistence)

        page.addView(label(
            "This screen describes the target architecture, not a working VM yet. No Start, Pause, or Shutdown controls are shown until they are connected to a tested QEMU process.",
            12, muted, false
        ).apply { setPadding(dp(4), dp(16), dp(4), 0) })

        setContentView(scroll)
    }

    private fun sectionTitle(text: String) = label(text, 18, Color.WHITE, true).apply {
        setPadding(dp(2), dp(22), 0, dp(10))
    }

    private fun card() = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(17), dp(16), dp(17), dp(16))
        setBackgroundColor(surfaceColor)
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
