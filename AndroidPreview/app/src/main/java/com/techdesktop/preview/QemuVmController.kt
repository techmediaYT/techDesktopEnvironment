package com.techdesktop.preview

import android.content.Context
import android.net.Uri
import java.io.File
import java.io.FileOutputStream
import java.io.RandomAccessFile
import java.util.concurrent.atomic.AtomicBoolean

/**
 * Owns the persistent guest files and runs the Android QEMU shared library
 * through the JNI bridge. The large guest disk is never stored in the APK.
 */
class QemuVmController(context: Context) {
    private val app = context.applicationContext
    private val root = File(app.filesDir, "techde-vm")
    private val runtime = File(app.filesDir, "qemu")
    private val qemu = File(app.applicationInfo.nativeLibraryDir, "libqemu-system-x86_64.so")
    private val disk = File(root, "ubuntu-x86_64.raw")
    private val iso = File(root, "installer.iso")
    private val log = File(root, "qemu.log")
    private val preferences = app.getSharedPreferences("techde-preview-vm", Context.MODE_PRIVATE)
    private val running = AtomicBoolean(false)
    @Volatile private var vmThread: Thread? = null

    data class Status(
        val runtimeInstalled: Boolean,
        val installerSelected: Boolean,
        val diskCreated: Boolean,
        val running: Boolean,
        val bootFromInstaller: Boolean,
        val diskPath: String
    )

    init { root.mkdirs() }

    fun status() = Status(
        runtimeInstalled = qemu.isFile,
        installerSelected = iso.isFile && iso.length() > 0,
        diskCreated = disk.isFile && disk.length() >= MIN_DISK_BYTES,
        running = running.get(),
        bootFromInstaller = preferences.getBoolean("boot_from_installer", true),
        diskPath = disk.absolutePath
    )

    /**
     * Copies the bundled Ubuntu Server installer out of the APK on first launch.
     * It is kept in app-private storage so QEMU can open it as a normal file.
     */
    fun prepareBundledInstaller() {
        if (iso.isFile && iso.length() > 2_000_000_000L) return
        root.mkdirs()
        val temp = File(root, "installer.iso.part")
        temp.delete()
        app.assets.open("ubuntu/ubuntu-26.04.1-live-server-amd64.iso").use { input ->
            FileOutputStream(temp).use { output -> input.copyTo(output) }
        }
        check(temp.length() > 2_000_000_000L) {
            "The bundled Ubuntu installer is incomplete or missing."
        }
        if (!temp.renameTo(iso)) {
            temp.copyTo(iso, overwrite = true)
            temp.delete()
        }
        preferences.edit().putBoolean("boot_from_installer", true).apply()
    }

    fun importInstaller(uri: Uri) {
        root.mkdirs()
        val temp = File(root, "installer.iso.part")
        app.contentResolver.openInputStream(uri).use { input ->
            requireNotNull(input) { "Android could not open the selected ISO." }
            FileOutputStream(temp).use { output -> input.copyTo(output) }
        }
        require(temp.length() > 128L * 1024L * 1024L) {
            "The selected file is too small to be a Linux installer ISO."
        }
        if (!temp.renameTo(iso)) {
            temp.copyTo(iso, overwrite = true)
            temp.delete()
        }
        preferences.edit().putBoolean("boot_from_installer", true).apply()
    }

    fun setBootFromInstaller(enabled: Boolean) {
        preferences.edit().putBoolean("boot_from_installer", enabled).apply()
    }

    @Synchronized
    fun createDisk() {
        root.mkdirs()
        if (disk.exists() && disk.length() >= MIN_DISK_BYTES) return
        RandomAccessFile(disk, "rw").use { it.setLength(MIN_DISK_BYTES) }
    }

    @Synchronized
    fun start() {
        check(!running.get()) { "The virtual machine is already running." }
        check(qemu.isFile) { "The Android ARM64 QEMU runtime is not packaged in this APK yet." }
        val bootFromInstaller = preferences.getBoolean("boot_from_installer", true)
        check(!bootFromInstaller || (iso.isFile && iso.length() > 0)) {
            "Select an x86_64 Linux installer ISO first, or switch to the installed system."
        }
        check(disk.isFile && disk.length() >= MIN_DISK_BYTES) { "Create the virtual disk first." }

        ensureFirmware()
        val roms = File(runtime, "roms")
        val args = mutableListOf(
            "qemu-system-x86_64",
            "-name", "techDE Preview",
            "-L", roms.absolutePath,
            "-machine", "q35,accel=tcg",
            "-cpu", "max",
            "-smp", "4",
            "-m", "2048",
            "-rtc", "base=utc",
            "-drive", "if=none,id=osdisk,format=raw,file=${disk.absolutePath},cache=writeback",
            "-device", "virtio-blk-pci,drive=osdisk"
        )
        if (bootFromInstaller) {
            args.addAll(listOf(
                "-drive", "if=none,id=install,media=cdrom,format=raw,readonly=on,file=${iso.absolutePath}",
                "-device", "ide-cd,drive=install"
            ))
        }
        args.addAll(listOf(
            "-boot", if (bootFromInstaller) "order=d,menu=on" else "order=c,menu=on",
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
        ))

        check(running.compareAndSet(false, true)) { "The virtual machine is already starting." }
        vmThread = Thread({
            try {
                val result = QemuNative.run(
                    qemu.absolutePath,
                    root.absolutePath,
                    runtime.absolutePath,
                    args.toTypedArray()
                )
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
                } catch (_: java.io.IOException) {
                    // Ignore empty asset directories; required BIOS files are checked below.
                }
            } else {
                destination.mkdirs()
                for (child in children) copyTree("$assetPath/$child", File(destination, child))
            }
        }

        copyTree("qemu/roms", target)
        check(expectedBios.isFile) {
            "The QEMU BIOS files are missing from this APK. Rebuild with the Android QEMU runtime artifact."
        }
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

    companion object {
        const val MIN_DISK_BYTES = 24L * 1024L * 1024L * 1024L
    }
}
