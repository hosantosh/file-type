/* PS5 File Type - finds a file's real type from its header. GPLv3 or later. */
#pragma once
#include <stddef.h>
#include <stdint.h>

typedef enum {
  K_UNKNOWN, K_EMPTY, K_ZEROS, K_FOLDER, K_FOLDER_APP,
  K_FFPKG, K_UFS1, K_EXFAT, K_FFPFS, K_FFPFSC, K_PFSC, K_DISK, K_ISO,
  K_PKG5, K_PKG4, K_PKG5L, K_PUP, K_SELF_EXE, K_SELF_LIB, K_SELF_OTHER,
  K_ELF_PAYLOAD, K_ELF_OTHER, K_ELF_LINUX,
  K_ZIP, K_JAR, K_APK, K_OFFICE, K_RAR, K_7Z, K_GZ, K_TARGZ, K_TAR, K_ZST, K_XZ, K_BZ2, K_LZ4,
  K_PARAMJSON, K_JSON, K_SFO, K_GP5, K_GP4, K_XML, K_HTML, K_JS, K_LUA, K_LUAC, K_AUTOLOAD, K_SCRIPT, K_TEXT,
  K_PNG, K_JPG, K_GIF, K_BMP, K_WEBP, K_DDS, K_AT9, K_WAV, K_OGG, K_MP3, K_MP4, K_MKV, K_RIFF,
  K_TROPHY4, K_NPBIND, K_FONT, K_PDF, K_EXE, K_CLASS, K_SQLITE, K_DUMPDONE, K_UCP_NAME
} kind_t;

typedef struct {
  kind_t kind;
  int by_name;            /* 1: the header says nothing, the type is only what the name says */
  int inner;              /* what an archive holds: IN_* bits */
  char name[128];         /* real type, in words */
  char exts[64];          /* extensions that fit, as "|pkg|fpkg|" */
  char evidence[320];     /* the bytes that prove it */
  char detail[900];       /* lines, each ends with \n */
  char warn[700];         /* lines, each ends with \n */
  char first[64*3+1];     /* first bytes, hex (for the log) */
  uint32_t need_fw;       /* param.json: required system software, as 0x14200000; 0 = not known */
  uint64_t size;
} result_t;

enum { IN_IMAGE = 1, IN_PKG = 2, IN_APP = 4, IN_ELF = 8, IN_ENCRYPTED = 16, IN_ARCHIVE = 32 };

/* 0, or an errno value. Opens regular files only, always read-only. */
int detect_path(const char *path, result_t *r);
/* 1 fits, 0 does not fit, -1 cannot be judged */
int detect_ext_fits(const char *path, const result_t *r);
const char *path_base(const char *path);
/* first `outsz` bytes of a deflate stream; returns bytes made, or -1 */
int inflate_head(const uint8_t *in, size_t insz, uint8_t *out, size_t outsz);
