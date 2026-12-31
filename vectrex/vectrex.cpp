/* The GCE Vectrex: a 6809, a 6522 whose outputs steer the beam through two
 * integrators, and an AY-3-8912. The model of the analogue part is the one of
 * Valavan Manohararajah's vecx; here the time passes from one change of a
 * signal to the next instead of cycle by cycle. The console's own ROM is read
 * from /BIOS/vectrex.rom of the card. */
#include <initializer_list>
#include <string.h>
#include "../core/machine.h"
#include "../core/gr_port.h"
extern "C" {
#include "../core/ay.h"
}
#include "m6809.h"
extern "C" {
extern const char hc_name[] = "pico-Vectrex", hc_extensions[] = ".vec .bin .gam .zip";
}
static const hc_host_t *H; static uint32_t pads[2]; static uint8_t rows_[1];
static uint8_t bios[8192], ram[1024]; static uint8_t *cart; static uint32_t cartsize; static bool have_bios;
static m6809_cpu cpu; static ay_t ay;
enum { MX = 35000, MY = 43500, IDLE = 1 << 28, FRAME = 30000 };

static struct
{
    /* the 6522 */
    uint8_t orb, ora, ddrb, ddra, t1ll, t1lh, t2ll, sr, acr, pcr, ifr, ier;
    int32_t t1, t2; uint8_t t1on, t2on, pb7, ca2, cb2h, cb2s; int32_t srb, srt; /* bits still to go, and cycles to the next one */
    /* the analogue part */
    int32_t x, y; int16_t xsh, ysh, rsh, zsh, dac; uint8_t cmp, sel;
    /* the beam while it is on */
    uint8_t on, z; int32_t x0, y0; int16_t dx, dy;
    uint32_t now, lastcal; uint8_t bank;
} V;

/* --- the vectors ------------------------------------------------------------------------------------------- */
typedef struct { int16_t x0, y0, x1, y1; uint8_t z; } line_t; /* in 1/64 of a pixel of the picture */
enum { MAXLINES = 3000, PW = 193, PH = 240, PX = (320 - PW) / 2 };
static line_t *list[2]; static int count[2], cur, shown; static uint32_t began;
static uint8_t pic[PH][PW];
static void add(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t z)
{
    if (count[cur] >= MAXLINES) return; line_t *l = &list[cur][count[cur]++];
    l->x0 = (int16_t)(x0 * (PW * 64) / MX); l->y0 = (int16_t)(y0 * (PH * 32) / (MY / 2)); l->x1 = (int16_t)(x1 * (PW * 64) / MX); l->y1 = (int16_t)(y1 * (PH * 32) / (MY / 2)); l->z = z;
}
static void turn(void) { cur ^= 1; shown = 1; count[cur] = 0; began = V.now; } /* the other list is a whole picture */
static inline bool inside(int32_t x, int32_t y) { return x >= 0 && x < MX && y >= 0 && y < MY; }
static void beam_off(void) { if (V.on) { V.on = 0; add(V.x0, V.y0, V.x, V.y, V.z); } }
/* k cycles with every signal as it is */
static void GR_HOT(beam)(int k)
{
    const int blank = (V.acr & 0x10) ? V.cb2s : V.cb2h; int32_t dx = 0, dy = 0;
    if (!V.ca2) { beam_off(); /* to the middle */ if (blank && V.zsh > 0) { add(MX / 2, MY / 2, MX / 2, MY / 2, (uint8_t)V.zsh); } V.x = MX / 2; V.y = MY / 2; return; }
    if (!((V.acr & 0x80) ? V.pb7 : V.orb & 0x80)) { dx = V.xsh - V.rsh; dy = V.rsh - V.ysh; }
    const uint8_t z = (uint8_t)(blank && V.zsh > 0 ? V.zsh : 0);
    if (V.on && (!z || z != V.z || dx != V.dx || dy != V.dy)) beam_off();
    if (z && !V.on && inside(V.x, V.y)) { V.on = 1; V.z = z; V.x0 = V.x; V.y0 = V.y; V.dx = (int16_t)dx; V.dy = (int16_t)dy; }
    const int32_t nx = V.x + dx * k, ny = V.y + dy * k;
    if (V.on && !inside(nx, ny))
    { /* it leaves the picture: cut it there */
        int n = k; if (dx > 0) { const int m = (MX - 1 - V.x) / dx; if (m < n) n = m; } else if (dx < 0) { const int m = V.x / -dx; if (m < n) n = m; } if (dy > 0) { const int m = (MY - 1 - V.y) / dy; if (m < n) n = m; } else if (dy < 0) { const int m = V.y / -dy; if (m < n) n = m; }
        V.x += dx * n; V.y += dy * n; beam_off();
    }
    V.x = nx; V.y = ny;
}

