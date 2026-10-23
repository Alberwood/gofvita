#pragma once
void log_open(const char *path);
void log_printf(const char *fmt, ...) __attribute__((format(printf,1,2)));
void log_close(void);
