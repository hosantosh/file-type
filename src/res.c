/* PS5 File Type - counted memory. GPLv3 or later. */
#include "res.h"
#include <stdlib.h>
#include <string.h>
int g_mem, g_files, g_socks;
#ifdef _WIN32
static int refuse(void) { /* PC test: FT_FAILMEM=n refuses every request from the n-th on */
  static int n, at = -1; if (at < 0) { const char *e = getenv("FT_FAILMEM"); at = e ? atoi(e) : 0; }
  return at && ++n >= at;
}
#else
#define refuse() 0
#endif
void *mem_new(size_t n) { void *p = refuse() ? NULL : calloc(1, n ? n : 1); if (p) g_mem++; return p; }
void *mem_grow(void *p, size_t n) { void *q = refuse() ? NULL : realloc(p, n); if (q && !p) g_mem++; return q; }
char *mem_dup(const char *s) { size_t n = strlen(s) + 1; char *p = mem_new(n); if (p) memcpy(p, s, n); return p; }
void mem_free(void *p) { if (p) { g_mem--; free(p); } }
