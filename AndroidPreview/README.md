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
- **Storage:** persistent guest disk in app-private storage. The 24 GiB sparse guest disk is created on first setup and is not embedded in the APK.
- **Graphics:** start with software rendering. Hardware-accelerated wlroots rendering on Android is a separate investigation and is not guaranteed by the initial emulator.

## Performance and compatibility

An ARM64 tablet cannot use ordinary x86_64 hardware virtualization for this guest. QEMU TCG must translate x86_64 guest instructions, so performance will be much lower than on a physical PC, particularly while compiling tDE. The guest is nevertheless a real x86_64 Linux machine with its own kernel and services, not an ARM desktop pretending to be a PC.

The first release does not claim GPU acceleration, usable audio, suspend/resume or proven performance until each is tested on the target Android hardware. A foreground service is used to keep a user-started VM alive while the display Activity is backgrounded; Android process termination still ends the VM, while the persistent guest disk remains on storage.

## Current implementation status

**The Android ARM64 QEMU runtime and APK build both pass CI.** The APK includes the x86_64 system-emulator shared library, its Android ARM64 dependencies, the JNI bridge and SeaBIOS ROM files. The APK has not yet been boot-tested on the physical tablet, so a successful build must not be mistaken for a verified running guest.

Implemented:
- A persistent 24 GiB sparse raw disk in app-private storage.
- A bundled, checksum-verified Ubuntu 26.04.1 x86_64 Server installer ISO, copied into app-private storage on first launch. A document-picker remains available for choosing a different ISO.
- A boot-source switch between the installer ISO and the installed guest disk.
- A native JNI bridge that loads QEMU as an Android ARM64 shared library and runs its system-emulation main loop on a worker thread.
- A foreground service and partial wake lock for a user-started VM.
- QEMU 5.1.0 from the pinned Limbo Android port, targeting x86_64 system emulation with TCG, Q35, virtio disk/network, USB tablet, standard VGA and localhost-only VNC.
- An in-app RFB/VNC viewer with touch, hardware keyboard, Android soft-keyboard text entry and Esc/Tab/Enter/arrow controls.
- Bundled BIOS ROMs, dependent shared libraries and third-party license texts.

The APK build downloads and verifies the official Ubuntu 26.04.1 x86_64 Server ISO (about 2.7 GiB) and embeds it as an uncompressed asset. On first launch the app copies it into private storage, so allow several additional gigabytes of free space. Create the virtual disk and start in installer mode. After installation, install XFCE and SDDM (current tDE sources require Qt 6.5 or newer), then build/install tDE. After Ubuntu is installed, switch the boot source to the installed disk. Inside Ubuntu, install XFCE and SDDM, then build/install tDE from the native repository and select the tDE session at login.

Still required before calling the guest verified:
1. Boot the APK on a physical ARM64 Android tablet and verify QEMU startup, VNC display, touch and keyboard input.
2. Complete an Ubuntu installation and verify the installed-disk boot path and user-mode networking.
3. Verify XFCE + SDDM and build/install/select tDE inside the x86_64 guest.
4. Add OVMF UEFI firmware and test it separately; the initial boot path uses SeaBIOS.
5. Test long-running operation, clean shutdown, storage persistence and actual performance.

**Graphics limitation:** this VM has no host GPU passthrough or virgl acceleration. Guest Mesa llvmpipe may provide software OpenGL, but tDE's Qt Quick effects and compositor performance are not guaranteed and may be very slow.

A successful APK compile verifies packaging and native linking only; it does not prove that the VM boots or that tDE works inside the guest.

## Build techDE Preview for Android

The Android GitHub Actions workflow automatically downloads the latest successful QEMU runtime artifact before building the APK. For a local Android Studio build, first extract the `techDE-Preview-QEMU-Android-arm64` workflow artifact into `app/src/main/` so its `jniLibs/` and `assets/` directories are present. Then run:

```sh
gradle assembleDebug
```

The APK is written to `app/build/outputs/apk/debug/app-debug.apk`. It is several gigabytes because the Ubuntu installer ISO is bundled.
