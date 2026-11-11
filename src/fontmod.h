#pragma once
/* Fontes de outros idiomas: o atlas do menu (data/textures/main_menu.aei) so tem glifos latinos e esta cheio.
   Para russo e polones, os glifos que faltam (extraidos das fontes da versao Symbian) sao gravados nos "espacos"
   de letras acentuadas que o idioma escolhido nao usa; o arquivo modificado e gerado em ux0:data/gof/cache. */
const char *fontmod_redirect(const char *orig);          /* devolve o arquivo modificado se orig for main_menu.aei e o idioma pedir; senao orig */
int fontmod_build(const char *orig, const char *glyphs, const char *langfile, const char *out);   /* 0 = ok */
int fontmod_build_atlas(const char *orig, const char *glyphs, const char *atlas_out, const char *menu_out, int flags);   /* flags: 1 = aliases do arabe, 2 = glifos do idioma substituem os originais de mesmo codigo; 0 = ok */
int fontmod_atlas_active(void);                         /* 1 = o idioma usa textura de fonte propria (chines/arabe) */
const char *fontmod_atlas_path(void);                   /* caminho relativo do recurso de textura da fonte (como o jogo o enxerga) */
