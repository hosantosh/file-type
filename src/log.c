/* PS5 File Type - launch.log. Each line is written and flushed at once, so a crash loses nothing. GPLv3 or later. */
#include "log.h"
#include "life.h"
#include "plat.h"
#include "res.h"
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define MAX_FILE (512 * 1024)                 /* at a start: older than this becomes launch.old.log */
#define MAX_RUN (2 * 1024 * 1024)             /* one run never writes more */

char g_logpath[256] = "";
char g_step[160] = "starting";
static char g_mark[256] = "";
static int g_fd = -1, g_marked;
static size_t g_written;
int g_echo = 1, g_sync = 1, g_logerr;

void log_flush(void) { if (g_fd >= 0) plat_sync(g_fd); }

static void put(const char *s, size_t n) {
  if (plat_write(g_fd, s, n) != (long)n) { g_logerr = errno ? errno : EIO; return; } /* drive full or gone: go on without */
  g_written += n;
  if (g_sync) plat_sync(g_fd);
}

void log_raw(const char *s) {
  static const char full[] = "WARN this run has written 2 MB of log; the rest is left out\n";
  size_t n = strlen(s);
  if (g_fd >= 0 && g_written < MAX_RUN) { put(s, n); if (g_written >= MAX_RUN) put(full, sizeof full - 1); }
  if (g_echo) { ssize_t k = write(1, s, (unsigned)n); (void)k; }
}

void log_line(const char *fmt, ...) {
  char b[1800]; time_t t = time(NULL); struct tm *g = gmtime(&t); size_t n = 0;
  if (g) n = strftime(b, 40, "%Y-%m-%d %H:%M:%S UTC  ", g);
  va_list a; va_start(a, fmt); vsnprintf(b + n, sizeof b - n - 2, fmt, a); va_end(a);
  for (char *p = b + n; *p; p++) if ((unsigned char)*p < 32) *p = ' '; /* a file name cannot fake a log line */
  strcat(b, "\n");
  log_raw(b);
}

void step(const char *fmt, ...) {
  va_list a; va_start(a, fmt); vsnprintf(g_step, sizeof g_step, fmt, a); va_end(a);
  beat();
}

static int try_dir(const char *d) { /* counts only if a line can really be written there */
  char old[300]; struct stat st;
  plat_mkdir(d);
  snprintf(g_logpath, sizeof g_logpath, "%s/launch.log", d);
  snprintf(old, sizeof old, "%s/launch.old.log", d);
  if (!stat(g_logpath, &st) && st.st_size > MAX_FILE) { remove(old); rename(g_logpath, old); }
  g_fd = open(g_logpath, O_WRONLY | O_CREAT | O_APPEND, 0666);
  if (g_fd < 0) return 0;
  g_files++; g_logerr = 0;
  { static const char s[] = "\n==================== start ====================\n"; put(s, sizeof s - 1); }
  if (g_logerr) { int e = g_logerr; close(g_fd); g_files--; g_fd = -1; errno = e; return 0; }
  snprintf(g_mark, sizeof g_mark, "%s/running", d);
  return 1;
}

void log_open(void) {
  static const char *const dirs[] = {"/data/filetype", "/mnt/usb0/filetype", "/mnt/usb1/filetype", "/user/temp/filetype", 0};
  const char *own = plat_env("FILETYPE_DIR"); int ok = own && try_dir(own), first = 0;
  for (int i = 0; !ok && dirs[i]; i++) { ok = try_dir(dirs[i]); if (!ok && !i) first = errno; }
  if (!ok) { g_logpath[0] = 0; g_logerr = first ? first : EIO; log_line("ERROR no log file could be made (%s); messages go only to the sender and the screen", strerror(first)); return; }
  log_line("log file: %s", g_logpath);
  if (first) log_line("WARN /data/filetype could not be used: %s", strerror(first));
}

void log_mark(void) {
  if (g_fd < 0) return;
  if (!access(g_mark, F_OK)) log_line("WARN the run before did not end by itself: it crashed, was killed, or the console was switched off. Its last lines are above.");
  int m = open(g_mark, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (m >= 0) { close(m); g_marked = 1; }
}

int log_isopen(void) { return g_fd >= 0; }

void log_close(void) {
  if (g_marked) { unlink(g_mark); g_marked = 0; }
  if (g_fd >= 0) { int f = g_fd; g_fd = -1; plat_sync(f); close(f); g_files--; }
}
