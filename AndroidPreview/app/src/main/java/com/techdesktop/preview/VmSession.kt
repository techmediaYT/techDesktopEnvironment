package com.techdesktop.preview

object VmSession {
    @Volatile var controller: QemuVmController? = null
}
