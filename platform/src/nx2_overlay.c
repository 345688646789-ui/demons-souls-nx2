#include <switch.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>

extern void ps3_overlay_image(const void* rgba, int w, int h, float cx, float bottom, float height);
extern unsigned ppu_boot_frames_presented(void);

static int g_menu_open;
static int g_cursor;
static int g_hud;
static int g_res = 1;
extern int nx2_clock_profile(void);
extern void nx2_clock_apply(int profile);
extern void nx2_clock_tick(void);
extern volatile int g_nx2_liartes_ppu_hooks;
extern void nx2_log(const char *fmt, ...); /* 0=360p 1=480p 2=720p, applied next boot */
static u64 g_prev;
static int g_dirty = 1;
static unsigned g_fps_frames;
static uint64_t g_fps_t0;
static int g_fps_tenths = -1;
static char g_fps_text[16] = "FPS --";

int nx2_overlay_menu_open(void) { return g_menu_open; }

static const uint8_t kDigits[10][5] = {
    {0b111,0b101,0b101,0b101,0b111},{0b010,0b110,0b010,0b010,0b111},
    {0b111,0b001,0b111,0b100,0b111},{0b111,0b001,0b111,0b001,0b111},
    {0b101,0b101,0b111,0b001,0b001},{0b111,0b100,0b111,0b001,0b111},
    {0b111,0b100,0b111,0b101,0b111},{0b111,0b001,0b001,0b001,0b001},
    {0b111,0b101,0b111,0b101,0b111},{0b111,0b101,0b111,0b001,0b111}
};
static const uint8_t kAlpha[26][5] = {
    {0b010,0b101,0b111,0b101,0b101},{0b110,0b101,0b110,0b101,0b110},
    {0b011,0b100,0b100,0b100,0b011},{0b110,0b101,0b101,0b101,0b110},
    {0b111,0b100,0b110,0b100,0b111},{0b111,0b100,0b110,0b100,0b100},
    {0b011,0b100,0b101,0b101,0b011},{0b101,0b101,0b111,0b101,0b101},
    {0b111,0b010,0b010,0b010,0b111},{0b001,0b001,0b001,0b101,0b010},
    {0b101,0b101,0b110,0b101,0b101},{0b100,0b100,0b100,0b100,0b111},
    {0b101,0b111,0b111,0b101,0b101},{0b101,0b111,0b111,0b111,0b101},
    {0b010,0b101,0b101,0b101,0b010},{0b110,0b101,0b110,0b100,0b100},
    {0b010,0b101,0b101,0b111,0b011},{0b110,0b101,0b110,0b101,0b101},
    {0b011,0b100,0b010,0b001,0b110},{0b111,0b010,0b010,0b010,0b010},
    {0b101,0b101,0b101,0b101,0b111},{0b101,0b101,0b101,0b101,0b010},
    {0b101,0b101,0b111,0b111,0b101},{0b101,0b101,0b010,0b101,0b101},
    {0b101,0b101,0b010,0b010,0b010},{0b111,0b001,0b010,0b100,0b111}
};

static const uint8_t *glyph(char c) {
    static const uint8_t blank[5] = {0,0,0,0,0};
    static const uint8_t dot[5] = {0,0,0,0,0b010};
    static const uint8_t colon[5] = {0,0b010,0,0b010,0};
    static const uint8_t dash[5] = {0,0,0b111,0,0};
    static const uint8_t plus[5] = {0,0b010,0b111,0b010,0};
    static const uint8_t gt[5] = {0b100,0b010,0b001,0b010,0b100};
    static const uint8_t slash[5] = {0b001,0b001,0b010,0b100,0b100};
    if (c >= '0' && c <= '9') return kDigits[c - '0'];
    if (c >= 'A' && c <= 'Z') return kAlpha[c - 'A'];
    if (c >= 'a' && c <= 'z') return kAlpha[c - 'a'];
    switch (c) {
    case '.': return dot;
    case ':': return colon;
    case '-': return dash;
    case '+': return plus;
    case '>': return gt;
    case '/': return slash;
    default: return blank;
    }
}

