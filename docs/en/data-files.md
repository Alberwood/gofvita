# Files in `data/` and `sce_sys/`

All files in `data/` are packed into the VPK (`app0:data/...`).

## Loader tables (derived from the 1.1.5 executable)

| File | What it is |
|---|---|
| `rebase_addrs.bin` | List of 32-bit addresses (original, little-endian) of words that hold pointers into the image and need `DELTA` added after loading. Built by analysing the 1.1.5 binary; a few false positives (integer constants that look like addresses) were removed by hand. |
| `import_slots.tsv` | Pointer slots filled by the dynamic linker: address, section, symbol name. `(local/abs)` marks slots that are not imports. |
| `extern_relocs.tsv` | External relocations (for example Objective-C class references): address, section, symbol, addend. |

Wrong data here usually crashes the game very early or corrupts a single feature, so these files are only valid for IPA 1.1.5.

## Language files

| File | What it is |
|---|---|
| `pt.lang`, `pt-pt.lang`, `pl.lang`, `ru.lang`, `zh-cn.lang`, `zh-tw.lang`, `ar.lang` | Replacements for the game's `gb.lang`, with the same 675 entries in the same order as the iOS 1.1.5 file. English, German, Spanish, French and Italian come from the IPA itself. See [Languages and fonts](languages-and-fonts.md) for the format. |
| `glyphs_pl.bin` | Accented Latin glyphs used by Portuguese and European Portuguese (older "free slot" method). |
| `glyphs_plx.bin`, `glyphs_ru.bin` | Glyphs missing from the iOS font for Polish and Russian. |
| `glyphs_zhs.bin`, `glyphs_zht.bin` | Chinese glyphs (Simplified and Traditional), 20x20 cells. |
| `glyphs_ar.bin` | Arabic letter forms (isolated, initial, medial, final) and Arabic punctuation. |

## Other

| File | What it is |
|---|---|
| `splash.raw` | The opening image: 960x544, RGBA, raw. Shown as soon as the app starts. |
| `sce_sys/icon0.png`, `pic0.png` | Bubble icon and background picture of the installed app. |
| `sce_sys/livearea/contents/` | LiveArea: `template.xml`, background (`bg0.png`), start button (`startup.png`) and one `conf_<lang>.png` Settings button per console language (the `target` `psla:-config` opens the settings screen). |

See `NOTICE.md` for which of these files are not covered by the MIT license.