/* --- the 6522, up to the cycle where the CPU is --------------------------------------------------------------- */
static int next_event(void) /* the cycles to the next change by itself */
{
    int n = IDLE; if (V.t1on && V.t1 + 1 < n) n = V.t1 + 1; if (V.t2on && !(V.acr & 0x20) && V.t2 + 1 < n) n = V.t2 + 1; if (V.srb && V.srt < n) n = V.srt; return n < 1 ? 1 : n;
}
static void GR_HOT(pass)(int n)
{
    while (n > 0)
    {
        int k = next_event(); if (k > n) k = n; beam(k); n -= k; V.now += (uint32_t)k;
        if (V.t1on && (V.t1 -= k) < 0) { V.ifr |= 0x40; if (V.acr & 0x40) { V.pb7 ^= 0x80; V.t1 = V.t1lh << 8 | V.t1ll; } else { V.pb7 = 0x80; V.t1on = 0; } }
        else if (!V.t1on) V.t1 -= k;
        if (!(V.acr & 0x20)) { V.t2 -= k; if (V.t2on && V.t2 < 0) { V.ifr |= 0x20; V.t2on = 0; } }
        if (V.srb && (V.srt -= k) <= 0)
        {
            if ((V.acr & 0x1c) == 0x18 || (V.acr & 0x1c) == 0x14 || (V.acr & 0x1c) == 0x10) { V.cb2s = V.sr >> 7; V.sr = (uint8_t)(V.sr << 1 | V.cb2s); } else V.sr = (uint8_t)(V.sr << 1);
            V.srt = V.acr & 8 ? 2 : 2 * (V.t2ll + 2); if (!--V.srb) V.ifr |= 4;
        }
    }
}
static uint32_t sliceend; static int32_t *mix; static int done, target; static uint32_t fstart;
static inline void catchup(void) { pass((int)(sliceend - (uint32_t)cpu.m_icount - V.now)); }
static void sync(void)
{
    int n = (int)((int64_t)(V.now - fstart) * target / FRAME); if (n > target) n = target; if (n <= done) return;
    ay_render(&ay, mix + done, n - done); if (V.dac) for (int i = done; i < n; i++) mix[i] += V.dac * 100; done = n;
}
static void irq(void) { cpu.set_input(M6809_IRQ_LINE, V.ifr & V.ier & 0x7f ? 1 : 0); }
static uint8_t buttons(void)
{
    uint8_t b = 0; static const uint8_t m[4] = {8, 4, 2, 1}; static const uint32_t p[4] = {HC_A, HC_B, HC_X, HC_Y};
    for (int i = 0; i < 4; i++) { if (pads[0] & p[i]) b |= m[i]; if (pads[1] & p[i]) b |= (uint8_t)(m[i] << 4); } return (uint8_t)~(b | (rows_[0] & 15));
}
static void psg(void)
{
    if (V.orb & 0x10) { if (V.orb & 8) { if (!(V.ora & 0xf0)) V.sel = V.ora & 15; } else if (V.sel != 14) { sync(); ay_write(&ay, V.sel, V.ora); } }
}
static void analog(void)
{
    static const int8_t push[3] = {64, 100, 127}; const int e = push[hc_optval[1]]; int j = 0;
    const uint32_t p = pads[V.orb >> 2 & 1]; if (V.orb & 2) j = (p & HC_UP ? e : 0) - (p & HC_DOWN ? e : 0); else j = (p & HC_RIGHT ? e : 0) - (p & HC_LEFT ? e : 0);
    V.xsh = (int8_t)V.ora;
    if (!(V.orb & 1)) switch (V.orb >> 1 & 3) { case 0: V.ysh = V.xsh; break; case 1: V.rsh = V.xsh; break; case 2: V.zsh = V.xsh > 0 ? V.xsh : 0; break; default: if (V.dac != V.xsh) { sync(); V.dac = V.xsh; } break; }
    V.cmp = j > V.xsh ? 0x20 : 0;
}
static void pages(void)
{
    const uint32_t b = cartsize > 32768 && (V.orb & 0x40 || !(V.ddrb & 0x40)) ? 32768 : 0;
    for (int p = 0; p < 128; p++) cpu.mem.rd[p] = b + p * 256u + 256 <= cartsize ? cart + b + p * 256 : NULL;
}
static uint8_t GR_HOT(io_r)(void *, uint16_t a)
{
    if (a < 0x8000) return a < cartsize ? cart[a] : 1; /* the last piece of an odd cartridge */
    if ((a & 0xf000) != 0xd000) return 0xff; catchup();
    cpu.spin_floor(cpu.m_icount - next_event() + 8);
    switch (a & 15)
    {
    case 0: return V.acr & 0x80 ? (V.orb & 0x5f) | V.pb7 | V.cmp : (V.orb & 0xdf) | V.cmp;
    case 1: if ((V.pcr & 0x0e) == 8) V.ca2 = 0; /* and as 15 */ [[fallthrough]];
    case 15: if ((V.orb & 0x18) == 8) return V.sel == 14 ? buttons() : ay.r[V.sel]; return V.ora;
    case 2: return V.ddrb; case 3: return V.ddra;
    case 4: V.ifr &= 0xbf; irq(); cpu.spin_floor(cpu.m_icount); return (uint8_t)V.t1; case 5: cpu.spin_floor(cpu.m_icount); return (uint8_t)(V.t1 >> 8); case 6: return V.t1ll; case 7: return V.t1lh;
    case 8: V.ifr &= 0xdf; irq(); cpu.spin_floor(cpu.m_icount); return (uint8_t)V.t2; case 9: cpu.spin_floor(cpu.m_icount); return (uint8_t)(V.t2 >> 8);
    case 10: V.ifr &= 0xfb; V.srb = 8; V.srt = 2; irq(); return V.sr; case 11: return V.acr; case 12: return V.pcr;
    case 13: return (uint8_t)(V.ifr | (V.ifr & V.ier & 0x7f ? 0x80 : 0)); default: return V.ier | 0x80;
    }
}
static void GR_HOT(io_w)(void *, uint16_t a, uint8_t d)
{
    cpu.spin_break(); if ((a & 0xf800) == 0xc800) { ram[a & 0x3ff] = d; return; }
    if ((a & 0xf000) != 0xd000) return; catchup();
    switch (a & 15)
    {
    case 0: { const uint8_t o = V.orb; V.orb = d; psg(); analog(); if ((V.pcr & 0xe0) == 0x80) V.cb2h = 0; if (cartsize > 32768 && (o ^ d) & 0x40) pages(); break; }
    case 1: if ((V.pcr & 0x0e) == 8) V.ca2 = 0; [[fallthrough]];
    case 15: V.ora = d; psg(); analog(); break;
    case 2: V.ddrb = d; if (cartsize > 32768) pages(); break; case 3: V.ddra = d; break;
    case 4: case 6: V.t1ll = d; break; case 7: V.t1lh = d; break;
    case 5: V.t1lh = d; V.t1 = d << 8 | V.t1ll; V.ifr &= 0xbf; V.t1on = 1; V.pb7 = 0; irq(); break;
    case 8: V.t2ll = d; break;
    case 9:
        V.t2 = d << 8 | V.t2ll; V.ifr &= 0xdf; V.t2on = 1; irq();
        if (V.now - began >= 12000 && V.t2 >= 6000) { beam_off(); V.lastcal = V.now; turn(); } /* the program begins another picture */
        break;
    case 10: V.sr = d; V.ifr &= 0xfb; V.srb = 8; V.srt = 2; irq(); break;
    case 11: V.acr = d; break;
    case 12: V.pcr = d; V.ca2 = (d & 0x0e) != 0x0c; V.cb2h = (d & 0xe0) != 0xc0; break;
    case 13: V.ifr &= (uint8_t)~(d & 0x7f); irq(); break;
    default: if (d & 0x80) V.ier |= d & 0x7f; else V.ier &= (uint8_t)~(d & 0x7f); irq(); break;
    }
}

