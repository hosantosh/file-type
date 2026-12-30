/* PS5 File Type - one way in, one way out, and a watchdog between them. GPLv3 or later. */
#pragma once
extern volatile int g_stop;                   /* 1: asked to end (SIGTERM) */
void life_start(const char *title);           /* crash reports, log, watchdog */
int life_end(int code, const char *why, const char *screen); /* the only normal end; gives back everything, returns code */
void life_crash(const char *what);            /* after a crash: log, message, gone. Never returns */
void beat(void);                              /* "still moving". Without one for HANG_S seconds the watchdog ends the program */
void life_patience(int s);                    /* one long step: seconds before the watchdog acts; 0 = back to normal */
int life_watched(void);                       /* the watchdog has been round at least once */
