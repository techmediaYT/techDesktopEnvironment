package com.techdesktop.preview

import android.app.Activity
import android.graphics.Color
import android.os.Bundle
import android.text.InputType
import android.view.Gravity
import android.view.ViewGroup
import android.widget.Button
import android.widget.EditText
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
            setPadding(dp(16), dp(10), dp(16), dp(10))
        }
        display = VncDisplayView(this).apply {
            onConnectionState = { status.text = it }
        }
        root.addView(status, LinearLayout.LayoutParams(-1, dp(42)))
        root.addView(display, LinearLayout.LayoutParams(-1, 0, 1f))

        val inputRow = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER_VERTICAL
            setPadding(dp(8), dp(5), dp(8), dp(5))
        }
        val textInput = EditText(this).apply {
            hint = "Type into the Linux guest"
            textSize = 14f
            setSingleLine(true)
            inputType = InputType.TYPE_CLASS_TEXT or InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
            setTextColor(Color.WHITE)
            setHintTextColor(Color.LTGRAY)
        }
        inputRow.addView(textInput, LinearLayout.LayoutParams(0, dp(48), 1f))
        inputRow.addView(Button(this).apply {
            text = "Send"
            isAllCaps = false
            setOnClickListener {
                display.sendText(textInput.text?.toString().orEmpty())
                textInput.text?.clear()
                display.requestFocus()
            }
        }, LinearLayout.LayoutParams(dp(82), dp(48)))
        root.addView(inputRow)

        val keys = LinearLayout(this).apply {
            orientation = LinearLayout.HORIZONTAL
            gravity = Gravity.CENTER
            setPadding(dp(5), 0, dp(5), dp(6))
        }
        val controls = listOf(
            "Esc" to 0xff1b,
            "Tab" to 0xff09,
            "Enter" to 0xff0d,
            "←" to 0xff51,
            "↑" to 0xff52,
            "↓" to 0xff54,
            "→" to 0xff53
        )
        controls.forEach { (label, symbol) ->
            keys.addView(Button(this).apply {
                text = label
                textSize = 11f
                isAllCaps = false
                minWidth = 0
                setPadding(dp(3), 0, dp(3), 0)
                setOnClickListener { display.sendSpecialKey(symbol) }
            }, LinearLayout.LayoutParams(0, dp(42), 1f).apply {
                marginStart = dp(2)
                marginEnd = dp(2)
            })
        }
        root.addView(keys)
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

    private fun dp(value: Int): Int = (value * resources.displayMetrics.density).toInt()

    override fun onDestroy() {
        display.disconnect()
        super.onDestroy()
    }
}
