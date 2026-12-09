# DejaVu Sans

`DejaVuSans-Latin1.ttf` is [DejaVu Sans](https://dejavu-fonts.github.io) version 2.33, cut down to the characters
that the library's bitmap fonts also cover:

- U+0020–U+007E (Basic Latin)
- U+00A0–U+00FF (Latin-1 Supplement)
- U+25A1 WHITE SQUARE, which is drawn for characters that the font does not have
- U+FFFD REPLACEMENT CHARACTER

The complete font is over 700 KiB; this subset is under 40 KiB. It keeps the TrueType hinting instructions, which
FreeType uses to hint glyphs, and the `kern` table, which the library uses for kerning. The OpenType layout
tables (GSUB and GPOS) are left out because the library does not use them.

The file was made with `pyftsubset` from [fontTools](https://github.com/fonttools/fonttools):

```bash
pyftsubset DejaVuSans.ttf --unicodes=U+0020-007E,U+00A0-00FF,U+25A1,U+FFFD --layout-features='' --legacy-kern --recalc-bounds --output-file=DejaVuSans-Latin1.ttf
```

The DejaVu fonts' license is in [LICENSES/LicenseRef-DejaVu.txt](../../../LICENSES/LicenseRef-DejaVu.txt).
