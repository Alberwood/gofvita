#pragma once
/* Opcoes do usuario: idioma e modo de controle. Vem de ux0:data/gof/config.txt e do parametro
   de lancamento da LiveArea (ex.: "lang=pt" ou "ctrl=physical"). */
typedef struct { char lang[16]; int ctrl; int debug; } gof_cfg_t;  /* ctrl: 0 = touch, 1 = fisico; debug: 0 = sem logs/diagnosticos, 1 = grava logs e imagens */
extern gof_cfg_t g_cfg;
extern int g_cfg_mode;                               /* 1 = aberto pelo botao de configuracoes da LiveArea (-config) */
void config_save(void);
const char *config_launch_param(void);               /* parametro de lancamento (lido uma unica vez) */
int config_peek_debug(void);                         /* le so a chave debug de config.txt (antes do log_open) */
void config_ui_run(void);                            /* tela de configuracoes; termina o processo ao sair */
void config_init(void);                              /* depois do log_open e da extracao do IPA */
const char *config_lang_path(const char *orig);      /* redireciona .../gb.lang para ux0:data/gof/lang/<idioma>.lang */
