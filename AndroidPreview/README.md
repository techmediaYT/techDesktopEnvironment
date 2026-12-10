# techDE Preview for Android

A separate native Android application. It does not replace, modify, or share a package ID with **tDE Moonlight**.

## Required architecture

techDE Preview is intended to run tDE as it runs on a normal x86_64 PC, inside a complete emulated PC on the Android tablet.

- **Host:** ARM64 Android, without root access or privileged kernel drivers.
- **Emulator:** QEMU system emulation, targeting x86_64 with TCG software CPU translation.
- **Guest machine:** PC/Q35-style machine with virtual CPU, RAM, UEFI firmware, disk, network and emulated display hardware.
- **Guest OS:** x86_64 Ubuntu Linux, booting its own kernel and systemd. This is not an ARM64 rootfs, PRoot, chroot, container, or userspace compatibility layer.
- **Desktop:** XFCE first, as the development and recovery desktop. SDDM remains available so the user can select tDE after building and installing it.
- **tDE workflow:** build and install the native `techDesktopEnvironment` source inside the x86_64 guest. Keep XFCE available if tDE fails.
- **Display/input:** initial implementation target is QEMU's VNC server bound to localhost, with an in-app framebuffer viewer and touch, hardware keyboard and mouse forwarding.
- **Storage:** persistent guest disk in app-private storage. The large guest disk is created/downloaded on first setup, not embedded in the APK.
- **Graphics:** start with software rendering. Hardware-accelerated wlroots rendering on Android is a separate investigation and is not guaranteed by the initial emulator.

## Performance and compatibility

An ARM64 tablet cannot use ordinary x86_64 hardware virtualization for this guest. QEMU TCG must translate x86_64 guest instructions, so performance will be much lower than on a physical PC, particularly while compiling tDE. The guest is nevertheless a real x86_64 Linux machine with its own kernel and services, not an ARM desktop pretending to be a PC.

The first release must not claim GPU acceleration, usable audio, suspend/resume, or reliable background execution until each has been implemented and tested on the target Android hardware. The VM must stop cleanly when Android terminates the app, and its disk must remain consistent.

## Current implementation status

**Not a working emulator yet.** The current Android project is a native launcher/status shell only. It does not include or launch QEMU, does not create a virtual disk, does not ship UEFI firmware, and does not boot a Linux guest. The app deliberately has no fake Start/Pause/Shutdown controls.

The next engineering milestones are:

1. Build and package an ARM64 Android-compatible `qemu-system-x86_64` binary with TCG and the required block, network, USB-tablet and VNC components.
2. Add and verify the required QEMU runtime data and x86_64 UEFI firmware. Audit all third-party licenses and notices.
3. Implement an app-private persistent disk setup flow and a supervised QEMU process lifecycle.
4. Implement an in-app VNC framebuffer viewer with touch, keyboard and mouse input.
5. Boot and test an x86_64 Ubuntu guest on a physical ARM64 Android device.
6. Add the XFCE-to-tDE build/install workflow inside that guest and verify SDDM session selection.

A successful Android APK build only verifies the launcher shell. It does not prove that the QEMU runtime or guest works.

## Build the current launcher shell

Open this directory in Android Studio, or run:

```sh
gradle assembleDebug
```

The APK is written to `app/build/outputs/apk/debug/app-debug.apk`.
