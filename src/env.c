/* PS5 File Type - elfldr, and the optional kstuff, nexHEN, etaHEN, ShadowMount+ and web explorers: running, version, compatible. GPLv3 or later. */
#include "env.h"
#include "life.h"
#include "log.h"
#include "res.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

const char *fw_text(uint32_t fw, char *b, size_t cap) {
  if (!fw) snprintf(b, cap, "unknown"); else snprintf(b, cap, "%x.%02x", fw >> 24, fw >> 16 & 0xff);
  return b;
}

/* `ms` is the limit for the whole exchange, however slowly the other side answers */
int http_local_t(int ms, int port, const char *path, const char *body, char *out, size_t cap, int *status) {
  sock_t s; char q[4400]; size_t got = 0, n, at = 0; long long end = plat_ms() + ms;
  out[0] = 0; if (status) *status = 0;
  int k = body ? snprintf(q, sizeof q, "POST %s HTTP/1.1\r\nHost: 127.0.0.1:%d\r\nContent-Type: application/json\r\nContent-Length: %u\r\nConnection: close\r\n\r\n%s", path, port, (unsigned)strlen(body), body)
               : snprintf(q, sizeof q, "GET %s HTTP/1.1\r\nHost: 127.0.0.1:%d\r\nConnection: close\r\n\r\n", path, port);
  if (k < 0 || k >= (int)sizeof q || plat_connect(port, 800, &s)) return -1;
  g_socks++; n = (size_t)k;
  while (got + 1 < cap && plat_ms() < end) {
    beat();
    int w = plat_wait(s, at < n, 200);
    if (w < 0 && at < n) break;
    if (!w) continue;
    if (at < n) { k = (int)send(s, q + at, n - at, 0); if (k > 0) at += (size_t)k; else if (!plat_again()) break; }
    else { k = (int)recv(s, out + got, cap - 1 - got, 0); if (k > 0) got += (size_t)k; else if (!k || !plat_again()) break; }
  }
  sock_close(s); g_socks--;
  out[got] = 0;
  if (strncmp(out, "HTTP/1.", 7)) return -1;
  if (status) *status = atoi(out + 9);
  char *b = strstr(out, "\r\n\r\n");
  if (!b) return -1;
  b += 4; got -= (size_t)(b - out);
  memmove(out, b, got + 1);
  return (int)got;
}
int http_local(int port, const char *path, const char *body, char *out, size_t cap, int *status) { return http_local_t(2500, port, path, body, out, cap, status); }

int json_get(const char *t, const char *key, char *out, size_t cap) {
  char k[64]; size_t o = 0; snprintf(k, sizeof k, "\"%s\"", key);
  const char *p = strstr(t, k);
  out[0] = 0;
  if (!p) return 0;
  p += strlen(k);
  while (*p == ' ' || *p == ':') p++;
  int q = *p == '"'; if (q) p++;
  while (*p && (q ? *p != '"' : *p != ',' && *p != '}') && o + 1 < cap) { out[o++] = (unsigned char)*p < 32 ? ' ' : *p; p++; }
  out[o] = 0;
  return o > 0;
}

/* 1.7beta13a -> 1, 7, 13, 'a'; a release without "beta" counts as newer than its betas */
static int sm_num(const char *v) {
  int a = 0, b = 0, c = 9999, n = 0; char l = 0;
  if (sscanf(v, "%d.%d%n", &a, &b, &n) != 2) return -1;
  if (!strncmp(v + n, "beta", 4)) { c = 0; sscanf(v + n + 4, "%d%c", &c, &l); }
  /* the release named "1.17beta13b" follows 1.7beta13a in the project's own list: a slip for 1.7 */
  if (a == 1 && b == 17 && c == 13) b = 7;
  if (!islower((unsigned char)l)) l = 'a' - 1;
  return a * 10000000 + b * 100000 * 3 + c * 27 + (l - 'a' + 1);
}

int sm_compat(const char *v, uint32_t fw) {
  int have = sm_num(v), maj = (int)(fw >> 16);
  if (have < 0 || !fw || maj < 0x1400) return C_UNSURE;
  if (maj <= 0x1423) return have >= sm_num("1.7beta13") ? C_YES : C_NO;
  if (maj <= 0x1442) return have >= sm_num("1.7beta13a") ? C_YES : C_NO;
  return C_UNSURE;
}

/* a port on this console is in use? Asked by trying to take it, so nobody is disturbed */
static int port_busy(int port) {
  struct sockaddr_in a; int on = 1;
  sock_t s = socket(AF_INET, SOCK_STREAM, 0);
  if (s == BAD_SOCK) return -1;
#ifndef _WIN32
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
#else
  (void)on;
#endif
  memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((uint16_t)port); a.sin_addr.s_addr = htonl(INADDR_ANY);
  int busy = bind(s, (struct sockaddr *)&a, sizeof a) != 0;
  sock_close(s);
  return busy;
}

