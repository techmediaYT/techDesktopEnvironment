package com.techdesktop.preview

import android.content.Context
import java.io.File
import java.io.FileOutputStream
import java.util.concurrent.atomic.AtomicBoolean

/** Persistent, pre-baked Ubuntu guest: tDE is already built in CI, so a boot goes straight to the desktop. */
class QemuVmController(context: Context) {
    private val app = context.applicationContext
    private val root = File(app.filesDir, "techde-vm")
    private val runtime = File(app.filesDir, "qemu")
    private val qemu = File(app.applicationInfo.nativeLibraryDir, "libqemu-system-x86_64.so")
    private val disk = File(root, "techde-baked.qcow2")
    private val log = File(root, "qemu.log")
    private val preferences = app.getSharedPreferences("techde-preview-vm", Context.MODE_PRIVATE)
    private val running = AtomicBoolean(false)
    @Volatile private var vmThread: Thread? = null

    data class Status(val runtimeInstalled: Boolean, val guestPrepared: Boolean, val running: Boolean)

    init { root.mkdirs() }

    fun status() = Status(
        runtimeInstalled = qemu.isFile,
        guestPrepared = disk.isFile && disk.length() > 300L * 1024L * 1024L,
        running = running.get()
    )

    /** Copy embedded guest assets once; the writable qcow2 becomes the persistent VM disk. */
    @Synchronized
    fun prepareGuest() {
        root.mkdirs()
        // The baked disk ships inside the APK; a new APK carries a new image, so replace the
        // writable copy (and any state in it) whenever the app was updated.
        val stamp = app.packageManager.getPackageInfo(app.packageName, 0).lastUpdateTime
        if (preferences.getLong("guest_stamp", 0L) != stamp) {
            disk.delete()
            File(root, "ubuntu-26.04-cloudimg-amd64.qcow2").delete()
            File(root, "seed.iso").delete()
        }
        copyAssetIfMissing("ubuntu/techde-baked.qcow2", disk, 300L * 1024L * 1024L)
        preferences.edit().putLong("guest_stamp", stamp).apply()
    }

    private fun copyAssetIfMissing(asset: String, destination: File, minimumBytes: Long) {
        if (destination.isFile && destination.length() > minimumBytes) return
        val temp = File(root, destination.name + ".part")
        temp.delete()
        app.assets.open(asset).use { input ->
            FileOutputStream(temp).use { output -> input.copyTo(output) }
        }
        check(temp.length() > minimumBytes) { "Bundled guest asset is missing or incomplete: $asset" }
        if (!temp.renameTo(destination)) {
            temp.copyTo(destination, overwrite = true)
            temp.delete()
        }
    }

    @Synchronized
    fun start() {
        check(!running.get()) { "The virtual machine is already running." }
        check(qemu.isFile) { "The Android ARM64 QEMU runtime is not packaged in this APK yet." }
        check(status().guestPrepared) { "The Ubuntu guest image is still being prepared." }
        ensureFirmware()

        val args = mutableListOf(
            "qemu-system-x86_64",
            "-name", "techDE Preview",
            "-L", File(runtime, "roms").absolutePath,
            "-machine", "q35,accel=tcg",
            "-cpu", "max",
            "-smp", "1",
            "-m", "2048",
            "-rtc", "base=utc",
            "-drive", "if=none,id=osdisk,format=qcow2,file=${disk.absolutePath},cache=writeback",
            "-device", "virtio-blk-pci,drive=osdisk",
            "-boot", "order=c,menu=off",
            "-netdev", "user,id=net0",
            "-device", "virtio-net-pci,netdev=net0",
            "-usb",
            "-device", "usb-tablet",
            "-vga", "std",
            "-display", "none",
            "-monitor", "none",
            "-serial", "none",
            "-parallel", "none",
            "-vnc", "127.0.0.1:0"
        )

        check(running.compareAndSet(false, true)) { "The virtual machine is already starting." }
        vmThread = Thread({
            try {
                val result = QemuNative.run(qemu.absolutePath, root.absolutePath, runtime.absolutePath, args.toTypedArray())
                log.writeText(result)
            } catch (e: Throwable) {
                log.writeText("QEMU native bridge failed: ${e.message}")
            } finally {
                running.set(false)
            }
        }, "techde-qemu-main-loop").also { it.start() }
    }

    private fun ensureFirmware() {
        val target = File(runtime, "roms")
        val expectedBios = File(target, "bios-256k.bin")
        val runtimeVersion = "limbo-qemu-5.1.0-887c6a68"
        if (preferences.getString("roms_version", "") == runtimeVersion && expectedBios.isFile) return
        target.deleteRecursively()
        target.mkdirs()

        fun copyTree(assetPath: String, destination: File) {
            val children = app.assets.list(assetPath) ?: emptyArray()
            if (children.isEmpty()) {
                try {
                    app.assets.open(assetPath).use { input ->
                        destination.parentFile?.mkdirs()
                        destination.outputStream().use { output -> input.copyTo(output) }
                    }
                } catch (_: java.io.IOException) { }
            } else {
                destination.mkdirs()
                for (child in children) copyTree("$assetPath/$child", File(destination, child))
            }
        }

        copyTree("qemu/roms", target)
        check(expectedBios.isFile) { "QEMU BIOS files are missing from this APK. Rebuild with the Android QEMU runtime artifact." }
        preferences.edit().putString("roms_version", runtimeVersion).apply()
    }

    @Synchronized
    fun stop() {
        if (!running.get()) return
        try {
            QemuNative.stop()
            vmThread?.join(10000)
        } catch (_: InterruptedException) {
            Thread.currentThread().interrupt()
        }
    }

    fun logFile() = log
    fun diskFile() = disk
}
