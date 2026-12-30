/* PS5 File Type. GPLv3 or later. */
#pragma once
#include "detect.h"
#include "plat.h"

enum { C_NO = 0, C_YES = 1, C_UNSURE = -1, C_NONE = 2 /* not judged */ };

typedef struct { char name[64]; int pid, port, compat; char version[64]; char note[260]; } tool_t;

typedef struct {
  uint32_t fw;
  int procs_ok;
  tool_t elfldr;    /* pid 0 = not running */
  tool_t sm;
  tool_t web[4]; int nweb;
  tool_t hen[3]; int nhen; /* kstuff, nexHEN, etaHEN: only the running ones, never needed */
  char others[600]; /* other *.elf processes */
} env_t;

void env_check(env_t *e);
void env_log(const env_t *e);
const char *fw_text(uint32_t fw, char *b, size_t cap);
int sm_compat(const char *version, uint32_t fw);
int json_get(const char *t, const char *key, char *out, size_t cap);
/* body of the answer, or -1. `body` NULL = GET */
int http_local_t(int ms, int port, const char *path, const char *body, char *out, size_t cap, int *status);
int http_local(int port, const char *path, const char *body, char *out, size_t cap, int *status);

/* what to open or install the file with; lines end with \n */
void advise(const char *path, const result_t *r, const env_t *e, char *out, size_t cap);
