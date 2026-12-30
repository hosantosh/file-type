#pragma once
extern char g_logpath[256];
extern char g_step[160];                      /* what is being done now; a crash report names it */
extern int g_echo;                             /* 1: also to whoever sent the ELF. Off once ready: a sender that stops reading would block us */
void log_open(void);
void log_line(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void step(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void log_raw(const char *s);                  /* safe inside a signal handler */
void log_end(const char *why);
