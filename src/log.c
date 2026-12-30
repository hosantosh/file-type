/* PS5 File Type - launch.log. Each line is written and flushed at once, so a crash loses nothing. GPLv3 or later. */
#include "log.h"
#include "plat.h"
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

char g_logpath[256] = "";
char g_step[160] = "starting";
static char g_mark[256] = "";
static int g_fd = -1;
int g_echo = 1;

void log_raw(const char *s) {
  size_t n = strlen(s);
  if (g_fd >= 0) { ssize_t k = write(g_fd, s, (unsigned)n); (void)k; plat_sync(g_fd); }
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
}

static int try_dir(const char *d) {
  char old[300]; struct stat st;
  plat_mkdir(d);
  snprintf(g_logpath, sizeof g_logpath, "%s/launch.log", d);
  snprintf(old, sizeof old, "%s/launch.old.log", d);
  if (!stat(g_logpath, &st) && st.st_size > 512 * 1024) { remove(old); rename(g_logpath, old); }
  g_fd = open(g_logpath, O_WRONLY | O_CREAT | O_APPEND, 0666);
  if (g_fd < 0) return 0;
  snprintf(g_mark, sizeof g_mark, "%s/running", d);
  return 1;
}

void log_open(void) {
  static const char *const dirs[] = {"/data/filetype", "/mnt/usb0/filetype", "/mnt/usb1/filetype", "/user/temp/filetype", 0};
  const char *own = getenv("FILETYPE_DIR"); int ok = own && try_dir(own), first = 0;
  for (int i = 0; !ok && dirs[i]; i++) { ok = try_dir(dirs[i]); if (!ok && !i) first = errno; }
  log_raw("\n==================== start ====================\n");
  if (!ok) { g_logpath[0] = 0; log_line("ERROR no log file could be made (%s); messages go only to the sender", strerror(first)); return; }
  log_line("log file: %s", g_logpath);
  if (first) log_line("WARN /data/filetype could not be used: %s", strerror(first));
  if (!access(g_mark, F_OK)) log_line("WARN the run before did not end by itself: it crashed, was killed, or the console was switched off or went to rest mode. Its last lines are above.");
  int m = open(g_mark, O_WRONLY | O_CREAT | O_TRUNC, 0666);
  if (m >= 0) close(m);
}

void log_end(const char *why) {
  log_line("END %s", why);
  if (g_mark[0]) unlink(g_mark);
}
