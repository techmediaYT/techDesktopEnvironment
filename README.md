# techDesktopEnvironment (tDE)

**techDesktopEnvironment (tDE)** is a modern Linux desktop environment focused on a **clean user interface**, **intuitive workflows**, and a familiar experience for users transitioning from Windows.  
tDE is written entirely from scratch in **C++**, using **Qt 6** and **Qt Quick** for its interface, animations, and effects.

tDE ships **pre‑installed** on [techOperatingSystem (tOS)](https://github.com/techmediaYT/tOS), a Debian‑based Linux distribution designed around simplicity and performance.

---

## Features

- **Modern UI design** with acrylic blur and smooth animations  
- **Simple, intuitive layout** inspired by familiar desktop paradigms  
- **Standalone Wayland compositor** (`techCompositor`) with native output, input, window and panel management  
- **Modular architecture** (dock, top bar, wallpaper engine, daemon)  
- **Built with Qt 6** for fast, GPU‑accelerated rendering  
- **Wayland‑first** design using `libqt6waylandclient6` and LayerShellQt  
- **Lightweight core**, designed to stay responsive even on older hardware  

> ⚠️ *tDE is currently in active development. Components may be incomplete, unstable, or subject to change.*

---

## Hardware Requirements

- **GPU required** (integrated or dedicated)  
  - tDE uses heavy GPU‑accelerated effects (acrylic blur, shadows, animations)
- **Minimum RAM:** 2 GB  
- **Recommended:** 4 GB or more for a smooth experience

> ⚠️ **Do not run tDE with software rendering.**  
> Qt Quick’s software backend (`QT_QUICK_BACKEND=software`) is not supported and will cause severe graphical issues.

---

## Software Dependencies

tDE depends on the following libraries:

### Qt 6 Core & GUI
- `libqt6core6`
- `libqt6gui6`

### Qt Quick & QML
- `libqt6qml6`
- `libqt6quick6`
- `libqt6quickcontrols2-6`
- `libqt6quickeffects6`

### IPC & Wayland
- `libqt6dbus6`
- `libqt6waylandclient6`
- `liblayershellqt-interface6` (Qt's layer-shell client adapter; no KDE Plasma session required)
- `libwayland-client0`
- `dbus`

### Build dependencies (Debian/Ubuntu package names, verify on your distro)

**Qt 6.5 or newer is required** because the UI uses `QtQuick.Effects`. Ubuntu 24.04's stock Qt 6.4 packages are too old; use Ubuntu 26.04 packages or a newer Qt distribution.

**New dependency for techDM: PAM development headers and linker library.** The techDM authentication backend links against Linux-PAM, so building it requires `libpam0g-dev` on Debian/Ubuntu (not just the PAM runtime package). On Fedora, install the equivalent `pam-devel` package. This dependency is included in both Debian/Ubuntu install commands below. It is a build-time dependency; the target system also needs a configured PAM service stack for techDM when the display manager becomes operational.
```bash
sudo apt install cmake g++ pkg-config wayland-protocols libwlroots-0.19-dev libvterm-dev libpixman-1-dev \
  qt6-base-dev qt6-base-private-dev qt6-declarative-dev \
  qt6-wayland-dev qml6-module-qtquick-effects liblayershellqtinterface-dev libpam0g-dev
```

### Optional full-feature install (required + optional dependencies)

This installs the build dependencies above **and** the optional runtime services and utilities used by tDE. You can use this instead of running the two commands separately. Some packages are only needed for specific hardware or compositor integrations.

```bash
sudo apt install cmake g++ pkg-config wayland-protocols libwlroots-0.19-dev libvterm-dev libpixman-1-dev \
  qt6-base-dev qt6-base-private-dev qt6-declarative-dev \
  qt6-wayland-dev qml6-module-qtquick-effects liblayershellqtinterface-dev libpam0g-dev \
  pipewire pipewire-pulse wireplumber \
  network-manager bluez \
  wlr-randr libkscreen-bin gammastep \
  swayidle wlopm brightnessctl power-profiles-daemon \
  accountsservice polkitd \
  krfb gnome-network-displays obs-studio
```

> The optional command is aimed at Ubuntu 26.04 and Debian-based systems with the relevant repositories (including Ubuntu's `universe`) enabled. Availability and package names can differ on other distributions. A running polkit authentication agent is also needed for graphical authorization prompts.

### Optional runtime services and utilities
- `wpctl` (WirePlumber / PipeWire) for volume and audio device selection
- NetworkManager and `nmcli` for Wi-Fi/Ethernet and network connection management
- BlueZ and `bluetoothctl` for Bluetooth discovery, pairing and connections
- `wlr-randr` for display mode, scale and orientation controls on compatible wlroots compositors
- `kscreen-doctor` as an optional display-control fallback when running tDE's client tools inside KDE Plasma/KWin; it is not needed for the tDE session
- `gammastep` for night-light color temperature
- `swayidle` for automatic session locking and `wlopm` for Wayland display blanking
- `brightnessctl` plus supported backlight hardware for screen brightness
- `power-profiles-daemon` (`powerprofilesctl`) for balanced/performance/power-saver modes
- `accountsservice` for listing, creating, locking and deleting user accounts (polkit authorization may be required)
- `krfb`, `gnome-network-displays` or `obs` for launching installed desktop-sharing and wireless-display tools
- any MPRIS media player for the media card

---

## Project Structure

tDE is composed of several core components:

- **techDM**  
  tDE's planned native display manager. Its initial backend discovers installed Wayland/X11 sessions and provides a PAM authentication/session-lifetime component. It is not yet a replacement for SDDM/GDM: the greeter, privileged seat/VT service, session launcher, and secure compositor-integrated lock screen are still under development. The backend can be built independently with `cmake -S src/techdm -B build/techdm`. Debian/Ubuntu and Fedora PAM stack templates are in `packaging/pam/`; distro packages must install the matching template as `/etc/pam.d/techdm`.

- **techCompositor**  
  tDE's standalone Wayland compositor. It owns the display backend, input seat, output layout and window scene; it implements xdg-shell for normal applications and wlr-layer-shell for tDE's panels and wallpaper. It can start directly from a display manager's Wayland session list, without Plasma, GNOME or Sway as a host desktop.

- **tde-daemon**  
  Central background service responsible for IPC, settings, and global state.

- **tde-dock**  
  Vertical application launcher and task manager anchored to the **LEFT** edge of the screen. Its app menu reads installed XDG
  `.desktop` entries and filters system/administrative categories by default.
  The internal override remains hidden; there is no visible “Show system apps”
  toggle.

- **tde-topbar**  
  System bar providing clock, indicators, and quick actions.

- **tde-wallpaper**  
  Wallpaper renderer and background engine.

- **tsettings**  
  Native settings application with appearance and wallpaper controls, Wi-Fi scanning/connection, Bluetooth discovery/pairing, audio device selection, power actions, battery reporting, and wlroots display mode controls.

- **about-tde**  
  "About tDE" window.

- **tde-session** (`scripts/tde-session`)  
  Session supervisor that starts the desktop components and records crash reports.

- **techcompositor-session** (`scripts/techcompositor-session`)  
  Starts `techCompositor` and launches the tDE desktop session inside its new Wayland display. The installed `tDE Moonlight` entry appears in display managers that support Wayland session files.

Each component is developed independently and started together by `tde-session`.

---

## techconfig

`techconfig` is the unified management interface for tDE. Run `techconfig -g`
to open its native Moonlight graphical control center, or use the CLI for
scripting and terminal workflows. It provides a full navigation-based control center for appearance, wallpapers, seasonal preferences, component launching and discovery, updates, reinstall safeguards, diagnostics, session details, preference editing/reset, and an advanced CLI console. GUI actions invoke the same `techconfig` CLI commands so both interfaces share behavior. APT/DNF update choices remain unavailable until official repositories are published.

Examples:

```bash
techconfig -g                 # Open the graphical control center
techconfig help
techconfig launch settings
techconfig set appearance/theme dark
techconfig set appearance/accent '#D85BD5'
techconfig get
techconfig components
techconfig diagnostics

# Fetch, configure and build the official source in a fresh temporary workspace
sudo techconfig update techDE -g official

# Future package-manager backends (after official repositories are published)
sudo techconfig update techDE -a official  # APT / Debian-based systems
sudo techconfig update techDE -d official  # DNF / Fedora-based systems

# The same shared source build can be requested for a named tDE component
sudo techconfig update techCompositor -g official
sudo techconfig update techDM -g official

# Rebuild and reinstall the complete tDE component set
sudo techconfig reinstall techDE --yes
```

The Git updater clones the official repository into a temporary directory,
configures a separate temporary CMake build directory, builds the source, and
runs installation only after the build succeeds. It does not run `git pull`,
does not delete an existing developer build directory, and does not replace
installed files during the fetch/configure/build stages. The update status
reports real stages; its current progress display is terminal-based.

The current CMake project has one shared install graph rather than isolated
CMake install components. Consequently, a named component update currently
rebuilds and installs the complete tDE set to keep binaries and shared assets
consistent. Component-only reinstall is deliberately refused until isolated
install rules exist.

`-a official` and `-d official` are reserved for future package-manager
integration. APT requires the official Debian/Ubuntu package repository and
verified package mapping; DNF requires the official RPM repository and package
mapping. Until those repositories are published, techconfig clearly refuses
both requests without changing installed packages. A full tOS reinstall is also deliberately blocked; it requires the
separate tOS recovery/partition installer and never formats or changes a
partition from this command.

The `-y`, `--yes`, and `--assume-yes` options are aliases. Component rebuild
and reinstall commands require explicit confirmation where appropriate.
Preferences are stored in the shared Qt settings file used by tDE applications.
Supported keys currently include `appearance/theme`, `appearance/accent`,
`appearance/blurEnabled`, `seasonal/enabled`, and `seasonal/theme`.

## Project Status

tDE is currently in **early development**.  
Many components exist but are not yet fully integrated. Expect:

- Missing features  
- Visual inconsistencies  
- Crashes or incomplete modules  
- Rapid changes in architecture  

This repository is intended for contributors, testers, and early adopters.

---

## License

tDE is licensed under the **GNU General Public License v3.0 (GPLv3)**.

You may copy, modify, and distribute this software under the terms of the GPLv3.

For the full license text, see the included [`LICENSE`](LICENSE) file or visit:  
https://www.gnu.org/licenses/gpl-3.0.en.html

> **Attribution Request (not legally required):**  
> If you modify, reverse-engineer, or include tDE in another project, we kindly ask that you provide credit and, if possible, contact us at **tech.enter@outlook.com**.  
> This is a courtesy request and does not impose additional restrictions beyond the GPLv3.


---

## Building tDE (experimental)

tDE uses **CMake**. Binaries are placed in the `tDE/` build folder.

```bash
cmake -B tDE -DCMAKE_BUILD_TYPE=Release
cmake --build tDE
sudo cmake --install tDE
```

### Running tDE as its own desktop session

After installation, choose **tDE Moonlight** in your display manager's session menu. The session entry launches `techCompositor`, which creates a new Wayland display and starts `tde-session` inside it. You do not need to start KDE Plasma, GNOME Shell, Sway or another compositor first. QML and icon resources are embedded in each application under Qt's standard `:/qt/qml` resource path, so the installed binaries work from `/usr/local/bin` without setting `QML_IMPORT_PATH` to the build directory.

On VirtualBox/VMware guests using the `vmwgfx` driver, tDE automatically defaults wlroots to the Pixman renderer, software cursors and no DRM format modifiers to avoid the known DMA-BUF path that can disconnect QtWayland clients. An explicitly supplied `WLR_RENDERER` value is respected.

For development inside an existing Wayland session, run a nested compositor:

```bash
WLR_BACKENDS=wayland WLR_WL_OUTPUTS=1 techCompositor --startup tde-session
```

For an X11-hosted nested test, use:

```bash
WLR_BACKENDS=x11 techCompositor --startup tde-session
```

Useful initial compositor controls: **Alt+Enter** opens an installed terminal, **Alt+Space** opens an installed application launcher, **Alt+F1** cycles windows, **Alt+F4** closes the focused window, **Alt+left-drag** moves a window, **Alt+right-drag** resizes a window, and **Alt+Escape** exits techCompositor.

> **Development status:** techCompositor is an initial standalone compositor, not yet a complete production desktop stack. Advanced session locking, XWayland compatibility, compositor output-management settings, accessibility/input-method integration, security portals and robust multi-monitor configuration still need further implementation. The tDE panels use LayerShellQt as a Qt client-side adapter for the standard layer-shell protocol; this library does not mean a KDE Plasma desktop session is required.

### techBlur

tDE provides its own open-source Wayland background-blur protocol, **techBlur**,
and a compositor implementation in `techCompositor`. The protocol definition
lives in `protocols/tech-blur-v1.xml`; the compositor's wlroots 0.19 rendering
integration is in `src/compositor/tech_blur_renderer.inc`. The Qt panel clients
request surface-local blur regions through the same protocol.

techBlur is enabled by default with `-DTDE_ENABLE_BLUR=ON`. Its renderer uses
wlroots 0.19 scene-output state building and texture readback, then composites
a blurred buffer between application windows and the top/overlay panel layers.
The current `techCompositor` implementation applies the effect to mapped
layer-shell surfaces (the tDE topbar, dock, and overlays); blur for ordinary
XDG application windows is not implemented yet.

For client-side diagnostics, run a component with:

```bash
TDE_BLUR_DEBUG=1 ./tDE/tde-topbar
```

> **Legacy KWin blur (Plasma 6.6 or older):** the optional KWin protocol remains
> built by default (`TDE_LEGACY_BLUR=ON`). It is selected only when techBlur is
> unavailable and the component is launched with `TDE_LEGACY_BLUR=1`:
> ```bash
> TDE_LEGACY_BLUR=1 TDE_BLUR_DEBUG=1 ./tDE/tde-topbar
> ```
> To omit the compatibility protocol from a build, configure with
> `-DTDE_LEGACY_BLUR=OFF`. Also enable the Blur desktop effect in KWin settings.

---

## Status

tDE is ready for testing, but still in early development (see above). Please use the files in the **main branch**, and the release (The releases are uploaded at the same time as the files in the main branch). If you have any questions, please contact us at [our email.](mailto:tech.enter@outlook.com)

---

## Build platforms

<p align="left">
  <img src="https://www.qt.io/hubfs/built-with-Qt-badge-white.svg" alt="Built with Qt" width="512">
</p>
