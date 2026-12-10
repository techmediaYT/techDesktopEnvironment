# techDE Preview for Android

A native Android app that runs a real x86_64 Ubuntu PC using the bundled ARM64 QEMU TCG runtime. It follows the Windows Preview's unattended cloud-image approach: no Ubuntu installer UI or user-supplied ISO is required.

## First launch

1. Install and open techDE Preview.
2. The app copies the embedded Ubuntu 26.04 cloud image and cloud-init seed into private app storage.
3. Tap **Start techDE Preview**. On the first boot, cloud-init creates the `techDE` account, installs XFCE, SDDM and the tDE build dependencies, clones the tDE source, builds and installs it, and enables the SDDM login screen.
4. Sign in with username `techDE` and password `tech.DE`. Select the tDE session at SDDM; XFCE remains available as a fallback.

First boot requires internet access inside the guest and may take a long time under software CPU emulation. Later launches reuse the persistent Ubuntu disk and do not repeat installation.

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
