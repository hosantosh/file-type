/* PS5 File Type. GPLv3 or later. */
#pragma once
#include "detect.h"

/* where: "PS5", "PC" ... ; repo: owner/name on github.com; does: what it does with this kind of file */
typedef struct { const char *name, *where, *repo, *does; } package_t;
enum { PACKAGES_MAX = 3 };

/* the packages that handle a file, best known first; 0 = none known */
int packages(const char *path, const result_t *r, package_t out[PACKAGES_MAX]);
