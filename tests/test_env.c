/* PS5 File Type. GPLv3 or later. */
/* ShadowMount+ version rules, and the table of packages */
#include "../src/env.h"
#include "../src/packages.h"
#include <stdio.h>
#include <string.h>
int main(void) {
  static const struct { const char *v; uint32_t fw; int want; } t[] = {
    {"1.7beta13", 0x14200000, C_YES}, {"1.7beta12", 0x14200000, C_NO}, {"1.7beta9", 0x14200000, C_NO}, {"1.7beta14a", 0x14200000, C_YES}, {"1.17beta13b", 0x14200000, C_YES},
    {"1.7", 0x14200000, C_YES}, {"1.6", 0x14200000, C_NO}, {"1.8beta1", 0x14200000, C_YES}, {"1.7beta13", 0x14420000, C_NO}, {"1.7beta13a", 0x14420000, C_YES},
    {"1.17beta13b", 0x14420000, C_YES}, {"1.7beta14a", 0x15000000, C_UNSURE}, {"garbage", 0x14200000, C_UNSURE}, {"1.7", 0x12000000, C_UNSURE}, {"1.7", 0, C_UNSURE} };
  int bad = 0;
  for (unsigned i = 0; i < sizeof t / sizeof *t; i++) { int g = sm_compat(t[i].v, t[i].fw); if (g != t[i].want) { bad++; printf("BAD %s fw %x: %d\n", t[i].v, t[i].fw, g); } }
  printf("%u version rules, %d wrong\n", (unsigned)(sizeof t / sizeof *t), bad);
  static result_t r; package_t p[PACKAGES_MAX]; int rows = 0, none = 0, wrong = 0;
  for (int k = 0; k <= K_UCP_NAME; k++) {
    r.kind = (kind_t)k; int n = packages(k == K_JS ? "/a/homebrew.js" : "/a/b", &r, p); rows += n; none += !n;
    if (n < 0 || n > PACKAGES_MAX) wrong++;
    for (int i = 0; i < n; i++) {
      const char *s = p[i].repo && p[i].name && p[i].does[0] ? strchr(p[i].repo, '/') : NULL;
      if (!s || strspn(p[i].repo, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_./") != strlen(p[i].repo) || strchr(s + 1, '/')) { wrong++; printf("BAD package of kind %d\n", k); }
      for (int j = 0; j < i; j++) if (p[i].repo == p[j].repo) { wrong++; printf("BAD package twice, kind %d\n", k); }
    }
  }
  r.kind = K_7Z; if (packages("/a.7z", &r, p) != 3 || strcmp(p[0].repo, "owendswang/wfm-7zip-helper")) wrong++;
  r.kind = K_PUP; if (packages("/a.PUP", &r, p)) wrong++;
  printf("%d file types, %d package rows, %d types without a package, %d wrong\n", K_UCP_NAME + 1, rows, none, wrong);
  return bad + wrong;
}
