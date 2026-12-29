# tDE Moonlight icon and accent system

## Identity

The tDE application glyph family uses a shared, original line-art language:
- 64 × 64 viewBox and transparent canvas;
- consistent 3.2-unit rounded strokes and joins;
- one clear central silhouette, with no brand wordmark inside the glyph;
- monochrome `currentColor` artwork, tinted at runtime with the user's tDE accent.

This is intentionally not an imitation of Samsung One UI. It uses tDE's own geometry and keeps third-party application artwork intact.

## Accent colour

The single accent value is stored as an uppercase `#RRGGBB` value at
`appearance/accent` in the existing tDE/Moonlight QSettings store. Old named
presets are migrated to their equivalent HEX values when read.

tSettings offers:
- a wallpaper-specific suggestion that the user explicitly applies;
- a two-dimensional saturation/brightness field and hue slider;
- direct HEX entry;
- direct RGB channel entry.

The wallpaper suggestion is curated for the built-in wallpapers; it does not
replace a manually chosen colour when the wallpaper changes.

## Icon tinting

The dock and application launcher tint only icons whose names end in
`-symbolic`. Their glyphs use the current accent. Full-colour third-party
application icons are not recoloured, preserving their brand identity.

The tWallpaper artwork is deliberately separate and should not be converted
into the symbolic accent-tinted family.

## Current original glyphs

- `tsettings-symbolic.svg`
- `tfiles-symbolic.svg`
- `tterminal-symbolic.svg`
- `tdisplay-symbolic.svg`
- `tclock-symbolic.svg`

New tDE applications should use this naming and drawing convention when
adding their desktop-entry icon. A dynamic clock face is a separate runtime
feature; the static tClock glyph is only its fallback artwork.