/* --- drawing ------------------------------------------------------------------------------------------------ */
static uint8_t bright[128]; static uint16_t pal[256];
static inline void dot(int x, int y, unsigned v) { if ((unsigned)x < PW && (unsigned)y < PH) { uint8_t &p = pic[y][x]; v += p; p = (uint8_t)(v > 255 ? 255 : v); } }
/* The beam is a pixel wide and 0.6 longer than its line; the pixels at the ends take their part. */
static void GR_HOT(draw_line)(const line_t &l)
{
    const unsigned b = bright[l.z & 127]; int a0 = l.x0, c0 = l.y0 - 32, a1 = l.x1, c1 = l.y1 - 32; int ax = a1 > a0 ? a1 - a0 : a0 - a1, ay_ = c1 > c0 ? c1 - c0 : c0 - c1; const bool up = ay_ > ax;
    if (up) { a0 = l.y0; a1 = l.y1; c0 = l.x0 - 32; c1 = l.x1 - 32; ax = ay_; }
    if (a0 > a1) { int t = a0; a0 = a1; a1 = t; t = c0; c0 = c1; c1 = t; }
    const int32_t g = ax ? ((int32_t)(c1 - c0) << 16) / ax : 0; const int s = a0 - 20, e = a1 + 20, last = (e - 1) >> 6; int i = s >> 6; int32_t c = (c0 << 10) + (int32_t)(((int64_t)g * ((i << 6) + 32 - a0)) >> 6);
    if (i == last || ax < 24) c = (c0 + c1) << 9; /* short: at its height */
    for (; i <= last; i++, c += g)
    {
        const int p0 = i << 6, w = (e < p0 + 64 ? e : p0 + 64) - (s > p0 ? s : p0); const unsigned v = b * (unsigned)w >> 6, f = c >> 10 & 63; const int q = c >> 16;
        if (up) { dot(q, i, v * (64 - f) >> 6); if (f) dot(q + 1, i, v * f >> 6); } else { dot(i, q, v * (64 - f) >> 6); if (f) dot(i, q + 1, v * f >> 6); }
    }
}
static int colour_ = -1;
static void colours(void)
{
    static const uint8_t c[4][3] = {{235, 245, 255}, {90, 255, 110}, {90, 170, 255}, {255, 190, 70}}; const int k = hc_optval[0]; if (k == colour_) return; colour_ = k;
    for (int i = 0; i < 256; i++) { const int w = i > 200 ? (i - 200) * 2 : 0; int v[3]; for (int q = 0; q < 3; q++) { v[q] = c[k][q] * i / 220 + w; if (v[q] > 255) v[q] = 255; } pal[i] = H->rgb((uint8_t)v[0], (uint8_t)v[1], (uint8_t)v[2]); }
}
static void GR_HOT(picture)(void)
{
    colours(); memset(pic, 0, sizeof pic); const int k = shown ? cur ^ 1 : cur; for (int i = 0; i < count[k]; i++) draw_line(list[k][i]);
    for (int y = 0; y < PH; y++) { uint16_t *d = H->line(y); memset(d, 0, PX * 2); d += PX; const uint8_t *s = pic[y]; for (int x = 0; x < PW; x++) d[x] = pal[s[x]]; memset(d + PW, 0, (320 - PX - PW) * 2); }
}

