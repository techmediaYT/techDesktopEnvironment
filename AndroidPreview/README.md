# techDE Preview for Android

A separate native Android application. It does not replace, modify, or share a package ID with **tDE Moonlight**.

## Required architecture

techDE Preview is intended to run tDE as it runs on a normal x86_64 PC, inside a complete emulated PC on the Android tablet.

- **Host:** ARM64 Android, without root access or privileged kernel drivers.
- **Emulator:** QEMU system emulation, targeting x86_64 with TCG software CPU translation.
- **Guest machine:** PC/Q35-style machine with virtual CPU, RAM, SeaBIOS for the initial installer path, persistent disk, user-mode network and emulated VGA. UEFI/OVMF is a planned follow-up.
- **Guest OS:** x86_64 Ubuntu Linux, booting its own kernel and systemd. This is not an ARM64 rootfs, PRoot, chroot, container, or userspace compatibility layer.
- **Desktop:** XFCE first, as the development and recovery desktop. SDDM remains available so the user can select tDE after building and installing it.
- **tDE workflow:** build and install the native `techDesktopEnvironment` source inside the x86_64 guest. Keep XFCE available if tDE fails.
- **Display/input:** QEMU VNC bound to localhost, with an in-app raw-framebuffer viewer, touch pointer, hardware keyboard, Android soft-keyboard text entry and navigation-key controls.
- **Storage:** persistent guest disk in app-private storage. The large guest disk is created/downloaded on first setup, not embedded in the APK.
- **Graphics:** start with software rendering. Hardware-accelerated wlroots rendering on Android is a separate investigation and is not guaranteed by the initial emulator.

## Performance and compatibility

An ARM64 tablet cannot use ordinary x86_64 hardware virtualization for this guest. QEMU TCG must translate x86_64 guest instructions, so performance will be much lower than on a physical PC, particularly while compiling tDE. The guest is nevertheless a real x86_64 Linux machine with its own kernel and services, not an ARM desktop pretending to be a PC.

The first release does not claim GPU acceleration, usable audio, suspend/resume or proven performance until each is tested on the target Android hardware. A foreground service is used to keep a user-started VM alive while the display Activity is backgrounded; Android process termination still ends the VM, while the persistent guest disk remains on storage.

## Current implementation status

**The Android app plumbing is implemented; the QEMU runtime is still being built and must pass CI before this becomes bootable.** Until that runtime artifact is bundled, the Start button remains unavailable.

Implemented in the Android project:
- A persistent 24 GiB sparse raw disk in app-private storage.
- An Android document-picker flow that imports an x86_64 installer ISO into app storage.
- A boot-source switch between the installer ISO and the installed guest disk, so the installer does not have to boot on every launch.
- A native JNI bridge designed to load QEMU as an Android ARM64 shared library and run its system-emulation main loop on a worker thread.
- A foreground service for a user-started VM.
- QEMU arguments for Q35 + TCG, 4 virtual CPUs, 2 GiB guest RAM, virtio disk/network, USB tablet, VGA and localhost-only VNC.
- An in-app RFB/VNC viewer requesting raw framebuffer updates, forwarding touch and hardware-keyboard events, and providing soft-keyboard text entry plus Esc/Tab/Enter/arrow controls.
- Runtime assets and third-party notices are packaged separately from the APK source. The build workflow targets QEMU 5.1.0 from the pinned Limbo Android port, with its ARM64 dependencies and BIOS ROM data.

Still required before a verified guest release:
1. Complete the Android ARM64 QEMU build and verify that the QEMU library exports the expected entry points and all dependent shared libraries are packaged.
2. Build the APK with that runtime artifact, then test QEMU startup and VNC rendering on a physical ARM64 Android tablet.
3. Install an x86_64 Ubuntu guest, add XFCE + SDDM, and verify building/installing tDE and selecting it as a session.
4. Add OVMF UEFI firmware and test it separately; the initial boot path uses SeaBIOS.
5. Test long-running operation, clean shutdown, storage persistence and performance on the tablet.

A successful APK compile alone does not prove that QEMU or the Linux guest works.

## Build the current launcher shell

Open this directory in Android Studio, or run:

```sh
gradle assembleDebug
```

The APK is written to `app/build/outputs/apk/debug/app-debug.apk`.
