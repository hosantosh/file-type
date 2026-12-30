/* PS5 File Type - tells what a file really is, from its header, and what opens it.
   Made for a jailbroken PS5 (firmware 14.20). Reads files only; never changes them.
   GPLv3 or later (built with ps5-payload-sdk). */
#include "detect.h"
#include "env.h"
#include "life.h"
#include "log.h"
#include "plat.h"
#include "res.h"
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

#define VERSION "1.1"
#ifndef BUILD_DATE
#define BUILD_DATE "(no date)"
#endif
#ifdef _WIN32
#define PORT plat_tune("FT_PORT", 9797)          /* PC test: several copies side by side */
#else
#define PORT 9797
#endif
#define PATHMAX 1024
#define PAGE_MAX (4u << 20)                   /* memory one page may take */
#define ASK_MS 5000                           /* a request has to be here within this */
#define SEND_MS 20000                         /* and its page has to be taken within this */
#define LIST_MS 10000                         /* reading one folder */
#define SCAN_MS 20000                         /* "check all files", then a Continue button */
#define SCAN_LOG 50                           /* files one check may write about in the log */
#define IDLE_S 900                            /* nobody used it for so long: end */

typedef struct { char *p; size_t n, cap; int full; } sb_t; /* full: 1 = no memory, 2 = page too large */
static env_t g_env;
static time_t g_env_at;
static int g_quit;
static sb_t g_page;                           /* the one page being made */

static void put(sb_t *b, const char *s, size_t k) {
  if (b->full) return;
  if (b->n + k + 1 > b->cap) {
    size_t c = (b->cap ? b->cap * 2 : 16384); while (c < b->n + k + 1) c *= 2;
    if (c > (size_t)plat_tune("FT_PAGE", PAGE_MAX)) { b->full = 2; return; }
    char *q = mem_grow(b->p, c); if (!q) { b->full = 1; return; } b->p = q; b->cap = c;
  }
  memcpy(b->p + b->n, s, k); b->n += k; b->p[b->n] = 0;
}
static void drop(sb_t *b) { mem_free(b->p); memset(b, 0, sizeof *b); }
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
  if (g_logerr) out(b, "<p class=\"bad\">launch.log cannot be written: %s</p>", strerror(g_logerr));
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
  int n = 0, cap = 0; ent_t *v = NULL; struct dirent *e; long long end = plat_ms() + LIST_MS;
  *cut = 0; *res = NULL;
  step("reading the folder %s", path);
  DIR *d = opendir(path);
  if (!d) return -1;
  g_files++;
  while ((e = readdir(d))) {
    char f[PATHMAX + 300]; struct stat st;
    if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
    if (n >= 3000) { *cut = 1; break; }
    if (plat_ms() > end) { *cut = 2; break; }
    beat();
    snprintf(f, sizeof f, "%s/%s", path, e->d_name);
    if (stat(f, &st) || !(S_ISDIR(st.st_mode) || S_ISREG(st.st_mode))) continue;
    if (n == cap) { int c = cap ? cap * 2 : 64; ent_t *q = mem_grow(v, (size_t)c * sizeof *v); if (!q) { *cut = 3; break; } v = q; cap = c; }
    if (!(v[n].name = mem_dup(e->d_name))) { *cut = 3; break; }
    v[n].dir = S_ISDIR(st.st_mode); v[n++].size = (uint64_t)st.st_size;
  }
  closedir(d); g_files--;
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

