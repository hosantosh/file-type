/* PS5 File Type - what differs between the console and the PC test build. GPLv3 or later. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock_t;
#define sock_close closesocket
#define BAD_SOCK INVALID_SOCKET
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
typedef int sock_t;
#define sock_close close
#define BAD_SOCK (-1)
#endif

typedef struct { int pid; char name[40]; } proc_t;

void plat_init(void);
uint32_t plat_fw(void);                       /* 0x14200000, 0 = not known */
int plat_procs(proc_t *out, int max);         /* -1 = could not be read */
int plat_pid(void);
void plat_end_process(int pid, int force);    /* force 0 = ask it to end (SIGTERM), 1 = end it */
void plat_name_self(const char *name);
void plat_notify(const char *text);
void plat_crash_handlers(void);
int plat_connect(int port, int ms, sock_t *out); /* 127.0.0.1; 0 = connected */
void plat_sync(int fd);
long plat_write(int fd, const char *p, size_t n);
int plat_mounted(const char *path);           /* a drive is there, not only its empty folder */
int plat_mkdir(const char *p);
void plat_sleep_ms(int ms);
long long plat_ms(void);                      /* a clock that only goes forward */
int plat_nonblock(sock_t s);
int plat_wait(sock_t s, int out, int ms);     /* 1 = ready, 0 = not yet, -1 = broken */
int plat_again(void);                         /* the last network call only had to wait */
int plat_thread_start(void (*f)(void));       /* one thread; 0 = started */
void plat_thread_join(void);
void plat_exit_now(int code) __attribute__((noreturn));
void plat_last_resort(int seconds);           /* the system ends the program after this, whatever happens */
int plat_tune(const char *name, int normal);  /* PC test only: shorter limits; on the console always `normal` */
#ifdef _WIN32
#define plat_env(n) getenv(n)
void plat_test_hook(const char *path);        /* PC test only: names that crash or hang on purpose */
#else
#define plat_env(n) ((const char *)0)         /* PC test settings; the console has none */
#define plat_test_hook(p) ((void)0)
#endif