static int sm_port(void) {
  char l[256]; int port = 10101; FILE *f = fopen("/data/shadowmount/config.ini", "r");
  if (!f) return port;
  while (fgets(l, sizeof l, f)) { int v; char *p = l; while (isspace((unsigned char)*p)) p++; if (sscanf(p, "api_port = %d", &v) == 1 && v > 0 && v < 65536) port = v; }
  fclose(f);
  return port;
}

static int find(const proc_t *p, int n, const char *name) {
  for (int i = 0; i < n; i++) if (!strncmp(p[i].name, name, 19)) return p[i].pid; /* the kernel keeps 19 letters */
  return 0;
}

void env_check(env_t *e) {
  static proc_t p[512]; static char t[65536]; char v[64]; int st;
  memset(e, 0, sizeof *e);
  e->fw = plat_fw();
  step("reading the process list");
  int n = plat_procs(p, 512);
  e->procs_ok = n >= 0; if (n < 0) n = 0;

  step("checking elfldr");
  tool_t *l = &e->elfldr;
  strcpy(l->name, "elfldr");
  l->pid = find(p, n, "elfldr.elf");
  int busy = port_busy(9021);
  l->port = busy == 1 ? 9021 : 0;
  if (l->pid && busy == 1) {
    l->compat = C_YES;
    if (e->fw >= 0x14000000) snprintf(l->note, sizeof l->note, "elfldr tells no version number. Firmware 14.xx needs v0.28 or newer, so yours is v0.28+ or a build patched for 14.xx.");
    else snprintf(l->note, sizeof l->note, "elfldr tells no version number.");
  } else if (l->pid) { l->compat = C_NO; snprintf(l->note, sizeof l->note, "The process is there but port 9021 is not open: send elfldr again."); }
  else if (busy == 1) { l->compat = C_UNSURE; snprintf(l->note, sizeof l->note, "No process named elfldr.elf, but something else listens on port 9021: another ELF loader (for example the exploit's own)."); }
  else snprintf(l->note, sizeof l->note, "Neither the process elfldr.elf nor port 9021 was found. Start it again from the jailbreak or autoloader.");

  step("checking ShadowMount+");
  tool_t *m = &e->sm;
  strcpy(m->name, "ShadowMount+");
  m->pid = find(p, n, "shadowmountplus.elf");
  int port = sm_port();
  if (m->pid || !e->procs_ok) {
    int k = http_local(port, "/api/v1/version", "{}", t, sizeof t, &st);
    if (k > 0 && json_get(t, "shadowmount_version", v, sizeof v)) {
      if (!m->pid) m->pid = -1;
      m->port = port;
      snprintf(m->version, sizeof m->version, "%s", v);
      m->compat = sm_compat(v, e->fw);
      if (json_get(t, "api_version", v, sizeof v) && strcmp(v, "1")) snprintf(m->note, sizeof m->note, "Its interface version is %s; this ELF knows version 1. ", v);
      size_t o = strlen(m->note);
      if (m->compat == C_NO) snprintf(m->note + o, sizeof m->note - o, "Too old for this firmware: 14.00-14.23 needs 1.7beta13 or newer, 14.42 needs 1.7beta13a.");
      else if (m->compat == C_UNSURE) snprintf(m->note + o, sizeof m->note - o, "This ELF has no information on this version with this firmware.");
    } else if (m->pid) {
      m->compat = C_UNSURE;
      snprintf(m->note, sizeof m->note, "Running, but it does not answer on port %d, so its version is not known: its API is off (api_enabled in /data/shadowmount/config.ini), or it is an old version, or still starting. See /data/shadowmount/debug.log.", port);
    }
  }
  if (!m->pid) snprintf(m->note, sizeof m->note, "Load kstuff first, then shadowmountplus.elf (1.7beta13 or newer for 14.20).");

  /* found by the names they give themselves; nothing is asked of them */
  static const struct { const char *name, *proc[2]; } hen[] = { {"kstuff", {"kstuff.elf", "kstuff"}}, {"nexHEN", {"nexHEN Daemon"}}, {"etaHEN", {"etaHEN Critical services", "etaHEN Utility Daemon"}} };
  step("checking kstuff, nexHEN and etaHEN");
  for (int i = 0; i < 3; i++) for (int j = 0; j < 2 && hen[i].proc[j]; j++) {
    int q = find(p, n, hen[i].proc[j]);
    if (!q) continue;
    tool_t *w = &e->hen[e->nhen++];
    snprintf(w->name, sizeof w->name, "%s", hen[i].name); w->pid = q; w->compat = C_NONE;
    snprintf(w->note, sizeof w->note, "Version not reported.");
    break;
  }

  step("checking web explorers");
  int pid = find(p, n, "web-file-mgr.elf");
  if (pid || !e->procs_ok) {
    for (int q = 8888; q < 8896; q++) {
      if (port_busy(q) != 1) continue;
      /* not /api/settings: release builds leave it out */
      int k = http_local(q, "/api/tasks", NULL, t, sizeof t, &st);
      if (k > 0 && st == 200 && strstr(t, "\"tasks\"")) {
        tool_t *w = &e->web[e->nweb++];
        snprintf(w->name, sizeof w->name, "PS5 Web File Manager"); w->pid = pid ? pid : -1; w->port = q; w->compat = C_YES;
        snprintf(w->note, sizeof w->note, "It tells no version number (it shows it on its own page). Not needed: choose the file on this page.");
        break;
      }
    }
    if (pid && !e->nweb) {
      tool_t *w = &e->web[e->nweb++];
      snprintf(w->name, sizeof w->name, "PS5 Web File Manager"); w->pid = pid; w->compat = C_UNSURE;
      snprintf(w->note, sizeof w->note, "Running, but it did not answer on ports 8888 to 8895.");
    }
  }
  if (port_busy(5905) == 1 && http_local(5905, "/api/status", NULL, t, sizeof t, &st) > 0 && strstr(t, "File Explorer")) {
    tool_t *w = &e->web[e->nweb++];
    snprintf(w->name, sizeof w->name, "PS5 File Explorer"); w->port = 5905; w->compat = C_YES; w->pid = -1;
    if (json_get(t, "pid", v, sizeof v)) w->pid = atoi(v);
    if (json_get(t, "tag", v, sizeof v)) snprintf(w->version, sizeof w->version, "%s", v);
    snprintf(w->note, sizeof w->note, "Not needed: choose the file on this page.");
  }
  pid = find(p, n, "websrv.elf");
  if (port_busy(8080) == 1 && http_local(8080, "/version", NULL, t, sizeof t, &st) > 0 && json_get(t, "tag", v, sizeof v)) {
    tool_t *w = &e->web[e->nweb++];
    snprintf(w->name, sizeof w->name, "websrv (homebrew launcher)"); w->port = 8080; w->pid = pid ? pid : -1;
    snprintf(w->version, sizeof w->version, "%s", v);
    json_get(t, "api", v, sizeof v);
    w->compat = !strcmp(v, "1") ? C_YES : C_UNSURE;
    snprintf(w->note, sizeof w->note, "%s", e->fw >= 0x14000000 ? "Not needed: choose the file on this page. The official 0.35 and older does not start on 14.xx, so this is a rebuilt or newer one." : "Not needed: choose the file on this page.");
  } else if (pid) {
    tool_t *w = &e->web[e->nweb++];
    snprintf(w->name, sizeof w->name, "websrv (homebrew launcher)"); w->pid = pid; w->compat = C_UNSURE;
    snprintf(w->note, sizeof w->note, "Running, but it did not answer on port 8080. Not needed: choose the file on this page.");
  }
  for (int i = 0; i < n; i++) {
    size_t o = strlen(e->others), k = strlen(p[i].name);
    if (k > 4 && !strcmp(p[i].name + k - 4, ".elf") && strcmp(p[i].name, "filetype.elf") && o + k + 20 < sizeof e->others)
      snprintf(e->others + o, sizeof e->others - o, "%s%s (%d)", o ? ", " : "", p[i].name, p[i].pid);
  }
  step("waiting for the browser");
}

