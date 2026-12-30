/* PS5 File Type - filetype-test.elf: starts, tries each building block once, says so, ends. No page, no port.
   Takes about 4 seconds. GPLv3 or later. */
#include "env.h"
#include "life.h"
#include "log.h"
#include "plat.h"
#include "res.h"
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#ifndef BUILD_DATE
#define BUILD_DATE "(no date)"
#endif

static int bad;
static void res(const char *what, int ok, const char *more) { log_line("TEST %s: %s%s%s", what, ok ? "ok" : "FAILED", more[0] ? ", " : "", more); if (!ok) bad++; }

int main(void) {
  static proc_t p[512]; static char m[200]; char t[120] = ""; int n, me = 0;
  setvbuf(stdout, NULL, _IONBF, 0);
  life_start("PS5 File Type start test, built " BUILD_DATE);
  log_mark();
  plat_name_self("filetype-test.elf");
  res("log file", g_logpath[0] && !g_logerr, g_logpath);

  step("reading the firmware version");
  uint32_t fw = plat_fw(); fw_text(fw, t, sizeof t); res("firmware", fw != 0, t);

  step("reading the process list");
  n = plat_procs(p, 512);
  for (int i = 0; i < n; i++) if (!strncmp(p[i].name, "filetype-test", 13)) me = p[i].pid;
  snprintf(t, sizeof t, "%d processes, this one is %d", n, me); res("process list", n > 0, t);

  step("using 1 MB of memory");
  char *b = mem_new(1 << 20); if (b) memset(b, 0x5a, 1 << 20);
  res("memory", b && b[(1 << 20) - 1] == 0x5a, ""); mem_free(b);

  step("making a network socket");
  sock_t s = socket(AF_INET, SOCK_STREAM, 0); int ok = s != BAD_SOCK && !plat_nonblock(s);
  if (s != BAD_SOCK) sock_close(s);
  res("network socket", ok, ok ? "" : strerror(errno));

  step("waiting for the watchdog");
  for (int i = 0; i < 30 && !life_watched(); i++) plat_sleep_ms(100);
  res("watchdog", life_watched(), "");
  long long a = plat_ms(); plat_sleep_ms(300); a = plat_ms() - a;
  snprintf(t, sizeof t, "300 ms took %d ms", (int)a); res("clock", a >= 250 && a < 3000, t);
  res("everything given back", !g_mem && !g_socks && g_files == (g_logpath[0] != 0), "");

  if (bad) snprintf(m, sizeof m, "PS5 File Type test: %d of 8 checks FAILED\nSee launch.log", bad);
  else snprintf(m, sizeof m, "PS5 File Type test: all 8 checks passed");
  log_line("%s", bad ? "TEST RESULT: FAILED" : "TEST RESULT: ALL OK");
  return life_end(bad != 0, "test finished", m);
}
