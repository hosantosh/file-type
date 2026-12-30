/* Small inflate: only the first bytes of a stream, to see what a .gz holds. GPLv3 or later. */
#include "detect.h"
#include <string.h>

typedef struct { const uint8_t *in; size_t n, pos; uint32_t buf; int cnt; int bad; } bits_t;
typedef struct { uint16_t count[16], sym[288]; } huff_t;

static int bits(bits_t *b, int need) {
  while (b->cnt < need) {
    if (b->pos >= b->n) { b->bad = 1; return 0; }
    b->buf |= (uint32_t)b->in[b->pos++] << b->cnt;
    b->cnt += 8;
  }
  int v = (int)(b->buf & ((1u << need) - 1));
  b->buf >>= need; b->cnt -= need;
  return v;
}

static int build(huff_t *h, const uint8_t *len, int n) {
  uint16_t offs[16]; int left = 1;
  memset(h->count, 0, sizeof h->count);
  for (int i = 0; i < n; i++) h->count[len[i]]++;
  if (h->count[0] == n) return 0;
  for (int i = 1; i < 16; i++) { left = left * 2 - h->count[i]; if (left < 0) return -1; }
  offs[1] = 0;
  for (int i = 1; i < 15; i++) offs[i + 1] = offs[i] + h->count[i];
  for (int i = 0; i < n; i++) if (len[i]) h->sym[offs[len[i]]++] = (uint16_t)i;
  return 0;
}

static int decode(bits_t *b, const huff_t *h) {
  int code = 0, first = 0, index = 0;
  for (int len = 1; len < 16; len++) {
    code |= bits(b, 1);
    if (b->bad) return -1;
    int count = h->count[len];
    if (code - count < first) return h->sym[index + (code - first)];
    index += count; first = (first + count) << 1; code <<= 1;
  }
  return -1;
}

int inflate_head(const uint8_t *in, size_t insz, uint8_t *out, size_t outsz) {
  static const uint16_t lbase[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
  static const uint8_t lext[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
  static const uint16_t dbase[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
  static const uint8_t dext[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
  static const uint8_t order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
  bits_t b = { in, insz, 0, 0, 0, 0 };
  size_t o = 0; int last;
  do {
    huff_t lh, dh; uint8_t len[320];
    last = bits(&b, 1);
    int type = bits(&b, 2);
    if (b.bad) break;
    if (type == 0) {
      b.buf = 0; b.cnt = 0;
      if (b.pos + 4 > b.n) break;
      size_t n = in[b.pos] | in[b.pos + 1] << 8, nn = in[b.pos + 2] | in[b.pos + 3] << 8;
      if (n != (nn ^ 0xffff)) return -1;
      b.pos += 4;
      while (n-- && o < outsz && b.pos < b.n) out[o++] = in[b.pos++];
      if (o == outsz || b.pos >= b.n) break;
      continue;
    }
    if (type == 3) return -1;
    if (type == 1) {
      int i = 0;
      for (; i < 144; i++) len[i] = 8;
      for (; i < 256; i++) len[i] = 9;
      for (; i < 280; i++) len[i] = 7;
      for (; i < 288; i++) len[i] = 8;
      build(&lh, len, 288);
      memset(len, 5, 30);
      build(&dh, len, 30);
    } else {
      int nl = bits(&b, 5) + 257, nd = bits(&b, 5) + 1, nc = bits(&b, 4) + 4, i;
      if (b.bad) break;
      if (nl > 286 || nd > 30) return -1;
      memset(len, 0, sizeof len);
      for (i = 0; i < nc; i++) len[order[i]] = (uint8_t)bits(&b, 3);
      if (build(&lh, len, 19)) return -1;
      memset(len, 0, sizeof len);
      for (i = 0; i < nl + nd;) {
        int s = decode(&b, &lh), rep, v = 0;
        if (s < 0) return o ? (int)o : -1;
        if (s < 16) { len[i++] = (uint8_t)s; continue; }
        if (s == 16) { if (!i) return -1; v = len[i - 1]; rep = 3 + bits(&b, 2); }
        else if (s == 17) rep = 3 + bits(&b, 3);
        else rep = 11 + bits(&b, 7);
        if (i + rep > nl + nd) return -1;
        while (rep--) len[i++] = (uint8_t)v;
      }
      if (build(&lh, len, nl) || build(&dh, len + nl, nd)) return -1;
    }
    for (;;) {
      int s = decode(&b, &lh);
      if (s < 0) return b.bad && o ? (int)o : -1;
      if (s == 256) break;
      if (s < 256) { if (o == outsz) return (int)o; out[o++] = (uint8_t)s; continue; }
      s -= 257;
      if (s >= 29) return -1;
      int n = lbase[s] + bits(&b, lext[s]);
      int d = decode(&b, &dh);
      if (d < 0 || d >= 30) return b.bad && o ? (int)o : -1;
      size_t dist = dbase[d] + (size_t)bits(&b, dext[d]);
      if (b.bad) return (int)o;
      if (dist > o) return -1;
      while (n--) { if (o == outsz) return (int)o; out[o] = out[o - dist]; o++; }
    }
  } while (!last && o < outsz);
  return (int)o;
}
