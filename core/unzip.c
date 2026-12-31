/* A small unzip: the biggest file of a .zip, stored or deflated (RFC 1951). */
#include <stddef.h>
#include <string.h>
#include "unzip.h"
typedef struct { const uint8_t *in, *end; uint8_t *out; uint32_t n, max; uint32_t bits; int nb, bad; } inf_t;
typedef struct { uint16_t count[16], sym[288]; } huff_t;
static unsigned bits(inf_t *s, int n)
{
    while (s->nb < n) { if (s->in >= s->end) { s->bad = 1; return 0; } s->bits |= (uint32_t)*s->in++ << s->nb; s->nb += 8; }
    const unsigned v = s->bits & ((1u << n) - 1); s->bits >>= n; s->nb -= n; return v;
}
static void build(huff_t *h, const uint8_t *len, int n)
{
    uint16_t offs[16]; memset(h->count, 0, sizeof h->count); for (int i = 0; i < n; i++) h->count[len[i]]++;
    h->count[0] = 0; offs[1] = 0; for (int i = 1; i < 15; i++) offs[i + 1] = (uint16_t)(offs[i] + h->count[i]);
    for (int i = 0; i < n; i++) if (len[i]) h->sym[offs[len[i]]++] = (uint16_t)i;
}
static int decode(inf_t *s, const huff_t *h)
{
    int code = 0, first = 0, index = 0;
    for (int l = 1; l <= 15; l++) { code |= (int)bits(s, 1); if (s->bad) return -1; const int c = h->count[l]; if (code - c < first) return h->sym[index + code - first]; index += c; first = (first + c) << 1; code <<= 1; }
    s->bad = 1; return -1;
}
static void codes(inf_t *s, const huff_t *hl, const huff_t *hd)
{
    static const uint16_t lb[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258}, db[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const uint8_t lx[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0}, dx[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    for (;;)
    {
        int c = decode(s, hl); if (s->bad || c == 256) return;
        if (c < 256) { if (s->n >= s->max) { s->bad = 1; return; } s->out[s->n++] = (uint8_t)c; continue; }
        if ((c -= 257) >= 29) { s->bad = 1; return; }
        uint32_t l = lb[c] + bits(s, lx[c]); c = decode(s, hd); if (s->bad || c >= 30) { s->bad = 1; return; }
        const uint32_t d = db[c] + bits(s, dx[c]); if (s->bad || d > s->n || s->n + l > s->max) { s->bad = 1; return; }
        while (l--) { s->out[s->n] = s->out[s->n - d]; s->n++; }
    }
}
static int inflate(const uint8_t *in, uint32_t size, uint8_t *out, uint32_t max)
{
    static huff_t hl, hd; static uint8_t len[320]; inf_t s = {in, in + size, out, 0, max, 0, 0, 0}; int last;
    do
    {
        last = (int)bits(&s, 1); const int type = (int)bits(&s, 2);
        if (type == 0)
        {
            s.bits = 0; s.nb = 0; if (s.end - s.in < 4) return 0; const uint32_t n = (uint32_t)(s.in[0] | s.in[1] << 8); s.in += 4;
            if ((uint32_t)(s.end - s.in) < n || s.n + n > max) return 0; memcpy(out + s.n, s.in, n); s.in += n; s.n += n;
        }
        else if (type == 1) { memset(len, 8, 144); memset(len + 144, 9, 112); memset(len + 256, 7, 24); memset(len + 280, 8, 8); build(&hl, len, 288); memset(len, 5, 30); build(&hd, len, 30); codes(&s, &hl, &hd); }
        else if (type == 2)
        {
            static const uint8_t ord[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
            const int nl = (int)bits(&s, 5) + 257, nd = (int)bits(&s, 5) + 1, nc = (int)bits(&s, 4) + 4; if (nl > 286 || nd > 30) return 0;
            memset(len, 0, 19); for (int i = 0; i < nc; i++) len[ord[i]] = (uint8_t)bits(&s, 3); build(&hl, len, 19);
            for (int i = 0; i < nl + nd;)
            {
                const int c = decode(&s, &hl); if (s.bad) return 0; if (c < 16) { len[i++] = (uint8_t)c; continue; }
                int v = 0, r; if (c == 16) { if (!i) return 0; v = len[i - 1]; r = 3 + (int)bits(&s, 2); } else if (c == 17) r = 3 + (int)bits(&s, 3); else r = 11 + (int)bits(&s, 7);
                if (i + r > nl + nd) return 0; while (r--) len[i++] = (uint8_t)v;
            }
            build(&hl, len, nl); build(&hd, len + nl, nd); codes(&s, &hl, &hd);
        }
        else return 0;
    } while (!last && !s.bad);
    return !s.bad && s.n == max;
}
static uint32_t r2(const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8); }
static uint32_t r4(const uint8_t *p) { return r2(p) | r2(p + 2) << 16; }
uint8_t *hc_unzip(void *(*alloc)(uint32_t), void (*release)(void *), const uint8_t *z, uint32_t size, uint32_t *out)
{
    if (size < 22 || r4(z) != 0x04034b50) return NULL;
    uint32_t e = size - 22; while (r4(z + e) != 0x06054b50) if (!e-- || size - e > 65600) return NULL;
    uint32_t at = r4(z + e + 16), best = 0, big = 0;
    for (int n = (int)r2(z + e + 10); n > 0 && at + 46 <= size && r4(z + at) == 0x02014b50; n--) { const uint32_t u = r4(z + at + 24); if (u > big) { big = u; best = at; } at += 46 + r2(z + at + 28) + r2(z + at + 30) + r2(z + at + 32); }
    if (!big || big > 0x400000) return NULL;
    const uint8_t *c = z + best; const uint32_t cs = r4(c + 20), lo = r4(c + 42); if (lo + 30 > size) return NULL;
    const uint32_t d = lo + 30 + r2(z + lo + 26) + r2(z + lo + 28); if (d > size || cs > size - d) return NULL;
    uint8_t *o = (uint8_t *)alloc(big); if (!o) return NULL;
    const uint32_t m = r2(c + 10); int ok = 0; if (m == 0 && cs == big) { memcpy(o, z + d, big); ok = 1; } else if (m == 8) ok = inflate(z + d, cs, o, big);
    if (!ok) { release(o); return NULL; } *out = big; return o;
}
