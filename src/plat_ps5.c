/* PS5 File Type - the console side. GPLv3 or later.
   plat_procs() and notify_request_t are adapted from elfldr (elfldr.c, notify.c), https://github.com/ps5-payload-dev/elfldr:
   Copyright (C) 2024 John Törnblom, GNU General Public License, version 3 or later. Changed for this program, Dec 2026. */
#include "plat.h"
#include "life.h"
#include "log.h"
#include "res.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>
#include <ps5/kernel.h>

typedef struct { char unused[45]; char message[3075]; } notify_request_t;
int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);

/* The SDK's start-up code refuses to start a program when the console lacks one function that it names. These three are not
   seen in other payloads, so they are optional: without them the program still runs on a firmware that has them not. */
#pragma weak sigaltstack
#pragma weak alarm
#pragma weak _exit

extern char __text_start[] __attribute__((visibility("hidden")));
extern char __text_end[] __attribute__((visibility("hidden")));

void plat_init(void) { signal(SIGPIPE, SIG_IGN); }
uint32_t plat_fw(void) { return kernel_get_fw_version(); }
int plat_pid(void) { return (int)getpid(); }
void plat_end_process(int pid, int force) { if (pid > 1 && pid != getpid()) kill(pid, force ? SIGKILL : SIGTERM); }
void plat_name_self(const char *n) { syscall(SYS_thr_set_name, -1, n); }

/* as elfldr's own search: entries of ki_structsize bytes, pid at 72, thread name at 447 */
int plat_procs(proc_t *o, int max) {
  int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0}, n = 0; size_t len = 0; uint8_t *b;
  if (sysctl(mib, 4, 0, &len, 0, 0)) return -1;
  len += len / 4 + 4096;
  if (!(b = mem_new(len))) return -1;
  if (sysctl(mib, 4, b, &len, 0, 0)) { mem_free(b); return -1; }
  for (size_t p = 0; p + 470 <= len && n < max;) {
    int sz; memcpy(&sz, b + p, 4);
    if (sz < 470 || p + (size_t)sz > len) break;
    memcpy(&o[n].pid, b + p + 72, 4);
    memcpy(o[n].name, b + p + 447, 20); o[n].name[20] = 0;
    n++; p += (size_t)sz;
  }
  mem_free(b);
  return n;
}

void plat_notify(const char *t) {
  static notify_request_t r;
  memset(&r, 0, sizeof r);
  snprintf(r.message, sizeof r.message, "%s", t);
  sceKernelSendNotificationRequest(0, &r, sizeof r, 0);
}

static char *put(char *p, const char *t) { while ((*p = *t++)) p++; return p; }
static char *hex(char *p, uint64_t v) {
  *p++ = '0'; *p++ = 'x';
  int s = 60; while (s > 0 && !(v >> s & 15)) s -= 4;
  for (; s >= 0; s -= 4) *p++ = "0123456789abcdef"[v >> s & 15];
  *p = 0;
  return p;
}

/* text for life_crash(), made without printf */
static void on_crash(int sig, siginfo_t *si, void *uc) {
  static char b[300]; char *p = b; const uint64_t *u = uc;
  uint64_t a = (uint64_t)__text_start, z = (uint64_t)__text_end;
  const char *n = sig == SIGSEGV ? "SIGSEGV (bad memory)" : sig == SIGBUS ? "SIGBUS" : sig == SIGILL ? "SIGILL" : sig == SIGFPE ? "SIGFPE" : sig == SIGABRT ? "SIGABRT" : sig == SIGSYS ? "SIGSYS (blocked call)" : "signal";
  p = put(p, n); p = put(p, " at address "); p = hex(p, si ? (uint64_t)si->si_addr : 0);
  /* where in the program: mc_rip is at 0xB0 in FreeBSD's layout and at 0xE0 in Sony's */
  if (u) {
    static const int at[2] = {0xb0 / 8, 0xe0 / 8};
    for (int i = 0; i < 2; i++) if (u[at[i]] >= a && u[at[i]] < z) { p = put(p, ", code offset "); p = hex(p, u[at[i]] - a); }
  }
  life_crash(b);
}
static void on_stop(int sig) { (void)sig; g_stop = 1; } /* asked from outside: end the normal way */

void plat_crash_handlers(void) {
  static char stack[65536]; stack_t ss; struct sigaction sa;
  static const int sigs[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGSYS};
  memset(&ss, 0, sizeof ss); ss.ss_sp = stack; ss.ss_size = sizeof stack;
  int alt = sigaltstack && !sigaltstack(&ss, 0);
  if (!alt) log_line("WARN sigaltstack: %s", sigaltstack ? strerror(errno) : "this firmware has none");
  memset(&sa, 0, sizeof sa); sa.sa_sigaction = on_crash; sa.sa_flags = SA_SIGINFO | (alt ? SA_ONSTACK : 0);
  for (unsigned i = 0; i < sizeof sigs / sizeof *sigs; i++)
    if (sigaction(sigs[i], &sa, 0)) log_line("WARN no crash report for signal %d: %s", sigs[i], strerror(errno));
  signal(SIGTERM, on_stop); signal(SIGINT, on_stop); signal(SIGHUP, on_stop);
}

int plat_nonblock(sock_t s) { int f = fcntl(s, F_GETFL, 0); return f < 0 ? -1 : fcntl(s, F_SETFL, f | O_NONBLOCK); }
int plat_wait(sock_t s, int out, int ms) {
  struct pollfd p = { s, out ? POLLOUT : POLLIN, 0 }; int k = poll(&p, 1, ms);
  if (k < 0) return errno == EINTR ? 0 : -1;
  return !k ? 0 : p.revents & (out ? POLLOUT : POLLIN) ? 1 : -1;
}
int plat_again(void) { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }

/* the socket stays non-blocking: every wait has a limit */
int plat_connect(int port, int ms, sock_t *out) {
  struct sockaddr_in a; int err = 0; socklen_t el = sizeof err;
  int s = socket(AF_INET, SOCK_STREAM, 0);
  if (s < 0) return -1;
  memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (plat_nonblock(s)) { close(s); return -1; }
  if (connect(s, (struct sockaddr *)&a, sizeof a)) {
    struct pollfd p = { s, POLLOUT, 0 };
    if (errno != EINPROGRESS || poll(&p, 1, ms) != 1 || getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &el) || err) { close(s); return -1; }
  }
  *out = s; return 0;
}
void plat_sync(int fd) { fsync(fd); }
int plat_mounted(const char *p) { struct stat a, b; return !stat(p, &a) && !stat("/mnt", &b) && S_ISDIR(a.st_mode) && a.st_dev != b.st_dev; }
int plat_mkdir(const char *p) { return mkdir(p, 0777); }
void plat_sleep_ms(int ms) { usleep((useconds_t)ms * 1000); }
long plat_write(int fd, const char *p, size_t n) { return (long)write(fd, p, n); }
long long plat_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000LL + t.tv_nsec / 1000000; }
int plat_tune(const char *name, int normal) { (void)name; return normal; }
void plat_exit_now(int code) { if (_exit) _exit(code); for (;;) syscall(SYS_exit, code); }
void plat_last_resort(int s) { if (!alarm) return; signal(SIGALRM, SIG_DFL); alarm((unsigned)s); }
static pthread_t g_thread;
static void *thread_main(void *f) { ((void (*)(void))f)(); return NULL; }
int plat_thread_start(void (*f)(void)) { return pthread_create(&g_thread, NULL, thread_main, (void *)f); }
void plat_thread_join(void) { pthread_join(g_thread, NULL); }
