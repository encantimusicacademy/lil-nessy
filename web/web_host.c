/* SPDX-License-Identifier: GPL-3.0-only */
/* Lil Nessy in a browser: a fake FM-1 without a C library, for WebAssembly (web/build.sh). platform.c includes this
 * file instead of the hardware when LILNESSY_WEB is set; it is tests/host.c with the files taken out and a few exports
 * for the page (web/page.html): keys, buttons and encoders in, the screen, the lights and the sound out.
 *
 * The page calls web_render(n) from its audio callback. Making sound is what moves the fake FM-1's time on: each
 * pass of the app's main loop is one millisecond, and every 256 frames the audio interrupt's code runs. */
#include <stdint.h>
#include <stddef.h>

#define WEB_EXPORT(name) __attribute__((export_name(#name), used))

void *memset(void *d, int c, size_t n) { uint8_t *p = d; while (n--) *p++ = (uint8_t)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { uint8_t *p = d; const uint8_t *q = s; while (n--) *p++ = *q++; return d; }
void *memmove(void *d, const void *s, size_t n)
{
    uint8_t *p = d; const uint8_t *q = s;
    if (p < q) while (n--) *p++ = *q++;
    else while (n--) p[n] = q[n];
    return d;
}
int memcmp(const void *a, const void *b, size_t n)
{
    const uint8_t *p = a, *q = b;
    for (; n--; p++, q++) if (*p != *q) return *p - *q;
    return 0;
}

#ifndef APP_NAME
#define APP_NAME "LIL NESSY"
#endif
#ifndef APP_VER
#define APP_VER "0.0"
#endif
#define FS 44100u
#define HALF_FRAMES 256u
#define HOST_NENC 7

static volatile uint32_t fm1_ms;
static struct { uint32_t notes, buttons; } fm1_in;
static uint32_t host_edges, host_rel;
static uint32_t fm1_input_edges(uint32_t *released)
{
    uint32_t b = host_edges;
    host_edges = 0;
    *released = host_rel;
    host_rel = 0;
    return b;
}
static uint32_t fm1_input_note_edges(void) { return 0; }
static int32_t host_enc[HOST_NENC];
static int32_t fm1_enc_take(uint32_t e) { int32_t v = host_enc[e % HOST_NENC]; host_enc[e % HOST_NENC] = 0; return v; }
static uint64_t host_leds, host_glow;           /* bit id: 0..13 buttons, 14..40 keys */
static void fm1_irq_off(void) {}
static void fm1_irq_on(void) {}
static void fm1_led_key(uint32_t id, int on) { if (on) host_leds |= (uint64_t)1 << id; else host_leds &= ~((uint64_t)1 << id); }
static void fm1_led_key_glow(uint32_t id, int on) { if (on) host_glow |= (uint64_t)1 << id; else host_glow &= ~((uint64_t)1 << id); }

/* the screen: 240 x 240 RGB565 */
static uint16_t fb[240 * 240];
static uint32_t fb_gen;
static void lcd_sync(void) {}
static void lcd_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, j;
    for (j = y; j < y + h && j < 240u; j++)
        for (i = x; i < x + w && i < 240u; i++)
            fb[j * 240u + i] = c;
    fb_gen++;
}
static void lcd_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *px)
{
    uint32_t i, j;
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            if (x + i < 240u && y + j < 240u) {
                uint16_t c = px[j * w + i];
                fb[(y + j) * 240u + x + i] = (uint16_t)(c >> 8 | c << 8);
            }
    fb_gen++;
}
#ifndef CV_MAX
#define CV_MAX (240u * 64u)
#endif
#include "gfx.c"

/* storage: in memory; the page keeps a copy (web_store, web_store_gen) and hands it back at the next visit */
#include "store.h"
#define WEB_STORE_N (2u * (SECTOR_MAX + 4u))    /* the settings, blob 0 (Lil Nessy uses no other) */
static uint8_t host_store[WEB_STORE_N];
static uint32_t store_gen;
static int host_load(uint8_t *a, uint32_t max, void *p, uint32_t n)
{
    if (!a[0] || n > max || (uint32_t)(a[1] | a[2] << 8 | a[3] << 16) != n) return -1;
    memcpy(p, a + 4, n);
    return 0;
}
static int host_save(uint8_t *a, uint32_t max, const void *p, uint32_t n)
{
    if (n > max) return -1;
    a[0] = 1; a[1] = (uint8_t)n; a[2] = (uint8_t)(n >> 8); a[3] = (uint8_t)(n >> 16);
    memcpy(a + 4, p, n);
    store_gen++;
    return 0;
}
static int settings_load(void *p, uint32_t n) { return host_load(host_store, SECTOR_MAX, p, n); }
static int settings_save(const void *p, uint32_t n) { return host_save(host_store, SECTOR_MAX, p, n); }
static int blob_load(uint32_t i, void *p, uint32_t n) { return i ? -1 : host_load(host_store + SECTOR_MAX + 4u, SECTOR_MAX, p, n); }
static int blob_save(uint32_t i, const void *p, uint32_t n) { return i ? -1 : host_save(host_store + SECTOR_MAX + 4u, SECTOR_MAX, p, n); }
static int slot_load(uint32_t i, void *p, uint32_t n) { (void)i; (void)p; (void)n; return -1; }
static int slot_save(uint32_t i, const void *p, uint32_t n) { (void)i; (void)p; (void)n; return -1; }

