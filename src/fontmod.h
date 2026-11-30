#pragma once
/* Fontes de outros idiomas: o atlas do menu (data/textures/main_menu.aei) so tem 160 glifos latinos e esta cheio.
   - pt e pt-PT: os glifos acentuados que faltam (glyphs_pl.bin) sao gravados nos "espacos" de letras que o idioma nao usa (fontmod_build);
     o arquivo modificado e gerado em ux0:data/gof/cache.
   - pl, ru, zh-cn, zh-tw e ar: textura de fonte propria (fontx.aei, 1024x1024) com os glifos originais mais os do idioma (fontmod_build_atlas);
     os glifos vem de data/glyphs_*.bin (ver tools/make_glyphs.py e docs/en/languages-and-fonts.md). */
const char *fontmod_redirect(const char *orig);          /* devolve o arquivo modificado se orig for main_menu.aei e o idioma pedir; senao orig */
int fontmod_build(const char *orig, const char *glyphs, const char *langfile, const char *out);   /* 0 = ok */
int fontmod_build_atlas(const char *orig, const char *glyphs, const char *atlas_out, const char *menu_out, int flags);   /* flags: 1 = aliases do arabe, 2 = glifos do idioma substituem os originais de mesmo codigo; 0 = ok */
int fontmod_atlas_active(void);                         /* 1 = o idioma usa textura de fonte propria (chines/arabe) */
const char *fontmod_atlas_path(void);                   /* caminho relativo do recurso de textura da fonte (como o jogo o enxerga) */
