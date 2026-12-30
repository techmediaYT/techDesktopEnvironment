# techDE Preview for Android

A native Android app that runs a real x86_64 Ubuntu PC using the bundled ARM64 QEMU TCG runtime. It follows the Windows Preview's unattended cloud-image approach: no Ubuntu installer UI or user-supplied ISO is required.

## First launch

1. Install and open techDE Preview.
2. The app copies the embedded, pre-baked techDE guest disk into private app storage (once per app update).
3. Tap **Start techDE Preview**. CI already installed and compiled tDE into the guest disk (`preview/android/user-data`, `bake-guest.sh`) and removed compilers, headers and unneeded services, so the guest boots straight into an auto-login tDE session: no cloud-init, no apt, no build on the tablet.
4. Sign in with username `techDE` and password `tech.DE`. Select the tDE session at SDDM; XFCE remains available as a fallback.

Boot is still software-emulated x86_64 on ARM, so it is far slower than a PC, but no setup runs on the device. Launches reuse the persistent disk until the app is updated (an update replaces the disk and its state).

## Guest and storage

- Ubuntu 26.04 x86_64 cloud image, expanded to a 24 GiB virtual disk during CI packaging.
- Cloud-init NoCloud seed generated from `preview/cloud-init/user-data` and `meta-data`.
- QEMU TCG, Q35, virtio disk/network, standard VGA and VNC display.
- Guest disk and cloud-init seed are copied into app-private storage. App updates preserve the disk.
- QEMU runtime is bundled; no root access, Android driver or separate QEMU installation is needed.
- The previous `tDE Moonlight` WebView app is untouched.

## Limitations

The host tablet is ARM64 and the guest is x86_64, so QEMU must translate guest CPU instructions. First boot and tDE compilation will be slow. There is no GPU passthrough or virgl acceleration. A successful APK build does not prove that the guest boots or that the desktop works on a physical tablet; device testing is still required.

## Build

The GitHub Actions workflow downloads the Ubuntu cloud image, expands its virtual capacity, creates the cloud-init seed, and embeds both as uncompressed APK assets. The Android QEMU runtime artifact is packaged alongside the JNI bridge, native dependencies and SeaBIOS ROM files.


## Moonlight control center

The Android dashboard uses the Moonlight visual theme and an adaptive launcher icon with tDE lettering and an Android robot badge. Its VM controls include Start, Go to VM, Restart, and Shut down. The performance panel samples Android-host CPU and memory usage and plots the recent readings; it does not present these as guest-only measurements. GPU utilization is labelled unavailable because this QEMU standard-VGA configuration does not expose a reliable Android-side GPU metric. The diagnostics panel displays and can copy the QEMU log.

The dashboard uses entrance and button-press animations. VM display/input remains in the separate VNC activity. Restart and shutdown act on the QEMU process; they do not erase the persistent guest disk.
