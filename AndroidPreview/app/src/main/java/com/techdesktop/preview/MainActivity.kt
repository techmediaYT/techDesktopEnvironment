package com.techdesktop.preview

import android.app.Activity
import android.app.Dialog
import android.app.ActivityManager
import android.content.Context
import android.content.Intent
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Path
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.os.Bundle
import android.os.Handler
import android.os.Looper
import android.view.Gravity
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.view.View
import android.view.animation.DecelerateInterpolator
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import android.widget.Toast
import java.io.RandomAccessFile
import kotlin.math.max

class MainActivity : Activity() {
    private val bg = Color.rgb(13, 14, 29)
    private val panel = Color.rgb(29, 29, 58)
    private val accent = Color.rgb(174, 105, 255)
    private val blue = Color.rgb(63, 154, 255)
    private val green = Color.rgb(65, 220, 151)
    private val amber = Color.rgb(255, 195, 72)
    private val muted = Color.rgb(169, 174, 202)
    private lateinit var state: TextView
    private lateinit var detail: TextView
    private lateinit var start: Button
    private lateinit var go: Button
    private lateinit var restart: Button
    private lateinit var stop: Button
    private lateinit var cpu: TextView
    private lateinit var ram: TextView
    private lateinit var graph: Graph
    private val handler = Handler(Looper.getMainLooper())
    private var lastCpu = cpuTimes()
    private val cpuSamples = ArrayDeque<Float>()
    private val ramSamples = ArrayDeque<Float>()
    private val vm: QemuVmController by lazy {
        VmSession.controller ?: QemuVmController(this).also { VmSession.controller = it }
    }
    private val ticker = object : Runnable {
        override fun run() {
            if (isFinishing) return
            sample()
            refresh()
            handler.postDelayed(this, 1500)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.statusBarColor = Color.TRANSPARENT
        window.navigationBarColor = Color.TRANSPARENT
        enableImmersiveMode()
        val page = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(20), dp(20), dp(20), dp(26))
            background = GradientDrawable(GradientDrawable.Orientation.TL_BR,
                intArrayOf(Color.rgb(49, 25, 82), bg, Color.rgb(11, 18, 42)))
        }
        val scroll = ScrollView(this).apply { isFillViewport = true; addView(page) }
        val header = LinearLayout(this).apply { gravity = Gravity.CENTER_VERTICAL }
        header.addView(brand(), LinearLayout.LayoutParams(dp(82), dp(82)))
        val names = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }
        names.addView(label("techDE", 15, accent, true))
        names.addView(label("Preview", 32, Color.WHITE, true))
        names.addView(label("Your virtual Linux PC", 13, muted, false))
        header.addView(names, LinearLayout.LayoutParams(0, -2, 1f))
        header.addView(button("⋮", false) { menu() }, LinearLayout.LayoutParams(dp(48), dp(48)))
        page.addView(header)
        page.addView(section("VIRTUAL MACHINE"))
        val status = card()
        state = label("Checking QEMU…", 20, blue, true)
        detail = label("Checking system image", 13, muted, false)
        status.addView(state); status.addView(detail)
        page.addView(enter(status, 0))

        page.addView(section("YOUR VIRTUAL PC"))
        val controls = card()
        controls.addView(label("Ubuntu 26.04  ·  XFCE  ·  SDDM  ·  tDE", 16, Color.WHITE, true))
        controls.addView(label("Preconfigured x86_64 Linux PC. No installer or compilation is required on your tablet. Your virtual disk remains in app storage.", 13, muted, false))
        start = button("▶   Start techDE Preview", true) {
            action("Starting virtual PC…") {
                vm.start()
                startForegroundService(Intent(this, QemuForegroundService::class.java))
                openVmWhenReady()
            }
        }
        go = button("↗   Go to VM", false) { startActivity(Intent(this, VncActivity::class.java)) }
        restart = button("⟳   Restart virtual PC", false) {
            action("Restarting virtual PC…") {
                vm.stop()
                Thread.sleep(700)
                vm.start()
                startForegroundService(Intent(this, QemuForegroundService::class.java))
                openVmWhenReady()
            }
        }
        stop = button("■   Shut down virtual PC", false) {
            action("Stopping virtual PC…") {
                vm.stop()
                startService(Intent(this, QemuForegroundService::class.java).setAction(QemuForegroundService.ACTION_STOP))
            }
        }
        controls.addView(start); controls.addView(go); controls.addView(restart); controls.addView(stop)
        page.addView(enter(controls, 90))

        page.addView(section("PERFORMANCE"))
        val row = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        val cpuBox = metric("HOST CPU", blue); cpu = cpuBox.second
        val ramBox = metric("HOST MEMORY", green); ram = ramBox.second
        row.addView(cpuBox.first, LinearLayout.LayoutParams(0, -2, 1f).apply { marginEnd = dp(5) })
        row.addView(ramBox.first, LinearLayout.LayoutParams(0, -2, 1f).apply { marginStart = dp(5) })
        page.addView(row)
        val chart = card()
        chart.addView(label("LIVE HOST ACTIVITY", 11, muted, true))
        graph = Graph(this).apply { layoutParams = LinearLayout.LayoutParams(-1, dp(145)) }
        chart.addView(graph)
        chart.addView(label("CPU and RAM are measured on Android, not inside the guest.", 11, muted, false))
        chart.addView(label("GPU · Unavailable (standard VGA; no virgl acceleration)", 12, amber, true))
        page.addView(enter(chart, 170))

        page.addView(section("TOOLS & DIAGNOSTICS"))
        val tools = card()
        tools.addView(button("View QEMU diagnostics and boot log", false) { diagnostics() })
        tools.addView(button("Virtual machine information", false) { info() })
        tools.addView(button("Open display and input", false) {
            if (vm.status().running) startActivity(Intent(this, VncActivity::class.java))
            else toast("Start the virtual PC first.")
        })
        page.addView(enter(tools, 240))
        page.addView(label("techDE Preview · Moonlight edition\nARM64 Android host · x86_64 guest · QEMU TCG", 11, muted, false)
            .apply { gravity = Gravity.CENTER; setPadding(dp(8), dp(22), dp(8), 0) })
        setContentView(scroll)
        sample()
        refresh()
        handler.post(ticker)
        if (!vm.status().guestPrepared) {
            detail.text = "Preparing bundled Ubuntu image…"
            Thread({
                try { vm.prepareGuest(); runOnUiThread { toast("techDE system image is ready."); refresh() } }
                catch (e: Exception) { runOnUiThread { detail.text = "Guest preparation failed: " + e.message; refresh() } }
            }, "techde-guest-prepare").start()
        }
    }

    override fun onResume() { super.onResume(); enableImmersiveMode(); if (::state.isInitialized) refresh(); handler.removeCallbacks(ticker); handler.post(ticker) }
    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) enableImmersiveMode()
    }

    @Suppress("DEPRECATION")
    private fun enableImmersiveMode() {
        if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.R) {
            window.setDecorFitsSystemWindows(false)
            window.insetsController?.let { controller ->
                controller.hide(WindowInsets.Type.statusBars() or WindowInsets.Type.navigationBars())
                controller.systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
            }
        } else {
            window.decorView.systemUiVisibility = (View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                or View.SYSTEM_UI_FLAG_FULLSCREEN
                or View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                or View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                or View.SYSTEM_UI_FLAG_LAYOUT_STABLE)
        }
    }
    override fun onPause() { handler.removeCallbacks(ticker); super.onPause() }

    private fun refresh() {
        if (!::state.isInitialized) return
        val s = vm.status()
        state.text = if (s.running) "QEMU is running" else if (!s.runtimeInstalled) "QEMU runtime missing" else "Virtual PC is stopped"
        state.setTextColor(if (s.running) green else if (s.runtimeInstalled) blue else amber)
        detail.text = when {
            !s.runtimeInstalled -> "ARM64 QEMU runtime is not packaged correctly."
            !s.guestPrepared -> "Preparing persistent Ubuntu system disk…"
            s.running -> "VM process active · Open its display or inspect diagnostics."
            else -> "System image ready · Waiting to start"
        }
        start.isEnabled = s.runtimeInstalled && s.guestPrepared && !s.running
        go.isEnabled = s.running
        restart.isEnabled = s.runtimeInstalled && s.guestPrepared && s.running
        stop.isEnabled = s.running
    }

    private fun sample() {
        val now = cpuTimes()
        val before = lastCpu
        lastCpu = now
        if (before != null && now != null) {
            val total = (now.first - before.first).coerceAtLeast(1)
            val idle = (now.second - before.second).coerceAtLeast(0)
            val value = ((total - idle).toFloat() / total * 100f).coerceIn(0f, 100f)
            cpuSamples.addLast(value); while (cpuSamples.size > 36) cpuSamples.removeFirst()
            cpu.text = value.toInt().toString() + "%"
        }
        val manager = getSystemService(Context.ACTIVITY_SERVICE) as ActivityManager
        val memory = ActivityManager.MemoryInfo()
        manager.getMemoryInfo(memory)
        val used = (memory.totalMem - memory.availMem).coerceAtLeast(0)
        val percent = used.toFloat() / memory.totalMem.coerceAtLeast(1) * 100f
        ramSamples.addLast(percent); while (ramSamples.size > 36) ramSamples.removeFirst()
        ram.text = String.format("%.1f / %.1f GB", used / 1073741824.0, memory.totalMem / 1073741824.0)
        if (::graph.isInitialized) graph.update(cpuSamples.toList(), ramSamples.toList())
    }

    private fun cpuTimes(): Pair<Long, Long>? = try {
        RandomAccessFile("/proc/stat", "r").use {
            val v = it.readLine().trim().split(Regex("\\s+")).drop(1).map { n -> n.toLong() }
            Pair(v.sum(), v.getOrElse(3) { 0L } + v.getOrElse(4) { 0L })
        }
    } catch (_: Exception) { null }

    private fun metric(title: String, color: Int): Pair<LinearLayout, TextView> {
        val box = card()
        box.addView(label(title, 10, muted, true))
        val value = label("—", 20, color, true).apply { setPadding(0, dp(6), 0, 0) }
        box.addView(value)
        return Pair(box, value)
    }

    private fun brand(): View {
        val box = LinearLayout(this).apply {
            gravity = Gravity.CENTER
            background = GradientDrawable(GradientDrawable.Orientation.TL_BR,
                intArrayOf(Color.rgb(123, 61, 198), Color.rgb(43, 32, 91))).apply { cornerRadius = dp(22).toFloat() }
        }
        box.addView(TextView(this).apply {
            text = "tDE"; textSize = 23f; setTextColor(Color.WHITE)
            typeface = Typeface.create("sans-serif-black", Typeface.BOLD); gravity = Gravity.CENTER
        }, LinearLayout.LayoutParams(-1, -1))
        val robot = android.widget.ImageView(this).apply {
            setImageResource(com.techdesktop.preview.R.drawable.android_bot_2023)
            background = GradientDrawable().apply { shape = GradientDrawable.OVAL; setColor(Color.rgb(72, 232, 139)); setStroke(dp(3), Color.rgb(36, 25, 65)) }
            setPadding(dp(6), dp(6), dp(6), dp(6))
        }
        box.addView(robot, LinearLayout.LayoutParams(dp(34), dp(34)).apply {
            gravity = Gravity.BOTTOM or Gravity.END; marginEnd = dp(2); bottomMargin = dp(2)
        })
        return box
    }

    private fun section(text: String) = label(text, 12, Color.rgb(198, 174, 255), true).apply { setPadding(dp(3), dp(21), 0, dp(9)) }
    private fun card() = LinearLayout(this).apply {
        orientation = LinearLayout.VERTICAL; setPadding(dp(16), dp(15), dp(16), dp(15))
        background = GradientDrawable(GradientDrawable.Orientation.TL_BR, intArrayOf(Color.rgb(40, 39, 77), panel)).apply {
            cornerRadius = dp(19).toFloat(); setStroke(dp(1), Color.argb(65, 184, 146, 255))
        }
        layoutParams = LinearLayout.LayoutParams(-1, -2).apply { bottomMargin = dp(10) }
    }
    private fun enter(v: View, delay: Long): View {
        v.alpha = 0f; v.translationY = dp(14).toFloat()
        v.post { v.animate().alpha(1f).translationY(0f).setStartDelay(delay).setDuration(450).setInterpolator(DecelerateInterpolator()).start() }
        return v
    }
    private fun button(text: String, primary: Boolean, click: () -> Unit) = Button(this).apply {
        this.text = text; isAllCaps = false; textSize = 14f; setTextColor(Color.WHITE)
        background = GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,
            if (primary) intArrayOf(Color.rgb(135, 72, 220), Color.rgb(83, 83, 204)) else intArrayOf(Color.rgb(56, 52, 86), Color.rgb(43, 45, 70))).apply { cornerRadius = dp(13).toFloat() }
        setOnClickListener {
            animate().scaleX(.98f).scaleY(.98f).setDuration(70).withEndAction {
                animate().scaleX(1f).scaleY(1f).setDuration(100).start(); click()
            }.start()
        }
        layoutParams = LinearLayout.LayoutParams(-1, dp(48)).apply { topMargin = dp(7) }
    }
    private fun label(text: String, size: Int, color: Int, bold: Boolean) = TextView(this).apply {
        this.text = text; textSize = size.toFloat(); setTextColor(color)
        typeface = if (bold) Typeface.DEFAULT_BOLD else Typeface.DEFAULT
        gravity = Gravity.START; setLineSpacing(dp(3).toFloat(), 1f)
    }
    private fun action(message: String, task: () -> Unit) {
        toast(message)
        Thread({
            try { task(); runOnUiThread { refresh() } }
            catch (e: Exception) { runOnUiThread { toast(e.message ?: "VM operation failed."); refresh() } }
        }, "techde-vm-action").start()
    }
    private fun openVmWhenReady() {
        Thread({
            repeat(20) {
                if (vm.status().running) { runOnUiThread { startActivity(Intent(this, VncActivity::class.java)); refresh() }; return@Thread }
                Thread.sleep(250)
            }
            runOnUiThread { refresh(); toast("QEMU did not remain running. Check diagnostics.") }
        }, "techde-vm-open").start()
    }
    private fun diagnostics() {
        val file = vm.logFile()
        val log = try { if (file.isFile) file.readText().takeLast(12000) else "No QEMU log yet. Start the VM first." }
            catch (e: Exception) { "Cannot read QEMU log: " + e.message }
        showPopup("QEMU diagnostics", log, listOf("Copy" to { val cb = getSystemService(Context.CLIPBOARD_SERVICE) as android.content.ClipboardManager; cb.setPrimaryClip(android.content.ClipData.newPlainText("QEMU log", log)); toast("Diagnostics copied.") }, "Close" to {}))
    }
    private fun info() {
        val s = vm.status()
        val message = "Runtime: " + if (s.runtimeInstalled) "available" else "missing"
        val all = message + "\nGuest disk: " + (if (s.guestPrepared) "prepared" else "not ready") +
            "\nVM process: " + (if (s.running) "running" else "stopped") +
            "\nHost: ARM64 Android\nGuest: x86_64 Ubuntu\nAcceleration: QEMU TCG software translation\nDisplay: standard VGA over local VNC\nLogin: techDE"
        showPopup("Virtual PC information", all, listOf("Close" to {}))
    }
    private fun menu() {
        showPopup("techDE Preview", "What would you like to open?", listOf("Diagnostics" to { diagnostics() }, "Virtual PC information" to { info() }, "Open VM display" to { if (vm.status().running) startActivity(Intent(this, VncActivity::class.java)) else toast("The virtual PC is stopped.") }, "Cancel" to {}))
    }
    private fun showPopup(title: String, message: String, actions: List<Pair<String, () -> Unit>>) {
        val dialog = Dialog(this)
        val shell = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            setPadding(dp(22), dp(20), dp(22), dp(16))
            background = GradientDrawable(GradientDrawable.Orientation.TL_BR,
                intArrayOf(Color.rgb(48, 34, 83), Color.rgb(24, 24, 49))).apply {
                cornerRadius = dp(22).toFloat()
                setStroke(dp(1), Color.argb(110, 174, 105, 255))
            }
        }
        shell.addView(label(title, 20, Color.WHITE, true))
        val body = TextView(this).apply {
            text = message; textSize = 13f; setTextColor(muted)
            setPadding(0, dp(12), 0, dp(18)); typeface = Typeface.create("sans-serif", Typeface.NORMAL)
        }
        val scroller = ScrollView(this).apply { addView(body) }
        shell.addView(scroller, LinearLayout.LayoutParams(-1, -2).apply { weight = 1f })
        val buttons = LinearLayout(this).apply { gravity = Gravity.END; orientation = LinearLayout.HORIZONTAL }
        actions.forEach { (caption, callback) ->
            val b = Button(this).apply {
                text = caption; isAllCaps = false; textSize = 12f; setTextColor(Color.WHITE)
                background = GradientDrawable().apply {
                    setColor(if (caption == actions.firstOrNull()?.first) Color.rgb(111, 69, 190) else Color.rgb(58, 52, 86))
                    cornerRadius = dp(11).toFloat()
                }
                setOnClickListener { dialog.dismiss(); callback() }
            }
            buttons.addView(b, LinearLayout.LayoutParams(-2, dp(42)).apply { marginStart = dp(7) })
        }
        shell.addView(buttons)
        dialog.setContentView(shell)
        dialog.window?.apply {
            setBackgroundDrawableResource(android.R.color.transparent)
            setDimAmount(.62f)
            addFlags(android.view.WindowManager.LayoutParams.FLAG_DIM_BEHIND)
            setLayout((resources.displayMetrics.widthPixels * .82f).toInt(), -2)
            setGravity(Gravity.CENTER)
        }
        dialog.show()
        dialog.window?.setLayout((resources.displayMetrics.widthPixels * .82f).toInt(), -2)
    }

    private fun toast(text: String) {
        val dialog = Dialog(this)
        val pill = TextView(this).apply {
            this.text = text; textSize = 13f; setTextColor(Color.WHITE)
            setPadding(dp(18), dp(13), dp(18), dp(13))
            background = GradientDrawable().apply {
                setColor(Color.rgb(48, 38, 77)); cornerRadius = dp(18).toFloat()
                setStroke(dp(1), Color.argb(100, 174, 105, 255))
            }
        }
        dialog.setContentView(pill)
        dialog.window?.apply {
            setBackgroundDrawableResource(android.R.color.transparent)
            addFlags(android.view.WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE or android.view.WindowManager.LayoutParams.FLAG_DIM_BEHIND)
            setDimAmount(0f); setGravity(Gravity.BOTTOM or Gravity.CENTER_HORIZONTAL)
            setLayout(-2, -2); attributes = attributes.apply { y = dp(36) }
        }
        dialog.show()
        dialog.window?.setLayout(-2, -2)
        handler.postDelayed({ if (dialog.isShowing) dialog.dismiss() }, 2300)
    }
    private fun dp(v: Int) = (v * resources.displayMetrics.density).toInt()

    private inner class Graph(context: Context) : View(context) {
        private val cpuPaint = Paint(3).apply { color = blue; strokeWidth = dp(2).toFloat(); style = Paint.Style.STROKE }
        private val ramPaint = Paint(3).apply { color = green; strokeWidth = dp(2).toFloat(); style = Paint.Style.STROKE }
        private val fill = Paint(3).apply { color = Color.argb(35, 63, 154, 255) }
        private var c = emptyList<Float>()
        private var r = emptyList<Float>()
        fun update(cpu: List<Float>, ram: List<Float>) { c = cpu; r = ram; invalidate() }
        override fun onDraw(canvas: Canvas) {
            super.onDraw(canvas)
            val l = dp(4).toFloat(); val right = width - dp(4).toFloat()
            val top = dp(8).toFloat(); val bottom = height - dp(8).toFloat()
            val grid = Paint(3).apply { color = Color.argb(45, 210, 210, 255) }
            for (i in 0..3) { val y = top + (bottom - top) * i / 3f; canvas.drawLine(l, y, right, y, grid) }
            series(canvas, c, l, right, top, bottom, cpuPaint, true)
            series(canvas, r, l, right, top, bottom, ramPaint, false)
        }
        private fun series(canvas: Canvas, values: List<Float>, l: Float, right: Float, top: Float, bottom: Float, paint: Paint, shaded: Boolean) {
            if (values.isEmpty()) return
            val p = Path()
            values.forEachIndexed { i, v ->
                val x = l + (right - l) * i / max(1, values.size - 1)
                val y = bottom - (bottom - top) * v.coerceIn(0f, 100f) / 100f
                if (i == 0) p.moveTo(x, y) else p.lineTo(x, y)
            }
            if (shaded) { val area = Path(p); area.lineTo(right, bottom); area.lineTo(l, bottom); area.close(); canvas.drawPath(area, fill) }
            canvas.drawPath(p, paint)
        }
    }
}
