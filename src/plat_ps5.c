/* PS5 File Type - the console side. GPLv3 or later. */
#include "plat.h"
#include "log.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysctl.h>
#include <sys/time.h>
#include <unistd.h>
#include <ps5/kernel.h>

typedef struct { char unused[45]; char message[3075]; } notify_request_t;
int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);

extern char __text_start[] __attribute__((visibility("hidden")));
extern char __text_end[] __attribute__((visibility("hidden")));

void plat_init(void) { signal(SIGPIPE, SIG_IGN); }
uint32_t plat_fw(void) { return kernel_get_fw_version(); }
void plat_name_self(const char *n) { syscall(SYS_thr_set_name, -1, n); }

/* as elfldr's own search: entries of ki_structsize bytes, pid at 72, thread name at 447 */
int plat_procs(proc_t *o, int max) {
  int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0}, n = 0; size_t len = 0; uint8_t *b;
  if (sysctl(mib, 4, 0, &len, 0, 0)) return -1;
  len += len / 4 + 4096;
  if (!(b = malloc(len))) return -1;
  if (sysctl(mib, 4, b, &len, 0, 0)) { free(b); return -1; }
  for (size_t p = 0; p + 470 <= len && n < max;) {
    int sz; memcpy(&sz, b + p, 4);
    if (sz < 470 || p + (size_t)sz > len) break;
    memcpy(&o[n].pid, b + p + 72, 4);
    memcpy(o[n].name, b + p + 447, 20); o[n].name[20] = 0;
    n++; p += (size_t)sz;
  }
  free(b);
  return n;
}

void plat_notify(const char *t) {
  static notify_request_t r;
  memset(&r, 0, sizeof r);
  snprintf(r.message, sizeof r.message, "%s", t);
  sceKernelSendNotificationRequest(0, &r, sizeof r, 0);
}

static char *hex(char *p, uint64_t v) {
  *p++ = '0'; *p++ = 'x';
  int s = 60; while (s > 0 && !(v >> s & 15)) s -= 4;
  for (; s >= 0; s -= 4) *p++ = "0123456789abcdef"[v >> s & 15];
  *p = 0;
  return p;
}

/* only write() is used here: nothing else is safe after a crash */
static void on_crash(int sig, siginfo_t *si, void *uc) {
  static volatile sig_atomic_t again; char b[400], *p = b; const uint64_t *u = uc;
  uint64_t a = (uint64_t)__text_start, z = (uint64_t)__text_end;
  if (again) _exit(1);
  again = 1;
  const char *n = sig == SIGSEGV ? "SIGSEGV (bad memory)" : sig == SIGBUS ? "SIGBUS" : sig == SIGILL ? "SIGILL" : sig == SIGFPE ? "SIGFPE" : sig == SIGABRT ? "SIGABRT" : sig == SIGSYS ? "SIGSYS (blocked call)" : sig == SIGTERM ? "SIGTERM (stopped from outside)" : "signal";
  p = stpcpy(p, "CRASH "); p = stpcpy(p, n); p = stpcpy(p, " at address "); p = hex(p, si ? (uint64_t)si->si_addr : 0);
  /* where in the program: mc_rip is at 0xB0 in FreeBSD's layout and at 0xE0 in Sony's */
  if (u) {
    static const int at[2] = {0xb0 / 8, 0xe0 / 8};
    for (int i = 0; i < 2; i++) if (u[at[i]] >= a && u[at[i]] < z) { p = stpcpy(p, ", code offset "); p = hex(p, u[at[i]] - a); }
  }
  stpcpy(p, ", while: "); log_raw(b); log_raw(g_step); log_raw("\n");
  _exit(1);
}

void plat_crash_handlers(void) {
  static char stack[65536]; stack_t ss; struct sigaction sa;
  static const int sigs[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGSYS, SIGTERM};
  memset(&ss, 0, sizeof ss); ss.ss_sp = stack; ss.ss_size = sizeof stack;
  int alt = !sigaltstack(&ss, 0);
  if (!alt) log_line("WARN sigaltstack: %s", strerror(errno));
  memset(&sa, 0, sizeof sa); sa.sa_sigaction = on_crash; sa.sa_flags = SA_SIGINFO | (alt ? SA_ONSTACK : 0);
  for (unsigned i = 0; i < sizeof sigs / sizeof *sigs; i++)
    if (sigaction(sigs[i], &sa, 0)) log_line("WARN no crash report for signal %d: %s", sigs[i], strerror(errno));
}

void plat_sock_timeout(sock_t s, int ms) {
  struct timeval t = { ms / 1000, ms % 1000 * 1000 };
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &t, sizeof t);
}

int plat_connect(int port, int ms, sock_t *out) {
  struct sockaddr_in a; int err = 0; socklen_t el = sizeof err;
  int s = socket(AF_INET, SOCK_STREAM, 0);
  if (s < 0) return -1;
  memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  int fl = fcntl(s, F_GETFL, 0); fcntl(s, F_SETFL, fl | O_NONBLOCK);
  if (connect(s, (struct sockaddr *)&a, sizeof a)) {
    struct pollfd p = { s, POLLOUT, 0 };
    if (errno != EINPROGRESS || poll(&p, 1, ms) != 1 || getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &el) || err) { close(s); return -1; }
  }
  fcntl(s, F_SETFL, fl);
  *out = s; return 0;
}
void plat_sync(int fd) { fsync(fd); }
int plat_mkdir(const char *p) { return mkdir(p, 0777); }
void plat_sleep_ms(int ms) { usleep((useconds_t)ms * 1000); }
