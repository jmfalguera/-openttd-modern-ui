# Modern UI alpha.3

The Modern layout retains alpha.2's window arrangement and uses the same input
handlers and viewport. Classic remains the default layout. Enable Modern under
the advanced interface settings and reopen the game.

## Icons and indexed colour

The outline icons are derived from [Lucide 0.468.0](https://github.com/lucide-icons/lucide/tree/0.468.0/icons).
The checked-in strokes approximate the SVG curves on a quarter-unit grid in a
24 × 24 view box. The game scales and draws them with its existing indexed line
primitive. Unmapped commands, including the directional track pieces, keep
their sprites. The license notices for Lucide and Feather are shipped in
`docs/licenses`.

The palette roles in `src/ui_theme.h` use fixed indices from the existing game
palette. Floating windows use flat fills, a one-pixel company-colour accent in
owned captions, and brighter text in active controls. The layout changes no
world graphics, palette mappings or animation. Custom-rendered windows outside
the migrated directories, vehicle lists, town view, finances and construction
toolbar retain their original rendering.

## Typeface evaluation

Inter 4.001 from the Debian `fonts-inter` package was evaluated externally
under the SIL Open Font License 1.1. Its regular face contained 2,852 mapped
code points. Sample text covered Spanish, Greek and Cyrillic. Arabic, Hebrew,
Japanese and Thai samples required fallback. At 10–20 px the sample
`Construcción · Líneas · £1.000.000` measured roughly 164–328 px in FreeType.
These are face measurements. In-game layout depends on the selected font
provider, zoom and the available fallback.

Inter is optional through the existing custom font settings on builds with a
scalable font provider. Use a locally installed face or a supported font file
via `medium_font` and `small_font` in the config file. The settings can be
cleared to restore the standard OpenTTD faces. The repository does not bundle
Inter or change font loading. The current indexed text colours suppress
shadows on migrated UI surfaces and use secondary tones for metadata.
