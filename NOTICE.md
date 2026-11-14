# Notices / Avisos

## What the MIT license covers / O que a licença MIT cobre

The MIT license in `LICENSE` covers the **source code** of this project (the loader and its shims, under `src/`, the build files and the original documentation).

A licença MIT do arquivo `LICENSE` cobre o **código-fonte** deste projeto (o loader e seus shims, em `src/`, os arquivos de build e a documentação original).

## What it does not cover / O que ela não cobre

This project is **not affiliated with or endorsed by FISHLABS Entertainment GmbH**. *Galaxy on Fire* is a trademark of its owner. The game itself is **not included**: you must supply your own legally obtained copy of the iOS IPA.

The following files in `data/` and `sce_sys/` are derived from, or consist of, material that belongs to the game's rights holders (or to the original sources named below) and are **not** covered by the MIT license:

- `*.lang`: language files based on the game's own texts. `pt.lang` is based on the Zeebo Portuguese translation and `pt-pt.lang` on the official Symbian file. `pl`, `ru`, `zh-cn`, `zh-tw` and `ar` are new translations written from the English text.
- `glyphs_*.bin`: font glyphs, partly extracted from the Symbian version of the game and partly rendered from open fonts (WenQuanYi Zen Hei Sharp, Liberation Sans, DejaVu Sans, Noto Sans CJK).
- `splash.raw`, `icon0.png`, `pic0.png` and the LiveArea files: artwork from the game and/or third parties.

Este projeto **não é afiliado nem endossado pela FISHLABS Entertainment GmbH**. *Galaxy on Fire* é marca de seu titular. O jogo **não está incluído**: você deve fornecer sua própria cópia obtida legalmente do IPA de iOS.

Os arquivos acima, em `data/` e `sce_sys/`, derivam de material dos detentores dos direitos do jogo (ou das fontes citadas) e **não** são cobertos pela licença MIT.

## Third-party components / Componentes de terceiros

The VPK is built from source by the workflow in `.github/workflows/build.yml`, which downloads the components below. Each keeps its own license.

| Component | License |
|---|---|
| [vitaGL](https://github.com/Rinnegatamante/vitaGL) | LGPL-3.0 |
| [vitaShaRK](https://github.com/Rinnegatamante/vitaShaRK) | LGPL-3.0 |
| [math-neon](https://github.com/Rinnegatamante/math-neon) | original: LGPL-3.0 or later; Rinnegatamante's Vita port: MIT |
| [SceShaccCgExt](https://github.com/bythos14/SceShaccCgExt) | LGPL-2.1 |
| [kubridge](https://github.com/bythos14/kubridge) (link stubs only; the plugin is installed separately by the user) | license not declared by the author (possibly MIT) |
| [taiHEN](https://github.com/yifanlu/taiHEN) | MIT |
| [VitaSDK](https://vitasdk.org) | MIT |
| [minimp3](https://github.com/lieff/minimp3) | CC0 1.0 |

The LGPL libraries are linked statically into the VPK. Because this project and the build workflow are open, anyone can rebuild the VPK with a modified or replaced version of those libraries, as the LGPL requires.

As bibliotecas LGPL são ligadas estaticamente ao VPK. Como este projeto e o workflow de build são abertos, qualquer pessoa pode recompilar o VPK com uma versão modificada ou substituída dessas bibliotecas, como a LGPL exige.
