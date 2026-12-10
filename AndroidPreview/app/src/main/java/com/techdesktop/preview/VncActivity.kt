package com.techdesktop.preview

import android.app.Activity
import android.graphics.Color
import android.os.Bundle
import android.view.Gravity
import android.widget.LinearLayout
import android.widget.TextView

class VncActivity : Activity() {
    private lateinit var display: VncDisplayView
    private lateinit var status: TextView

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.statusBarColor = Color.rgb(8, 11, 18)
        window.navigationBarColor = Color.rgb(8, 11, 18)

        val root = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setBackgroundColor(Color.rgb(8, 11, 18))
        }
        status = TextView(this).apply {
            text = "Connecting to the emulated PC…"
            setTextColor(Color.WHITE)
            textSize = 13f
            gravity = Gravity.CENTER_VERTICAL
            setPadding(16, 10, 16, 10)
        }
        display = VncDisplayView(this).apply {
            onConnectionState = { status.text = it }
        }
        root.addView(status, LinearLayout.LayoutParams(-1, 44))
        root.addView(display, LinearLayout.LayoutParams(-1, 0, 1f))
        setContentView(root)
        display.requestFocus()
        Thread({
            var connected = false
            for (attempt in 0 until 30) {
                if (isFinishing) return@Thread
                try {
                    java.net.Socket().use { socket ->
                        socket.connect(java.net.InetSocketAddress("127.0.0.1", 5900), 400)
                    }
                    connected = true
                    break
                } catch (_: Exception) {
                    Thread.sleep(500)
                }
            }
            runOnUiThread {
                if (connected) display.connect()
                else {
                    val log = VmSession.controller?.logFile()
                    val detail = try { if (log?.isFile == true) log.readText().take(500) else "" } catch (_: Exception) { "" }
                    status.text = if (detail.isNotBlank()) detail else "QEMU did not open its VNC display. Check the runtime package."
                }
            }
        }, "techde-vnc-wait").start()
    }

    override fun onDestroy() {
        display.disconnect()
        super.onDestroy()
    }
}
