/* PS5 File Type - filetype-icon.elf: puts the "File Type" icon into the PS5's Media bar, says so, ends.
   Run it once. The icon only opens http://127.0.0.1:9797/, the page of filetype.elf; it cannot start filetype.elf.
   It writes two files, /user/app/FTYP09797/sce_sys/param.json and icon0.png, and asks the console's own
   installer to show them. If that fails, both files are taken away again. GPLv3 or later. */
#include "life.h"
#include "log.h"
#include "plat.h"
#include "res.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifndef BUILD_DATE
#define BUILD_DATE "(no date)"
#endif
#ifndef O_BINARY
#define O_BINARY 0
#endif
#define TITLE "FTYP09797"
#define INSTALL_S 80                          /* the installer may take its time; ending it halfway would be worse */

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc23-extensions"
static const char PARAM[] = {
#embed "../icon/param.json"
};
static const char ICON[] = {
#embed "../icon/icon0.png"
};
#pragma clang diagnostic pop

/* The console's libraries are loaded here, one by one, and not by the linker: that would happen before main(), without log
   and watchdog. (The first build did that and got stuck there, 31 Dec 2026.) The user and system services come first, as in
   Payload Manager and ShadowMount+. They are not unloaded again: the end of the process does that. */
#ifdef _WIN32 /* PC test: FT_INIT, FT_INSTALL are answers; FT_NOLIB, FT_NODIR: not there; FT_HOOK, FT_HOOKLIB: crash or hang */
#define ROOT getenv("FT_APPROOT")
static int t_init(void *x) { (void)x; return plat_tune("FT_INIT", 0); }
static int t_dir(const char *id, const char *dir, void *x) { (void)x; plat_test_hook(getenv("FT_HOOK") ? getenv("FT_HOOK") : ""); log_line("(PC test) installer called for %s in %s", id, dir); return plat_tune("FT_INSTALL", 0); }
static int t_all(void *x) { (void)x; log_line("(PC test) installer called for all"); return plat_tune("FT_INSTALL", 0); }
static void *lib_open(const char *n) { static int x; const char *no = getenv("FT_NOLIB"), *h = getenv("FT_HOOKLIB"); if (h && strstr(n, "AppInst")) plat_test_hook(h); return no && strstr(n, no) ? NULL : &x; }
static void *lib_find(void *l, const char *n) { (void)l; return strstr(n, "TitleDir") ? getenv("FT_NODIR") ? NULL : (void *)t_dir : strstr(n, "All") ? (void *)t_all : (void *)t_init; }
#else
#include <dlfcn.h>
#define ROOT "/user/app"
static void *lib_open(const char *n) { return dlopen(n, RTLD_NOW); }
static void *lib_find(void *l, const char *n) { return dlsym(l, n); }
#endif
static int (*f_init)(void *), (*f_end)(void *), (*f_all)(void *), (*f_dir)(const char *title_id, const char *parent, void *);

static char g_why[300];
static void *need(const char *name) {
  step("loading the console's %s", name);
  void *l = lib_open(name);
  if (l) log_line("LIB %s loaded", name); else snprintf(g_why, sizeof g_why, "the console's %s could not be loaded", name);
  return l;
}
static int installer(void) { /* 0 = ready */
  void *u = need("libSceUserService.sprx"), *l; if (!u || !need("libSceSystemService.sprx")) return -1;
  *(void **)&f_init = lib_find(u, "sceUserServiceInitialize");
  if (f_init) { int prio = 256; step("starting the user service"); log_line("user service: 0x%08X", (unsigned)f_init(&prio)); } /* "already started" is fine */
  if (!(l = need("libSceAppInstUtil.sprx"))) return -1;
  *(void **)&f_init = lib_find(l, "sceAppInstUtilInitialize"); *(void **)&f_end = lib_find(l, "sceAppInstUtilTerminate");
  *(void **)&f_all = lib_find(l, "sceAppInstUtilAppInstallAll"); *(void **)&f_dir = lib_find(l, "sceAppInstUtilAppInstallTitleDir");
  if (!f_init || (!f_dir && !f_all)) { snprintf(g_why, sizeof g_why, "the console's installer lacks a function"); return -1; }
  step("starting the console's installer");
  int e = f_init(NULL); if (e) { snprintf(g_why, sizeof g_why, "the console's installer did not start (0x%08X)", (unsigned)e); return -1; }
  return 0;
}

static char g_app[300], g_sys[320], g_param[340], g_png[340];

