# Languages and fonts

## The `.lang` format

A `.lang` file is a sequence of strings, each one stored as a big-endian 16-bit byte length followed by that many bytes of UTF-8. The game reads entry *n* by position, so every language file must have the same number of entries, in the same order, as the iOS `gb.lang` (675 in IPA 1.1.5). Line breaks inside a string are real `\n` characters.

At startup `config.c` copies the bundled languages to `ux0:data/gof/lang/` (if a file already there differs, the old one is kept as `<name>.lang.bak`) and also exposes the languages found in the IPA. The chosen language is served to the game in place of `gb.lang` by `objc_rt.c`. Any `.lang` file placed in that folder appears in the settings screen.

## Why fonts need extra work

The iOS game has **one** Latin font (`main_menu.aei`: 160 glyphs, 14 px, in a 1024x1024 atlas). It has no Cyrillic, Chinese, Arabic or most accented letters. `fontmod.c` adds the missing glyphs when the selected language needs them:

- **Portuguese and European Portuguese:** accented glyphs from `glyphs_pl.bin` go into free slots of the original atlas.
- **Polish and Russian:** `glyphs_plx.bin` and `glyphs_ru.bin` hold only glyphs that the iOS font lacks, drawn in the same style as the original (14 px, 1-pixel strokes, no anti-aliasing, so they match the Latin letters). A separate atlas, `fontx.aei`, is built at runtime and registered as a texture resource.
- **Chinese and Arabic:** their glyphs are 20x20 (Chinese) or 18 px high (Arabic) bitmaps. `fontx.aei` is built the same way; the glyphs are scaled to 80% so the text fits in the game's boxes.

## Glyph file format (`glyphs_*.bin`)

Little-endian. A 16-bit glyph count, then for each glyph: a 16-bit Unicode code point, one byte width, one byte height, and `width x height` bytes of alpha (0-255).

## Arabic

Arabic text is stored in logical order in `ar.lang`. At draw time `arabic.c` and `arabic_tab.h` choose the letter forms (isolated/initial/medial/final) and reorder the line visually, keeping Latin words and numbers in reading order. A hook on the game's `ImageFontDrawString` does this. The text is left-aligned (right alignment is not implemented).

## Translation rules used

The Polish, Russian, Chinese and Arabic files were written from the English text. No string may be wider or need more lines than the Brazilian Portuguese version, so that it fits the game's dialog boxes. Character and place names (Maxwell, Vossk, Terran...) stay in Latin letters, and the numbers and placeholders of the English text are kept.

## Adding a language

1. Write a `.lang` with 675 entries, in the order of the English file.
2. If it uses characters the iOS font lacks, add a `glyphs_<name>.bin` and teach `fontmod.c` to use it for that language code.
3. Add the code to `config_ui.c` (`lang_name` and the texts table) so the name and settings screen appear correctly.
4. Add the file to `vita_create_vpk` in `CMakeLists.txt`.
