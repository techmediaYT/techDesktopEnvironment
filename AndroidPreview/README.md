# techDE Preview for Android

A separate native Android application. It does not replace or modify **tDE Moonlight**.

## Target design

- ARM64 Linux userspace on ARM64 Android devices; avoid defaulting to full x86 machine emulation.
- No root requirement.
- Persistent Linux filesystem stored in app-private storage.
- XFCE as the initial development desktop and recovery environment.
- A build/install workflow for the native `techDesktopEnvironment` source tree.
- Touch, hardware keyboard and mouse support.
- Optional QEMU machine emulation as a later capability, not a prerequisite for the native ARM64 environment.

## Important implementation boundary

This repository currently contains the native Android application shell only. It does **not** yet contain a working Linux userspace, PRoot runtime, desktop server, or tDE build environment. The UI deliberately reports that state rather than presenting nonfunctional VM controls as working.

The next implementation milestone is a reproducible ARM64 userspace/runtime pipeline, followed by a persistent rootfs installer and supervised session lifecycle. The desktop transport must then be integrated and tested on physical Android hardware.

## Build

Open this directory in Android Studio, or run:

```sh
gradle assembleDebug
```

The APK is written to `app/build/outputs/apk/debug/app-debug.apk`.