/* MIDI: in from the page (a keyboard on WebMIDI), out to it */
static uint8_t mq[64][3], mo[64][3];
static uint32_t mq_w, mq_r, mo_w, mo_r;
static int midi_get(uint8_t *st, uint8_t *d1, uint8_t *d2)
{
    if (mq_r == mq_w) return 0;
    *st = mq[mq_r % 64u][0]; *d1 = mq[mq_r % 64u][1]; *d2 = mq[mq_r % 64u][2];
    mq_r++;
    return 1;
}
static void midi_send(uint32_t st, uint32_t d1, uint32_t d2)
{
    mo[mo_w % 64u][0] = (uint8_t)st; mo[mo_w % 64u][1] = (uint8_t)d1; mo[mo_w % 64u][2] = (uint8_t)d2;
    mo_w++;
}

static void app_audio(int32_t *out, uint32_t n);
static void app_init(void);
static void app_step(void);
static void app_main(void);

/* the sound: a ring of frames the main loop's passes fill, web_render empties */
#define RING 8192u
static int16_t ring[RING * 2u];
static uint32_t ring_w, ring_r;
static float out_l[2048], out_r[2048];

static void platform_poll(void)                 /* one call = one millisecond */
{
    static uint32_t owed;
    static int32_t blk[2u * HALF_FRAMES];
    fm1_ms++;
    owed += FS;
    while (owed >= 1000u * HALF_FRAMES) {
        uint32_t i;
        owed -= 1000u * HALF_FRAMES;
        memset(blk, 0, sizeof blk);
        app_audio(blk, HALF_FRAMES);
        for (i = 0; i < HALF_FRAMES; i++) {
            int32_t l = blk[2u * i], r = blk[2u * i + 1u];
            uint32_t k = (ring_w++ % RING) * 2u;
            ring[k] = (int16_t)(l > 32767 ? 32767 : l < -32767 ? -32767 : l);
            ring[k + 1u] = (int16_t)(r > 32767 ? 32767 : r < -32767 ? -32767 : r);
        }
    }
}

WEB_EXPORT(web_boot) void web_boot(void) { app_init(); }
WEB_EXPORT(web_render) void web_render(uint32_t n)   /* n frames (<= 2048) into out_l / out_r */
{
    uint32_t k;
    if (n > 2048u) n = 2048u;
    while (ring_w - ring_r < n) app_step();
#ifndef PK_RULES_CHECK                         /* (the only floats in the tree: the browser wants them) */
    for (k = 0; k < n; k++) {
        uint32_t i = (ring_r++ % RING) * 2u;
        out_l[k] = (float)ring[i] / 32768.0f;
        out_r[k] = (float)ring[i + 1u] / 32768.0f;
    }
#else
    (void)k;
#endif
}
WEB_EXPORT(web_out_l) float *web_out_l(void) { return out_l; }
WEB_EXPORT(web_out_r) float *web_out_r(void) { return out_r; }
WEB_EXPORT(web_keys) void web_keys(uint32_t mask) { fm1_in.notes = mask & 0x7FFFFFFu; }
WEB_EXPORT(web_button) void web_button(uint32_t id, uint32_t down)
{
    if (id > 13u) return;
    if (down) { if (!(fm1_in.buttons >> id & 1u)) host_edges |= 1u << id; fm1_in.buttons |= 1u << id; }
    else { if (fm1_in.buttons >> id & 1u) host_rel |= 1u << id; fm1_in.buttons &= ~(1u << id); }
}
WEB_EXPORT(web_enc) void web_enc(uint32_t id, int32_t n) { host_enc[id % HOST_NENC] += n; }
WEB_EXPORT(web_midi) void web_midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    mq[mq_w % 64u][0] = (uint8_t)st; mq[mq_w % 64u][1] = (uint8_t)d1; mq[mq_w % 64u][2] = (uint8_t)d2;
    mq_w++;
}
WEB_EXPORT(web_midi_out) uint32_t web_midi_out(void)   /* the next message out: st << 16 | d1 << 8 | d2, 0 = none */
{
    uint32_t m;
    if (mo_r == mo_w) return 0;
    m = (uint32_t)mo[mo_r % 64u][0] << 16 | (uint32_t)mo[mo_r % 64u][1] << 8 | mo[mo_r % 64u][2];
    mo_r++;
    return m;
}
WEB_EXPORT(web_fb) uint16_t *web_fb(void) { return fb; }
WEB_EXPORT(web_fb_gen) uint32_t web_fb_gen(void) { return fb_gen; }
WEB_EXPORT(web_leds) uint32_t web_leds(uint32_t which)   /* 0 buttons lit, 1 keys lit, 2 buttons dim, 3 keys dim */
{
    uint64_t v = which & 2u ? host_glow : host_leds;
    return which & 1u ? (uint32_t)(v >> 14) & 0x7FFFFFFu : (uint32_t)v & 0x3FFFu;
}
WEB_EXPORT(web_store) uint8_t *web_store(void) { return host_store; }
WEB_EXPORT(web_store_size) uint32_t web_store_size(void) { return WEB_STORE_N; }
WEB_EXPORT(web_store_gen) uint32_t web_store_gen(void) { return store_gen; }
WEB_EXPORT(web_ms) uint32_t web_ms(void) { return fm1_ms; }