static void putpx(uint8_t *img, int w, int h, int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    uint8_t *p = img + ((size_t)y * (size_t)w + (size_t)x) * 4;
    p[0] = (uint8_t)((r * a) / 255);
    p[1] = (uint8_t)((g * a) / 255);
    p[2] = (uint8_t)((b * a) / 255);
    p[3] = a;
}

static void box(uint8_t *img, int w, int h, int x, int y, int bw, int bh, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    for (int yy = 0; yy < bh; yy++)
        for (int xx = 0; xx < bw; xx++)
            putpx(img, w, h, x + xx, y + yy, r, g, b, a);
}

static void text(uint8_t *img, int w, int h, int x, int y, int scale, const char *s, uint8_t r, uint8_t g, uint8_t b) {
    for (; *s; s++) {
        const uint8_t *gl = glyph(*s);
        for (int row = 0; row < 5; row++)
            for (int col = 0; col < 3; col++)
                if (gl[row] & (1u << (2 - col)))
                    box(img, w, h, x + col * scale, y + row * scale, scale, scale, r, g, b, 255);
        x += 4 * scale;
    }
}

static const char *res_name(int r) {
    if (r == 0) return "360P";
    if (r == 2) return "720P";
    return "480P";
}

static void save_res(void) {
    FILE *f = fopen("sdmc:/switch/demons-souls/nx2_res.txt", "w");
    if (!f) return;
    fprintf(f, "%s\n", g_res == 0 ? "0.5" : g_res == 2 ? "1" : "0.6667");
    fclose(f);
}

static void load_res(void) {
    FILE *f = fopen("sdmc:/switch/demons-souls/nx2_res.txt", "r");
    if (!f) { g_res = 1; return; }
    char buf[32] = {0};
    if (fgets(buf, sizeof buf, f)) {
        if (buf[0] == '0' && buf[2] == '5' && buf[3] != '6') g_res = 0;
        else if (buf[0] == '1') g_res = 2;
        else g_res = 1;
    }
    fclose(f);
}

