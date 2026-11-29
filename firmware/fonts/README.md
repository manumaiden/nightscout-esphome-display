# Fonts

Archivo Narrow, static instances 400 (Regular) and 700 (Bold), downloaded from the Google Fonts API
(`fonts.googleapis.com/css2?family=Archivo+Narrow:wght@400` and `@700`, TTF files from `fonts.gstatic.com`).
Copyright 2019 The Archivo Narrow Project Authors (https://github.com/Omnibus-Type/ArchivoNarrow).
License: SIL Open Font License 1.1, text in `OFL.txt` (from `github.com/google/fonts/ofl/archivonarrow`).

Used in `../common.yaml` with `bpp: 4` and only the glyphs that `ui.h` prints: if you add text with a new
character, add it to `glyphs` too, otherwise the log shows a warning and the character is not drawn.

## Icons

`mdi-subset.ttf`: Material Design Icons (Pictogrammers) 7.4.47 from npm `@mdi/font`
(`cdn.jsdelivr.net/npm/@mdi/font@7.4.47/fonts/materialdesignicons-webfont.ttf`), reduced with
`pyftsubset --unicodes=U+F01E7,U+F0475,U+F06E9` (earth, screen-rotation, lightbulb-on-outline). License: Apache 2.0
(Pictogrammers Free License), text in `MDI-LICENSE.txt`. Code points from the official CSS of the same package.
