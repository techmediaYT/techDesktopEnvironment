package com.techdesktop.preview

import android.content.Context
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Paint
import android.view.MotionEvent
import android.view.View
import android.view.KeyEvent
import java.io.BufferedInputStream
import java.io.BufferedOutputStream
import java.net.InetSocketAddress
import java.net.Socket
import java.util.concurrent.atomic.AtomicBoolean

/**
 * Minimal RFB 3.x client for QEMU's loopback VNC server.
 * Requests raw 32-bit pixels so no native image codec is needed.
 */
class VncDisplayView(context: Context) : View(context) {
    private val paint = Paint(Paint.FILTER_BITMAP_FLAG)
    private val alive = AtomicBoolean(false)
    @Volatile private var bitmap: Bitmap? = null
    @Volatile private var socket: Socket? = null
    @Volatile private var output: BufferedOutputStream? = null
    @Volatile var onConnectionState: ((String) -> Unit)? = null

    init { isFocusable = true; isFocusableInTouchMode = true }

    fun connect(host: String = "127.0.0.1", port: Int = 5900) {
        if (!alive.compareAndSet(false, true)) return
        Thread({
            try {
                val s = Socket()
                socket = s
                s.connect(InetSocketAddress(host, port), 15000)
                s.tcpNoDelay = true
                val input = BufferedInputStream(s.getInputStream())
                val out = BufferedOutputStream(s.getOutputStream())
                output = out

                val version = readBytes(input, 12)
                val versionText = String(version, Charsets.US_ASCII)
                require(versionText.startsWith("RFB 003.")) { "Unsupported VNC server: $versionText" }
                out.write("RFB 003.008\n".toByteArray(Charsets.US_ASCII)); out.flush()

                val securityCount = input.read()
                require(securityCount > 0) { "VNC server rejected the connection." }
                val security = readBytes(input, securityCount)
                require(security.contains(1.toByte())) { "VNC server requires authentication not supported by this viewer." }
                out.write(1); out.flush()
                val securityResult = readInt(input)
                require(securityResult == 0) { "VNC security negotiation failed." }
                out.write(1); out.flush() // shared session

                val serverInit = readBytes(input, 24)
                val width = u16(serverInit, 0)
                val height = u16(serverInit, 2)
                require(width > 0 && height > 0) { "VNC returned an invalid display size." }
                val nameLength = u32(serverInit, 20)
                if (nameLength > 0) readBytes(input, nameLength.coerceAtMost(1024 * 1024).toInt())

                bitmap = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888)
                // SetPixelFormat: 32bpp, 24-bit depth, little endian, true colour.
                out.write(byteArrayOf(0, 0, 0, 0, 32, 24, 0, 1, 0, -1, 0, -1, 0, -1, 16, 8, 0, 0, 0, 0)); out.flush()
                // SetEncodings: one encoding, Raw (0).
                out.write(byteArrayOf(2, 0, 0, 1, 0, 0, 0, 0)); out.flush()
                requestUpdate(out, width, height, false)
                post { onConnectionState?.invoke("Connected · ${width} × ${height}") }

                while (alive.get() && !s.isClosed) {
                    when (input.read()) {
                        0 -> {
                            readBytes(input, 1) // padding
                            val count = readU16(input)
                            repeat(count) {
                                val header = readBytes(input, 12)
                                val x = u16(header, 0); val y = u16(header, 2)
                                val w = u16(header, 4); val h = u16(header, 6)
                                val encoding = i32(header, 8)
                                require(encoding == 0) { "QEMU sent an unsupported VNC encoding: $encoding" }
                                require(x + w <= width && y + h <= height) { "VNC rectangle is outside the framebuffer." }
                                val raw = readBytes(input, w * h * 4)
                                val pixels = IntArray(w * h)
                                var p = 0
                                for (i in pixels.indices) {
                                    val b = raw[p++].toInt() and 255
                                    val g = raw[p++].toInt() and 255
                                    val r = raw[p++].toInt() and 255
                                    p++ // unused alpha byte
                                    pixels[i] = (0xff shl 24) or (r shl 16) or (g shl 8) or b
                                }
                                bitmap?.setPixels(pixels, 0, w, x, y, w, h)
                            }
                            postInvalidate()
                            requestUpdate(out, width, height, true)
                        }
                        1 -> { readBytes(input, 1); val colors = readU16(input); readBytes(input, colors * 6) }
                        2 -> post { onConnectionState?.invoke("VNC server bell") }
                        3 -> { readBytes(input, 3); val n = readInt(input); if (n > 0) readBytes(input, n.coerceAtMost(1024 * 1024)) }
                        -1 -> error("VNC server closed the connection.")
                        else -> error("Unknown VNC server message.")
                    }
                }
            } catch (e: Exception) {
                if (alive.get()) post { onConnectionState?.invoke("Display error: ${e.message ?: e.javaClass.simpleName}") }
            } finally {
                alive.set(false)
                try { socket?.close() } catch (_: Exception) {}
                socket = null
                output = null
            }
        }, "techde-vnc").start()
    }

    private fun requestUpdate(out: BufferedOutputStream, width: Int, height: Int, incremental: Boolean) {
        synchronized(out) {
            out.write(byteArrayOf(3, if (incremental) 1 else 0, 0, 0,
                (width shr 8).toByte(), width.toByte(), (height shr 8).toByte(), height.toByte()))
            out.flush()
        }
    }

    fun disconnect() {
        alive.set(false)
        try { socket?.close() } catch (_: Exception) {}
        bitmap?.recycle()
        bitmap = null
    }

    override fun onDraw(canvas: Canvas) {
        super.onDraw(canvas)
        val frame = bitmap ?: return
        val scale = minOf(width.toFloat() / frame.width, height.toFloat() / frame.height)
        val left = (width - frame.width * scale) / 2f
        val top = (height - frame.height * scale) / 2f
        canvas.drawColor(0xff080b12.toInt())
        canvas.drawBitmap(frame, null,
            android.graphics.RectF(left, top, left + frame.width * scale, top + frame.height * scale), paint)
    }

    override fun onTouchEvent(event: MotionEvent): Boolean {
        val frame = bitmap ?: return true
        val scale = minOf(width.toFloat() / frame.width, height.toFloat() / frame.height)
        val left = (width - frame.width * scale) / 2f
        val top = (height - frame.height * scale) / 2f
        val x = ((event.x - left) / scale).toInt().coerceIn(0, frame.width - 1)
        val y = ((event.y - top) / scale).toInt().coerceIn(0, frame.height - 1)
        val mask = if (event.action == MotionEvent.ACTION_UP || event.action == MotionEvent.ACTION_CANCEL) 0 else 1
        sendPointer(mask, x, y)
        return true
    }

    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean {
        sendKey(keySym(keyCode), true); return true
    }
    override fun onKeyUp(keyCode: Int, event: KeyEvent): Boolean {
        sendKey(keySym(keyCode), false); return true
    }

    fun sendText(text: String) {
        text.codePoints().forEach { codePoint ->
            val symbol = if (codePoint <= 0xff) codePoint else (0x01000000 or codePoint)
            sendKey(symbol, true)
            sendKey(symbol, false)
        }
    }

    fun sendSpecialKey(keySym: Int) {
        sendKey(keySym, true)
        sendKey(keySym, false)
    }

    private fun sendPointer(mask: Int, x: Int, y: Int) {
        val out = output ?: return
        synchronized(out) {
            try {
                out.write(byteArrayOf(5, mask.toByte(), (x shr 8).toByte(), x.toByte(), (y shr 8).toByte(), y.toByte()))
                out.flush()
            } catch (_: Exception) {}
        }
    }

    private fun sendKey(key: Int, down: Boolean) {
        if (key == 0) return
        val out = output ?: return
        synchronized(out) {
            try {
                out.write(byteArrayOf(4, if (down) 1 else 0, 0, 0,
                    (key shr 24).toByte(), (key shr 16).toByte(), (key shr 8).toByte(), key.toByte()))
                out.flush()
            } catch (_: Exception) {}
        }
    }

    private fun keySym(code: Int): Int = when (code) {
        KeyEvent.KEYCODE_ENTER -> 0xff0d
        KeyEvent.KEYCODE_DEL -> 0xff08
        KeyEvent.KEYCODE_TAB -> 0xff09
        KeyEvent.KEYCODE_ESCAPE -> 0xff1b
        KeyEvent.KEYCODE_DPAD_LEFT -> 0xff51
        KeyEvent.KEYCODE_DPAD_UP -> 0xff52
        KeyEvent.KEYCODE_DPAD_RIGHT -> 0xff53
        KeyEvent.KEYCODE_DPAD_DOWN -> 0xff54
        KeyEvent.KEYCODE_HOME -> 0xff50
        KeyEvent.KEYCODE_MOVE_END -> 0xff57
        KeyEvent.KEYCODE_PAGE_UP -> 0xff55
        KeyEvent.KEYCODE_PAGE_DOWN -> 0xff56
        in KeyEvent.KEYCODE_A..KeyEvent.KEYCODE_Z -> 'a'.code + code - KeyEvent.KEYCODE_A
        in KeyEvent.KEYCODE_0..KeyEvent.KEYCODE_9 -> '0'.code + code - KeyEvent.KEYCODE_0
        KeyEvent.KEYCODE_SPACE -> 32
        else -> 0
    }

    private fun readBytes(input: BufferedInputStream, length: Int): ByteArray {
        require(length >= 0)
        val data = ByteArray(length)
        var offset = 0
        while (offset < length) {
            val n = input.read(data, offset, length - offset)
            if (n < 0) throw java.io.EOFException("Unexpected end of VNC stream.")
            offset += n
        }
        return data
    }
    private fun readU16(input: BufferedInputStream) = (input.read() shl 8) or input.read()
    private fun readInt(input: BufferedInputStream): Int =
        (input.read() shl 24) or (input.read() shl 16) or (input.read() shl 8) or input.read()
    private fun u16(b: ByteArray, o: Int) = ((b[o].toInt() and 255) shl 8) or (b[o + 1].toInt() and 255)
    private fun u32(b: ByteArray, o: Int): Long =
        ((b[o].toLong() and 255) shl 24) or ((b[o + 1].toLong() and 255) shl 16) or
        ((b[o + 2].toLong() and 255) shl 8) or (b[o + 3].toLong() and 255)
    private fun i32(b: ByteArray, o: Int) = u32(b, o).toInt()
}
