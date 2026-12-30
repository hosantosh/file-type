/* PS5 File Type - everything taken is counted, so the end can prove that all of it was given back. GPLv3 or later. */
#pragma once
#include <stddef.h>
extern int g_mem, g_files, g_socks;           /* memory blocks, files and folders, connections in use */
void *mem_new(size_t n);                      /* zeroed; NULL = none left */
void *mem_grow(void *p, size_t n);            /* on NULL the old block is still there */
char *mem_dup(const char *s);
void mem_free(void *p);
