/* PS5 File Type - tells what a file really is, from its header, and what opens it.
   Made for a jailbroken PS5 (firmware 14.20). Reads files only; never changes them.
   GPLv3 or later (built with ps5-payload-sdk). */
#include "detect.h"
#include "env.h"
#include "log.h"
#include "plat.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define VERSION "1.0"
#ifndef BUILD_DATE
#define BUILD_DATE "(no date)"
#endif
#define PORT 9797
#define PATHMAX 1024

typedef struct { char *p; size_t n, cap; } sb_t;
static env_t g_env;
static time_t g_env_at;
static int g_quit;

static void put(sb_t *b, const char *s, size_t k) {
  if (b->n + k + 1 > b->cap) {
    size_t c = (b->cap ? b->cap * 2 : 16384); while (c < b->n + k + 1) c *= 2;
    char *q = realloc(b->p, c); if (!q) return; b->p = q; b->cap = c;
  }
  memcpy(b->p + b->n, s, k); b->n += k; b->p[b->n] = 0;
}
static void out(sb_t *b, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void out(sb_t *b, const char *fmt, ...) {
  char t[4096]; va_list a; va_start(a, fmt); int n = vsnprintf(t, sizeof t, fmt, a); va_end(a);
  if (n > 0) put(b, t, (size_t)n < sizeof t ? (size_t)n : sizeof t - 1);
}
static void esc(sb_t *b, const char *s) {
  for (; *s; s++) switch (*s) {
    case '<': put(b, "&lt;", 4); break; case '>': put(b, "&gt;", 4); break; case '&': put(b, "&amp;", 5); break;
    case '"': put(b, "&quot;", 6); break; case '\'': put(b, "&#39;", 5); break; default: put(b, s, 1);
  }
}
static void url(sb_t *b, const char *s) {
  for (; *s; s++) if (isalnum((unsigned char)*s) || strchr("/-_.~", *s)) put(b, s, 1); else out(b, "%%%02X", (unsigned char)*s);
}
static void lines(sb_t *b, const char *cls, const char *s) { /* one paragraph per line */
  while (*s) { const char *e = strchr(s, '\n'); size_t k = e ? (size_t)(e - s) : strlen(s); char t[1024];
    if (k >= sizeof t) k = sizeof t - 1; memcpy(t, s, k); t[k] = 0;
    out(b, "<p class=\"%s\">", cls); esc(b, t); out(b, "</p>"); if (!e) break; s = e + 1; }
}

static void env_fresh(int force) {
  time_t t = time(NULL);
  if (!force && g_env_at && t - g_env_at < 60) return;
  env_check(&g_env); env_log(&g_env); g_env_at = t;
}

static const char CSS[] =
  "body{background:#10141c;color:#e8ecf3;font:22px/1.45 sans-serif;margin:0;padding:24px 40px}h1{font-size:32px;margin:0 0 4px}h2{font-size:25px;margin:28px 0 8px}"
  "a{color:#8fc1ff}p{margin:4px 0}.b{display:inline-block;background:#24406b;color:#fff;padding:10px 20px;border-radius:8px;text-decoration:none;border:0;font:inherit;margin:4px 8px 4px 0}"
  ".card{background:#1a2130;border-radius:10px;padding:14px 20px;margin:10px 0}.big{font-size:30px;font-weight:bold}.ok{color:#7be0a0}.bad{color:#ff9b8f}.mid{color:#ffd479}.dim{color:#9aa7bb}"
  "table{border-collapse:collapse;width:100%}td,th{text-align:left;padding:8px 10px;border-bottom:1px solid #2a3447;overflow-wrap:anywhere}input[type=text]{font:inherit;width:60%;padding:9px;border-radius:8px;border:1px solid #4a5a78;background:#0c1018;color:#fff}pre{white-space:pre-wrap;overflow-wrap:anywhere;font-size:17px}";

static void head(sb_t *b, const char *title) {
  out(b, "<!DOCTYPE html><html lang=\"en\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width\"><title>%s</title><style>", title);
  put(b, CSS, sizeof CSS - 1);
  out(b, "</style></head><body>");
}

static void tool_card(sb_t *b, const tool_t *t, const char *host) {
  int other = !t->pid && t->port;
  out(b, "<div class=\"card\"><b>"); esc(b, t->name); out(b, "</b>: <span class=\"%s\">%s</span>", t->pid ? "ok" : other ? "mid" : "bad", t->pid ? "running" : other ? "another program is on its port" : "not running");
  if (t->pid) {
    out(b, " &middot; version "); esc(b, t->version[0] ? t->version : "not told by the program");
    out(b, " &middot; compatible: <span class=\"%s\">%s</span>", t->compat == C_YES ? "ok" : t->compat == C_NO ? "bad" : "mid", t->compat == C_YES ? "yes" : t->compat == C_NO ? "no" : "not certain");
  }
  if (t->port) out(b, " &middot; port %d", t->port);
  if (t->pid > 0) out(b, " &middot; process %d", t->pid);
  if (host && t->pid && t->port) { out(b, " &middot; <a href=\"http://"); esc(b, host); out(b, ":%d/\">open it</a>", t->port); }
  out(b, "<p class=\"dim\">"); esc(b, t->note); out(b, "</p></div>");
}

static void path_form(sb_t *b) {
  out(b, "<form action=\"/check\" method=\"get\"><input type=\"text\" name=\"p\" placeholder=\"or paste a path, e.g. /data/homebrew/game.ffpkg\"> <button class=\"b\">Check</button></form>");
}

static void page_home(sb_t *b, const char *host) {
  static const char *const roots[] = {"/data", "/data/homebrew", "/mnt/usb0", "/mnt/usb1", "/mnt/usb2", "/mnt/usb3", "/mnt/usb4", "/mnt/usb5", "/mnt/usb6", "/mnt/usb7", "/mnt/ext0", "/mnt/ext1", "/user/data", 0};
  char fw[24]; struct stat st; const char *extra = getenv("FILETYPE_ROOT");
  env_fresh(0);
  head(b, "PS5 File Type");
  out(b, "<h1>PS5 File Type</h1><p class=\"dim\">Version " VERSION " &middot; firmware %s</p><h2>Choose a folder</h2>", fw_text(g_env.fw, fw, sizeof fw));
  if (extra) { out(b, "<a class=\"b\" href=\"/ls?p="); url(b, extra); out(b, "\">"); esc(b, extra); out(b, "</a>"); }
  for (int i = 0; roots[i]; i++) if (!stat(roots[i], &st) && S_ISDIR(st.st_mode)) { out(b, "<a class=\"b\" href=\"/ls?p="); url(b, roots[i]); out(b, "\">%s</a>", roots[i]); }
  path_form(b);
  out(b, "<h2>What is running</h2>");
  if (!g_env.procs_ok) out(b, "<p class=\"bad\">The list of processes could not be read; only ports were checked.</p>");
  tool_card(b, &g_env.elfldr, NULL); tool_card(b, &g_env.sm, host);
  for (int i = 0; i < g_env.nweb; i++) tool_card(b, &g_env.web[i], host);
  if (!g_env.nweb) out(b, "<div class=\"card\"><b>Web explorer</b>: <span class=\"mid\">none running</span><p class=\"dim\">Not needed: files can be chosen on this page. Looked for PS5 Web File Manager, PS5 File Explorer and websrv.</p></div>");
  if (g_env.others[0]) { out(b, "<p class=\"dim\">Payloads seen: "); esc(b, g_env.others); out(b, "</p>"); }
  out(b, "<p><a class=\"b\" href=\"/status\">Check again</a><a class=\"b\" href=\"/log\">Show launch.log</a></p><form method=\"post\" action=\"/quit\"><button class=\"b\">Stop this program</button></form></body></html>");
}

typedef struct { char *name; int dir; uint64_t size; } ent_t;
static int by_name(const void *x, const void *y) {
  const ent_t *a = x, *b = y; if (a->dir != b->dir) return b->dir - a->dir;
  const char *p = a->name, *q = b->name; while (*p && tolower((unsigned char)*p) == tolower((unsigned char)*q)) p++, q++;
  return tolower((unsigned char)*p) - tolower((unsigned char)*q);
}

static int list(const char *path, ent_t **res, int *cut) {
  DIR *d = opendir(path); struct dirent *e; int n = 0, cap = 0; ent_t *v = NULL;
  *cut = 0; *res = NULL;
  if (!d) return -1;
  while ((e = readdir(d))) {
    char f[PATHMAX + 300]; struct stat st;
    if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
    if (n >= 3000) { *cut = 1; break; }
    snprintf(f, sizeof f, "%s/%s", path, e->d_name);
    if (stat(f, &st) || !(S_ISDIR(st.st_mode) || S_ISREG(st.st_mode))) continue;
    if (n == cap) { ent_t *q = realloc(v, (size_t)(cap = cap ? cap * 2 : 64) * sizeof *v); if (!q) break; v = q; }
    if (!(v[n].name = strdup(e->d_name))) break;
    v[n].dir = S_ISDIR(st.st_mode); v[n++].size = (uint64_t)st.st_size;
  }
  closedir(d);
  if (n) qsort(v, (size_t)n, sizeof *v, by_name);
  *res = v;
  return n;
}

static void size_text(uint64_t n, char *b, size_t cap) {
  if (n >= 1ull << 30) snprintf(b, cap, "%.2f GB", n / 1073741824.0); else if (n >= 1 << 20) snprintf(b, cap, "%.1f MB", n / 1048576.0);
  else if (n >= 1024) snprintf(b, cap, "%.1f KB", n / 1024.0); else snprintf(b, cap, "%u bytes", (unsigned)n);
}

static const char *join(char *f, size_t cap, const char *dir, const char *name) {
  size_t k = strlen(dir); snprintf(f, cap, "%s%s%s", dir, k && dir[k - 1] == '/' ? "" : "/", name); return f;
}

static void up_link(sb_t *b, const char *path) {
  char up[PATHMAX]; snprintf(up, sizeof up, "%s", path);
  char *s = strrchr(up, '/');
  out(b, "<p><a class=\"b\" href=\"/\">Start page</a>");
  if (s && s[1]) { if (s == up) s++; *s = 0; out(b, "<a class=\"b\" href=\"/ls?p="); url(b, up); out(b, "\">Folder above</a>"); }
}

static void log_result(const char *path, const result_t *r, const char *adv) {
  int fit = detect_ext_fits(path, r); char a[700];
  log_line("RESULT %s | %s | proof: %s | name fits: %s | %llu bytes", path, r->name, r->evidence, fit == 1 ? "yes" : fit == 0 ? "NO" : "not judged", (unsigned long long)r->size);
  if (r->warn[0]) log_line("  warning: %s", r->warn);
  if (r->kind == K_UNKNOWN || r->by_name || r->warn[0]) log_line("  first bytes: %s", r->first);
  if (adv) { snprintf(a, sizeof a, "%s", adv); log_line("  advice: %s", a); }
}

/* scan = also find the real type of every file */
static void page_folder(sb_t *b, const char *path, int scan) {
  ent_t *v; int cut, n = list(path, &v, &cut), wrong = 0; char f[PATHMAX + 300], sz[32];
  head(b, "PS5 File Type - folder");
  out(b, "<h1>"); esc(b, path); out(b, "</h1>");
  up_link(b, path);
  if (n < 0) { int e = errno; log_line("ERROR folder %s: %s", path, strerror(e)); out(b, "</p><p class=\"bad\">The folder could not be opened: %s</p></body></html>", strerror(e)); return; }
  if (!scan) { out(b, "<a class=\"b\" href=\"/scan?p="); url(b, path); out(b, "\">Check all files here</a>"); }
  out(b, "</p>");
  result_t fr;
  if (!detect_path(path, &fr) && fr.kind == K_FOLDER_APP) { out(b, "<div class=\"card\"><b>This folder is an app: </b>"); esc(b, fr.name); out(b, " &middot; <a href=\"/check?p="); url(b, path); out(b, "\">what to do with it</a></div>"); }
  out(b, "<table><tr><th>Name</th><th>Size</th>%s</tr>", scan ? "<th>Real type</th>" : "");
  for (int i = 0; i < n; i++) {
    join(f, sizeof f, path, v[i].name); size_text(v[i].size, sz, sizeof sz);
    out(b, "<tr><td><a href=\"%s?p=", v[i].dir ? "/ls" : "/check"); url(b, f); out(b, "\">"); esc(b, v[i].name); out(b, "%s</a></td><td>%s</td>", v[i].dir ? "/" : "", v[i].dir ? "folder" : sz);
    if (scan && v[i].dir) out(b, "<td></td>");
    else if (scan && i >= 1000) out(b, "<td class=\"dim\">not checked (first 1000 only)</td>");
    else if (scan) {
      result_t r; step("checking %s", f); int e = detect_path(f, &r);
      if (e) { out(b, "<td class=\"bad\">%s</td>", strerror(e)); log_line("ERROR %s: %s", f, strerror(e)); }
      else {
        int bad = detect_ext_fits(f, &r) == 0; wrong += bad; if (bad || r.warn[0] || r.kind == K_UNKNOWN) log_result(f, &r, NULL); /* the rest is only counted */
        out(b, "<td class=\"%s\">", bad || r.warn[0] ? "mid" : ""); esc(b, r.name); out(b, "%s%s</td>", bad ? " &middot; does not fit the name" : "", r.warn[0] ? " &middot; see its page" : "");
      }
    }
    out(b, "</tr>"); free(v[i].name);
  }
  free(v);
  out(b, "</table>");
  if (!n) out(b, "<p class=\"dim\">The folder is empty.</p>");
  if (cut) out(b, "<p class=\"mid\">Only the first 3000 entries are shown.</p>");
  if (scan) log_line("SCAN %s: %d entries, %d names that do not fit", path, n, wrong);
  if (scan) out(b, "<p>%d file name%s with the wrong ending.</p>", wrong, wrong == 1 ? "" : "s");
  out(b, "</body></html>");
  step("waiting for the browser");
}

static int check(const char *path, result_t *r, char *adv, size_t cap) {
  step("checking %s", path);
  log_line("SELECT %s", path);
  int e = detect_path(path, r);
  adv[0] = 0;
  if (e) log_line("ERROR %s: %s", path, e == EINVAL ? "not a file or folder (a device or a link to nothing)" : strerror(e));
  else { env_fresh(0); advise(path, r, &g_env, adv, cap); log_result(path, r, adv); }
  step("waiting for the browser");
  return e;
}

static void suggest(sb_t *b, const result_t *r) { /* first fitting extension */
  char x[64]; snprintf(x, sizeof x, "%s", r->exts + 1); char *q = strchr(x, '|'); if (q) *q = 0; esc(b, x);
}

static void page_check(sb_t *b, const char *path) {
  static result_t r; static char adv[2400]; char sz[32];
  int e = check(path, &r, adv, sizeof adv);
  head(b, "PS5 File Type - result");
  out(b, "<h1>"); esc(b, path_base(path)); out(b, "</h1><p class=\"dim\">"); esc(b, path); out(b, "</p>");
  if (e) out(b, "<div class=\"card\"><p class=\"big bad\">Could not be read</p><p>%s</p></div>", e == EINVAL ? "Not a normal file or folder." : strerror(e));
  else {
    int fit = detect_ext_fits(path, &r); size_text(r.size, sz, sizeof sz);
    out(b, "<div class=\"card\"><p class=\"big\">"); esc(b, r.name); out(b, "</p>");
    if (fit == 1) out(b, "<p class=\"ok\">The file name's ending fits.</p>");
    if (fit == 0) { out(b, "<p class=\"bad\">The file name's ending does not fit. It should be ."); suggest(b, &r); out(b, "</p>"); }
    if (r.by_name) out(b, "<p class=\"mid\">This rests on the name only.</p>");
    lines(b, "bad", r.warn);
    if (r.size) out(b, "<p>Size: %s</p>", sz);
    lines(b, "", r.detail);
    out(b, "<p class=\"dim\">Proof: "); esc(b, r.evidence); out(b, "</p></div><h2>What to open it with</h2><div class=\"card\">");
    lines(b, "", adv); out(b, "</div>");
  }
  up_link(b, path); out(b, "</p>"); path_form(b); out(b, "</body></html>");
}

/* the same as text: for websrv's window, the sender, and scripts */
static void text_check(sb_t *b, const char *path) {
  static result_t r; static char adv[2400];
  int e = check(path, &r, adv, sizeof adv), fit;
  if (e) { out(b, "File: %s\nCould not be read: %s\n", path, e == EINVAL ? "not a normal file or folder" : strerror(e)); return; }
  fit = detect_ext_fits(path, &r);
  out(b, "File: %s\nReal type: %s\nName's ending: %s\n", path, r.name, fit == 1 ? "fits" : fit == 0 ? "DOES NOT FIT" : "not judged");
  out(b, "Proof: %s\n", r.evidence); put(b, r.detail, strlen(r.detail)); if (r.warn[0]) out(b, "WARNING: %s", r.warn);
  out(b, "\nWhat to open it with:\n"); put(b, adv, strlen(adv));
}

static void page_log(sb_t *b) {
  FILE *f = g_logpath[0] ? fopen(g_logpath, "rb") : NULL; static char t[65537];
  head(b, "PS5 File Type - launch.log");
  out(b, "<h1>launch.log</h1><p class=\"dim\">"); esc(b, g_logpath[0] ? g_logpath : "no log file could be made"); out(b, "</p><p><a class=\"b\" href=\"/\">Start page</a></p><pre>");
  if (f) { fseek(f, 0, SEEK_END); long n = ftell(f), o = n > 65536 ? n - 65536 : 0; fseek(f, o, SEEK_SET); size_t k = fread(t, 1, 65536, f); t[k] = 0; fclose(f); esc(b, t); }
  out(b, "</pre></body></html>");
}

static int hexv(int c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
static int get_p(const char *q, char *o, size_t cap) { /* value of p= in the query */
  size_t n = 0;
  while (q && strncmp(q, "p=", 2)) { q = strchr(q, '&'); if (q) q++; }
  if (!q) return 0;
  for (q += 2; *q && *q != '&'; q++) {
    int c = (unsigned char)*q;
    if (c == '+') c = ' '; else if (c == '%') { int a = hexv((unsigned char)q[1]), d = a < 0 ? -1 : hexv((unsigned char)q[2]); if (d < 0) return 0; c = a * 16 + d; q += 2; }
    if (!c || n + 1 >= cap) return 0;
    o[n++] = (char)c;
  }
  while (n && isspace((unsigned char)o[n - 1])) n--;
  while (n > 1 && o[n - 1] == '/' && o[n - 2] != ':') n--;
  o[n] = 0;
#ifdef _WIN32
  if (isalpha((unsigned char)o[0]) && o[1] == ':') return 1;
#endif
  return o[0] == '/' && strncmp(o, "/dev", 4);
}

/* a web page elsewhere must not reach this through a made-up domain name (DNS rebinding) */
static int host_ok(const char *h) {
  char b[128]; snprintf(b, sizeof b, "%s", h); char *c = strchr(b, ':'); if (c) *c = 0;
  if (!b[0]) return 0;
  if (strspn(b, "0123456789.") == strlen(b) || !strchr(b, '.')) return 1;
  size_t n = strlen(b); return (n > 6 && !strcmp(b + n - 6, ".local")) || (n > 4 && !strcmp(b + n - 4, ".lan")) || (n > 5 && !strcmp(b + n - 5, ".home"));
}

static void header(const char *req, const char *name, char *o, size_t cap) {
  size_t k = strlen(name), n = 0; o[0] = 0;
  for (const char *p = strstr(req, "\r\n"); p; p = strstr(p + 2, "\r\n")) {
    size_t i = 0; while (i < k && tolower((unsigned char)p[2 + i]) == tolower((unsigned char)name[i])) i++;
    if (i == k && p[2 + k] == ':') { p += 3 + k; while (*p == ' ') p++; while (*p && *p != '\r' && n + 1 < cap) o[n++] = *p++; o[n] = 0; return; }
  }
}

static void send_all(sock_t s, const char *p, size_t n) { while (n) { int k = (int)send(s, p, n > 65536 ? 65536 : n, 0); if (k <= 0) return; p += k; n -= (size_t)k; } }

static void serve(sock_t c) {
  static char q[8192], ua_seen[160]; size_t n = 0; char host[128], ua[160], path[PATHMAX], hd[300]; sb_t b = {0};
  const char *type = "text/html; charset=utf-8", *status = "200 OK"; int log404 = 0;
  plat_sock_timeout(c, 2000);
  while (n + 1 < sizeof q) { int k = (int)recv(c, q + n, sizeof q - 1 - n, 0); if (k <= 0) break; n += (size_t)k; q[n] = 0; if (strstr(q, "\r\n\r\n")) break; }
  q[n] = 0;
  if (!strstr(q, "\r\n\r\n")) return;
  header(q, "Host", host, sizeof host); header(q, "User-Agent", ua, sizeof ua);
  int post = !strncmp(q, "POST ", 5);
  char *t = strchr(q, ' '), *e = t ? strchr(t + 1, ' ') : NULL;
  if (!t || !e) return;
  *e = 0; t++;
  char *qs = strchr(t, '?'); if (qs) *qs++ = 0;
  if (ua[0] && strcmp(ua, ua_seen)) { snprintf(ua_seen, sizeof ua_seen, "%s", ua); log_line("BROWSER %s%s", strstr(ua, "PlayStation 5") ? "the PS5's own browser: " : "", ua); }
  int withp = get_p(qs, path, sizeof path);
  char hn[128]; snprintf(hn, sizeof hn, "%s", host); char *col = strchr(hn, ':'); if (col) *col = 0;

  if (!host_ok(host)) { status = "403 Forbidden"; out(&b, "Open this page by the console's IP address."); type = "text/plain"; }
  else if (post && !strcmp(t, "/quit")) { g_quit = 1; head(&b, "Stopped"); out(&b, "<h1>PS5 File Type has stopped</h1><p>Send filetype.elf again to use it.</p></body></html>"); }
  else if (post) { status = "405 Method Not Allowed"; }
  else if (!strcmp(t, "/")) page_home(&b, hn);
  else if (!strcmp(t, "/status")) { env_fresh(1); page_home(&b, hn); }
  else if (!strcmp(t, "/log")) page_log(&b);
  else if (!strcmp(t, "/ping")) { type = "text/plain"; out(&b, "filetype " VERSION); }
  else if (withp && !strcmp(t, "/ls")) page_folder(&b, path, 0);
  else if (withp && !strcmp(t, "/scan")) page_folder(&b, path, 1);
  else if (withp && !strcmp(t, "/check")) page_check(&b, path);
  else if (withp && !strcmp(t, "/check.txt")) { type = "text/plain; charset=utf-8"; text_check(&b, path); }
  else { status = "404 Not Found"; log404 = strcmp(t, "/favicon.ico") != 0; head(&b, "Not found"); out(&b, "<h1>Not found</h1><p>A path has to start with / and must not be a device.</p><p><a class=\"b\" href=\"/\">Start page</a></p></body></html>"); }
  if (log404) log_line("WARN asked for something that does not exist: %s", t);
  int k = snprintf(hd, sizeof hd, "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %u\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nConnection: close\r\n\r\n", status, type, (unsigned)b.n);
  send_all(c, hd, (size_t)k); if (b.p) send_all(c, b.p, b.n);
  free(b.p);
}

static void my_address(char *b, size_t cap) { /* a UDP "connect" sends nothing; it only picks the network address */
  struct sockaddr_in a; socklen_t l = sizeof a; sock_t s = socket(AF_INET, SOCK_DGRAM, 0);
  snprintf(b, cap, "127.0.0.1");
  if (s == BAD_SOCK) return;
  memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(9); a.sin_addr.s_addr = htonl(0xc0000201);
  if (!connect(s, (struct sockaddr *)&a, sizeof a) && !getsockname(s, (struct sockaddr *)&a, &l) && a.sin_addr.s_addr) inet_ntop(AF_INET, &a.sin_addr, b, (socklen_t)cap);
  sock_close(s);
}

static void print_check(const char *path) {
  static result_t r; char m[700]; sb_t b = {0}; text_check(&b, path);
  if (b.p) { fputs("\n", stdout); fputs(b.p, stdout); fflush(stdout); }
  if (!detect_path(path, &r)) { snprintf(m, sizeof m, "%s\n%s", path_base(path), r.name); plat_notify(m); }
  free(b.p);
}

int main(int argc, char **argv) {
  static char t[16384]; char ip[64], m[256], arg[PATHMAX] = ""; int st; struct sockaddr_in a; int on = 1;
  setvbuf(stdout, NULL, _IONBF, 0);
  plat_init();
  /* a file chosen in websrv arrives as the first argument */
  if (argc > 1 && argv[1] && strlen(argv[1]) < sizeof arg) snprintf(arg, sizeof arg, "%s", argv[1]);

  int k = http_local(PORT, "/ping", NULL, t, sizeof t, &st);
  if (k > 0 && !strncmp(t, "filetype ", 9)) {
    if (arg[0] && !strcmp(t, "filetype " VERSION)) { /* one is running: let it answer, so there is one log */
      sb_t u = {0}; out(&u, "/check.txt?p="); url(&u, arg);
      if (u.p && http_local(PORT, u.p, NULL, t, sizeof t, &st) > 0) {
        printf("%s\nThe page: http://127.0.0.1:%d\n", t, PORT);
        result_t r; if (!detect_path(arg, &r)) { snprintf(m, sizeof m, "%.100s\n%s", path_base(arg), r.name); plat_notify(m); }
        free(u.p); return 0;
      }
      free(u.p);
    }
    http_local(PORT, "/quit", "", t, sizeof t, &st); /* take the older one's place */
    plat_sleep_ms(1200);
  }

  log_open();
  log_line("PS5 File Type " VERSION ", built " BUILD_DATE ", process %d", (int)getpid());
  plat_crash_handlers();
  plat_name_self("filetype.elf");
  char fw[24]; log_line("LOADED: an ELF loader started this program on firmware %s", fw_text(plat_fw(), fw, sizeof fw));
  env_fresh(1);
  if (arg[0]) print_check(arg);

  step("opening the page's port");
  sock_t s = socket(AF_INET, SOCK_STREAM, 0);
  if (s == BAD_SOCK) { log_line("ERROR socket: %s", strerror(errno)); plat_notify("PS5 File Type: no network socket. See launch.log"); log_end("no socket"); return 1; }
#ifndef _WIN32
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
#endif
  (void)on;
  memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(PORT); a.sin_addr.s_addr = htonl(INADDR_ANY);
  int ok = 0;
  for (int i = 0; i < 6 && !(ok = !bind(s, (struct sockaddr *)&a, sizeof a)); i++) plat_sleep_ms(500);
  if (!ok || listen(s, 8)) {
    log_line("ERROR port %d could not be opened: %s", PORT, strerror(errno));
    plat_notify("PS5 File Type: port 9797 is in use. See launch.log"); log_end("no port"); sock_close(s); return 1;
  }
  my_address(ip, sizeof ip);
  log_line("READY open http://%s:%d (or http://127.0.0.1:%d in the PS5's browser)", ip, PORT, PORT);
  snprintf(m, sizeof m, "PS5 File Type %s is ready\nOpen http://%s:%d in the browser", VERSION, ip, PORT);
  if (!arg[0]) plat_notify(m);
  g_echo = 0;
  step("waiting for the browser");
  for (int fails = 0; !g_quit;) {
    sock_t c = accept(s, NULL, NULL);
    if (c == BAD_SOCK) {
      if (errno == EINTR) continue;
      log_line("ERROR accept: %s", strerror(errno));
      if (++fails > 20) { log_end("the network stopped answering (rest mode?)"); sock_close(s); return 1; }
      plat_sleep_ms(1000); continue;
    }
    fails = 0; serve(c); sock_close(c);
  }
  sock_close(s);
  log_end("stopped from the page");
  return 0;
}
