/* PS5 File Type. GPLv3 or later. */
/* PC test build only. FT_PROCS="elfldr.elf:50,websrv.elf:60" and FT_FW=14200000 stand in for the console. */
#include "life.h"
#include "plat.h"
#include <direct.h>
#include <errno.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
void plat_init(void) { WSADATA w; WSAStartup(0x202, &w); }
uint32_t plat_fw(void) { const char *f = getenv("FT_FW"); return f ? (uint32_t)strtoul(f, 0, 16) : 0x14200000; }
static int gone(int pid) { DWORD c = 0; HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, (DWORD)pid); if (!h) return 1; GetExitCodeProcess(h, &c); CloseHandle(h); return c != STILL_ACTIVE; }
int plat_procs(proc_t *o, int max) {
  char b[600]; int n = 0; const char *e = getenv("FT_PROCS");
  if (!e) return 0;
  if (!strcmp(e, "fail")) return -1;
  snprintf(b, sizeof b, "%s", e);
  for (char *t = strtok(b, ","); t && n < max; t = strtok(NULL, ",")) { char *c = strchr(t, ':'); if (!c) continue; *c = 0; if (!strncmp(t, "filetype", 8) && gone(atoi(c + 1))) continue; snprintf(o[n].name, sizeof o[n].name, "%.19s", t); o[n++].pid = atoi(c + 1); }
  return n;
}
int plat_pid(void) { return (int)GetCurrentProcessId(); }
void plat_end_process(int pid, int force) { HANDLE h; if (force && (h = OpenProcess(PROCESS_TERMINATE, 0, (DWORD)pid))) { TerminateProcess(h, 9); CloseHandle(h); } }
void plat_name_self(const char *n) { (void)n; }
void plat_notify(const char *t) { printf("[notification] %s\n", t); fflush(stdout); }
static LONG WINAPI on_crash(EXCEPTION_POINTERS *e) { (void)e; life_crash("test exception"); return 0; }
void plat_crash_handlers(void) { SetUnhandledExceptionFilter(on_crash); }
int plat_nonblock(sock_t s) { u_long on = 1; return ioctlsocket(s, FIONBIO, &on); }
int plat_wait(sock_t s, int out, int ms) {
  WSAPOLLFD p = { s, out ? POLLOUT : POLLIN, 0 }; int k = WSAPoll(&p, 1, ms);
  return k < 0 ? -1 : !k ? 0 : p.revents & (out ? POLLOUT : POLLIN) ? 1 : -1;
}
int plat_again(void) { return WSAGetLastError() == WSAEWOULDBLOCK; }
long plat_write(int fd, const char *p, size_t n) { if (getenv("FT_FULL")) { errno = ENOSPC; return -1; } return _write(fd, p, (unsigned)n); }
long long plat_ms(void) { return (long long)GetTickCount64(); }
int plat_tune(const char *name, int normal) { const char *e = getenv(name); return e ? atoi(e) : normal; }
void plat_exit_now(int code) { TerminateProcess(GetCurrentProcess(), (UINT)code); for (;;) ; }
void plat_last_resort(int s) { (void)s; }
static HANDLE g_thread;
static DWORD WINAPI thread_main(void *f) { ((void (*)(void))f)(); return 0; }
int plat_thread_start(void (*f)(void)) { g_thread = CreateThread(0, 0, thread_main, (void *)f, 0, 0); return !g_thread; }
void plat_thread_join(void) { WaitForSingleObject(g_thread, INFINITE); CloseHandle(g_thread); }
void plat_test_hook(const char *p) { if (strstr(p, "HOOK-crash")) { volatile int *q = 0; *q = 1; } if (strstr(p, "HOOK-hang")) Sleep(INFINITE); if (strstr(p, "HOOK-slow")) Sleep(300); }
int plat_connect(int port, int ms, sock_t *out) {
  struct sockaddr_in a = {0}; (void)ms; sock_t s = socket(AF_INET, SOCK_STREAM, 0);
  a.sin_family = AF_INET; a.sin_port = htons((u_short)port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  { struct { USHORT rtt; UCHAR syn; } r = { 0xffff, 0xfe }; DWORD g; WSAIoctl(s, _WSAIOW(IOC_VENDOR, 17), &r, sizeof r, 0, 0, &g, 0, 0); } /* a closed port answers at once, as on the console */
  if (connect(s, (struct sockaddr *)&a, sizeof a)) { closesocket(s); return -1; }
  if (plat_nonblock(s)) { closesocket(s); return -1; }
  *out = s; return 0;
}
void plat_sync(int fd) { (void)fd; }
int plat_mounted(const char *p) { const char *e = getenv("FT_USB"); return e && !strcmp(e, p); }
int plat_mkdir(const char *p) { return _mkdir(p); }
void plat_sleep_ms(int ms) { Sleep((DWORD)ms); }