static void log_tool(const tool_t *t) {
  char pid[40] = "";
  if (t->pid > 0) snprintf(pid, sizeof pid, ", process %d", t->pid);
  if (!t->pid && !t->port) { log_line("CHECK %s: NOT RUNNING. %s", t->name, t->note); return; }
  log_line("CHECK %s: %s%s, port %d, version %s, compatible: %s. %s", t->name, t->pid ? "RUNNING" : "OTHER PROGRAM ON ITS PORT", pid, t->port,
           t->version[0] ? t->version : "not told", t->compat == C_YES ? "yes" : t->compat == C_NO ? "NO" : t->compat == C_NONE ? "not judged" : "not certain", t->note);
}

void env_log(const env_t *e) {
  char b[24];
  log_line("CHECK firmware: %s", fw_text(e->fw, b, sizeof b));
  if (!e->procs_ok) log_line("ERROR the process list could not be read; only ports were checked");
  log_tool(&e->elfldr); log_tool(&e->sm);
  for (int i = 0; i < e->nhen; i++) log_tool(&e->hen[i]);
  for (int i = 0; i < e->nweb; i++) log_tool(&e->web[i]);
  if (!e->nweb) log_line("CHECK web explorer: NONE RUNNING (looked for PS5 Web File Manager, PS5 File Explorer, websrv)");
  log_line("CHECK payload processes: %s", e->others[0] ? e->others : "none seen");
}
