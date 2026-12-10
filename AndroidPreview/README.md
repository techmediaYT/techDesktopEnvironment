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

**Not a bootable emulator release yet.** The Android app now has real VM setup and display plumbing, but the QEMU executable/runtime has not yet been built or bundled, so it cannot boot a guest at this point.

Implemented in the Android project:
- A persistent 24 GiB sparse raw disk in app-private storage.
- An Android document-picker flow that imports an x86_64 installer ISO into app storage.
- A QEMU process controller configured for Q35 + TCG, 4 virtual CPUs, 4 GiB RAM, virtio storage/network, USB tablet input and localhost-only VNC.
- An in-app RFB/VNC viewer requesting raw framebuffer updates and forwarding touch and basic hardware-keyboard input.
- QEMU is expected as a packaged ARM64 native executable in `libqemu-system-x86_64.so` under Android's extracted native-library directory; runtime data is kept separately under app-private storage.

Still required before this can boot:
1. Build QEMU for Android ARM64/bionic with `x86_64-softmmu`, TCG, VNC, user-mode networking and the required storage devices. Package its complete shared-library closure and runtime data; do not use a Termux binary with Termux's hard-coded private paths.
2. Include and verify x86_64 UEFI firmware (OVMF) and configure the VM to boot through it.
3. Build and test the APK, then test QEMU startup and VNC rendering on a physical ARM64 Android tablet.
4. Install an x86_64 Ubuntu guest, add XFCE + SDDM, and verify building/installing tDE and selecting it as a session.

The current APK build verifies Android code compilation only. It does not prove QEMU or the guest works.

## Build the current launcher shell

Open this directory in Android Studio, or run:

```sh
gradle assembleDebug
```

The APK is written to `app/build/outputs/apk/debug/app-debug.apk`.
