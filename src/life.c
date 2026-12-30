/* PS5 File Type - start, watchdog, end. GPLv3 or later.
   Normal end: main() reaches life_end() once. Crash or hang: life_crash() / the watchdog, which use no memory
   and no locks of ours, because nothing can be trusted then; the system takes back what the process held. */
#include "life.h"
#include "log.h"
#include "plat.h"
#include "res.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#define HANG_S 30
volatile int g_stop;
static atomic_int g_ticks, g_rounds, g_dying, g_dogstop;
static int g_dog, g_normal = HANG_S; static atomic_int g_hang = HANG_S;
static char g_msg[700];

void beat(void) { atomic_store(&g_ticks, 0); }
void life_patience(int s) { beat(); atomic_store(&g_hang, s && g_normal == HANG_S ? s : g_normal); }
int life_watched(void) { return atomic_load(&g_rounds) > 0; }

static void say(const char *a, const char *b) { /* no printf: this also runs after a crash */
  size_t n = 0; const char *p[] = {"PS5 File Type ended itself: ", a, "\nWhile: ", b, "\nSee launch.log"};
  for (int i = 0; i < 5; i++) for (const char *s = p[i]; *s && n + 1 < sizeof g_msg; s++) g_msg[n++] = *s;
  g_msg[n] = 0;
}

void life_crash(const char *what) {
  if (atomic_exchange(&g_dying, 1)) plat_exit_now(1);
  plat_last_resort(5);                        /* should even this get stuck, the system ends us */
  log_raw("CRASH "); log_raw(what); log_raw(", while: "); log_raw(g_step); log_raw("\n");
  say(what, g_step); plat_notify(g_msg);
  plat_exit_now(1);
}

/* counts seconds it was awake itself, so rest mode does not look like a hang */
static void dog(void) {
  while (!atomic_load(&g_dogstop)) {
    for (int i = 0; i < 4 && !atomic_load(&g_dogstop); i++) plat_sleep_ms(250);
    atomic_fetch_add(&g_rounds, 1);
    if (atomic_fetch_add(&g_ticks, 1) + 1 < atomic_load(&g_hang) || atomic_load(&g_dogstop)) continue;
    if (atomic_exchange(&g_dying, 1)) return;
    plat_last_resort(5);
    say("it was stuck, usually a drive that does not answer", g_step); plat_notify(g_msg); /* first: the log's drive may be the stuck one */
    g_sync = 0; log_raw("HANG no progress for too long, ended by the watchdog, while: "); log_raw(g_step); log_raw("\n");
    plat_exit_now(3);
  }
}

void life_start(const char *title) {
  g_normal = plat_tune("FT_HANG", HANG_S); atomic_store(&g_hang, g_normal);
  plat_init();
  plat_crash_handlers();
  log_open();
  log_line("%s", title);
  g_dog = !plat_thread_start(dog);
  if (!g_dog) log_line("WARN the watchdog could not be started: a hanging drive would not be noticed");
}

int life_end(int code, const char *why, const char *screen) {
  step("ending");
  int files = g_files - log_isopen();         /* the log itself is closed right after this line */
  log_line("END %s | still in use: %d memory blocks, %d files, %d connections%s", why, g_mem, files, g_socks, g_mem || files || g_socks ? " (LEAK, please report)" : "");
  log_close();
  if (screen) { step("showing the last message"); plat_notify(screen); }
  atomic_store(&g_dogstop, 1);                /* last, so a hang while ending is caught too */
  if (g_dog) plat_thread_join();
  return code;
}
