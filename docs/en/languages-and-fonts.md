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

Tab titles are the tightest case: when a title is wider than its tab the game draws nothing (a blank tab). Measured as the sum of the glyph widths of the upper-case text, titles up to 136 (Portuguese "MODO DE JOGO") are shown and 148 ("MODOS DE JOGO") was not, so the Game Modes title (text 552) is "Modo de Jogo" in pt-BR. Keep every tab title (texts 65, 95, 116, 552 and the like) at or below about 136 when adding a language.

## Translation tools (`tools/`, `tr/`)

- `tr/<lang>.tsv` is an editable spreadsheet of every text of a language: `index<TAB>text`, with `\n`, `\t` and `\\` escaped. Indices 0-674 are the `.lang` file (same order as the English `gb.lang`), 675-691 are the 17 texts that only IPA 1.1.6 uses (`tail116_<lang>.lang`).
- `tools/lang_tsv.py export|build|check <lang>` converts between the two (run it from the project root). `build` writes `data/<lang>.lang` and `data/tail116_<lang>.lang`; `check` confirms the TSV reproduces the files in `data/` byte for byte.
- `tools/make_glyphs.py` renders the glyphs that the iOS font lacks, for the characters used by a language, into a `glyphs_<name>.bin` (needs Pillow, a TTF/OTF font with those characters, and the IPA's `main_menu.aei`, which is only read to learn which codes already exist). Example for Russian, in the same style as the original font:

```
python3 tools/make_glyphs.py --aei main_menu.aei --font LiberationSans-Regular.ttf \
    --lang data/ru.lang --lang data/tail116_ru.lang --out data/glyphs_ru.bin --size 12
```

  Use `--aa` for anti-aliased glyphs and `--ttc-index` to pick a face inside a `.ttc`. Glyph cell: 14 px high, baseline at row 11 (9 px capitals fill rows 2-10), 3 px of left margin. The script warns about characters that the chosen font does not have.
- `tools/gen_tail116.py` still holds the 17 extra texts of IPA 1.1.6 in all languages.

## Adding a language

Example: Japanese (`ja`), which needs its own glyphs.

1. **Texts.** Copy `tr/pt.tsv` (or `tr/zh-cn.tsv`) to `tr/ja.tsv` and translate the second column of all 692 rows. Keep each text no wider and no taller (in lines) than the Brazilian Portuguese one, keep names such as Maxwell or Vossk and the numbers/placeholders, then run `python3 tools/lang_tsv.py build ja`. (To start from an existing `.lang`, run `export` first.)
2. **Glyphs** (only if the language uses characters that the iOS font lacks): run `tools/make_glyphs.py` with a suitable font, for Japanese a CJK font such as Noto Sans CJK JP at `--size 12`, to produce `data/glyphs_ja.bin`.
3. **`fontmod.c`, end of the file** (`fontmod_redirect`): add `!strcmp(g_cfg.lang, "ja") ? "app0:data/glyphs_ja.bin"` to the chain that sets `ag` (the file used for languages with their own font atlas). The last argument of `fontmod_build_atlas` is a flag (1 = Arabic aliases, 2 = glyphs replace the original ones of the same code, 0 = glyphs only added); CJK languages use 0. If the glyphs are larger than the game's 14 px boxes, add a case to `lang_pct` (percentage applied to the glyph size; Chinese uses 80%).
4. **`config.c`**: add the code to the `extra[]` list and raise the loop count (`for (int i = 0; i < 7; ...)`) so the VPK copies the file to `ux0:data/gof/lang/`.
5. **`config_ui.c`**: add the language name to `lang_name` (its glyphs must exist, as the settings screen draws them from `glyphs_*.bin` for Chinese and Arabic; add the file to the loader at the top of that file for a new CJK language) and a row to the settings text table.
6. **`CMakeLists.txt`**: add `FILE data/ja.lang`, `FILE data/tail116_ja.lang` and `FILE data/glyphs_ja.bin` to `vita_create_vpk`.
7. **LiveArea (optional)**: add the settings-button image for the language like the others.
8. Build, select the language in the settings screen and check the log (`[fonte]` lines report glyphs written or missing). Delete `ux0:data/gof/cache` after changing glyphs.

## Known open points

- Credit-purchase windows: on IPA 1.1.6 every place that opened the "get credits" window was patched (Hangar tabs, destination info, store without funds, travel without funds, the Credits box). The routine `0x45b30` still has four callers that were **not** patched because no screen was found that reaches them: `0x41334`, `0x47798`, `0x479ec` and `0x47c9c`. If someone ever sees that window again, those are the places to neutralise (same method as in `loader.c`: check the expected bytes, replace the branch with a NOP, log `[patch]`).
- Diagnostics: the footer rectangle and the mission logs (`[missao]`, `[minas]`) are disabled on 1.1.6, and the `[2d]` draw log (the loading bar and frame seam analysis) exists only when Debug is on in the settings screen. With Debug off no log or image is written.
