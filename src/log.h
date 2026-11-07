#pragma once
void log_open(const char *prefix); /* "log" ou "log_config" */
void log_printf(const char *fmt, ...) __attribute__((format(printf,1,2)));
void log_close(void);
void log_shot_path(char *out, int n); /* ux0:data/gof/screenshots/shot_AAAAMMDD_HHMMSS.bmp */
extern volatile int g_ctrace;      /* >0: registra chamadas objc/imports (janela apos um toque) */
extern volatile int g_after_touch; /* quadros restantes para capturas apos um toque */
