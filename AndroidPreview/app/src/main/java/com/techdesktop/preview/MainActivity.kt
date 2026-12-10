package com.techdesktop.preview

import android.app.Activity
import android.content.Intent
import android.graphics.Color
import android.net.Uri
import android.os.Bundle
import android.view.Gravity
import android.view.View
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
    private lateinit var isoText: TextView
    private lateinit var diskText: TextView
    private lateinit var bootModeText: TextView
    private lateinit var switchBootButton: Button
    private lateinit var startButton: Button
    private lateinit var stopButton: Button
    private val controller: QemuVmController by lazy {
        VmSession.controller ?: QemuVmController(this).also { VmSession.controller = it }
    }

    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode == REQUEST_ISO && resultCode == RESULT_OK) {
            val uri = data?.data ?: return
            try { contentResolver.takePersistableUriPermission(uri, Intent.FLAG_GRANT_READ_URI_PERMISSION) } catch (_: Exception) {}
            Thread({
                try {
                    controller.importInstaller(uri)
                    runOnUiThread { toast("Installer ISO copied into app storage."); refresh() }
                } catch (e: Exception) {
                    runOnUiThread { toast("ISO import failed: ${e.message}") }
                }
            }, "techde-iso-import").start()
        }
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
        page.addView(label(
            "A real x86_64 PC, emulated on your Android tablet.",
            15, muted, false
        ).apply { setPadding(0, dp(4), 0, dp(20)) })

        val statusCard = card()
        statusCard.addView(label("VIRTUAL MACHINE", 11, muted, true))
        statusText = label("Checking QEMU runtime…", 18, warning, true).apply {
            setPadding(0, dp(8), 0, dp(4))
        }
        statusCard.addView(statusText)
        statusCard.addView(label(
            "QEMU is bundled in this APK. The guest installer ISO and persistent PC disk are stored privately by the app. No separate QEMU installation or Android root access is needed.",
            13, muted, false
        ))
        page.addView(statusCard)

        page.addView(sectionTitle("1 · Included Ubuntu installer"))
        val isoCard = card()
        isoText = label("Preparing bundled Ubuntu 26.04.1 Server ISO…", 14, muted, false)
        isoCard.addView(isoText)
        isoCard.addView(actionButton("Choose a different ISO") {
            val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
                addCategory(Intent.CATEGORY_OPENABLE)
                type = "*/*"
                putExtra(Intent.EXTRA_MIME_TYPES, arrayOf("application/x-iso9660-image", "application/octet-stream"))
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION)
            }
            startActivityForResult(intent, REQUEST_ISO)
        })
        page.addView(isoCard)

        page.addView(sectionTitle("2 · Create the persistent PC disk"))
        val diskCard = card()
        diskText = label("Virtual disk not created · 24 GB allocated as a sparse file", 14, muted, false)
        diskCard.addView(diskText)
        diskCard.addView(actionButton("Create 24 GB virtual disk") {
            Thread({
                try {
                    controller.createDisk()
                    runOnUiThread { toast("Persistent virtual disk created."); refresh() }
                } catch (e: Exception) {
                    runOnUiThread { toast("Disk creation failed: ${e.message}") }
                }
            }, "techde-disk-create").start()
        })
        page.addView(diskCard)

        page.addView(sectionTitle("3 · Boot the PC"))
        val bootCard = card()
        bootModeText = label("Boot mode: installer", 13, muted, false)
        bootCard.addView(bootModeText)
        switchBootButton = actionButton("Switch to installed system") {
            val next = !controller.status().bootFromInstaller
            controller.setBootFromInstaller(next)
            refresh()
        }
        bootCard.addView(switchBootButton)
        startButton = actionButton("Start virtual PC") {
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
        bootCard.addView(startButton)
        bootCard.addView(stopButton)
        page.addView(bootCard)

        page.addView(sectionTitle("Guest configuration"))
        val guest = card()
        guest.addView(label("Ubuntu 26.04+ x86_64 · XFCE · SDDM · tDE", 17, Color.WHITE, true))
        guest.addView(label(
            "Use an x86_64 Ubuntu 26.04+ installer; current tDE sources require Qt 6.5 or newer. Install XFCE as the development and recovery desktop and SDDM as the login manager. Then build and install tDE inside the guest and select its session at login. Keep XFCE available as the fallback.",
            13, muted, false
        ))
        page.addView(guest)

        page.addView(sectionTitle("Performance and graphics"))
        val performance = card()
        performance.addView(label("Software CPU translation", 17, Color.WHITE, true))
        performance.addView(label(
            "The host tablet is ARM64 and the guest is x86_64. QEMU TCG translates guest CPU instructions, so compiling tDE and running the desktop will be much slower than on a physical PC. The VM uses standard VGA over VNC, with no GPU passthrough or virgl acceleration. Guest Mesa llvmpipe may provide software OpenGL, but tDE's Qt Quick effects and compositor performance are not guaranteed.",
            13, muted, false
        ))
        page.addView(performance)

        page.addView(label(
            "No root access or privileged Android driver is required. The guest disk is stored privately by this app and is not removed when the app is updated.",
            12, muted, false
        ).apply { setPadding(dp(4), dp(16), dp(4), 0) })

        setContentView(scroll)
        refresh()
        if (!controller.status().installerSelected) {
            isoText.text = "Copying bundled Ubuntu 26.04.1 installer to app storage…"
            Thread({
                try {
                    controller.prepareBundledInstaller()
                    runOnUiThread { toast("Bundled Ubuntu installer is ready."); refresh() }
                } catch (e: Exception) {
                    runOnUiThread {
                        isoText.text = "Bundled installer unavailable: " + e.message
                        toast("Could not prepare bundled Ubuntu ISO: " + e.message)
                        refresh()
                    }
                }
            }, "techde-bundled-iso").start()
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
        isoText.text = if (s.installerSelected) "Installer ISO ready · ${FileSize.format(java.io.File(s.diskPath).parentFile?.resolve("installer.iso")?.length() ?: 0L)}" else "No installer ISO selected"
        diskText.text = if (s.diskCreated) "Persistent 24 GB virtual disk ready" else "Virtual disk not created · 24 GB sparse disk"
        bootModeText.text = if (s.bootFromInstaller) "Boot mode: installer ISO" else "Boot mode: installed virtual disk"
        switchBootButton.text = if (s.bootFromInstaller) "Switch to installed system" else "Switch back to installer ISO"
        switchBootButton.isEnabled = s.installerSelected
        startButton.isEnabled = s.runtimeInstalled && s.diskCreated && (!s.bootFromInstaller || s.installerSelected) && !s.running
        stopButton.isEnabled = s.running
    }

    private fun sectionTitle(text: String) = label(text, 18, Color.WHITE, true).apply {
        setPadding(dp(2), dp(22), 0, dp(10))
    }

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

    companion object { private const val REQUEST_ISO = 1001 }

    private fun toast(message: String) = Toast.makeText(this, message, Toast.LENGTH_LONG).show()
    private fun dp(value: Int): Int = (value * resources.displayMetrics.density).toInt()
}

private object FileSize {
    fun format(bytes: Long): String = when {
        bytes >= 1024L * 1024L * 1024L -> "${bytes / (1024L * 1024L * 1024L)} GB"
        bytes >= 1024L * 1024L -> "${bytes / (1024L * 1024L)} MB"
        else -> "${bytes} bytes"
    }
}