static int same(const char *path, const char *want, size_t n) { /* 1 = the file holds exactly this */
  struct stat st; size_t at = 0; int ok = 0;
  if (stat(path, &st) || (unsigned long long)st.st_size != n) return 0;
  char *b = mem_new(n); if (!b) return 0;
  int f = open(path, O_RDONLY | O_BINARY);
  if (f >= 0) { g_files++; while (at < n) { long k = (long)read(f, b + at, (unsigned)(n - at)); if (k <= 0) break; at += (size_t)k; } close(f); g_files--; ok = at == n && !memcmp(b, want, n); }
  mem_free(b);
  return ok;
}

static int save(const char *path, const char *d, size_t n) { /* 0 = written, and read back the same */
  step("writing %s", path);
  int f = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_BINARY, 0644), e = 0;
  if (f < 0) { snprintf(g_why, sizeof g_why, "cannot write %s: %s", path, strerror(errno)); return -1; }
  g_files++;
  for (size_t at = 0; at < n && !e;) { errno = 0; long k = plat_write(f, d + at, n - at); if (k <= 0) e = errno ? errno : EIO; else at += (size_t)k; }
  if (!e) plat_sync(f);
  if (close(f) && !e) e = errno;
  g_files--;
  if (!e && same(path, d, n)) return 0;
  snprintf(g_why, sizeof g_why, "cannot write %s: %s", path, e ? strerror(e) : "it reads back differently");
  return -1;
}

static void take_back(void) { /* only our two files; the folders only when empty */
  step("taking the icon's files away again");
  unlink(g_param); unlink(g_png);
  int left = rmdir(g_sys) | rmdir(g_app);
  log_line("UNDO the icon's files were taken away again%s", left ? " (the folder is still there)" : "");
}

static int install(const char *root) { /* 0 = done, 1 = was there already, -1 = failed, see g_why */
  struct stat st; int e, there;
  if (!root || stat(root, &st) || !S_ISDIR(st.st_mode)) { snprintf(g_why, sizeof g_why, "%s is not there", root ? root : "the app folder"); return -1; }
  snprintf(g_app, sizeof g_app, "%s/" TITLE, root); snprintf(g_sys, sizeof g_sys, "%s/sce_sys", g_app);
  snprintf(g_param, sizeof g_param, "%s/param.json", g_sys); snprintf(g_png, sizeof g_png, "%s/icon0.png", g_sys);
  step("looking for the icon in %s", g_app);
  there = !stat(g_app, &st);
  if (same(g_param, PARAM, sizeof PARAM) && same(g_png, ICON, sizeof ICON)) return 1;
  if (installer()) return -1;
  log_line("%s %s", there ? "UPDATE" : "NEW", g_app);
  if ((plat_mkdir(g_app) && errno != EEXIST) || (plat_mkdir(g_sys) && errno != EEXIST)) { snprintf(g_why, sizeof g_why, "cannot make the folder %s: %s", g_sys, strerror(errno)); e = -1; }
  else if (save(g_param, PARAM, sizeof PARAM) || save(g_png, ICON, sizeof ICON)) e = -1;
  else {
    char parent[300]; snprintf(parent, sizeof parent, "%s/", root);
    life_patience(INSTALL_S);
    step("the console's installer is adding the icon");
    log_line("INSTALL %s", f_dir ? "this icon" : "through the list of all apps, as this firmware has no call for one");
    e = f_dir ? f_dir(TITLE, parent, NULL) : f_all(NULL);
    log_line("the installer answered 0x%08X", (unsigned)e);
    if ((unsigned)e == 0x80990002u) e = 0;    /* "was already there": ShadowMount+ takes it as done, too */
    if (e) snprintf(g_why, sizeof g_why, "the console's installer refused the icon (0x%08X)", (unsigned)e);
    step("the installer has answered");
    life_patience(0);
  }
  if (e) take_back();
  step("closing the console's installer"); if (f_end) f_end(NULL);
  return e ? -1 : 0;
}

int main(void) {
  static char m[700];
  setvbuf(stdout, NULL, _IONBF, 0);
  life_start("PS5 File Type icon, built " BUILD_DATE);
  plat_name_self("filetype-icon.elf");
  int r = install(ROOT);
  if (r < 0) snprintf(m, sizeof m, "File Type icon: not added\n%s", g_why);
  else snprintf(m, sizeof m, "File Type icon: %s\nFind it in the Media bar", r ? "it is already there" : "added");
  log_line("%s%s", r < 0 ? "ICON RESULT: FAILED, " : r ? "ICON RESULT: OK, already there" : "ICON RESULT: OK, added", r < 0 ? g_why : "");
  return life_end(r < 0, "icon program finished", m);
}