/* --- what main.cpp calls ------------------------------------------------------------------------------------- */
extern "C" {
const hc_key_t hc_keylist[] = {{"Button 1", 0, 0, 0x1e}, {"Button 2", 0, 1, 0x1f}, {"Button 3", 0, 2, 0x20}, {"Button 4", 0, 3, 0x21}, {"Reset", 0, 4, 0x3c}};
const int hc_nkeys = 5; const uint8_t hc_hid_shift = 0xff, hc_hid_ctrl = 0xff, hc_hid_graph = 0xff; const uint8_t hc_osk[] = {0, 1, 2, 3, 0xff, 4, 0xff, 0xfe}, hc_osk_shift = 0xfd;
static const char *const n_col[] = {"White", "Green", "Blue", "Amber"}, *const n_stick[] = {"Slow", "Normal", "Full"};
const hc_option_t hc_options[] = {{"Colour", "The colour of the vectors", 4, n_col, 0, 0}, {"Stick", "How far the pad pushes the analogue stick", 3, n_stick, 2, 0}}; const int hc_noptions = 2; int hc_optval[2] = {0, 2};
void hc_init(const hc_host_t *h) { static hc_host_t k; k = *h; H = &k; cpu.start(); for (int i = 0; i < 128; i++) { const int v = 40 + i * 5 / 2; bright[i] = (uint8_t)(i ? v > 255 ? 255 : v : 0); } }
void hc_reset(void)
{
    memset(&V, 0, sizeof V); V.ca2 = V.cb2h = 1; V.pb7 = 0x80; V.x = MX / 2; V.y = MY / 2; V.t1 = V.t2 = 0xffff; count[0] = count[1] = cur = shown = 0; began = 0; sliceend = fstart = 0; ay_reset(&ay, 1500000, HC_SAMPLERATE);
    for (int i = 0; i < 1024; i++) ram[i] = (uint8_t)(i * 37 ^ i >> 3); /* the BIOS looks whether it was on already */
    memset(&cpu.mem, 0, sizeof cpu.mem); cpu.mem.read = io_r; cpu.mem.write = io_w; pages(); for (int p = 0; p < 8; p++) { cpu.mem.rd[0xc8 + p] = cpu.mem.wr[0xc8 + p] = ram + (p & 3) * 256; } for (int p = 0; p < 32; p++) cpu.mem.rd[0xe0 + p] = bios + p * 256;
    cpu.m_icount = 0; cpu.reset();
}
void hc_stop(void) { for (int i = 0; i < 2; i++) { if (list[i]) H->free(list[i]); list[i] = NULL; } }
const char *hc_start(const char *, uint8_t *data, uint32_t size)
{
    hc_stop(); if (size > 65536 || size < 256) return "Not a Vectrex cartridge"; cart = data; cartsize = size;
    if (!have_bios) for (const char *n : {"/BIOS/vectrex.rom", "/BIOS/exec_rom.bin", "/BIOS/vectrex.bin"}) { uint32_t s = 0; uint8_t *b = H->load(n, &s); if (b && s == 8192) { memcpy(bios, b, 8192); have_bios = true; } if (b) H->free(b); if (have_bios) break; }
    if (!have_bios) return "The console's own ROM is missing: vectrex.rom (8 KB) in /BIOS";
    for (int i = 0; i < 2; i++) if (!(list[i] = (line_t *)H->alloc(MAXLINES * sizeof(line_t)))) return "Not enough memory";
    hc_reset(); return NULL;
}
int hc_fps(void) { return 50; }
int GR_HOT(hc_frame)(int draw, int16_t *audio)
{
    static int32_t m[HC_MAX_SAMPLES]; static bool held; mix = m; target = HC_SAMPLERATE / 50; done = 0; memset(m, 0, sizeof m);
    if (rows_[0] & 16) { if (!held) hc_reset(); held = true; } else held = false;
    fstart = V.now; const uint32_t end = fstart + FRAME;
    while ((int32_t)(end - V.now) > 0)
    {
        int n = (int)(end - V.now); if (V.ier & 0x7f) { const int e = next_event(); if (e < n) n = e; } if (n < 1) n = 1;
        /* m_icount cycles are left of the slice, always: sliceend - m_icount is now */
        const int over = cpu.m_icount; sliceend = V.now + (uint32_t)n; (void)over; cpu.m_icount = 0; cpu.run(n); catchup(); irq();
    }
    if (V.now - began > 100000) { beam_off(); turn(); } /* one that does not use the timer */
    if (draw) picture(); done = done; { const uint32_t t = V.now; V.now = end + 1000; sync(); V.now = t; }
    for (int i = 0; i < target; i++) { int32_t s = m[i] * 7 / 8; s = s > 32767 ? 32767 : s < -32768 ? -32768 : s; audio[2 * i] = audio[2 * i + 1] = (int16_t)s; }
    return target;
}
void hc_canvas(int *w, int *h) { *w = 320; *h = 240; }
void hc_keys(const uint8_t r[16]) { rows_[0] = r[0]; }
void hc_pads(uint32_t a, uint32_t b) { pads[0] = a; pads[1] = b; }
int hc_typing(void) { return 0; } int hc_disk_dirty(void) { return 0; } void hc_disk_clean(void) {} const uint8_t *hc_disk(uint32_t *n) { *n = 0; return NULL; }
const char *hc_insert(uint8_t *, uint32_t) { return "No drive"; } int hc_disk_led(void) { return 0; } uint8_t *hc_battery(uint32_t *n) { *n = 0; return NULL; }
int hc_state(hc_state_fn fn, void *ctx, int loading)
{
    m6809_mem keep = cpu.mem; const int ok = fn(ctx, &V, sizeof V) && fn(ctx, ram, sizeof ram) && fn(ctx, &ay, sizeof ay) && fn(ctx, (void *)&cpu, sizeof cpu);
    cpu.mem = keep; if (loading) { count[0] = count[1] = shown = 0; began = V.now; pages(); } return ok;
}
}
