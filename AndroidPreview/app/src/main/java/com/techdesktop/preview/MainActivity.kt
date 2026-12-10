package com.techdesktop.preview

import android.app.Activity
import android.content.Intent
import android.graphics.Color
import android.os.Bundle
import android.view.Gravity
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast

class MainActivity : Activity() {
    private val backgroundColor = Color.rgb(13, 17, 29)
    private val surfaceColor = Color.rgb(25, 32, 49)
    private val muted = Color.rgb(160, 174, 196)
    private val accent = Color.rgb(113, 190, 255)
    private val warning = Color.rgb(255, 190, 110)
    private lateinit var statusText: TextView
    private lateinit var guestText: TextView
    private lateinit var startButton: Button
    private lateinit var stopButton: Button
    private val controller: QemuVmController by lazy {
        VmSession.controller ?: QemuVmController(this).also { VmSession.controller = it }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.statusBarColor = backgroundColor
        window.navigationBarColor = backgroundColor

        val page = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(22), dp(28), dp(22), dp(24))
            setBackgroundColor(backgroundColor)
        }
        val scroll = ScrollView(this).apply { addView(page) }

        page.addView(label("techDE", 15, accent, true))
        page.addView(label("Preview", 34, Color.WHITE, true))
        page.addView(label("A complete x86_64 Linux PC, emulated on your Android tablet.", 15, muted, false)
            .apply { setPadding(0, dp(4), 0, dp(20)) })

        val statusCard = card()
        statusCard.addView(label("VIRTUAL MACHINE", 11, muted, true))
        statusText = label("Checking QEMU runtime…", 18, warning, true).apply {
            setPadding(0, dp(8), 0, dp(4))
        }
        statusCard.addView(statusText)
        guestText = label("Preparing the included Ubuntu system…", 14, muted, false)
        statusCard.addView(guestText)
        page.addView(statusCard)

        page.addView(sectionTitle("Automatic first-time setup"))
        val setup = card()
        setup.addView(label("Ubuntu 26.04 · XFCE · SDDM · tDE", 17, Color.WHITE, true))
        setup.addView(label(
            "No installer screens and no ISO selection. On its first boot, Ubuntu cloud-init automatically creates the techDE account, installs XFCE, SDDM and tDE build dependencies, downloads the tDE source, builds and installs tDE, then enables the SDDM login screen. This first boot needs internet access and can take a long time under x86_64 software emulation.",
            13, muted, false
        ))
        setup.addView(label("Login: techDE    Password: tech.DE", 13, accent, true)
            .apply { setPadding(0, dp(12), 0, 0) })
        page.addView(setup)

        page.addView(sectionTitle("Your virtual PC"))
        val vm = card()
        vm.addView(label(
            "The Ubuntu system disk is persistent. Setup runs only on its first boot; later launches continue from the installed system. The app keeps the VM disk in its private storage.",
            13, muted, false
        ))
        startButton = actionButton("Start techDE Preview") {
            try {
                controller.start()
                startForegroundService(Intent(this, QemuForegroundService::class.java))
                startActivity(Intent(this, VncActivity::class.java))
                refresh()
            } catch (e: Exception) {
                toast(e.message ?: "Could not start QEMU.")
                refresh()
            }
        }
        stopButton = actionButton("Shut down virtual PC") {
            startService(Intent(this, QemuForegroundService::class.java).setAction(QemuForegroundService.ACTION_STOP))
            Thread({
                Thread.sleep(1000)
                runOnUiThread { toast("Shutdown requested."); refresh() }
            }, "techde-vm-stop").start()
        }
        vm.addView(startButton)
        vm.addView(stopButton)
        page.addView(vm)

        page.addView(sectionTitle("Performance and graphics"))
        val performance = card()
        performance.addView(label("Software CPU translation", 17, Color.WHITE, true))
        performance.addView(label(
            "Your tablet is ARM64 while the guest is x86_64. QEMU TCG translates guest CPU instructions, so first-boot setup, compiling tDE and running the desktop will be much slower than on a PC. The VM uses standard VGA over VNC, without GPU passthrough or virgl acceleration.",
            13, muted, false
        ))
        page.addView(performance)
        page.addView(label(
            "No Android root access or privileged driver is required. The existing tDE Moonlight WebView app is not modified.",
            12, muted, false
        ).apply { setPadding(dp(4), dp(16), dp(4), 0) })

        setContentView(scroll)
        refresh()
        if (!controller.status().guestPrepared) {
            guestText.text = "Copying the bundled Ubuntu cloud image and automatic setup seed…"
            Thread({
                try {
                    controller.prepareGuest()
                    runOnUiThread { toast("Ubuntu system is ready for its automatic first boot."); refresh() }
                } catch (e: Exception) {
                    runOnUiThread {
                        guestText.text = "Guest preparation failed: " + e.message
                        toast("Could not prepare Ubuntu: " + e.message)
                        refresh()
                    }
                }
            }, "techde-guest-prepare").start()
        }
    }

    override fun onResume() { super.onResume(); if (::statusText.isInitialized) refresh() }

    private fun refresh() {
        val s = controller.status()
        statusText.text = when {
            s.running -> "QEMU is running"
            !s.runtimeInstalled -> "QEMU runtime missing"
            else -> "QEMU runtime ready"
        }
        statusText.setTextColor(if (s.runtimeInstalled) accent else warning)
        guestText.text = if (s.guestPrepared) "Ubuntu cloud image and unattended setup are ready."
            else "Preparing the Ubuntu system image…"
        startButton.isEnabled = s.runtimeInstalled && s.guestPrepared && !s.running
        stopButton.isEnabled = s.running
    }

    private fun sectionTitle(text: String) = label(text, 18, Color.WHITE, true)
        .apply { setPadding(dp(2), dp(22), 0, dp(10)) }

    private fun card() = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL
        setPadding(dp(17), dp(16), dp(17), dp(16))
        setBackgroundColor(surfaceColor)
        val params = LinearLayout.LayoutParams(-1, -2)
        params.bottomMargin = dp(10)
        layoutParams = params
    }

    private fun actionButton(text: String, action: () -> Unit) = Button(this).apply {
        this.text = text
        isAllCaps = false
        textSize = 14f
        setOnClickListener { action() }
        val params = LinearLayout.LayoutParams(-1, -2)
        params.topMargin = dp(10)
        layoutParams = params
    }

    private fun label(text: String, size: Int, color: Int, bold: Boolean) = TextView(this).apply {
        this.text = text
        textSize = size.toFloat()
        setTextColor(color)
        typeface = if (bold) android.graphics.Typeface.DEFAULT_BOLD else android.graphics.Typeface.DEFAULT
        gravity = Gravity.START
        setLineSpacing(dp(3).toFloat(), 1f)
    }

    private fun toast(message: String) = Toast.makeText(this, message, Toast.LENGTH_LONG).show()
    private fun dp(value: Int): Int = (value * resources.displayMetrics.density).toInt()
}
