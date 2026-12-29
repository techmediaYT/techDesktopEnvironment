# techCompositor

`techCompositor` is tDE Moonlight's standalone Wayland compositor. It is
built on wlroots 0.19 and is intended to be the session compositor selected
from a display manager, rather than a panel/client that must be hosted by
Sway, KDE Plasma, GNOME or another desktop.

## What is implemented

- Creates and owns a Wayland display and chooses a wlroots backend. The DRM
  backend is used for a direct session when the user has seat/device access;
  Wayland and X11 backends can be selected for nested development.
- Initializes the renderer, output allocator, output layout and scene graph.
- Enables detected outputs using their preferred modes and renders scene
  frames through wlroots.
- Exposes core Wayland compositor, subcompositor, data-device, xdg-shell and
  wlr-layer-shell globals.
- Manages xdg-shell application toplevels, focus, activation, popup surfaces,
  basic move/resize requests, maximize/fullscreen requests and close requests.
- Routes keyboard and pointer input through a `wl_seat`.
- Provides the four standard layer-shell layers (background, bottom, top and
  overlay), layer positioning and exclusive-zone reservation. The tDE
  wallpaper, dock and topbar are designed around this protocol.
- Offers initial keyboard shortcuts: Alt+Enter for a terminal, Alt+Space for
  an installed application launcher, Alt+F1 to cycle windows, Alt+F4 to close
  the focused window and Alt+Escape to stop the compositor. Alt+left-drag
  moves windows and Alt+right-drag resizes them, including undecorated clients.
- Can start `tde-session` itself and exports the tDE desktop/session
  environment variables to its clients.
- Installs a `tDE Moonlight` Wayland session entry under
  `share/wayland-sessions`.

## Build and run

The native build needs wlroots 0.19 development files in addition to the Qt
and Wayland dependencies listed in the README. On Ubuntu 26.04, the package
is `libwlroots-0.19-dev libvterm-dev`. The build generates the server-side layer-shell
protocol header from `protocols/wlr-layer-shell-unstable-v1.xml`; it does not
depend on a distro-specific generated header.

For a nested development session:

```bash
WLR_BACKENDS=wayland WLR_WL_OUTPUTS=1 techCompositor --startup tde-session
```

or, nested inside X11:

```bash
WLR_BACKENDS=x11 techCompositor --startup tde-session
```

For normal use, install tDE and choose **tDE Moonlight** in the display
manager's session selector. This starts `techcompositor-session`, which
executes `techCompositor --startup tde-session`.

## Shutdown and VT restoration

On session exit, the compositor first detaches its global event listeners and
destroys Wayland clients. It then releases scene, cursor, output-layout,
allocator and renderer resources before explicitly destroying the wlroots
backend. The `wl_seat` is deliberately kept alive until after
`wlr_backend_destroy()` completes: backend-owned keyboard devices can emit
final key-release and destroy events during teardown, and those events must
not reach a freed seat. Per-output and per-keyboard listeners are removed by
their respective destroy callbacks as the backend releases those devices.
Only after backend teardown is the seat destroyed and the Wayland display
released. This ordering is important for clean DRM/VT release back to the
display manager.

CI starts the compositor with a headless output, sends it `SIGTERM`, and
requires a zero exit status. This catches regressions in the ordinary backend
shutdown path; it does not replace a live DRM/VT restoration test on hardware.

## Relationship to KDE and other desktops

The compositor does not launch or embed Plasma, GNOME, Sway or any other
desktop compositor. It owns the Wayland display in a native tDE session.

The existing Qt panel clients still use LayerShellQt as a client-side Qt
adapter for the standard wlr-layer-shell protocol. That library is a KDE
Frameworks component, but it does not require the KDE Plasma desktop or KWin
to be running. Replacing that client adapter with tDE-maintained QtWayland
protocol bindings would remove this remaining KDE Frameworks build/runtime
dependency; it has not been done yet.

KWin-specific toplevel tracking is disabled by default. The compositor's
own window-list protocol and integration with the dock still need to be
implemented, so the dock currently retains its process-based running
indicator for applications launched from the dock.

## Not yet implemented / limitations

This is an initial compositor milestone, not a feature-complete replacement
for mature projects such as Sway, KWin or Mutter. In particular:

- XWayland is not started, so legacy X11 applications will not run inside the
  session yet.
- There is no compositor-native lock screen/session-lock UI or full idle and
  suspend policy manager yet.
- There is no graphical output-management protocol/UI for changing modes,
  scale or multi-monitor layout from tSettings.
- Hotplugged output handling, output mode selection and multiple-output
  layout need more work; the current initial output setup uses preferred
  modes.
- Keyboard layout is currently read from the standard XKB environment
  variables. There is no input-method, on-screen keyboard or accessibility
  stack yet.
- Move/resize and maximize/fullscreen handling are basic; tiling, workspaces,
  window rules, server-side decorations, effects and a full task/window model
  are not implemented.
- Clipboard/data-device manager support is initialized, but drag-and-drop and
  selection edge cases have not been comprehensively tested.
- Portals, screen sharing, global shortcuts, power/session integration and
  security policy still need dedicated implementations or integration.
- The compositor and session have not yet been runtime-tested on physical
  DRM/KMS hardware. The CI headless shutdown check cannot verify a real DRM
  device's VT restoration or display-manager handoff.

These gaps are intentionally listed so a successful build is not confused
with a finished desktop session. The standalone architecture and the first
compositor path are present; each subsystem still needs implementation and
testing before tDE can be treated as a production desktop.