/* scan = also find the real type of every file, from entry `from` on, as far as the time allows */
static void page_folder(sb_t *b, const char *path, int scan, int from) {
  ent_t *v; int cut, n = list(path, &v, &cut), err = errno, wrong = 0, told = 0, done = 0, i; char f[PATHMAX + 300], sz[32];
  head(b, "PS5 File Type - folder");
  out(b, "<h1>"); esc(b, path); out(b, "</h1>");
  up_link(b, path);
  if (n < 0) { log_line("ERROR folder %s: %s", path, strerror(err)); out(b, "</p><p class=\"bad\">The folder could not be opened: %s</p></body></html>", strerror(err)); step("waiting for the browser"); return; }
  if (!scan) { out(b, "<a class=\"b\" href=\"/scan?p="); url(b, path); out(b, "\">Check all files here</a>"); }
  out(b, "</p>");
  result_t fr;
  if (!detect_path(path, &fr) && fr.kind == K_FOLDER_APP) { out(b, "<div class=\"card\"><b>This folder is an app: </b>"); esc(b, fr.name); out(b, " &middot; <a href=\"/check?p="); url(b, path); out(b, "\">what to do with it</a></div>"); }
  if (!scan || from < 0 || from >= n) from = 0;
  if (scan) { log_line("SCAN %s: %d entries, from number %d", path, n, from + 1); g_sync = 0; } /* one flush at the end */
  long long end = plat_ms() + plat_tune("FT_SCAN", SCAN_MS);
  out(b, "<table><tr><th>Name</th><th>Size</th>%s</tr>", scan ? "<th>Real type</th>" : "");
  for (i = from; i < n && !b->full && !(scan && i > from && plat_ms() > end); i++) {
    join(f, sizeof f, path, v[i].name); size_text(v[i].size, sz, sizeof sz);
    out(b, "<tr><td><a href=\"%s?p=", v[i].dir ? "/ls" : "/check"); url(b, f); out(b, "\">"); esc(b, v[i].name); out(b, "%s</a></td><td>%s</td>", v[i].dir ? "/" : "", v[i].dir ? "folder" : sz);
    if (scan && v[i].dir) out(b, "<td></td>");
    else if (scan) {
      result_t r; step("checking %s", f); plat_test_hook(f); int e = detect_path(f, &r); done++;
      if (e) { out(b, "<td class=\"bad\">%s</td>", strerror(e)); if (told++ < SCAN_LOG) log_line("ERROR %s: %s", f, strerror(e)); }
      else {
        int bad = detect_ext_fits(f, &r) == 0; wrong += bad;
        if ((bad || r.warn[0] || r.kind == K_UNKNOWN) && told++ < SCAN_LOG) log_line("  %s | %s | name fits: %s | first bytes: %.48s", f, r.name, bad ? "NO" : "not judged", r.first);
        out(b, "<td class=\"%s\">", bad || r.warn[0] ? "mid" : ""); esc(b, r.name); out(b, "%s%s</td>", bad ? " &middot; does not fit the name" : "", r.warn[0] ? " &middot; see its page" : "");
      }
      plat_sleep_ms(3); /* leaves the drive to the rest of the console */
    }
    out(b, "</tr>");
  }
  out(b, "</table>");
  for (int k = 0; k < n; k++) mem_free(v[k].name);
  mem_free(v);
  if (!n && !cut) out(b, "<p class=\"dim\">The folder is empty.</p>");
  if (cut == 1) out(b, "<p class=\"mid\">Only the first 3000 entries are shown.</p>");
  if (cut == 2) out(b, "<p class=\"mid\">The drive is slow: only the entries read within %d seconds are shown.</p>", LIST_MS / 1000);
  if (cut == 3) out(b, "<p class=\"bad\">Not enough memory for the whole folder.</p>");
  if (cut) log_line("WARN folder %s not complete: %s", path, cut == 1 ? "more than 3000 entries" : cut == 2 ? "the drive is slow" : "not enough memory");
  if (scan) {
    log_line("SCAN END %s: entries %d to %d of %d, %d files checked, %d names that do not fit, %d not listed here", path, n ? from + 1 : 0, i, n, done, wrong, told > SCAN_LOG ? told - SCAN_LOG : 0);
    g_sync = 1; log_flush();
    out(b, "<p>Entries %d to %d of %d. %d file name%s with the wrong ending.</p>", n ? from + 1 : 0, i, n, wrong, wrong == 1 ? "" : "s");
    if (i < n) { out(b, "<p><a class=\"b\" href=\"/scan?from=%d&amp;p=", i); url(b, path); out(b, "\">Continue</a></p>"); }
  }
  out(b, "</body></html>");
  step("waiting for the browser");
}