static uint64_t now_ns(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static int sample_fps(void) {
    unsigned frames = ppu_boot_frames_presented();
    uint64_t now = now_ns();
    if (!g_fps_t0) { g_fps_t0 = now; g_fps_frames = frames; return 0; }
    uint64_t dt = now - g_fps_t0;
    if (dt < 400000000ull) return 0;
    double fps = (double)(frames - g_fps_frames) * 1e9 / (double)dt;
    int tenths = (int)(fps * 10.0 + 0.5);
    g_fps_t0 = now;
    g_fps_frames = frames;
    if (tenths == g_fps_tenths) return 0;
    g_fps_tenths = tenths;
    snprintf(g_fps_text, sizeof g_fps_text, "FPS %d.%d", tenths / 10, tenths % 10);
    return 1;
}

static void redraw(void) {
    if (!g_menu_open && !g_hud) {
        ps3_overlay_image(NULL, 0, 0, 0, 0, 0);
        return;
    }
    if (g_hud && !g_menu_open) {
        enum { W = 240, H = 56 };
        static uint8_t img[W * H * 4];
        memset(img, 0, sizeof img);
        box(img, W, H, 0, 0, W, H, 8, 8, 14, 210);
        text(img, W, H, 12, 10, 7, g_fps_text, 80, 255, 120);
        ps3_overlay_image(img, W, H, 0.16f, 0.12f, 0.078f);
        return;
    }
    enum { W = 420, H = 278 };
    static uint8_t img[W * H * 4];
    memset(img, 0, sizeof img);
    box(img, W, H, 0, 0, W, H, 12, 15, 26, 230);
    box(img, W, H, 0, 0, W, 32, 23, 36, 61, 255);
    text(img, W, H, 12, 8, 3, "DEMON'S SOULS NX2 V29B", 90, 216, 255);

    char rows[4][48];
    snprintf(rows[0], sizeof rows[0], "%c 1. FPS HUD:   %s", g_cursor == 0 ? '>' : ' ', g_hud ? "ON" : "OFF");
    snprintf(rows[1], sizeof rows[1], "%c 2. RES SCALE: %s NEXT BOOT", g_cursor == 1 ? '>' : ' ', res_name(g_res));
    {
        static const char* cpu_names[4] = { "OC SAFE (1702/3200)", "OC MAX (1702/3750)", "FASTLOAD", "STOCK" };
        int mode = nx2_clock_profile();
        if (mode < 0 || mode > 3) mode = 2;
        snprintf(rows[2], sizeof rows[2], "%c 3. CPU BOOST: %s", g_cursor == 2 ? '>' : ' ', cpu_names[mode]);
    }
    {
        int lh = __atomic_load_n(&g_nx2_liartes_ppu_hooks, __ATOMIC_RELAXED);
        snprintf(rows[3], sizeof rows[3], "%c 4. PPU HOOKS: %s", g_cursor == 3 ? '>' : ' ', lh ? "+66 LIARTES" : "BASE (7)");
    }
    for (int i = 0; i < 4; i++) {
        int ry = 48 + i * 32;
        if (i == g_cursor) box(img, W, H, 8, ry - 6, W - 16, 26, 36, 61, 97, 255);
        text(img, W, H, 16, ry, 3, rows[i], i == g_cursor ? 255 : 224, i == g_cursor ? 235 : 230, i == g_cursor ? 64 : 240);
    }
    if (g_hud)
        text(img, W, H, 16, 182, 3, g_fps_text, 80, 255, 120);
    box(img, W, H, 8, H - 46, W - 16, 1, 51, 89, 128, 255);
    text(img, W, H, 12, H - 38, 2, "D-PAD NAV/SET   B CLOSE   L+R+DOWN", 166, 199, 230);
    text(img, W, H, 12, H - 20, 2, "PORT MADE BY CATLANTERN WITH GROK BOT", 250, 204, 76);
    ps3_overlay_image(img, W, H, 0.5f, 0.72f, 0.40f);
}

void nx2_overlay_poll(u64 buttons) {
    nx2_clock_tick();
    static int loaded;
    if (!loaded) { loaded = 1; load_res(); }
    const u64 combo = HidNpadButton_L | HidNpadButton_R | HidNpadButton_Down;
    const u64 hudcombo = HidNpadButton_L | HidNpadButton_R | HidNpadButton_Plus;
    u64 rising = buttons & ~g_prev;
    int changed = 0;
    if ((buttons & combo) == combo && (g_prev & combo) != combo) {
        g_menu_open = !g_menu_open;
        changed = 1;
    }
    if ((buttons & hudcombo) == hudcombo && (g_prev & hudcombo) != hudcombo) {
        g_hud = !g_hud;
        changed = 1;
    }
    if (g_menu_open && !(buttons & (HidNpadButton_L | HidNpadButton_R))) {
        if (rising & HidNpadButton_Up) { g_cursor = (g_cursor + 3) % 4; changed = 1; }
        if (rising & HidNpadButton_Down) { g_cursor = (g_cursor + 1) % 4; changed = 1; }
        if (rising & HidNpadButton_B) { g_menu_open = 0; changed = 1; }
        if (rising & (HidNpadButton_Left | HidNpadButton_Right | HidNpadButton_A)) {
            if (g_cursor == 0) g_hud = !g_hud;
            if (g_cursor == 1) {
                if (rising & HidNpadButton_Left) g_res = (g_res + 2) % 3;
                else g_res = (g_res + 1) % 3;
                save_res();
            }
            if (g_cursor == 2) {
                int next = (nx2_clock_profile() + 1) % 4;
                nx2_clock_apply(next);
            }
            if (g_cursor == 3) {
                int next = !__atomic_load_n(&g_nx2_liartes_ppu_hooks, __ATOMIC_RELAXED);
                __atomic_store_n(&g_nx2_liartes_ppu_hooks, next, __ATOMIC_RELAXED);
                nx2_log("[nx2] PPU HOOKS -> %s\n", next ? "+66 LIARTES" : "BASE (7)");
            }
            changed = 1;
        }
    }
    g_prev = buttons;
    if (g_hud && sample_fps()) changed = 1;
    if (changed || g_dirty) {
        g_dirty = 0;
        redraw();
    }
}
