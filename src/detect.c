/* PS5 File Type - finds a file's real type from its header. GPLv3 or later.
   Layouts: ShadowMountPlus README, MkPFS (PFS / PFSC), ps5-web-file-manager pkg_info.c (packages),
   FreeBSD ffs/fs.h (UFS2), exFAT specification, psdevwiki (SELF, SLB2). Links: README.md, Credits. */
#include "detect.h"
#include "res.h"
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#ifdef _WIN32
#include <io.h>
#define OPEN_FLAGS (O_RDONLY | O_BINARY)
#else
#define OPEN_FLAGS (O_RDONLY | O_NONBLOCK)
#endif

#define HEAD 8192

typedef struct { int fd; uint64_t size; const char *path; } src_t;

static void shut(int fd) { close(fd); g_files--; }

static size_t rd(const src_t *s, uint64_t off, void *buf, size_t n) {
  size_t got = 0;
  if (off >= s->size) return 0;
  if (n > s->size - off) n = (size_t)(s->size - off);
#ifdef _WIN32
  if (_lseeki64(s->fd, (int64_t)off, SEEK_SET) < 0) return 0;
#endif
  while (got < n) {
#ifdef _WIN32
    int k = _read(s->fd, (char *)buf + got, (unsigned)(n - got));
#else
    ssize_t k = pread(s->fd, (char *)buf + got, n - got, (off_t)(off + got));
    if (k < 0 && errno == EINTR) continue;
#endif
    if (k <= 0) break;
    got += (size_t)k;
  }
  return got;
}

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t le64(const uint8_t *p) { return le32(p) | (uint64_t)le32(p + 4) << 32; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

static void add(char *dst, size_t cap, const char *fmt, ...) {
  size_t n = strlen(dst);
  va_list a;
  if (n + 1 >= cap) return;
  va_start(a, fmt); vsnprintf(dst + n, cap - n, fmt, a); va_end(a);
}
#define DET(...) add(r->detail, sizeof r->detail, __VA_ARGS__)
#define WARN(...) add(r->warn, sizeof r->warn, __VA_ARGS__)

static void is(result_t *r, kind_t k, const char *exts, const char *name, const char *fmt, ...) {
  va_list a;
  r->kind = k;
  snprintf(r->exts, sizeof r->exts, "%s", exts);
  snprintf(r->name, sizeof r->name, "%s", name);
  va_start(a, fmt); vsnprintf(r->evidence, sizeof r->evidence, fmt, a); va_end(a);
}

/* copies printable ASCII only */
static void clean(char *dst, size_t cap, const uint8_t *s, size_t n) {
  size_t o = 0;
  for (size_t i = 0; i < n && s[i] && o + 1 < cap; i++) dst[o++] = s[i] >= 32 && s[i] < 127 ? (char)s[i] : '?';
  dst[o] = 0;
}

static const char *human(uint64_t n, char *b, size_t cap) {
  if (n >= 1ull << 30) snprintf(b, cap, "%.2f GB", n / 1073741824.0);
  else if (n >= 1 << 20) snprintf(b, cap, "%.1f MB", n / 1048576.0);
  else if (n >= 1024) snprintf(b, cap, "%.1f KB", n / 1024.0);
  else snprintf(b, cap, "%u bytes", (unsigned)n);
  return b;
}

static void size_check(result_t *r, uint64_t want, const char *what) {
  char a[32], b[32];
  if (want > r->size)
    WARN("The file is cut short: the %s says %s, the file has %s. The copy or download is not complete.\n", what,
         human(want, a, sizeof a), human(r->size, b, sizeof b));
}

const char *path_base(const char *p) {
  const char *b = p;
  for (; *p; p++) if (*p == '/' || *p == '\\') b = p + 1;
  return b;
}

static void lower(char *dst, size_t cap, const char *s) {
  size_t i = 0;
  for (; s[i] && i + 1 < cap; i++) dst[i] = (char)tolower((unsigned char)s[i]);
  dst[i] = 0;
}

static int ends(const char *s, const char *e) {
  size_t a = strlen(s), b = strlen(e);
  return a >= b && !strcmp(s + a - b, e);
}

int detect_ext_fits(const char *path, const result_t *r) {
  char b[512], pat[80]; const char *dot;
  if (!r->exts[0] || r->by_name) return -1;
  lower(b, sizeof b, path_base(path));
  if (ends(b, ".tar.gz")) dot = "tar.gz";
  else if (!(dot = strrchr(b, '.')) || !dot[1]) return -1;
  else dot++;
  if (strlen(dot) > 60) return 0;
  snprintf(pat, sizeof pat, "|%s|", dot);
  if (strstr(r->exts, pat)) return 1;
  /* text can have any ending, except one that promises something else */
  if ((r->kind == K_TEXT || r->kind == K_XML || r->kind == K_JSON) &&
      !strstr("|pkg|fpkg|ffpkg|exfat|ffpfs|ffpfsc|zip|rar|7z|gz|tar.gz|zst|tar|elf|bin|self|prx|sprx|pup|ucp|png|dds|at9|jar|gp5|", pat)) return -1;
  return 0;
}

/* what the names inside an archive tell */
static int name_bits(const char *n) {
  char l[512]; const char *b;
  lower(l, sizeof l, n);
  b = path_base(l);
  if (ends(l, ".ffpkg") || ends(l, ".exfat") || ends(l, ".ffpfs") || ends(l, ".ffpfsc")) return IN_IMAGE;
  if (ends(l, ".pkg") || ends(l, ".fpkg")) return IN_PKG;
  if (ends(l, "sce_sys/param.json") || !strcmp(b, "eboot.bin")) return IN_APP;
  if (ends(l, ".elf")) return IN_ELF;
  if (ends(l, ".zip") || ends(l, ".rar") || ends(l, ".7z") || ends(l, ".gz") || ends(l, ".zst")) return IN_ARCHIVE;
  return 0;
}

static void inner_text(result_t *r) {
  if (r->inner & IN_IMAGE) DET("Holds a game image (.ffpkg / .exfat / .ffpfs / .ffpfsc).\n");
  if (r->inner & IN_PKG) DET("Holds a package (.pkg).\n");
  if (r->inner & IN_APP) DET("Holds an unpacked app or dump (eboot.bin / sce_sys).\n");
  if (r->inner & IN_ELF) DET("Holds an ELF payload or program.\n");
  if (r->inner & IN_ARCHIVE) DET("Holds another archive.\n");
}

static void do_zip(const src_t *s, const uint8_t *h, result_t *r) {
  size_t tn = s->size < 66000 ? (size_t)s->size : 66000;
  uint8_t *t = mem_new(tn), *cd = NULL;
  uint64_t cdo = 0, cds = 0, total = 0;
  int jar = 0, apk = 0, office = 0, found = 0;
  char first[160] = "";
  is(r, K_ZIP, "|zip|", "ZIP archive", "50 4B %02X %02X (\"PK\") at offset 0", h[2], h[3]);
  if (h[2] == 3 && (le16(h + 6) & 1)) r->inner |= IN_ENCRYPTED;
  if (t && rd(s, s->size - tn, t, tn) == tn) {
    for (size_t i = tn >= 22 ? tn - 22 : 0; tn >= 22; i--) {
      if (le32(t + i) == 0x06054b50) {
        found = 1; total = le16(t + i + 10); cds = le32(t + i + 12); cdo = le32(t + i + 16);
        if ((total == 0xffff || cdo == 0xffffffff || cds == 0xffffffff) && i >= 20 && le32(t + i - 20) == 0x07064b50) {
          uint8_t z[56];
          if (rd(s, le64(t + i - 12), z, 56) == 56 && le32(z) == 0x06064b50) {
            total = le64(z + 32); cds = le64(z + 40); cdo = le64(z + 48);
          }
        }
        break;
      }
      if (!i) break;
    }
  }
  if (!t) {
    WARN("Not enough memory to look inside.\n");
  } else if (!found) {
    WARN("The end record of the ZIP is missing: the file is cut short, or one part of a split archive.\n");
  } else {
    size_t cn = cds < (2u << 20) ? (size_t)cds : 2u << 20;
    cd = mem_new(cn + 1);
    if (!cd) WARN("Not enough memory to look inside.\n");
    size_t got = cd ? rd(s, cdo, cd, cn) : 0;
    for (size_t p = 0; p + 46 <= got && le32(cd + p) == 0x02014b50;) {
      size_t nl = le16(cd + p + 28), xl = le16(cd + p + 30), cl = le16(cd + p + 32);
      char n[512];
      if (p + 46 + nl > got) break;
      if (le16(cd + p + 8) & 1) r->inner |= IN_ENCRYPTED;
      size_t c = nl < sizeof n - 1 ? nl : sizeof n - 1;
      memcpy(n, cd + p + 46, c); n[c] = 0;
      if (!first[0]) clean(first, sizeof first, (uint8_t *)n, c);
      if (!strcmp(n, "META-INF/MANIFEST.MF")) jar = 1;
      if (!strcmp(n, "AndroidManifest.xml")) apk = 1;
      if (!strcmp(n, "[Content_Types].xml")) office = 1;
      r->inner |= name_bits(n);
      p += 46 + nl + xl + cl;
    }
    DET("%llu entries; the first is %s\n", (unsigned long long)total, first[0] ? first : "(none)");
  }
  if (apk) { r->kind = K_APK; strcpy(r->name, "Android app (APK, a ZIP)"); strcpy(r->exts, "|apk|"); add(r->evidence, sizeof r->evidence, " + AndroidManifest.xml inside"); }
  else if (jar) { r->kind = K_JAR; strcpy(r->name, "Java archive (JAR, a ZIP), e.g. for a BD-J disc"); strcpy(r->exts, "|jar|"); add(r->evidence, sizeof r->evidence, " + META-INF/MANIFEST.MF inside"); }
  else if (office) { r->kind = K_OFFICE; strcpy(r->name, "Office document (a ZIP)"); strcpy(r->exts, "|docx|xlsx|pptx|vsix|nupkg|"); add(r->evidence, sizeof r->evidence, " + [Content_Types].xml inside"); }
  inner_text(r);
  if (r->inner & IN_ENCRYPTED) WARN("The archive needs a password.\n");
  mem_free(t); mem_free(cd);
}

static int tar_ok(const uint8_t *b) { /* checksum, so old tars without "ustar" count too */
  unsigned sum = 0, want = 0; int dig = 0;
  if (!b[0]) return 0;
  for (int i = 0; i < 512; i++) sum += i >= 148 && i < 156 ? 32 : b[i];
  for (int i = 148; i < 156; i++) { if (b[i] >= '0' && b[i] <= '7') { want = want * 8 + (unsigned)(b[i] - '0'); dig++; } else if (dig) break; }
  return dig > 0 && sum == want;
}

static void do_gz(const src_t *s, const uint8_t *h, size_t n, result_t *r) {
  size_t p = 10; uint8_t out[512]; char name[160] = "", first[104];
  is(r, K_GZ, "|gz|gzip|", "gzip compressed file", "1F 8B 08 at offset 0");
  if (h[3] & 4) p += 2 + le16(h + 10);
  if ((h[3] & 8) && p < n) { clean(name, sizeof name, h + p, n - p); while (p < n && h[p]) p++; p++; }
  if (h[3] & 16) { while (p < n && h[p]) p++; p++; }
  if (h[3] & 2) p += 2;
  if (name[0]) DET("Original file name: %s\n", name);
  if (p >= s->size) return;
  size_t cap = 65536; uint8_t *in = mem_new(cap);
  size_t got = in ? rd(s, p, in, cap) : 0;
  int k = got ? inflate_head(in, got, out, sizeof out) : -1;
  mem_free(in);
  if (k == 512 && tar_ok(out)) {
    r->kind = K_TARGZ; strcpy(r->exts, "|tar.gz|tgz|"); strcpy(r->name, "tar.gz archive (tar inside gzip)");
    add(r->evidence, sizeof r->evidence, "; unpacked, it starts with a tar header");
    clean(first, sizeof first, out, 100);
    DET("First entry: %s\n", first);
    r->inner |= name_bits(first); inner_text(r);
  } else if (k < 0) WARN("The compressed data could not be read: it may be damaged.\n");
  else DET("Holds one file, not a tar.\n");
}

static void do_self(const uint8_t *h, size_t n, result_t *r) {
  int five = h[0] == 0x54; unsigned seg = le16(h + 0x18); size_t e = 0x20 + seg * 0x20;
  unsigned et = 0; const char *gen = five ? "PS5-style SELF" : "PS4-style SELF";
  char ev[96];
  snprintf(ev, sizeof ev, "%02X %02X %02X %02X at offset 0 (%s)", h[0], h[1], h[2], h[3], gen);
  if (e + 64 <= n && !memcmp(h + e, "\x7f""ELF", 4)) et = le16(h + e + 16);
  if (et == 0xfe18) is(r, K_SELF_LIB, "|prx|sprx|", "Signed library module (PRX / SPRX)", "%s; ELF type FE18 inside = library", ev);
  else if (et == 0xfe00 || et == 0xfe10) is(r, K_SELF_EXE, "|bin|self|elf|", "Signed program (eboot.bin / SELF)", "%s; ELF type %04X inside = program", ev, et);
  else is(r, K_SELF_OTHER, "|bin|self|prx|sprx|elf|pup|", "SELF container, kind of program not readable", "%s; no readable ELF header inside", ev);
  DET("%s. The style alone does not say which console it is for: PS5 homebrew often uses the PS4 style.\n", gen);
  if (et) {
    size_t x = (e + 64 + (size_t)le16(h + e + 56) * le16(h + e + 54) + 15) & ~(size_t)15;
    if (x + 16 <= n && (h[x + 7] & 0xf0) == 0x30) {
      if (le64(h + x + 8) == 1) DET("Fake-signed (fSELF): runs only while kstuff is loaded.\n");
      else DET("Not fake-signed (program type %u): an original, still encrypted Sony file, or a system module.\n", (unsigned)le64(h + x + 8));
    }
  }
}

static void do_elf(const src_t *s, const uint8_t *h, size_t n, result_t *r) {
  unsigned et = le16(h + 16), m = le16(h + 18); int interp = 0;
  uint64_t po = le64(h + 32); unsigned pn = le16(h + 56), end = 0; (void)end;
  if (h[4] == 2 && h[5] == 1)
    for (unsigned i = 0; i < pn && i < 64 && po + (i + 1) * 56 <= n; i++) if (le32(h + po + i * 56) == 3) interp = 1;
  if (h[4] != 2 || m != 0x3e) {
    is(r, K_ELF_OTHER, "|elf|so|", "ELF program for another processor", "7F 45 4C 46 (\"\\x7fELF\"), machine %u, %s-bit", m, h[4] == 2 ? "64" : "32");
    WARN("Not for the PS5's processor (x86-64), so it cannot run there.\n");
  } else if (interp) {
    is(r, K_ELF_LINUX, "|elf|so|", "ELF program for a PC (Linux or BSD)", "7F 45 4C 46 (\"\\x7fELF\") with a program interpreter");
    WARN("Built for a PC operating system, not a PS5 payload.\n");
  } else if (et == 0xfe00 || et == 0xfe10 || et == 0xfe18) {
    is(r, K_ELF_OTHER, "|elf|bin|prx|sprx|", et == 0xfe18 ? "Decrypted library module (plain ELF)" : "Decrypted program (plain ELF)", "7F 45 4C 46 (\"\\x7fELF\"), type %04X", et);
    DET("Not signed: it has to be made into an fSELF before the PS5 starts it from an app folder.\n");
  } else if (et == 2 || et == 3) {
    is(r, K_ELF_PAYLOAD, "|elf|", "ELF payload / homebrew program (x86-64)", "7F 45 4C 46 (\"\\x7fELF\"), x86-64, type %u, no PC interpreter", et);
    DET("The header does not say for which firmware it was made, or whether for PS4 or PS5: check its release page.\n");
  } else is(r, K_ELF_OTHER, "|elf|o|", "ELF object file", "7F 45 4C 46 (\"\\x7fELF\"), type %u", et);
  uint64_t so = le64(h + 40); unsigned sn = le16(h + 60), ss = le16(h + 58);
  if (h[4] == 2 && so && sn && ss == 64) size_check(r, so + (uint64_t)sn * ss, "ELF header");
  (void)s;
}

static void do_pkg(const src_t *s, const uint8_t *h, result_t *r) {
  uint8_t c[0x80]; uint64_t o = 0; char id[40];
  if (h[1] == 'F') { is(r, K_PKG5, "|pkg|fpkg|", "PS5 package (PKG)", "7F 46 49 48 (\"\\x7f""FIH\") at offset 0"); o = le64(h + 0x58); }
  else if (h[1] == 'L') { is(r, K_PKG5L, "|pkg|", "PS5 package (PKG, \"LIH\" kind)", "7F 4C 49 48 (\"\\x7fLIH\") at offset 0"); o = le64(h + 0x30); }
  else is(r, K_PKG4, "|pkg|fpkg|", "PS4 package (PKG)", "7F 43 4E 54 (\"\\x7f""CNT\") at offset 0");
  if (o > s->size || s->size - o < sizeof c) {
    WARN("The file is cut short: its content table should be at %llu, past the end. Or it is one part of a split package.\n", (unsigned long long)o);
    return;
  }
  if (rd(s, o, c, sizeof c) != sizeof c || memcmp(c, "\x7f""CNT", 4)) { WARN("The content table inside the package was not found: damaged or a split part.\n"); return; }
  clean(id, sizeof id, c + 0x40, 36);
  DET("Content ID: %s\n", id);
  DET("Content type 0x%02X, flags 0x%08X\n", be32(c + 0x74), be32(c + 0x78));
  DET("The header does not prove whether it is a fake-signed (FPKG) or a store package.\n");
}

static int has_pfsc(const src_t *s, uint32_t bs, uint64_t *at) {
  uint8_t b[4];
  /* the nested image's data starts on a block border soon after the inodes */
  uint64_t max = s->size < (64ull << 20) ? s->size : 64ull << 20;
  for (uint64_t o = bs; o < max; o += bs) if (rd(s, o, b, 4) == 4 && !memcmp(b, "PFSC", 4)) { *at = o; return 1; }
  return 0;
}

static void do_pfs(const src_t *s, const uint8_t *h, result_t *r) {
  uint32_t bs = le32(h + 0x20); uint64_t nb = le64(h + 0x38), at = 0; unsigned mode = le16(h + 0x1c);
  int okbs = bs >= 4096 && bs <= (1u << 24) && !(bs & (bs - 1));
  if (okbs && has_pfsc(s, bs, &at))
    is(r, K_FFPFSC, "|ffpfsc|", "Compressed game image (FFPFSC, PFS with PFSC inside)", "PFS magic 0B 2A 33 01 at offset 8, and \"PFSC\" at offset %llu", (unsigned long long)at);
  else
    is(r, K_FFPFS, "|ffpfs|", "PFS game image (FFPFS)", "PFS magic 0B 2A 33 01 at offset 8, version %u", le32(h));
  DET("PFS version %u (%s), block size %u\n", le32(h), le32(h) == 2 ? "PS5" : le32(h) == 1 ? "PS4" : "unknown", bs);
  if (mode & 4) WARN("The image is encrypted: ShadowMount+ needs its key.\n");
  if (okbs && nb < (1ull << 40)) size_check(r, nb * bs, "PFS header");
}

static void do_ufs2(const src_t *s, const uint8_t *sb, result_t *r) {
  int32_t bsz = (int32_t)le32(sb + 48), fsz = (int32_t)le32(sb + 52); uint64_t frags = le64(sb + 1080); char b[32];
  is(r, K_FFPKG, "|ffpkg|", "UFS2 game image (FFPKG)", "UFS2 magic 19 01 54 19 at offset 66908 (superblock at 64 KB)");
  DET("Block size %d, fragment size %d\n", bsz, fsz);
  if (fsz > 0 && fsz <= 65536 && frags < (1ull << 40)) { DET("File system size: %s\n", human(frags * (uint64_t)fsz, b, sizeof b)); size_check(r, frags * (uint64_t)fsz, "file system"); }
  (void)s;
}

static void do_exfat(const uint8_t *h, result_t *r) {
  unsigned ss = h[0x6c], cs = h[0x6d]; uint64_t secs = le64(h + 0x48);
  is(r, K_EXFAT, "|exfat|", "exFAT game image", "\"EXFAT   \" at offset 3");
  if (ss >= 9 && ss <= 12 && cs <= 25 - ss) {
    unsigned cl = 1u << (ss + cs);
    DET("Cluster size: %u KB%s\n", cl / 1024, cl == 65536 ? " (as ShadowMount+ recommends)" : "");
    if (cl != 65536) WARN("The cluster size is not 64 KB, which ShadowMount+ recommends for .exfat images: it may be slow or fail.\n");
    if (secs < (1ull << 50)) size_check(r, secs << ss, "exFAT header");
  }
}

static int json_str(const char *t, const char *key, char *out, size_t cap) {
  char k[64]; snprintf(k, sizeof k, "\"%s\"", key);
  const char *p = strstr(t, k); size_t o = 0;
  if (!p) return 0;
  p += strlen(k);
  while (*p && isspace((unsigned char)*p)) p++;
  if (*p++ != ':') return 0;
  while (*p && isspace((unsigned char)*p)) p++;
  if (*p++ != '"') return 0;
  while (*p && *p != '"' && o + 1 < cap) { if (*p == '\\' && p[1]) p++; out[o++] = *p++; }
  out[o] = 0;
  return 1;
}

static int has(const char *t, const char *w) { return strstr(t, w) != NULL; }

/* counts how many of the words occur */
static int score(const char *t, const char *const *w) { int n = 0; for (; *w; w++) n += has(t, *w); return n; }

static int is_text(const uint8_t *h, size_t n) {
  size_t bad = 0;
  for (size_t i = 0; i < n; i++) {
    if (!h[i]) return 0;
    if (h[i] < 32 && h[i] != '\n' && h[i] != '\r' && h[i] != '\t' && h[i] != 27 && h[i] != 12) bad++;
  }
  /* bytes above 127 have to be UTF-8 */
  for (size_t i = 0; i < n;) {
    int k = h[i] < 0x80 ? 0 : (h[i] & 0xe0) == 0xc0 ? 1 : (h[i] & 0xf0) == 0xe0 ? 2 : (h[i] & 0xf8) == 0xf0 ? 3 : -1;
    if (k < 0) return 0;
    if (i + (size_t)k >= n && k) break;
    for (int j = 1; j <= k; j++) if ((h[i + (size_t)j] & 0xc0) != 0x80) return 0;
    i += (size_t)k + 1;
  }
  return bad == 0;
}

static void do_text(const src_t *s, const uint8_t *h, size_t n, result_t *r) {
  static const char *const js[] = {"function ", "function(", "const ", "=> ", "=>{", "===", "var ", "async ", "await ", "document.", "window.", "console.log", "export default", "require(", 0};
  static const char *const lua[] = {"\nlocal ", "local function ", " then\n", "\nend\n", "elseif ", " ~= ", "--[[", "function(", "require(", " .. ", "= nil", 0};
  char l[512], v[64]; char *t; const uint8_t *p = h;
  size_t cap = s->size < 262144 ? (size_t)s->size : 262144, got;
  if (!(t = mem_new(cap + 1))) { is(r, K_UNKNOWN, "", "Text, kind not known", "not enough memory to read it"); return; }
  got = rd(s, 0, t, cap);
  { size_t o = 0; for (size_t i = 0; i < got; i++) if (t[i] != '\r') t[o++] = t[i]; t[o] = 0; }
  lower(l, sizeof l, path_base(s->path));
  if (n >= 3 && !memcmp(p, "\xef\xbb\xbf", 3)) p += 3;
  while (*p && isspace(*p)) p++;
  if (*p == '<') {
    if (has(t, "fmt=\"gp5\"") || (has(t, "<psproject") && (has(t, "gp5") || has(t, "prospero")))) is(r, K_GP5, "|gp5|", "PS5 package project (GP5)", "XML with <psproject> in the gp5 format");
    else if (has(t, "<psproject")) is(r, K_GP4, "|gp4|", "PS4 package project (GP4)", "XML with <psproject>");
    else if (has(t, "<html") || has(t, "<HTML") || has(t, "<!DOCTYPE html") || has(t, "<!doctype html")) {
      is(r, K_HTML, "|html|htm|", "Web page (HTML)", "text starting with an HTML tag");
      if (!ends(l, ".html") && !ends(l, ".htm")) WARN("A web page under another name: a failed download often looks like this. Download the file again.\n");
    } else is(r, K_XML, "|xml|config|manifest|svg|rdf|plist|", "XML text", "text starting with <");
  } else if (*p == '{' || (*p == '[' && (has(t, "\":") || has(t, "\" :")))) {
    if ((has(t, "\"titleId\"") && has(t, "\"contentId\"")) || (has(t, "\"titleId\"") && has(t, "\"applicationCategoryType\""))) {
      is(r, K_PARAMJSON, "|json|", "PS5 app description (param.json)", "JSON with \"titleId\" and \"contentId\"");
      if (json_str(t, "titleId", v, sizeof v)) DET("Title ID: %s\n", v);
      if (json_str(t, "titleName", v, sizeof v)) DET("Name: %s\n", v);
      if (json_str(t, "contentId", v, sizeof v)) DET("Content ID: %s\n", v);
      if (json_str(t, "contentVersion", v, sizeof v)) DET("Version: %s\n", v);
      if (json_str(t, "requiredSystemSoftwareVersion", v, sizeof v) && !strncmp(v, "0x", 2)) {
        r->need_fw = (uint32_t)(strtoull(v, NULL, 16) >> 32);
        if (r->need_fw) DET("Needs system software: %x.%02x\n", r->need_fw >> 24, r->need_fw >> 16 & 0xff);
      }
      if (strcmp(l, "param.json")) WARN("The console only reads it under the name param.json, in the app's sce_sys folder.\n");
    } else is(r, K_JSON, "|json|", "JSON text", "text starting with %c", *p);
  } else if (!strncmp((const char *)p, "#!", 2)) is(r, K_SCRIPT, "|sh|py|pl|bash|js|lua|", "Script", "text starting with #!");
  else {
    int j = score(t, js), u = score(t, lua), autol = has(t, ".elf") && (ends(l, "autoload.txt") || strstr(l, "autoload"));
    if (autol) is(r, K_AUTOLOAD, "|txt|", "Payload start list (autoload.txt)", "text that lists .elf files");
    else if (u >= 2 && u > j) is(r, K_LUA, "|lua|", "Lua script", "text with %d Lua words (scripts have no header)", u);
    else if (j >= 3 && j > u) is(r, K_JS, "|js|mjs|", "JavaScript", "text with %d JavaScript words (scripts have no header)", j);
    else if (ends(l, ".js") || ends(l, ".lua")) {
      is(r, ends(l, ".js") ? K_JS : K_LUA, "", ends(l, ".js") ? "JavaScript, going by the name" : "Lua script, going by the name", "plain text; too few words to be sure of the language");
      r->by_name = 1;
    } else is(r, K_TEXT, "|txt|md|ini|cfg|conf|lst|log|csv|yml|yaml|c|h|py|bat|ps1|toml|cmd|css|", "Plain text", "only text characters in the first %u bytes", (unsigned)n);
  }
  mem_free(t);
}

static void do_riff(const uint8_t *h, size_t n, result_t *r) {
  static const uint8_t at9[16] = {0xd2,0x42,0xe1,0x47,0xba,0x36,0x8d,0x4d,0x88,0xfc,0x61,0x65,0x4f,0x8c,0x83,0x6c};
  if (!memcmp(h + 8, "WEBP", 4)) { is(r, K_WEBP, "|webp|", "WebP picture", "\"RIFF\" at 0, \"WEBP\" at 8"); return; }
  if (memcmp(h + 8, "WAVE", 4)) { is(r, K_RIFF, "|avi|riff|wem|", "RIFF file", "\"RIFF\" at offset 0"); return; }
  for (size_t p = 12; p + 8 <= n && p < 4096;) {
    uint32_t len = le32(h + p + 4);
    if (!memcmp(h + p, "fmt ", 4) && p + 8 + 16 <= n) {
      const uint8_t *f = h + p + 8;
      if (le16(f) == 0xfffe && len >= 40 && p + 48 <= n && !memcmp(f + 24, at9, 16))
        is(r, K_AT9, "|at9|", "ATRAC9 sound (AT9)", "\"RIFF\"/\"WAVE\" with the ATRAC9 identifier D242E147-BA36-8D4D-88FC-61654F8C836C");
      else is(r, K_WAV, "|wav|", "WAV sound", "\"RIFF\"/\"WAVE\", format %u", le16(f));
      DET("%u channels, %u Hz\n", le16(f + 2), le32(f + 4));
      return;
    }
    p += 8 + (size_t)len + (len & 1);
  }
  is(r, K_WAV, "|wav|at9|", "WAVE sound, format not readable", "\"RIFF\"/\"WAVE\"");
}

static int magic(const uint8_t *h, size_t n, const char *m, size_t k) { return n >= k && !memcmp(h, m, k); }
#define M(lit) magic(h, n, lit, sizeof lit - 1)

static void identify(const src_t *s, const uint8_t *h, size_t n, result_t *r) {
  uint8_t sb[1376], x[8]; char l[512];
  lower(l, sizeof l, path_base(s->path));

  if (n >= 0x60 && (M("\x7f""FIH") || M("\x7f""LIH") || M("\x7f""CNT"))) { do_pkg(s, h, r); return; }
  if (n >= 64 && M("\x7f""ELF")) { do_elf(s, h, n, r); return; }
  if (n >= 64 && (M("\x54\x14\xf5\xee") || M("\x4f\x15\x3d\x1d"))) { do_self(h, n, r); return; }
  if (n >= 128 && !memcmp(h + 3, "EXFAT   ", 8)) { do_exfat(h, r); return; }
  if (n >= 0x50 && le64(h + 8) == 20130315) { do_pfs(s, h, r); return; }
  if (M("PFSC")) { is(r, K_PFSC, "|pfsc|", "PFSC compressed data without its PFS container", "\"PFSC\" at offset 0"); return; }
  if (M("SLB2")) {
    is(r, K_PUP, "|pup|", "System software update (PUP)", "53 4C 42 32 (\"SLB2\") at offset 0");
    WARN("Do NOT install it on a jailbroken console: an update removes the jailbreak.\n");
    return;
  }
  if (M("PK\x03\x04") || M("PK\x05\x06") || M("PK\x07\x08")) { do_zip(s, h, r); return; }
  if (M("Rar!\x1a\x07\x01\x00")) { is(r, K_RAR, "|rar|cbr|", "RAR archive (version 5)", "\"Rar!\" 1A 07 01 00 at offset 0"); return; }
  if (M("Rar!\x1a\x07\x00")) { is(r, K_RAR, "|rar|cbr|", "RAR archive (version 4 or older)", "\"Rar!\" 1A 07 00 at offset 0"); return; }
  if (M("7z\xbc\xaf\x27\x1c")) {
    is(r, K_7Z, "|7z|", "7-Zip archive", "37 7A BC AF 27 1C at offset 0");
    if (n >= 32 && le64(h + 12) < (1ull << 50)) size_check(r, 32 + le64(h + 12) + le64(h + 20), "7z header");
    return;
  }
  if (n >= 18 && M("\x1f\x8b\x08")) { do_gz(s, h, n, r); return; }
  if (M("\x28\xb5\x2f\xfd")) { is(r, K_ZST, "|zst|zstd|", ends(l, ".tar.zst") ? "Zstandard archive (.tar.zst, going by the name)" : "Zstandard compressed file (ZST)", "28 B5 2F FD at offset 0"); DET("What is packed inside is not checked.\n"); return; }
  if (M("\xfd""7zXZ\x00")) { is(r, K_XZ, "|xz|txz|", "XZ compressed file", "FD 37 7A 58 5A 00 at offset 0"); return; }
  if (M("BZh") && n > 10 && !memcmp(h + 4, "1AY&SY", 6)) { is(r, K_BZ2, "|bz2|tbz2|", "bzip2 compressed file", "\"BZh\" at offset 0"); return; }
  if (M("\x04\x22\x4d\x18")) { is(r, K_LZ4, "|lz4|", "LZ4 compressed file", "04 22 4D 18 at offset 0"); return; }
  if (M("\x89PNG\r\n\x1a\n")) { is(r, K_PNG, "|png|", "PNG picture", "89 50 4E 47 0D 0A 1A 0A at offset 0"); if (n >= 24) DET("%u x %u pixels\n", be32(h + 16), be32(h + 20)); return; }
  if (M("DDS ") && n >= 128) {
    is(r, K_DDS, "|dds|", "DDS texture", "44 44 53 20 (\"DDS \") at offset 0"); DET("%u x %u pixels\n", le32(h + 16), le32(h + 12)); return;
  }
  if (M("\xff\xd8\xff")) { is(r, K_JPG, "|jpg|jpeg|", "JPEG picture", "FF D8 FF at offset 0"); return; }
  if (M("GIF8")) { is(r, K_GIF, "|gif|", "GIF picture", "\"GIF8\" at offset 0"); return; }
  if (M("BM") && n > 30 && le32(h + 2) == s->size) { is(r, K_BMP, "|bmp|", "BMP picture", "\"BM\" and the file's size"); return; }
  if (M("RIFF") && n >= 12) { do_riff(h, n, r); return; }
  if (M("OggS")) { is(r, K_OGG, "|ogg|oga|opus|ogv|", "Ogg sound or video", "\"OggS\" at offset 0"); return; }
  if (M("ID3")) { is(r, K_MP3, "|mp3|", "MP3 sound", "\"ID3\" at offset 0"); return; }
  if (n >= 12 && !memcmp(h + 4, "ftyp", 4)) { is(r, K_MP4, "|mp4|m4a|m4v|mov|", "MP4 video or sound", "\"ftyp\" at offset 4"); return; }
  if (M("\x1a\x45\xdf\xa3")) { is(r, K_MKV, "|mkv|webm|", "Matroska / WebM video", "1A 45 DF A3 at offset 0"); return; }
  if (M("\x00PSF")) { is(r, K_SFO, "|sfo|", "PS4 app description (param.sfo)", "00 50 53 46 at offset 0"); return; }
  if (M("\xdc\xa2\x4d\x00")) { is(r, K_TROPHY4, "|trp|", "PS4 trophy file (TRP)", "DC A2 4D 00 at offset 0"); return; }
  if (M("\xd2\x94\xa0\x18")) { is(r, K_NPBIND, "|dat|", "npbind.dat (trophy / network link)", "D2 94 A0 18 at offset 0"); return; }
  if (M("\x1bLua") || M("\x1bLJ")) { is(r, K_LUAC, "|lua|luac|bin|", "Compiled Lua script", "1B 4C %02X at offset 0", h[2]); return; }
  if (M("\xca\xfe\xba\xbe") && n > 8 && be32(h + 4) >= 45 && be32(h + 4) < 200) { is(r, K_CLASS, "|class|", "Java class", "CA FE BA BE at offset 0"); return; }
  if (M("SQLite format 3")) { is(r, K_SQLITE, "|db|sqlite|", "SQLite database", "\"SQLite format 3\""); return; }
  if (M("%PDF-")) { is(r, K_PDF, "|pdf|", "PDF document", "\"%%PDF-\" at offset 0"); return; }
  if (M("PZPF")) { is(r, K_FONT, "|huifont|", "PS5 game font (huifont)", "\"PZPF\" at offset 0"); return; }
  if (M("OTTO") || M("\x00\x01\x00\x00\x00") || M("ttcf")) { is(r, K_FONT, "|ttf|otf|ttc|", "Font", "font signature at offset 0"); return; }
  if (M("PS5DONE1")) { is(r, K_DUMPDONE, "|complete|", "\"Finished\" marker of a PS5 tool", "\"PS5DONE1\" at offset 0"); DET("Not a package, only a note that a copy or dump finished.\n"); return; }
  if (M("MZ") && n >= 64) {
    uint32_t pe = le32(h + 60);
    if (pe + 4 <= n && !memcmp(h + pe, "PE\0\0", 4)) { is(r, K_EXE, "|exe|dll|sys|", "Windows program or library", "\"MZ\" and \"PE\""); return; }
  }
  if (n >= 512 && tar_ok(h)) {
    char f[104]; clean(f, sizeof f, h, 100);
    is(r, K_TAR, "|tar|", "tar archive", "a valid tar header%s", !memcmp(h + 257, "ustar", 5) ? ", \"ustar\" at offset 257" : "");
    DET("First entry: %s\n", f); r->inner |= name_bits(f); inner_text(r); return;
  }
  /* these have nothing at offset 0 */
  if (rd(s, 65536, sb, sizeof sb) == sizeof sb && le32(sb + 1372) == 0x19540119) { do_ufs2(s, sb, r); return; }
  if (rd(s, 8192, sb, sizeof sb) == sizeof sb && le32(sb + 1372) == 0x00011954) { is(r, K_UFS1, "|ufs|img|", "UFS1 disk image", "UFS1 magic at offset 9564"); WARN("ShadowMount+ wants UFS2 (.ffpkg), not UFS1.\n"); return; }
  if (rd(s, 0x8001, x, 5) == 5 && !memcmp(x, "CD001", 5)) { is(r, K_ISO, "|iso|", "Disc image (ISO)", "\"CD001\" at offset 32769"); return; }
  if (n >= 520 && !memcmp(h + 512, "EFI PART", 8)) { is(r, K_DISK, "|img|bin|", "Whole-disk image with a partition table (GPT)", "\"EFI PART\" at offset 512"); WARN("ShadowMount+ wants the bare file system, not a whole disk.\n"); return; }
  if (n >= 512 && h[510] == 0x55 && h[511] == 0xaa) {
    is(r, K_DISK, "|img|bin|", "Disk or boot image (not exFAT)", "55 AA at offset 510");
    WARN("ShadowMount+ wants the bare exFAT or UFS2 file system.\n"); return;
  }
  if (is_text(h, n)) { do_text(s, h, n, r); return; }

  size_t nz = 0; unsigned char seen[256] = {0}; int distinct = 0;
  for (size_t i = 0; i < n; i++) { if (h[i]) nz++; if (!seen[h[i]]) { seen[h[i]] = 1; distinct++; } }
  if (!nz) { is(r, K_ZEROS, "", "Starts with zeros only", "the first %u bytes are all 0, and no UFS2 superblock at 64 KB", (unsigned)n); WARN("Either not a known image, or the download only reserved the space and is not complete.\n"); return; }
  if (ends(l, ".ucp")) {
    is(r, K_UCP_NAME, "", "Trophy / activity data (UCP), going by the name", "no public description of a UCP header is known, so this rests on the name; the first bytes are in launch.log");
    r->by_name = 1; return;
  }
  is(r, K_UNKNOWN, "", "Unknown type", "no known signature");
  if (ends(l, ".bin")) DET("A raw .bin payload has no header, so it cannot be proved. Only run it if you know where it is from.\n");
  if (n >= 4096 && distinct >= 250) DET("The bytes look random: encrypted, compressed, or a later part of a split file.\n");
}

int detect_path(const char *path, result_t *r) {
  struct stat st; src_t s; uint8_t *h;
  memset(r, 0, sizeof *r);
  if (stat(path, &st)) return errno;
  if (S_ISDIR(st.st_mode)) {
    char p[1100]; struct stat a, b;
    snprintf(p, sizeof p, "%s/eboot.bin", path); int e = !stat(p, &a);
    snprintf(p, sizeof p, "%s/sce_sys/param.json", path); int j = !stat(p, &b);
    snprintf(p, sizeof p, "%s/sce_sys/param.sfo", path); int f = !stat(p, &b);
    if (e && (j || f)) is(r, K_FOLDER_APP, "", j ? "Unpacked PS5 app or game dump (folder)" : "Unpacked PS4 app or game dump (folder)", "eboot.bin and sce_sys/%s are in it", j ? "param.json" : "param.sfo");
    else is(r, K_FOLDER, "", "Folder", "a directory");
    return 0;
  }
  if (!S_ISREG(st.st_mode)) return EINVAL; /* never open a device */
  r->size = (uint64_t)st.st_size;
  if (!r->size) { is(r, K_EMPTY, "", "Empty file", "0 bytes"); WARN("The file holds nothing: copy or download it again.\n"); return 0; }
  if ((s.fd = open(path, OPEN_FLAGS)) < 0) return errno ? errno : EIO;
  g_files++;
  s.size = r->size; s.path = path;
  if (!(h = mem_new(HEAD + 1))) { shut(s.fd); return ENOMEM; }
  size_t n = rd(&s, 0, h, HEAD);
  if (!n) { mem_free(h); shut(s.fd); return EIO; }
  for (size_t i = 0; i < n && i < 64; i++) snprintf(r->first + i * 3, 4, "%02X ", h[i]);
  identify(&s, h, n, r);
  mem_free(h); shut(s.fd);
  return 0;
}
