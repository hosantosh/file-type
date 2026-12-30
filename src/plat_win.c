/* PC test build only. FT_PROCS="elfldr.elf:50,websrv.elf:60" and FT_FW=14200000 stand in for the console. */
#include "plat.h"
#include <direct.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
void plat_init(void) { WSADATA w; WSAStartup(0x202, &w); }
uint32_t plat_fw(void) { const char *f = getenv("FT_FW"); return f ? (uint32_t)strtoul(f, 0, 16) : 0x14200000; }
int plat_procs(proc_t *o, int max) {
  char b[600]; int n = 0; const char *e = getenv("FT_PROCS");
  if (!e) return 0;
  if (!strcmp(e, "fail")) return -1;
  snprintf(b, sizeof b, "%s", e);
  for (char *t = strtok(b, ","); t && n < max; t = strtok(NULL, ",")) { char *c = strchr(t, ':'); if (!c) continue; *c = 0; snprintf(o[n].name, sizeof o[n].name, "%.19s", t); o[n++].pid = atoi(c + 1); }
  return n;
}
void plat_name_self(const char *n) { (void)n; }
void plat_notify(const char *t) { printf("[notification] %s\n", t); fflush(stdout); }
void plat_crash_handlers(void) {}
void plat_sock_timeout(sock_t s, int ms) { DWORD t = (DWORD)ms; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char *)&t, sizeof t); setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (char *)&t, sizeof t); }
int plat_connect(int port, int ms, sock_t *out) {
  struct sockaddr_in a = {0}; (void)ms; sock_t s = socket(AF_INET, SOCK_STREAM, 0);
  a.sin_family = AF_INET; a.sin_port = htons((u_short)port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (connect(s, (struct sockaddr *)&a, sizeof a)) { closesocket(s); return -1; }
  *out = s; return 0;
}
void plat_sync(int fd) { (void)fd; }
int plat_mkdir(const char *p) { return _mkdir(p); }
void plat_sleep_ms(int ms) { Sleep((DWORD)ms); }
