package com.techdesktop.preview

/**
 * JNI entry point for the Android QEMU port. QEMU is built as a shared library
 * and its main loop runs on a dedicated Kotlin worker thread.
 */
object QemuNative {
    init { System.loadLibrary("techde-vm") }

    external fun run(libraryPath: String, storageDirectory: String, baseDirectory: String, arguments: Array<String>): String
    external fun stop(): String
}
