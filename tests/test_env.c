/* PS5 File Type. GPLv3 or later. */
/* ShadowMount+ version rules */
#include "../src/env.h"
#include <stdio.h>
int main(void) {
  static const struct { const char *v; uint32_t fw; int want; } t[] = {
    {"1.7beta13", 0x14200000, C_YES}, {"1.7beta12", 0x14200000, C_NO}, {"1.7beta9", 0x14200000, C_NO}, {"1.7beta14a", 0x14200000, C_YES}, {"1.17beta13b", 0x14200000, C_YES},
    {"1.7", 0x14200000, C_YES}, {"1.6", 0x14200000, C_NO}, {"1.8beta1", 0x14200000, C_YES}, {"1.7beta13", 0x14420000, C_NO}, {"1.7beta13a", 0x14420000, C_YES},
    {"1.17beta13b", 0x14420000, C_YES}, {"1.7beta14a", 0x15000000, C_UNSURE}, {"garbage", 0x14200000, C_UNSURE}, {"1.7", 0x12000000, C_UNSURE}, {"1.7", 0, C_UNSURE} };
  int bad = 0;
  for (unsigned i = 0; i < sizeof t / sizeof *t; i++) { int g = sm_compat(t[i].v, t[i].fw); if (g != t[i].want) { bad++; printf("BAD %s fw %x: %d\n", t[i].v, t[i].fw, g); } }
  printf("%u version rules, %d wrong\n", (unsigned)(sizeof t / sizeof *t), bad);
  return bad;
}
