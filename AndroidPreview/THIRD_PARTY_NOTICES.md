# Android Preview third-party notices

The Android ARM64 QEMU runtime is built from the following upstream projects:

- **QEMU 5.1.0**, licensed under GPL-2.0-or-later as indicated by the upstream release.
- **Limbo Android compatibility layer**, GPL-2.0; source: https://github.com/limboemu/limbo at commit `887c6a68cd6b414377d7f8071bc12bbc16e59809`.
- **GLib 2.56.1**, LGPL-2.1-or-later.
- **libffi 3.3**, MIT.
- **Pixman 0.40.0**, MIT.

The runtime workflow includes upstream license texts in the generated runtime artifact under `assets/third_party/`. The QEMU runtime is not a closed-source binary and must be redistributed with the corresponding license notices and source-offer/source availability required by each license. The build workflow pins the Limbo source revision and upstream dependency versions.

The native Android application code in this directory remains part of techDesktopEnvironment. It is not the existing `AndroidView/` WebView wrapper and does not replace tDE Moonlight.
