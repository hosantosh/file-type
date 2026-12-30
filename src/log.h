/* PS5 File Type. GPLv3 or later. */
#pragma once
extern char g_logpath[256];
extern char g_step[160];                      /* what is being done now; a crash report names it */
extern int g_echo;                             /* 1: also to whoever sent the ELF. Off once ready: a sender that stops reading would block us */
extern int g_sync;                             /* 1: every line goes to the drive at once. Off only inside a folder check */
extern int g_logerr;                           /* errno of the last line that could not be written, 0 = fine */
void log_open(void);
void log_mark(void);                          /* tells of an unclean end before, and sets the mark for this run */
void log_line(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void step(const char *fmt, ...) __attribute__((format(printf, 1, 2))); /* also tells the watchdog that we move */
void log_raw(const char *s);                  /* safe inside a signal handler */
void log_flush(void);
int log_isopen(void);
void log_close(void);                         /* also takes the mark away */
