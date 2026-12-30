/* PS5 File Type. GPLv3 or later. */
/* test_detect <folder of make_samples.py> [rounds]: checks each sample, then damages headers at random and looks for crashes. */
#include "../src/detect.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int c, char **v) {
  char p[1000], l[2000]; static char names[200][100]; static result_t r; int n = 0, bad = 0;
  snprintf(p, sizeof p, "%s/want.tsv", v[1]); FILE *f = fopen(p, "r"); if (!f) return 2;
  while (fgets(l, sizeof l, f)) {
    l[strcspn(l, "\n")] = 0; char *k = strchr(l, '\t'); *k++ = 0; char *x = strchr(k, '\t'); *x++ = 0; char *w = strchr(x, '\t'); *w++ = 0;
    snprintf(p, sizeof p, "%s/%s", v[1], l); strcpy(names[n++], l);
    int e = detect_path(p, &r), fit = detect_ext_fits(p, &r);
    if (e || strncmp(r.name, k, strlen(k)) || fit != atoi(x) || (w[0] ? !strstr(r.warn, w) : r.warn[0] != 0)) { bad++; printf("BAD %s: got [%s] fit %d warn [%s], wanted [%s] %s [%s]\n", l, r.name, fit, r.warn, k, x, w); }
  }
  fclose(f); printf("%d samples, %d wrong\n", n, bad);
  int rounds = c > 2 ? atoi(v[2]) : 0; srand(7); static unsigned char b[300000];
  for (int i = 0; i < rounds; i++) {
    snprintf(p, sizeof p, "%s/%s", v[1], names[rand() % n]); f = fopen(p, "rb"); size_t k = fread(b, 1, sizeof b, f); fclose(f);
    if (k) for (int j = rand() % 12; j >= 0; j--) b[(size_t)(rand() % (rand() % 3 ? 160 : 70000)) % k] = (unsigned char)(rand() % 4 ? rand() : 255);
    if (rand() % 3 == 0) k = k ? (size_t)rand() % k : 0;
    const char *ext = strrchr(p, '.'); char q[1000]; snprintf(q, sizeof q, "%s/fuzz%s", v[1], ext && !strchr(ext, '/') ? ext : "");
    f = fopen(q, "wb"); fwrite(b, 1, k, f); fclose(f); detect_path(q, &r); detect_ext_fits(q, &r); remove(q);
  }
  printf("%d damaged files read without a crash\n", rounds);
  return bad != 0;
}