static int check(const char *path, result_t *r, char *adv, size_t cap) {
  step("checking %s", path);
  log_line("SELECT %s", path);
  plat_test_hook(path);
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
  if (f) { g_files++; fseek(f, 0, SEEK_END); long n = ftell(f), o = n > 65536 ? n - 65536 : 0; fseek(f, o, SEEK_SET); size_t k = fread(t, 1, 65536, f); t[k] = 0; fclose(f); g_files--; esc(b, t); }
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

static int get_from(const char *q) {
  while (q && strncmp(q, "from=", 5)) { q = strchr(q, '&'); if (q) q++; }
  int v = 0; if (q) for (q += 5; isdigit((unsigned char)*q) && v < 100000; q++) v = v * 10 + *q - '0';
  return v;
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

static int send_all(sock_t s, const char *p, size_t n, long long end) { /* 0 = all sent before `end` */
  while (n) {
    beat();
    if (plat_ms() > end) return -1;
    int w = plat_wait(s, 1, 250); if (w < 0) return -1; if (!w) continue;
    int k = (int)send(s, p, n > 65536 ? 65536 : n, 0);
    if (k > 0) { p += k; n -= (size_t)k; } else if (!plat_again()) return -1;
  }
  return 0;
}

/* 1 = somebody really used the page (keeps the program awake) */
static int serve(sock_t c) {
  static char q[8192], ua_seen[160]; size_t n = 0; char host[128], ua[160], path[PATHMAX], hd[300]; sb_t *b = &g_page;
  const char *type = "text/html; charset=utf-8", *status = "200 OK", *body; int log404 = 0;
  if (plat_nonblock(c)) return 0;
  q[0] = 0;
  for (long long end = plat_ms() + ASK_MS; n + 1 < sizeof q && plat_ms() < end;) {
    beat();
    int w = plat_wait(c, 0, 250); if (w < 0) break; if (!w) continue;
    int k = (int)recv(c, q + n, sizeof q - 1 - n, 0);
    if (k > 0) { n += (size_t)k; q[n] = 0; if (strstr(q, "\r\n\r\n")) break; } else if (!k || !plat_again()) break;
  }
  q[n] = 0;
  if (!strstr(q, "\r\n\r\n")) return 0;
  header(q, "Host", host, sizeof host); header(q, "User-Agent", ua, sizeof ua);
  int post = !strncmp(q, "POST ", 5);
  char *t = strchr(q, ' '), *e = t ? strchr(t + 1, ' ') : NULL;
  if (!t || !e) return 0;
  *e = 0; t++;
  char *qs = strchr(t, '?'); if (qs) *qs++ = 0;
  if (ua[0] && strcmp(ua, ua_seen)) { snprintf(ua_seen, sizeof ua_seen, "%s", ua); log_line("BROWSER %s%s", strstr(ua, "PlayStation 5") ? "the PS5's own browser: " : "", ua); }
  int from = get_from(qs), ping = 0, withp = get_p(qs, path, sizeof path);
  char hn[128]; snprintf(hn, sizeof hn, "%s", host); char *col = strchr(hn, ':'); if (col) *col = 0;

  if (!host_ok(host)) { status = "403 Forbidden"; out(b, "Open this page by the console's IP address."); type = "text/plain"; }
  else if (post && !strcmp(t, "/quit")) { g_quit = 1; head(b, "Stopped"); out(b, "<h1>PS5 File Type has stopped</h1><p>Send filetype.elf again to use it.</p></body></html>"); }
  else if (post) { status = "405 Method Not Allowed"; }
  else if (!strcmp(t, "/")) page_home(b, hn);
  else if (!strcmp(t, "/status")) { env_fresh(1); page_home(b, hn); }
  else if (!strcmp(t, "/log")) page_log(b);
  else if (!strcmp(t, "/ping")) { type = "text/plain"; out(b, "filetype " VERSION); ping = 1; }
  else if (withp && !strcmp(t, "/ls")) page_folder(b, path, 0, 0);
  else if (withp && !strcmp(t, "/scan")) page_folder(b, path, 1, from);
  else if (withp && !strcmp(t, "/check")) page_check(b, path);
  else if (withp && !strcmp(t, "/check.txt")) { type = "text/plain; charset=utf-8"; text_check(b, path); }
  else { status = "404 Not Found"; log404 = strcmp(t, "/favicon.ico") != 0; head(b, "Not found"); out(b, "<h1>Not found</h1><p>A path has to start with / and must not be a device.</p><p><a class=\"b\" href=\"/\">Start page</a></p></body></html>"); }
  if (log404) log_line("WARN asked for something that does not exist: %s", t);
  if (b->full) { /* a clear message in place of half a page */
    int why = b->full; drop(b); status = "507 Insufficient Storage"; type = "text/plain; charset=utf-8";
    log_line("WARN page %s not shown: %s", t, why == 2 ? "it would be larger than 4 MB" : "not enough memory");
    b->full = why; body = (why == 2 ? "This folder's page would be larger than 4 MB. Paste the file's path on the start page instead." : "Not enough memory for this page. Go back and try a smaller folder.");
  }
  else body = b->p ? b->p : "";
  size_t bn = strlen(body);
  step("sending a page");
  int k = snprintf(hd, sizeof hd, "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %u\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\nConnection: close\r\n\r\n", status, type, (unsigned)bn);
  long long end = plat_ms() + SEND_MS;
  if (send_all(c, hd, (size_t)k, end) || send_all(c, body, bn, end)) log_line("WARN the browser did not take the page %s", t);
  drop(b);
  step("waiting for the browser");
  return !ping;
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
  drop(&b);
}

/* a second start with a file: the one already running answers, so there is one log. 1 = done */
static int ask_older(const char *arg) {
  static char t[16384], m[256]; sb_t u = {0}; result_t r; int st, ok = 0;
  out(&u, "/check.txt?p="); url(&u, arg);
  step("asking the copy that already runs");
  if (u.p && !u.full && http_local_t(25000, PORT, u.p, NULL, t, sizeof t, &st) > 0 && st == 200) {
    printf("%s\nThe page: http://127.0.0.1:%d\n", t, PORT); ok = 1;
    if (!detect_path(arg, &r)) { snprintf(m, sizeof m, "%.100s\n%s", path_base(arg), r.name); plat_notify(m); }
  }
  drop(&u);
  return ok;
}

/* everything between life_start() and life_end(): any `return` here ends the program the normal way */
static int run(const char *arg, const char **why, const char **screen) {
  static char t[4096], m[256]; char ip[64], fw[24]; int st, on = 1, ok = 0; struct sockaddr_in a;
  step("looking for a copy that already runs");
  int k = http_local(PORT, "/ping", NULL, t, sizeof t, &st);
  if (k > 0 && !strncmp(t, "filetype ", 9)) {
    if (arg[0] && !strcmp(t, "filetype " VERSION) && ask_older(arg)) { *why = "the copy that already runs has answered"; return 0; }
    log_line("another copy (%s) is running: it is asked to end", t);
    http_local(PORT, "/quit", "", t, sizeof t, &st);
    for (int i = 0; i < 40 && http_local(PORT, "/ping", NULL, t, sizeof t, &st) > 0; i++) plat_sleep_ms(250);
  }
  log_mark();
  plat_name_self("filetype.elf");
  log_line("LOADED: an ELF loader started this program on firmware %s", fw_text(plat_fw(), fw, sizeof fw));
  env_fresh(1);
  if (arg[0]) print_check(arg);

  step("opening the page's port");
  sock_t s = socket(AF_INET, SOCK_STREAM, 0);
  if (s == BAD_SOCK) { log_line("ERROR socket: %s", strerror(errno)); *why = "no network connection could be made"; *screen = "PS5 File Type ended: no network socket.\nSee launch.log"; return 1; }
  g_socks++;
#ifndef _WIN32
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
#endif
  (void)on;
  memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(PORT); a.sin_addr.s_addr = htonl(INADDR_ANY);
  for (int i = 0; i < 12 && !(ok = !bind(s, (struct sockaddr *)&a, sizeof a)); i++) { beat(); plat_sleep_ms(500); }
  if (!ok || listen(s, 8) || plat_nonblock(s)) {
    log_line("ERROR port %d could not be opened: %s", PORT, strerror(errno)); sock_close(s); g_socks--;
    *why = "the port is in use"; *screen = "PS5 File Type ended: port 9797 is in use.\nSee launch.log"; return 1;
  }
  my_address(ip, sizeof ip);
  log_line("READY open http://%s:%d (or http://127.0.0.1:%d in the PS5's browser)", ip, PORT, PORT);
  snprintf(m, sizeof m, "PS5 File Type %s is ready\nOpen http://%s:%d in the browser", VERSION, ip, PORT);
  if (!arg[0]) plat_notify(m);
  g_echo = 0;
  step("waiting for the browser");
  long long used = plat_ms(), idle = plat_tune("FT_IDLE", IDLE_S) * 1000LL; int fails = 0, code = 0;
  for (;;) { /* comes round at least once a second */
    beat();
    if (g_quit) { *why = "stopped from the page"; *screen = "PS5 File Type has stopped"; break; }
    if (g_stop) { *why = "stopped from outside"; break; }
    if (plat_ms() - used > idle) { *why = "nobody used it for 15 minutes"; *screen = "PS5 File Type has stopped: not used for 15 minutes"; break; }
    if (fails > 20) { *why = "the network stopped answering (rest mode?)"; *screen = "PS5 File Type ended: the network stopped answering"; code = 1; break; }
    int w = plat_wait(s, 0, 1000);
    if (!w) continue;
    sock_t c = w < 0 ? BAD_SOCK : accept(s, NULL, NULL);
    if (c == BAD_SOCK) {
      if (w > 0 && plat_again()) continue;
      if (!fails++) log_line("ERROR waiting for the browser: %s", strerror(errno));
      plat_sleep_ms(500); continue;
    }
    g_socks++; fails = 0;
    if (serve(c)) used = plat_ms();
    sock_close(c); g_socks--;
  }
  sock_close(s); g_socks--;
  return code;
}

int main(int argc, char **argv) {
  static char arg[PATHMAX]; const char *why = "done", *screen = NULL;
  setvbuf(stdout, NULL, _IONBF, 0);
  life_start("PS5 File Type " VERSION ", built " BUILD_DATE);
  /* a file chosen in websrv arrives as the first argument */
  if (argc > 1 && argv[1] && strlen(argv[1]) < sizeof arg) snprintf(arg, sizeof arg, "%s", argv[1]);
  int code = run(arg, &why, &screen);
  return life_end(code, why, screen);
}
