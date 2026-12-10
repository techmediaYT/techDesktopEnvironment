package com.techdesktop.preview

import android.content.Context
import android.net.Uri
import java.io.File
import java.io.FileOutputStream
import java.io.RandomAccessFile

/**
 * Owns the unprivileged QEMU process and persistent guest files.
 *
 * Runtime layout (installed by the separate QEMU runtime package):
 * files/qemu/bin/qemu-system-x86_64
 * files/qemu/lib/*.so
 * files/qemu/share/qemu/*
 */
class QemuVmController(context: Context) {
    private val app = context.applicationContext
    private val root = File(app.filesDir, "techde-vm")
    private val runtime = File(app.filesDir, "qemu")
    // Android permits packaged native executables from nativeLibraryDir; filesDir is data-only.
    private val qemu = File(app.applicationInfo.nativeLibraryDir, "libqemu-system-x86_64.so")
    private val disk = File(root, "ubuntu-x86_64.raw")
    private val iso = File(root, "installer.iso")
    private val log = File(root, "qemu.log")

    @Volatile private var process: Process? = null

    data class Status(
        val runtimeInstalled: Boolean,
        val installerSelected: Boolean,
        val diskCreated: Boolean,
        val running: Boolean,
        val diskPath: String
    )

    init { root.mkdirs() }

    @Synchronized
    fun status() = Status(
        runtimeInstalled = qemu.isFile && qemu.canExecute(),
        installerSelected = iso.isFile && iso.length() > 0,
        diskCreated = disk.isFile && disk.length() >= MIN_DISK_BYTES,
        running = process?.isAlive == true,
        diskPath = disk.absolutePath
    )

    fun importInstaller(uri: Uri) {
        root.mkdirs()
        val temp = File(root, "installer.iso.part")
        app.contentResolver.openInputStream(uri).use { input ->
            requireNotNull(input) { "Android could not open the selected ISO." }
            FileOutputStream(temp).use { output -> input.copyTo(output) }
        }
        require(temp.length() > 128L * 1024 * 1024) { "The selected file is too small to be a Linux installer ISO." }
        if (!temp.renameTo(iso)) {
            temp.copyTo(iso, overwrite = true)
            temp.delete()
        }
    }

    @Synchronized
    fun createDisk() {
        root.mkdirs()
        if (disk.exists() && disk.length() >= MIN_DISK_BYTES) return
        RandomAccessFile(disk, "rw").use { it.setLength(MIN_DISK_BYTES) }
    }

    @Synchronized
    fun start(): Process {
        check(process?.isAlive != true) { "The virtual machine is already running." }
        check(qemu.isFile && qemu.canExecute()) {
            "The QEMU Android ARM64 runtime is not installed. This app build does not bundle it yet."
        }
        check(iso.isFile && iso.length() > 0) { "Select an x86_64 Linux installer ISO first." }
        check(disk.isFile && disk.length() >= MIN_DISK_BYTES) { "Create the virtual disk first." }

        val args = listOf(
            qemu.absolutePath,
            "-name", "techDE Preview",
            "-machine", "q35,accel=tcg",
            "-cpu", "max",
            "-smp", "4",
            "-m", "4096",
            "-rtc", "base=utc",
            "-drive", "if=none,id=osdisk,format=raw,file=${disk.absolutePath},cache=writeback",
            "-device", "virtio-blk-pci,drive=osdisk",
            "-drive", "if=none,id=install,media=cdrom,format=raw,readonly=on,file=${iso.absolutePath}",
            "-device", "ide-cd,drive=install",
            "-boot", "order=d,menu=on",
            "-netdev", "user,id=net0",
            "-device", "virtio-net-pci,netdev=net0",
            "-device", "usb-ehci,id=usb",
            "-device", "usb-tablet,bus=usb.0",
            "-vga", "std",
            "-display", "none",
            "-vnc", "127.0.0.1:0",
            "-no-reboot"
        )

        val env = HashMap(System.getenv())
        val lib = File(app.applicationInfo.nativeLibraryDir)
        val share = File(runtime, "share/qemu")
        env["LD_LIBRARY_PATH"] = lib.absolutePath + ":" + File(runtime, "lib").absolutePath
        env["QEMU_AUDIO_DRV"] = "none"
        val builder = ProcessBuilder(args)
            .directory(root)
            .redirectErrorStream(true)
            .redirectOutput(log)
        builder.environment().putAll(env)
        if (share.isDirectory) builder.environment()["QEMU_DATADIR"] = share.absolutePath
        val started = builder.start()
        process = started
        return started
    }

    @Synchronized
    fun stop() {
        val p = process ?: return
        if (p.isAlive) {
            p.destroy()
            try {
                if (!p.waitFor(5, java.util.concurrent.TimeUnit.SECONDS)) {
                    p.destroyForcibly()
                    p.waitFor()
                }
            } catch (_: InterruptedException) {
                Thread.currentThread().interrupt()
                p.destroyForcibly()
            }
        }
        process = null
    }

    fun logFile() = log
    fun diskFile() = disk

    companion object {
        const val MIN_DISK_BYTES = 24L * 1024L * 1024L * 1024L
    }
}
