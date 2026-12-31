/* An AY-3-8910 as it is played: rendered up to the moment of each write. The
 * registers are in the order of the 8910; an 8914 (Intellivision) puts them in
 * another, and its envelope has a volume of its own in each channel. */
#ifndef HC_AY_H
#define HC_AY_H
#include <stdint.h>
#include <string.h>
#include "gr_port.h"
typedef struct { uint8_t r[16]; uint32_t cnt[3], ncnt, ecnt, rng, frac, step; uint8_t out[3], epos, ehold, einv; int8_t estep; uint8_t v14; int32_t dc; } ay_t;
/* clock: the chip's; a tone of period n has a cycle of 16n of its pulses */
static inline void ay_reset(ay_t *a, uint32_t clock, uint32_t rate) { memset(a, 0, sizeof *a); a->rng = 1; a->r[7] = 0x3f; a->step = (uint32_t)(((uint64_t)clock / 8 << 16) / rate); }
static inline void ay_write(ay_t *a, int r, uint8_t d)
{
    static const uint8_t mk[16] = {0xff, 15, 0xff, 15, 0xff, 15, 31, 0xff, 63, 63, 63, 0xff, 0xff, 15, 0xff, 0xff}; a->r[r & 15] = d & mk[r & 15];
    if (r == 13) { a->epos = 0; a->ecnt = 0; a->ehold = 0; a->einv = d & 4 ? 0 : 1; /* attack: up */ }
}
static inline int ay_env(const ay_t *a) { const int p = a->epos & 31; return (a->einv ? 31 - p : p) >> 1; }
/* adds n mono samples to out, at most 3 * 10900 */
static void GR_HOT(ay_render)(ay_t *a, int32_t *out, int n)
{
    static const uint16_t vol[16] = {0, 110, 164, 240, 340, 500, 700, 1160, 1370, 2200, 3100, 3930, 5160, 6700, 8600, 10900}; /* of a real chip, measured, as in MAME */
    const uint32_t per[3] = {(uint32_t)(a->r[0] | a->r[1] << 8), (uint32_t)(a->r[2] | a->r[3] << 8), (uint32_t)(a->r[4] | a->r[5] << 8)};
    const uint32_t np = (uint32_t)(a->r[6] ? a->r[6] : 1) * 2, ep = (uint32_t)(a->r[11] | a->r[12] << 8); const uint8_t en = a->r[7], sh = a->r[13];
    while (n--)
    {
        int32_t s = 0; int k = 0; a->frac += a->step;
        do
        {
            if (a->frac >= 0x10000) a->frac -= 0x10000; else if (k) break;
            for (int c = 0; c < 3; c++) if (++a->cnt[c] >= per[c]) { a->cnt[c] = 0; a->out[c] ^= 1; }
            if (++a->ncnt >= np) { a->ncnt = 0; a->rng = a->rng >> 1 ^ ((a->rng & 1) ? 0x12000u : 0); }
            if (!a->ehold && ++a->ecnt >= ep) { a->ecnt = 0; if (++a->epos >= 32) { a->epos = 0; if (!(sh & 8)) { a->ehold = 1; a->einv = 0; a->epos = 0; } else { if (sh & 1) { a->ehold = 1; a->epos = 31; if (sh & 2) a->einv ^= 1; } else if (sh & 2) a->einv ^= 1; } } }
            const int e = ay_env(a), nb = a->rng & 1;
            for (int c = 0; c < 3; c++) if ((a->out[c] | (en >> c & 1)) & (nb | (en >> (3 + c) & 1)))
            {
                const uint8_t v = a->r[8 + c];
                if (a->v14) { const int q = v >> 4 & 3; s += vol[q ? e >> (3 - q) : v & 15]; } else s += vol[v & 16 ? e : v & 15];
            }
            k++;
        } while (a->frac >= 0x10000);
        s /= k; a->dc += (s * 256 - a->dc) >> 9; *out++ += s - (a->dc >> 8);
    }
}
#endif
