# tDE Moonlight adaptive icons

Painted by `src/common/MoonlightIcons.h` (QPainter, 100x100 canvas): superellipse tile,
blue-to-accent gradient, moon glow, aurora ridges, fixed star grain, solid white symbols.

- Names: `tsettings`, `tfiles`, `tterminal`, `tdisplay`, `tclock` (`-symbolic` aliases work).
  Each has a desktop entry; `tdisplay` opens tSettings on its Display page.
- Colour: the single tSettings accent (`appearance/accent`); background tones are derived
  from it and capped in brightness so white symbols stay readable. No restart needed.
- Clock: the dock, launcher and tClock repaint every minute (no second hand). Other
  launchers only see the static PNG in `hicolor`.
- Third-party icons and the wallpaper icon are not touched.
- Regenerate the static PNGs after changing the artwork: `tools/render-icons.cpp`.
