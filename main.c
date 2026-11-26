/*
 * MoronCraft  -  PSP / PSP Go icin Minecraft tarzi voxel oyunu (PSPSDK / pspgu)
 *
 * KONTROLLER
 *   Analog              : yuru
 *   Ucgen/X/Kare/Daire  : bakis (yukari / asagi / sola / saga)
 *   START               : zipla (suda yuz). Cift basinca ucus (yaratici modda)
 *   SELECT x2 (cift tik): menu ac / kapat
 *   SELECT basili + KARE: eldeki esyayi at
 *   SELECT basili + UCGEN: envanter ac / kapat
 *   L                   : kir / saldir (basili tut)
 *   R                   : blok koy
 *   D-Pad Sol/Sag       : hotbar sec        D-Pad Yukari: kosu     D-Pad Asagi: ucarken alcal
 */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psppower.h>
#include <pspgu.h>
#include <pspgum.h>
#include <pspiofilemgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

PSP_MODULE_INFO("MoronCraft", 0, 3, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(18 * 1024);

#define SCR_W 480
#define SCR_H 272
#define BUF_W 512
#define WX 128
#define WY 64
#define WZ 128
#define CS 16
#define NCX (WX / CS)
#define NCZ (WZ / CS)
#define NCY (WY / CS)
#define SEA 24
#define PI 3.14159265f
#define RGBA(r,g,b,a) ((u32)(((a)<<24)|((b)<<16)|((g)<<8)|(r)))
#define IDX(x,y,z) ((y)*WX*WZ + (z)*WX + (x))
#define SI(cx,cy,cz) (((cy)*NCZ + (cz))*NCX + (cx))
#define NSEC (NCX * NCY * NCZ)
#define VT3 (GU_TEXTURE_32BITF|GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_3D)

/* ---------------- callbacks ---------------- */
static int exit_callback(int a, int b, void *c) { sceKernelExitGame(); return 0; }
static int callback_thread(SceSize args, void *argp) {
    int id = sceKernelCreateCallback("Exit Callback", exit_callback, NULL);
    sceKernelRegisterExitCallback(id);
    sceKernelSleepThreadCB();
    return 0;
}
static void setup_callbacks(void) {
    int t = sceKernelCreateThread("update_thread", callback_thread, 0x11, 0xFA0, 0, 0);
    if (t >= 0) sceKernelStartThread(t, 0, 0);
}

/* ---------------- GU ---------------- */
static unsigned int __attribute__((aligned(16))) list[131072];

static void init_gu(void) {
    sceGuInit();
    sceGuStart(GU_DIRECT, list);
    sceGuDrawBuffer(GU_PSM_8888, (void *)0, BUF_W);
    sceGuDispBuffer(SCR_W, SCR_H, (void *)0x88000, BUF_W);
    sceGuDepthBuffer((void *)0x110000, BUF_W);
    sceGuOffset(2048 - (SCR_W / 2), 2048 - (SCR_H / 2));
    sceGuViewport(2048, 2048, SCR_W, SCR_H);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, SCR_W, SCR_H);
    sceGuEnable(GU_SCISSOR_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuFrontFace(GU_CCW);                 /* yuzlerimiz disaridan bakinca saat yonu tersi */
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_CLIP_PLANES);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

/* ---------------- 2D cizim + yazi tipi (3x5) ---------------- */
typedef struct { u32 c; short x, y, z, pad; } V2;
typedef struct { unsigned short u, v; u32 c; short x, y, z, pad; } V2T;
typedef struct { float u, v; u32 c; float x, y, z; } V3;
#define MAXR 6000
static V2 rb[MAXR * 2];
static int rn;

static void flush2d(void) {
    if (!rn) return;
    V2 *m = sceGuGetMemory(rn * 2 * sizeof(V2));
    memcpy(m, rb, rn * 2 * sizeof(V2));
    sceGuDrawArray(GU_SPRITES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, rn * 2, 0, m);
    rn = 0;
}
static void rect(int x, int y, int w, int h, u32 c) {
    if (rn >= MAXR) flush2d();
    V2 *a = &rb[rn * 2];
    a[0].c = c; a[0].x = x;     a[0].y = y;     a[0].z = 0; a[0].pad = 0;
    a[1].c = c; a[1].x = x + w; a[1].y = y + h; a[1].z = 0; a[1].pad = 0;
    rn++;
}
static void quad_grad(int y0, int y1, u32 c0, u32 c1) {      /* dikey gecisli dolgu (hemen cizer) */
    flush2d();
    V2 *v = sceGuGetMemory(6 * sizeof(V2));
    static const int PX[6] = {0, SCR_W, SCR_W, 0, SCR_W, 0};
    static const int PY[6] = {0, 0, 1, 0, 1, 1};
    for (int i = 0; i < 6; i++) {
        v[i].c = PY[i] ? c1 : c0; v[i].x = PX[i]; v[i].y = PY[i] ? y1 : y0; v[i].z = 0; v[i].pad = 0;
    }
    sceGuDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 6, 0, v);
}
static void tex_icon(int x, int y, int s, int t) {          /* atlastan dokulu kare */
    flush2d();
    int tx = (t % 8) * 16, ty = (t / 8) * 16;
    V2T *m = sceGuGetMemory(2 * sizeof(V2T));
    m[0].u = tx;      m[0].v = ty;      m[0].c = 0xFFFFFFFF; m[0].x = x;     m[0].y = y;     m[0].z = 0; m[0].pad = 0;
    m[1].u = tx + 16; m[1].v = ty + 16; m[1].c = 0xFFFFFFFF; m[1].x = x + s; m[1].y = y + s; m[1].z = 0; m[1].pad = 0;
    sceGuEnable(GU_TEXTURE_2D);
    sceGuDrawArray(GU_SPRITES, GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_VERTEX_16BIT | GU_TRANSFORM_2D, 2, 0, m);
    sceGuDisable(GU_TEXTURE_2D);
}

#define G(a,b,c,d,e) (((a)<<12)|((b)<<9)|((c)<<6)|((d)<<3)|(e))
#define GBIT(g,r,k) (((g) >> (14 - ((r) * 3 + (k)))) & 1)
static const char CHS[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ.:-+/!?%,()<>=";
static const unsigned short GL[50] = {
    G(7,5,5,5,7),G(2,6,2,2,7),G(7,1,7,4,7),G(7,1,7,1,7),G(5,5,7,1,1),
    G(7,4,7,1,7),G(7,4,7,5,7),G(7,1,1,1,1),G(7,5,7,5,7),G(7,5,7,1,7),
    G(2,5,7,5,5),G(6,5,6,5,6),G(7,4,4,4,7),G(6,5,5,5,6),G(7,4,6,4,7),
    G(7,4,6,4,4),G(7,4,5,5,7),G(5,5,7,5,5),G(7,2,2,2,7),G(1,1,1,5,2),
    G(5,5,6,5,5),G(4,4,4,4,7),G(5,7,7,5,5),G(7,5,5,5,5),G(2,5,5,5,2),
    G(6,5,6,4,4),G(2,5,5,7,3),G(6,5,6,5,5),G(3,4,2,1,6),G(7,2,2,2,2),
    G(5,5,5,5,7),G(5,5,5,5,2),G(5,5,7,7,5),G(5,5,2,5,5),G(5,5,2,2,2),
    G(7,1,2,4,7),
    G(0,0,0,0,2),G(0,2,0,2,0),G(0,0,7,0,0),G(0,2,7,2,0),G(1,1,2,4,4),
    G(2,2,2,0,2),G(6,1,2,0,2),G(5,1,2,4,5),G(0,0,0,2,4),G(1,2,2,2,1),
    G(4,2,2,2,4),G(1,2,4,2,1),G(4,2,1,2,4),G(0,7,0,7,0)
};
static void text(int x, int y, int s, u32 col, const char *t) {
    for (; *t; t++) {
        char c = *t;
        if (c >= 'a' && c <= 'z') c -= 32;
        const char *p = c ? strchr(CHS, c) : NULL;
        if (p) {
            unsigned short g = GL[p - CHS];
            for (int r = 0; r < 5; r++) {            /* yatay seritleri birlestir: daha az dikdortgen */
                int k = 0;
                while (k < 3) {
                    if (GBIT(g, r, k)) {
                        int e = k;
                        while (e < 3 && GBIT(g, r, e)) e++;
                        rect(x + k * s, y + r * s, (e - k) * s, s, col);
                        k = e;
                    } else k++;
                }
            }
        }
        x += 4 * s;
    }
}
static void ptext(int x, int y, int s, u32 col, const char *t) {
    text(x + 1, y + 1, s, RGBA(0,0,0,200), t);
    text(x, y, s, col, t);
}
static int twidth(const char *t, int s) { return (int)strlen(t) * 4 * s; }
static void ctext(int cx, int y, int s, u32 col, const char *t) { ptext(cx - twidth(t, s) / 2, y, s, col, t); }

/* ---------------- yardimcilar ---------------- */
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static u32 seed, rngs = 12345;
static u32 rnd(void) { rngs = rngs * 1664525u + 1013904223u; return rngs >> 8; }
static float rndf(void) { return (rnd() & 0xFFFF) / 65536.0f; }
static u32 hsh(int x, int y, int z) {
    u32 h = (u32)x * 374761393u + (u32)y * 668265263u + (u32)z * 2147483629u + seed * 1274126177u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
static float hf(int x, int y, int z) { return (hsh(x, y, z) & 0xFFFF) / 65535.0f; }
static float sm(float t) { return t * t * (3 - 2 * t); }
static float lerp(float a, float b, float t) { return a + (b - a) * t; }
static float vn2(float x, float z) {
    int ix = (int)floorf(x), iz = (int)floorf(z);
    float fx = sm(x - ix), fz = sm(z - iz);
    return lerp(lerp(hf(ix,0,iz), hf(ix+1,0,iz), fx), lerp(hf(ix,0,iz+1), hf(ix+1,0,iz+1), fx), fz);
}
static float fbm2(float x, float z) {
    float s = 0, a = 0.5f, n = 0;
    for (int i = 0; i < 4; i++) { s += vn2(x, z) * a; n += a; a *= 0.5f; x *= 2; z *= 2; }
    return s / n;
}
static float vn3(float x, float y, float z) {
    int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
    float fx = sm(x - ix), fy = sm(y - iy), fz = sm(z - iz);
    float c00 = lerp(hf(ix,iy,iz),     hf(ix+1,iy,iz),     fx);
    float c10 = lerp(hf(ix,iy+1,iz),   hf(ix+1,iy+1,iz),   fx);
    float c01 = lerp(hf(ix,iy,iz+1),   hf(ix+1,iy,iz+1),   fx);
    float c11 = lerp(hf(ix,iy+1,iz+1), hf(ix+1,iy+1,iz+1), fx);
    return lerp(lerp(c00, c10, fy), lerp(c01, c11, fy), fz);
}
static int cl(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }

/* ---------------- bloklar ---------------- */
enum { AIR, GRASS, DIRT, STONE, COBBLE, SAND, GRAVEL, LOG, LEAVES, PLANKS, WATER, BEDROCK,
       COAL, IRON, GOLD, DIAMOND, GLASS, BRICK, SNOW, TNT, GLOW, BOOKS, CACTUS,
       W1, W2, W3, W4, W5, W6, W7, NB };               /* W1..W7: akan su (kaynaga uzaklik 1..7) */
#define ISW(b) ((b) == WATER || ((b) >= W1 && (b) <= W7))
#define C1(r,g,b) {r,g,b,r,g,b,r,g,b}
#define WCOL C1(50,90,220)
static const struct { const char *n; u8 c[9]; float h; } BI[NB] = {
    {"HAVA", C1(0,0,0), 0},
    {"CIM", {98,160,60, 125,100,60, 121,85,55}, 0.6f},
    {"TOPRAK", C1(121,85,55), 0.5f},
    {"TAS", C1(125,125,125), 1.8f},
    {"KIRMA TAS", C1(100,100,100), 2.0f},
    {"KUM", C1(219,207,142), 0.5f},
    {"CAKIL", C1(136,126,126), 0.6f},
    {"ODUN", {160,130,80, 100,78,45, 160,130,80}, 1.5f},
    {"YAPRAK", C1(50,125,35), 0.2f},
    {"TAHTA", C1(170,135,80), 1.2f},
    {"SU", WCOL, 0},
    {"KAYA DIBI", C1(40,40,40), -1},
    {"KOMUR", C1(60,60,60), 2.5f},
    {"DEMIR", C1(205,165,135), 2.5f},
    {"ALTIN", C1(245,212,60), 2.8f},
    {"ELMAS", C1(80,230,220), 3.0f},
    {"CAM", C1(200,230,240), 0.3f},
    {"TUGLA", C1(150,70,55), 2.0f},
    {"KAR", C1(245,248,252), 0.3f},
    {"TNT", {200,60,50, 215,85,70, 200,60,50}, 0.0f},
    {"PARLAKTAS", C1(255,220,120), 0.5f},
    {"KITAPLIK", {170,135,80, 110,80,50, 170,135,80}, 1.2f},
    {"KAKTUS", {55,145,60, 40,115,45, 55,145,60}, 0.4f},
    {"SU", WCOL, 0}, {"SU", WCOL, 0}, {"SU", WCOL, 0}, {"SU", WCOL, 0},
    {"SU", WCOL, 0}, {"SU", WCOL, 0}, {"SU", WCOL, 0}
};
/* doku atlasi karo numaralari: ust, yan, alt */
static const u8 TT[NB][3] = {
    {0,0,0},{0,1,2},{2,2,2},{3,3,3},{4,4,4},{5,5,5},{6,6,6},{7,8,7},{9,9,9},{10,10,10},
    {11,11,11},{12,12,12},{13,13,13},{14,14,14},{15,15,15},{16,16,16},{17,17,17},{18,18,18},
    {19,19,19},{21,22,23},{24,24,24},{10,25,10},{27,26,27},
    {11,11,11},{11,11,11},{11,11,11},{11,11,11},{11,11,11},{11,11,11},{11,11,11}
};
/* alet sinifi: 1 kazma, 2 balta, 3 kurek ; NEEDP: dusurmek icin gereken kazma seviyesi */
static const u8 BCLASS[NB] = {
    [STONE]=1,[COBBLE]=1,[COAL]=1,[IRON]=1,[GOLD]=1,[DIAMOND]=1,[BRICK]=1,
    [LOG]=2,[PLANKS]=2,[BOOKS]=2,
    [DIRT]=3,[GRASS]=3,[SAND]=3,[GRAVEL]=3,[SNOW]=3
};
static const u8 NEEDP[NB] = { [STONE]=1,[COBBLE]=1,[COAL]=1,[BRICK]=1,[IRON]=2,[GOLD]=3,[DIAMOND]=3 };

static u8 world[WX * WY * WZ];
static signed char topy[WX * WZ];
static u8 hmap[WX * WZ];

static inline int inb(int x, int y, int z) { return x >= 0 && x < WX && y >= 0 && y < WY && z >= 0 && z < WZ; }
static inline u8 gb(int x, int y, int z) {
    if (y >= WY) return AIR;
    if (!inb(x, y, z)) return BEDROCK;
    return world[IDX(x, y, z)];
}
static inline int solid_b(u8 b) { return b != AIR && !ISW(b); }
static inline int blocks_light(u8 b) { return b != AIR && !ISW(b) && b != GLASS; }
static int wdist(u8 b) { return b == WATER ? 0 : b - W1 + 1; }
static float wheight(int x, int y, int z) {
    u8 b = gb(x, y, z);
    if (!ISW(b)) return 0;
    if (ISW(gb(x, y + 1, z))) return 1.0f;
    return 0.9f - 0.11f * wdist(b);
}

/* ---------------- doku atlasi (kodla uretilir) ---------------- */
static u32 atlas[128 * 128] __attribute__((aligned(16)));
static void put(int t, int x, int y, int r, int g, int b, int a) {
    atlas[((t / 8) * 16 + y) * 128 + (t % 8) * 16 + x] = RGBA(cl(r), cl(g), cl(b), cl(a));
}
static int pn(int t, int x, int y) { return (int)(hsh(t * 131 + x * 7, y * 13 + t, 99) & 255); }
static void tnoise(int t, int r, int g, int b, int amp) {
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        int n = (pn(t, x, y) % (2 * amp + 1)) - amp;
        put(t, x, y, r + n, g + n, b + n, 255);
    }
}
static void ore(int t, int r, int g, int b) {
    tnoise(t, 125, 125, 125, 12);
    for (int i = 0; i < 8; i++) {
        int cx = pn(t, i, 1) % 14, cy = pn(t, i, 2) % 14;
        for (int dy = 0; dy < 2; dy++) for (int dx = 0; dx < 2; dx++) put(t, cx + dx, cy + dy, r, g, b, 255);
    }
}
static void gen_atlas(void) {
    seed = 777;
    memset(atlas, 0, sizeof(atlas));
    tnoise(0, 95, 160, 55, 18);
    tnoise(1, 121, 85, 55, 14);
    for (int x = 0; x < 16; x++) {
        int hg = 3 + (pn(1, x, 0) & 1);
        for (int y = 0; y < hg; y++) { int n = (pn(1, x, y) % 25) - 12; put(1, x, y, 95 + n, 160 + n, 55 + n, 255); }
    }
    tnoise(2, 121, 85, 55, 14);
    for (int i = 0; i < 12; i++) put(2, pn(2, i, 5) % 16, pn(2, i, 6) % 16, 90, 62, 40, 255);
    tnoise(3, 125, 125, 125, 12);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        int g = 95 + (pn(4, x / 4, y / 4) % 40);
        if (x % 4 == 0 || y % 4 == 0) g -= 30;
        put(4, x, y, g, g, g, 255);
    }
    tnoise(5, 219, 207, 142, 8);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        int g = 95 + (pn(6, x / 2, y / 2) % 70);
        put(6, x, y, g, g - 4, g - 4, 255);
    }
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        float dx = x - 7.5f, dy = y - 7.5f, d = sqrtf(dx * dx + dy * dy);
        int n = pn(7, x, y) % 9 - 4;
        if (x == 0 || y == 0 || x == 15 || y == 15) put(7, x, y, 100 + n, 78 + n, 45 + n, 255);
        else if (((int)d) % 2) put(7, x, y, 165 + n, 135 + n, 85 + n, 255);
        else put(7, x, y, 130 + n, 102 + n, 62 + n, 255);
    }
    for (int x = 0; x < 16; x++) {
        int nx = pn(8, x, 0) % 30 - 15;
        for (int y = 0; y < 16; y++) { int n = nx + pn(8, x, y) % 8 - 4; put(8, x, y, 100 + n, 78 + n, 45 + n, 255); }
    }
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        int n = pn(9, x, y) % 60;
        if (n < 12) put(9, x, y, 20, 80, 15, 255); else put(9, x, y, 30 + n / 3, 100 + n, 25 + n / 4, 255);
    }
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        int n = pn(10, x, y) % 11 - 5, d = 0;
        if (y % 4 == 3) d = 40; else if (x == (((y / 4) % 2) ? 3 : 11)) d = 30;
        put(10, x, y, 170 + n - d, 135 + n - d, 80 + n - d, 255);
    }
    tnoise(11, 50, 100, 220, 10);
    tnoise(12, 60, 60, 60, 30);
    ore(13, 30, 30, 30); ore(14, 215, 170, 140); ore(15, 250, 215, 50); ore(16, 90, 240, 230);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        if (x == 0 || y == 0 || x == 15 || y == 15) put(17, x, y, 225, 240, 245, 230);
        else if (x - y == 3 && x < 9) put(17, x, y, 255, 255, 255, 150);
        else put(17, x, y, 200, 230, 240, 45);
    }
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        int n = pn(18, x / 3, y / 4) % 20 - 10;
        if (y % 4 == 3 || x % 8 == ((y / 4) % 2) * 4) put(18, x, y, 190, 185, 175, 255);
        else put(18, x, y, 150 + n, 70 + n / 2, 55 + n / 2, 255);
    }
    tnoise(19, 245, 248, 252, 5);
    tnoise(21, 200, 60, 50, 6);
    for (int y = 6; y < 10; y++) for (int x = 6; x < 10; x++) put(21, x, y, 40, 40, 40, 255);
    tnoise(22, 210, 70, 55, 6);
    for (int y = 5; y < 11; y++) for (int x = 0; x < 16; x++) {
        if (y >= 6 && y <= 9 && (x / 2) % 2 == 0 && x > 2 && x < 13) put(22, x, y, 60, 60, 60, 255);
        else put(22, x, y, 230, 225, 215, 255);
    }
    tnoise(23, 190, 55, 45, 6);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        int n = pn(24, x / 2, y / 2) % 60;
        put(24, x, y, 235 + n / 4, 185 + n / 2, 85 + n / 2, 255);
    }
    static const u8 BK[5][3] = {{150,40,40},{40,80,150},{50,120,50},{180,150,60},{100,60,120}};
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        int n = pn(25, x, y) % 9 - 4;
        if (y < 3 || y > 12) put(25, x, y, 170 + n, 135 + n, 80 + n, 255);
        else {
            int k = pn(25, x / 2, y / 5) % 5;
            if (x % 2 == 1 || y % 5 == 0) put(25, x, y, 35, 25, 18, 255);
            else put(25, x, y, BK[k][0] + n, BK[k][1] + n, BK[k][2] + n, 255);
        }
    }
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {   /* kaktus yan */
        int n = pn(26, x, y) % 9 - 4, d = (x % 4 == 0) ? 25 : 0;
        if (pn(26, x / 2, y / 3) % 11 == 0) put(26, x, y, 220, 230, 190, 255);
        else put(26, x, y, 40 + n - d, 120 + n - d, 45 + n - d, 255);
    }
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {   /* kaktus ust */
        int n = pn(27, x, y) % 9 - 4;
        int edge = (x < 2 || y < 2 || x > 13 || y > 13);
        put(27, x, y, (edge ? 35 : 70) + n, (edge ? 100 : 160) + n, (edge ? 40 : 75) + n, 255);
    }
    sceKernelDcacheWritebackAll();
}

/* ---------------- su kuyrugu ---------------- */
#define WQN 16384
static int wq[WQN], wqh, wqt;
static void wpush(int x, int y, int z) {
    if (!inb(x, y, z)) return;
    int nx = (wqt + 1) & (WQN - 1);
    if (nx == wqh) return;
    wq[wqt] = IDX(x, y, z); wqt = nx;
}

/* ---------------- bolumler (16x16x16 mesh) ---------------- */
typedef struct { V3 *v; int n, cap; } VB;
typedef struct { V3 *v; int n; } SVB;
typedef struct { SVB op, tr; int dirty; } Sec;
static Sec sec[NSEC];
static VB sc_op, sc_tr;                              /* ortak gecici tamponlar */

static void update_top(int x, int z) {
    for (int y = WY - 1; y >= 0; y--)
        if (blocks_light(world[IDX(x, y, z)])) { topy[x + WX * z] = y; return; }
    topy[x + WX * z] = -1;
}
static inline int lit(int x, int y, int z) {
    if (y >= WY || x < 0 || z < 0 || x >= WX || z >= WZ) return 1;
    return y > topy[x + WX * z];
}
static void msec(int cx, int cy, int cz) {
    if (cx < 0 || cz < 0 || cy < 0 || cx >= NCX || cz >= NCZ || cy >= NCY) return;
    sec[SI(cx, cy, cz)].dirty = 1;
}
static void mark_cell(int x, int y, int z) {
    int cx = x / CS, cy = y / CS, cz = z / CS;
    int x0 = (x % CS == 0) ? -1 : 0, x1 = (x % CS == CS - 1) ? 1 : 0;
    int y0 = (y % CS == 0) ? -1 : 0, y1 = (y % CS == CS - 1) ? 1 : 0;
    int z0 = (z % CS == 0) ? -1 : 0, z1 = (z % CS == CS - 1) ? 1 : 0;
    for (int dz = z0; dz <= z1; dz++) for (int dy = y0; dy <= y1; dy++) for (int dx = x0; dx <= x1; dx++)
        msec(cx + dx, cy + dy, cz + dz);
}
static void mark_column(int x, int z) {              /* isik degisti: kolon + komsu kolonlar */
    static const int D[5][2] = {{0,0},{1,0},{-1,0},{0,1},{0,-1}};
    for (int k = 0; k < 5; k++) {
        int nx = x + D[k][0], nz = z + D[k][1];
        if (nx < 0 || nz < 0 || nx >= WX || nz >= WZ) continue;
        for (int cy = 0; cy < NCY; cy++) msec(nx / CS, cy, nz / CS);
    }
}
static void sb(int x, int y, int z, u8 b) {
    if (!inb(x, y, z)) return;
    int old = topy[x + WX * z];
    world[IDX(x, y, z)] = b;
    update_top(x, z);
    mark_cell(x, y, z);
    if (topy[x + WX * z] != old) mark_column(x, z);
    wpush(x, y, z); wpush(x + 1, y, z); wpush(x - 1, y, z);
    wpush(x, y + 1, z); wpush(x, y - 1, z); wpush(x, y, z + 1); wpush(x, y, z - 1);
}

/* ---- akan su ---- */
static int spreads(int x, int y, int z) {
    u8 b = gb(x, y, z), below = gb(x, y - 1, z);
    if (!ISW(b)) return 0;
    return solid_b(below) || (b == WATER && ISW(below));
}
static void water_step(int budget) {
    static const int D[4][2] = {{1,0},{-1,0},{0,1},{0,-1}};
    while (budget-- > 0 && wqh != wqt) {
        int i = wq[wqh]; wqh = (wqh + 1) & (WQN - 1);
        int x = i % WX, z = (i / WX) % WZ, y = i / (WX * WZ);
        u8 b = world[i];
        if (!ISW(b)) continue;
        int d = wdist(b);
        if (d > 0) {
            int fed = ISW(gb(x, y + 1, z));
            for (int k = 0; k < 4 && !fed; k++) {
                int nx = x + D[k][0], nz = z + D[k][1];
                u8 nb = gb(nx, y, nz);
                if (ISW(nb) && wdist(nb) < d && spreads(nx, y, nz)) fed = 1;
            }
            if (!fed) { sb(x, y, z, AIR); continue; }
        }
        u8 below = gb(x, y - 1, z);
        if (below == AIR) { sb(x, y - 1, z, W1); continue; }
        if (ISW(below) && below != WATER && below != W1) sb(x, y - 1, z, W1);
        if (!spreads(x, y, z) || d >= 7) continue;
        for (int k = 0; k < 4; k++) {
            int nx = x + D[k][0], nz = z + D[k][1];
            u8 nb = gb(nx, y, nz);
            if (nb == AIR) sb(nx, y, nz, W1 + d);
            else if (ISW(nb) && nb != WATER && wdist(nb) > d + 1) sb(nx, y, nz, W1 + d);
        }
    }
}

static void vpush(VB *b, u32 c, float x, float y, float z, float u, float v) {
    if (b->n >= b->cap) {
        b->cap = b->cap ? b->cap * 2 : 16384;
        b->v = (V3 *)realloc(b->v, b->cap * sizeof(V3));
    }
    V3 *p = &b->v[b->n++];
    p->u = u; p->v = v; p->c = c; p->x = x; p->y = y; p->z = z;
}

static const int FN[6][3] = {{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
static const int FC[6][4][3] = {
    {{1,0,0},{1,1,0},{1,1,1},{1,0,1}},
    {{0,0,1},{0,1,1},{0,1,0},{0,0,0}},
    {{0,1,0},{0,1,1},{1,1,1},{1,1,0}},
    {{0,0,1},{0,0,0},{1,0,0},{1,0,1}},
    {{0,0,1},{1,0,1},{1,1,1},{0,1,1}},
    {{1,0,0},{0,0,0},{0,1,0},{1,1,0}}
};
static const float FSH[6] = {0.78f, 0.78f, 1.0f, 0.5f, 0.88f, 0.88f};
static const float AOV[4] = {0.50f, 0.68f, 0.84f, 1.0f};
static void face_uv(int f, int k, float *u, float *v) {
    const int *c = FC[f][k];
    switch (f) {
    case 0: *u = c[2];     *v = 1 - c[1]; break;
    case 1: *u = 1 - c[2]; *v = 1 - c[1]; break;
    case 4: *u = c[0];     *v = 1 - c[1]; break;
    case 5: *u = 1 - c[0]; *v = 1 - c[1]; break;
    default: *u = c[0];    *v = c[2];
    }
}
static int vis(u8 b, u8 n) {
    if (b == GLASS) return n == AIR || ISW(n) || n == LEAVES;
    if (b == LEAVES) return n == AIR || ISW(n) || n == GLASS;
    return n == AIR || ISW(n) || n == GLASS || n == LEAVES;
}
static inline int occ(int x, int y, int z) {
    u8 b = gb(x, y, z);
    return b != AIR && !ISW(b) && b != GLASS;
}
static u32 shade_col(float s, int a) {
    int v = (int)(255 * s);
    if (v > 255) v = 255;
    return RGBA(v, v, v, a);
}

static void finish_vb(SVB *dst, VB *src) {
    if (dst->v) { free(dst->v); dst->v = NULL; }
    dst->n = 0;
    if (src->n > 0) {
        dst->v = (V3 *)malloc(src->n * sizeof(V3));
        if (dst->v) { memcpy(dst->v, src->v, src->n * sizeof(V3)); dst->n = src->n; }
    }
}

static void build_sec(int cx, int cy, int cz) {
    Sec *s = &sec[SI(cx, cy, cz)];
    s->dirty = 0; sc_op.n = 0; sc_tr.n = 0;
    static const int T0[6] = {0, 1, 2, 0, 2, 3}, T1[6] = {1, 2, 3, 1, 3, 0};
    int xs = cx * CS, ys = cy * CS, zs = cz * CS;
    for (int y = ys; y < ys + CS; y++)
        for (int z = zs; z < zs + CS; z++)
            for (int x = xs; x < xs + CS; x++) {
                u8 b = world[IDX(x, y, z)];
                if (!b) continue;
                int isw = ISW(b);
                VB *vb = (isw || b == GLASS) ? &sc_tr : &sc_op;
                float var = 0.93f + (hsh(x, y, z) & 7) * 0.01f;
                float wh = isw ? wheight(x, y, z) : 1.0f;
                for (int f = 0; f < 6; f++) {
                    int nx = x + FN[f][0], ny = y + FN[f][1], nz = z + FN[f][2];
                    u8 nb = gb(nx, ny, nz);
                    int show;
                    if (isw) {
                        show = (nb == AIR);
                        if (!show && f != 2 && f != 3 && ISW(nb)) show = wheight(nx, ny, nz) < wh - 0.01f;
                    } else show = vis(b, nb);
                    if (!show) continue;
                    float lt = lit(nx, ny, nz) ? 1.0f : 0.5f;
                    if (b == GLOW) lt = 1.2f;
                    float base = FSH[f] * lt * var;
                    u32 col[4]; int ao[4] = {3, 3, 3, 3};
                    if (isw) {
                        for (int k = 0; k < 4; k++) col[k] = shade_col(base, 150);
                    } else {
                        int na = f >> 1, a1 = (na == 0) ? 1 : 0, a2 = (na == 2) ? 1 : 2;
                        for (int k = 0; k < 4; k++) {
                            const int *c = FC[f][k];
                            int s1 = c[a1] * 2 - 1, s2 = c[a2] * 2 - 1;
                            int q1[3] = {nx, ny, nz}, q2[3] = {nx, ny, nz}, q3[3] = {nx, ny, nz};
                            q1[a1] += s1; q2[a2] += s2; q3[a1] += s1; q3[a2] += s2;
                            int o1 = occ(q1[0], q1[1], q1[2]), o2 = occ(q2[0], q2[1], q2[2]), o3 = occ(q3[0], q3[1], q3[2]);
                            ao[k] = (o1 && o2) ? 0 : 3 - (o1 + o2 + o3);
                            col[k] = shade_col(base * AOV[ao[k]], b == GLASS ? 255 : 255);
                        }
                    }
                    int tile = f == 2 ? TT[b][0] : (f == 3 ? TT[b][2] : TT[b][1]);
                    float tx = (float)(tile % 8), ty = (float)(tile / 8);
                    const int *T = (ao[0] + ao[2] > ao[1] + ao[3]) ? T1 : T0;
                    for (int t = 0; t < 6; t++) {
                        int k = T[t];
                        float u, v;
                        face_uv(f, k, &u, &v);
                        vpush(vb, col[k], x + FC[f][k][0], y + FC[f][k][1] * wh, z + FC[f][k][2],
                              (tx + 0.01f + u * 0.98f) / 8.0f, (ty + 0.01f + v * 0.98f) / 8.0f);
                    }
                }
            }
    finish_vb(&s->op, &sc_op);
    finish_vb(&s->tr, &sc_tr);
}

static void rebuild_all(void) {
    for (int cy = 0; cy < NCY; cy++) for (int cz = 0; cz < NCZ; cz++) for (int cx = 0; cx < NCX; cx++)
        build_sec(cx, cy, cz);
    sceKernelDcacheWritebackAll();
}

/* ---------------- dunya uretimi ---------------- */
static void gen_world(u32 sd) {
    seed = sd; rngs = sd ^ 0x9E3779B9u;
    wqh = wqt = 0;
    memset(world, 0, sizeof(world));
    for (int z = 0; z < WZ; z++)
        for (int x = 0; x < WX; x++) {
            float n = fbm2(x * 0.02f, z * 0.02f);
            float m = fbm2(x * 0.008f + 200, z * 0.008f + 200);
            float bio = fbm2(x * 0.012f + 900, z * 0.012f + 900);
            int h = (int)(24 + (n - 0.5f) * 36 + fmaxf(0, m - 0.55f) * 90);
            if (h < 3) h = 3;
            if (h > 56) h = 56;
            hmap[x + WX * z] = h;
            int desert = bio > 0.62f;
            for (int y = 0; y <= h; y++) {
                u8 b;
                if (y == 0) b = BEDROCK;
                else if (y < h - 3) {
                    b = STONE;
                    if (y > 3 && y < h - 1) {
                        float c1 = vn3(x * 0.07f, y * 0.1f, z * 0.07f);
                        float c2 = vn3(x * 0.07f + 43, y * 0.1f + 17, z * 0.07f + 91);
                        if (fabsf(c1 - 0.5f) < 0.055f && fabsf(c2 - 0.5f) < 0.055f) b = AIR;
                    }
                    if (b == STONE) {
                        u32 r = rnd() % 1000;
                        if (r < 14) b = COAL;
                        else if (r < 22 && y < 36) b = IRON;
                        else if (r < 26 && y < 20) b = GOLD;
                        else if (r < 28 && y < 13) b = DIAMOND;
                        else if (r < 40) b = GRAVEL;
                    }
                } else if (y < h) b = (h <= SEA + 1 || desert) ? SAND : DIRT;
                else {
                    if (h <= SEA + 1 || desert) b = SAND;
                    else if (h > 44) b = SNOW;
                    else b = GRASS;
                    if (h < SEA - 3 && (rnd() & 3) == 0) b = GRAVEL;
                }
                world[IDX(x, y, z)] = b;
            }
            for (int y = h + 1; y <= SEA; y++) world[IDX(x, y, z)] = WATER;
        }
    for (int z = 3; z < WZ - 3; z++)
        for (int x = 3; x < WX - 3; x++) {
            int h = hmap[x + WX * z];
            u8 top = world[IDX(x, h, z)];
            if (top == SAND && h > SEA + 1 && h + 4 < WY && rnd() % 220 == 0) {      /* kaktus */
                int ch_ = 1 + rnd() % 3;
                for (int dy = 1; dy <= ch_; dy++) world[IDX(x, h + dy, z)] = CACTUS;
                continue;
            }
            if (top != GRASS || rnd() % 90 != 0) continue;
            int th = 4 + rnd() % 3;
            if (h + th + 2 >= WY) continue;
            for (int dy = th - 2; dy <= th + 1; dy++) {
                int r = dy >= th ? 1 : 2;
                for (int dz = -r; dz <= r; dz++)
                    for (int dx = -r; dx <= r; dx++) {
                        if (r == 2 && abs(dx) == 2 && abs(dz) == 2 && (rnd() & 1)) continue;
                        if (world[IDX(x + dx, h + dy, z + dz)] == AIR) world[IDX(x + dx, h + dy, z + dz)] = LEAVES;
                    }
            }
            for (int dy = 1; dy <= th; dy++) world[IDX(x, h + dy, z)] = LOG;
        }
    for (int z = 0; z < WZ; z++) for (int x = 0; x < WX; x++) update_top(x, z);
}

/* ---------------- oyun durumu ---------------- */
typedef struct { float x, y, z, vx, vy, vz; int ground; float impact; } Ent;
typedef struct { u8 id, n; } Slot;                 /* aletlerde n = dayaniklilik */
typedef struct { int alive, type; Ent e; float yaw, hp, hurt, timer, dx, dz, atk; } Mob;
typedef struct { int alive; u8 id, dur; Ent e; float age, delay; } Item;
typedef struct { float x, y, z, vx, vy, vz, life; u8 r, g, b; } Part;
typedef struct { int hit, x, y, z, px, py, pz; float dist; } Ray;
#define MAXMOB 14
#define MAXITEM 48
#define MAXPART 64
enum { ST_PLAY, ST_MENU, ST_INV, ST_DEAD, ST_HELP, ST_TITLE };

static Ent pl;
static float yaw, pitch, hp = 20, airt = 10, inv_t, atkcd, brkcd, placecd, brk_p, nameT, gt, lastStart = -9, spawnT = 3, wtimer;
static int mode, flying, sprint, hot, state = ST_TITLE, headW, gameReady;
static int brk_x = -1, brk_y, brk_z;
static Slot inv[36];
static Mob mobs[MAXMOB];
static Item items[MAXITEM];
static Part parts[MAXPART];
static Ray gRay;
static float dayT = 0.2f, dayf = 1;
static int timeMode, rdist = 5, lookSens = 3, fov = 70, clouds = 1, cullOn = 1;
static float fovCur = 70;
static float spawnx, spawny, spawnz;
static char msg[64];
static float msgT;
static int menuSel, titleSel, invTab, invCur, invHeld = -1, palCur, recCur, recTop, splashIdx;

static void say(const char *s) { strncpy(msg, s, 63); msg[63] = 0; msgT = 2.5f; }

/* ---- aletler ---- */
#define IT_STICK 32
#define IT_TOOL0 33                                /* 33 + tip*4 + (seviye-1) */
static int is_tool(int id) { return id >= IT_TOOL0 && id < IT_TOOL0 + 16; }
static int tool_type(int id) { return (id - IT_TOOL0) / 4; }
static int tool_tier(int id) { return (id - IT_TOOL0) % 4 + 1; }
static const u8 MAXDUR[4] = {60, 130, 200, 250};
static int maxdur(int id) { return MAXDUR[tool_tier(id) - 1]; }
static const char *TIERN[4] = {"TAHTA", "TAS", "DEMIR", "ELMAS"};
static const char *TYPEN[4] = {"KAZMA", "BALTA", "KUREK", "KILIC"};
static const u8 TIERC[4][3] = {{170,135,80},{130,130,130},{225,225,230},{80,230,220}};
static const char *iname(int id) {
    static char buf[4][32]; static int k;
    if (id < NB) return BI[id].n;
    if (id == IT_STICK) return "CUBUK";
    k = (k + 1) & 3;
    snprintf(buf[k], 32, "%s %s", TIERN[tool_tier(id) - 1], TYPEN[tool_type(id)]);
    return buf[k];
}
static void item_rgb(int id, int *r, int *g, int *b) {
    if (id < NB) { *r = BI[id].c[0]; *g = BI[id].c[1]; *b = BI[id].c[2]; }
    else if (id == IT_STICK) { *r = 120; *g = 85; *b = 50; }
    else { const u8 *c = TIERC[tool_tier(id) - 1]; *r = c[0]; *g = c[1]; *b = c[2]; }
}
static int held_tool(int *type, int *tier) {
    int id = inv[hot].id;
    if (is_tool(id) && inv[hot].n > 0) { *type = tool_type(id); *tier = tool_tier(id); return 1; }
    return 0;
}
static float break_time(u8 b) {
    float h = BI[b].h; int ty, ti, cls = BCLASS[b];
    int has = held_tool(&ty, &ti);
    if (has && cls && ty == cls - 1) return h / (1.0f + ti * 1.5f);
    if (NEEDP[b]) return h * 2.5f;
    return h;
}
static int can_drop(u8 b) {
    if (!NEEDP[b]) return 1;
    int ty, ti;
    return held_tool(&ty, &ti) && ty == 0 && ti >= NEEDP[b];
}
static void wear(int n) {
    if (mode == 0) return;
    Slot *s = &inv[hot];
    if (!is_tool(s->id)) return;
    if (s->n <= n) { s->id = 0; s->n = 0; say("ALET KIRILDI"); } else s->n -= n;
}
static float attack_dmg(void) {
    if (mode == 0) return 20;
    int ty, ti;
    if (held_tool(&ty, &ti)) return ty == 3 ? 5 + ti * 1.5f : 4 + ti * 0.5f;
    return 4;
}

/* ---- envanter ---- */
static int add_tool(u8 id, int dur) {
    for (int i = 0; i < 36; i++) if (!inv[i].id) { inv[i].id = id; inv[i].n = dur; return 0; }
    return 1;
}
static int add_item(u8 id, int n) {
    if (is_tool(id)) { int left = 0; for (int k = 0; k < n; k++) left += add_tool(id, maxdur(id)); return left; }
    for (int i = 0; i < 36 && n > 0; i++)
        if (inv[i].id == id && inv[i].n < 64) { int t = 64 - inv[i].n; if (t > n) t = n; inv[i].n += t; n -= t; }
    for (int i = 0; i < 36 && n > 0; i++)
        if (!inv[i].id) { int t = n > 64 ? 64 : n; inv[i].id = id; inv[i].n = t; n -= t; }
    return n;
}
static int count_item(u8 id) { int c = 0; for (int i = 0; i < 36; i++) if (inv[i].id == id) c += inv[i].n; return c; }
static void remove_item(u8 id, int n) {
    for (int i = 35; i >= 0 && n > 0; i--)
        if (inv[i].id == id) { int t = inv[i].n < n ? inv[i].n : n; inv[i].n -= t; n -= t; if (!inv[i].n) inv[i].id = 0; }
}
static void starter_kit(void) {
    static const u8 k[9] = {GRASS, DIRT, STONE, COBBLE, PLANKS, LOG, GLASS, TNT, WATER};
    memset(inv, 0, sizeof(inv));
    for (int i = 0; i < 9; i++) { inv[i].id = k[i]; inv[i].n = 64; }
}

typedef struct { u8 a, an, b, bn, out, on; } Rec;
static Rec REC[48];
static int NREC;
static void add_rec(u8 a, u8 an, u8 b, u8 bn, u8 out, u8 on) {
    Rec r = {a, an, b, bn, out, on}; REC[NREC++] = r;
}
static void init_recipes(void) {
    NREC = 0;
    add_rec(LOG, 1, 0, 0, PLANKS, 4);
    add_rec(PLANKS, 2, 0, 0, IT_STICK, 4);
    static const u8 MAT[4] = {PLANKS, COBBLE, IRON, DIAMOND};
    static const u8 CNT[4] = {3, 3, 1, 2}, SC[4] = {2, 2, 2, 1};
    for (int ti = 0; ti < 4; ti++)
        for (int ty = 0; ty < 4; ty++)
            add_rec(MAT[ti], CNT[ty], IT_STICK, SC[ty], IT_TOOL0 + ty * 4 + ti, 1);
    add_rec(COBBLE, 1, 0, 0, STONE, 1);
    add_rec(SAND, 2, 0, 0, GLASS, 1);
    add_rec(STONE, 4, 0, 0, BRICK, 4);
    add_rec(PLANKS, 6, 0, 0, BOOKS, 1);
    add_rec(COAL, 2, SAND, 2, TNT, 1);
    add_rec(GOLD, 1, COAL, 1, GLOW, 2);
    add_rec(GRAVEL, 2, 0, 0, COBBLE, 2);
}
static u8 PAL[64];
static int NPAL;
static void init_palette(void) {
    NPAL = 0;
    for (int i = 1; i <= CACTUS; i++) PAL[NPAL++] = i;
    PAL[NPAL++] = IT_STICK;
    for (int i = 0; i < 16; i++) PAL[NPAL++] = IT_TOOL0 + i;
}

/* ---- carpisma ---- */
static int box_hit(float x, float y, float z, float hw, float h) {
    int x0 = (int)floorf(x - hw), x1 = (int)floorf(x + hw);
    int y0 = (int)floorf(y), y1 = (int)floorf(y + h);
    int z0 = (int)floorf(z - hw), z1 = (int)floorf(z + hw);
    for (int j = y0; j <= y1; j++) for (int k = z0; k <= z1; k++) for (int i = x0; i <= x1; i++)
        if (solid_b(gb(i, j, k))) return 1;
    return 0;
}
static int phys_move(Ent *e, float hw, float h, float dt) {
    int blocked = 0;
    float nx = e->x + e->vx * dt;
    if (!box_hit(nx, e->y, e->z, hw, h)) e->x = nx; else { e->vx = 0; blocked = 1; }
    float nz = e->z + e->vz * dt;
    if (!box_hit(e->x, e->y, nz, hw, h)) e->z = nz; else { e->vz = 0; blocked = 1; }
    float ny = e->y + e->vy * dt;
    e->ground = 0;
    if (!box_hit(e->x, ny, e->z, hw, h)) e->y = ny;
    else {
        if (e->vy < 0) { e->ground = 1; e->impact = e->vy; e->y = floorf(e->y + 0.0001f); }
        e->vy = 0;
    }
    return blocked;
}
static int touch_cactus(void) {
    int x0 = (int)floorf(pl.x - 0.45f), x1 = (int)floorf(pl.x + 0.45f);
    int z0 = (int)floorf(pl.z - 0.45f), z1 = (int)floorf(pl.z + 0.45f);
    int y0 = (int)floorf(pl.y), y1 = (int)floorf(pl.y + 1.5f);
    for (int j = y0; j <= y1; j++) for (int k = z0; k <= z1; k++) for (int i = x0; i <= x1; i++)
        if (gb(i, j, k) == CACTUS) return 1;
    return 0;
}

/* ---- parcaciklar / esyalar / patlama ---- */
static void spawn_parts(float x, float y, float z, u8 id, int n) {
    int r, g, b; item_rgb(id, &r, &g, &b);
    for (int i = 0; i < MAXPART && n > 0; i++)
        if (parts[i].life <= 0) {
            Part *p = &parts[i];
            p->x = x + rndf() - 0.5f; p->y = y + rndf() - 0.5f; p->z = z + rndf() - 0.5f;
            p->vx = (rndf() - 0.5f) * 4; p->vy = rndf() * 4 + 1; p->vz = (rndf() - 0.5f) * 4;
            p->life = 0.5f + rndf() * 0.4f;
            int v = (int)(rndf() * 40) - 20;
            p->r = cl(r + v); p->g = cl(g + v); p->b = cl(b + v);
            n--;
        }
}
static void update_parts(float dt) {
    for (int i = 0; i < MAXPART; i++) {
        Part *p = &parts[i];
        if (p->life <= 0) continue;
        p->life -= dt;
        p->vy -= 18 * dt;
        float nx = p->x + p->vx * dt, ny = p->y + p->vy * dt, nz = p->z + p->vz * dt;
        if (solid_b(gb((int)floorf(nx), (int)floorf(ny), (int)floorf(nz)))) { p->vx = p->vz = 0; p->vy = 0; }
        else { p->x = nx; p->y = ny; p->z = nz; }
    }
}
static Item *spawn_item(u8 id, float x, float y, float z, float vx, float vy, float vz, float delay) {
    for (int i = 0; i < MAXITEM; i++)
        if (!items[i].alive) {
            Item *it = &items[i];
            memset(it, 0, sizeof(*it));
            it->alive = 1; it->id = id; it->e.x = x; it->e.y = y; it->e.z = z;
            it->e.vx = vx; it->e.vy = vy; it->e.vz = vz; it->delay = delay;
            return it;
        }
    return NULL;
}
static void hurt(float d) {
    if (mode == 0 || inv_t > 0 || state == ST_DEAD) return;
    hp -= d; inv_t = 0.5f;
    if (hp <= 0) { hp = 0; state = ST_DEAD; }
}
static void settle(int x, int y, int z) {
    while (y > 0) {
        u8 b = gb(x, y, z);
        if (b != SAND && b != GRAVEL) break;
        u8 u = gb(x, y - 1, z);
        if (u != AIR && !ISW(u)) break;
        sb(x, y - 1, z, b); sb(x, y, z, AIR); y--;
    }
}
static void settle_above(int x, int y, int z) {
    for (int yy = y + 1; yy < WY; yy++) {
        u8 b = gb(x, yy, z);
        if (b != SAND && b != GRAVEL) break;
        settle(x, yy, z);
    }
}
static void explode(int cx, int cy, int cz, int r, int depth) {
    for (int dz = -r; dz <= r; dz++) for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++) {
        if (dx * dx + dy * dy + dz * dz > r * r + 1) continue;
        int x = cx + dx, y = cy + dy, z = cz + dz;
        u8 b = gb(x, y, z);
        if (b == AIR || b == BEDROCK || !inb(x, y, z)) continue;
        sb(x, y, z, AIR);
        if (b == TNT && depth < 4) explode(x, y, z, 3, depth + 1);
        else if (mode == 1 && (rnd() & 7) == 0 && !ISW(b)) spawn_item(b == STONE ? COBBLE : b, x + .5f, y + .5f, z + .5f, rndf() * 4 - 2, 4, rndf() * 4 - 2, 0.5f);
    }
    spawn_parts(cx + .5f, cy + .5f, cz + .5f, STONE, 20);
    float px = pl.x - cx - .5f, py = pl.y + 1 - cy - .5f, pz = pl.z - cz - .5f;
    float d = sqrtf(px * px + py * py + pz * pz);
    if (d < 7 && d > 0.01f) { hurt((1 - d / 7) * 14); pl.vx += px / d * 12; pl.vy += 6; pl.vz += pz / d * 12; }
    for (int i = 0; i < MAXMOB; i++) if (mobs[i].alive) {
        float mx = mobs[i].e.x - cx, my = mobs[i].e.y - cy, mz = mobs[i].e.z - cz;
        if (mx * mx + my * my + mz * mz < 49) mobs[i].alive = 0;
    }
}

/* ---- oyuncu ---- */
static void respawn(void) {
    pl.x = spawnx; pl.y = spawny; pl.z = spawnz; pl.vx = pl.vy = pl.vz = 0;
    hp = 20; airt = 10; state = ST_PLAY; flying = 0;
}
static void set_mode(int m) { mode = m; flying = 0; if (m == 0) hp = 20; }

static void new_game(u32 sd) {
    gen_world(sd);
    memset(mobs, 0, sizeof(mobs)); memset(items, 0, sizeof(items)); memset(parts, 0, sizeof(parts));
    int x = WX / 2, z = WZ / 2;
    while (topy[x + WX * z] < SEA && x < WX - 8) x++;
    spawnx = x + .5f; spawnz = z + .5f; spawny = topy[x + WX * z] + 1;
    if (mode == 0) starter_kit(); else memset(inv, 0, sizeof(inv));
    hot = 0; yaw = 0; pitch = 0; dayT = 0.2f;
    respawn();
    for (int i = 0; i < 6; i++) {
        int px = (int)(spawnx + rndf() * 40 - 20), pz = (int)(spawnz + rndf() * 40 - 20);
        if (px < 2 || pz < 2 || px >= WX - 2 || pz >= WZ - 2) continue;
        int y = topy[px + WX * pz];
        if (y >= SEA && gb(px, y, pz) == GRASS) {
            mobs[i].alive = 1; mobs[i].type = 0; mobs[i].hp = 10;
            mobs[i].e.x = px + .5f; mobs[i].e.y = y + 1; mobs[i].e.z = pz + .5f;
        }
    }
    rebuild_all();
    gameReady = 1;
}

/* ---- kaydet / yukle ---- */
typedef struct { char magic[8]; u32 seed; float t, px, py, pz, yaw, pitch, hp; int mode, hot; Slot inv[36]; } SaveHdr;
static const char *SDIR = "ms0:/PSP/GAME/MoronCraft";
static const char *SFILE = "ms0:/PSP/GAME/MoronCraft/world.sav";
#define NW (WX * WY * WZ)

static int save_world(void) {
    sceIoMkdir("ms0:/PSP/GAME", 0777);
    sceIoMkdir(SDIR, 0777);
    FILE *f = fopen(SFILE, "wb");
    if (!f) return 0;
    SaveHdr h; memset(&h, 0, sizeof(h));
    memcpy(h.magic, "MORON03", 8);
    h.seed = seed; h.t = dayT; h.px = pl.x; h.py = pl.y; h.pz = pl.z; h.yaw = yaw; h.pitch = pitch;
    h.hp = hp; h.mode = mode; h.hot = hot; memcpy(h.inv, inv, sizeof(inv));
    fwrite(&h, sizeof(h), 1, f);
    u8 buf[4096]; int bn = 0, i = 0;
    while (i < NW) {
        u8 v = world[i]; int run = 1;
        while (i + run < NW && run < 255 && world[i + run] == v) run++;
        buf[bn++] = run; buf[bn++] = v; i += run;
        if (bn >= 4094) { fwrite(buf, 1, bn, f); bn = 0; }
    }
    if (bn) fwrite(buf, 1, bn, f);
    fclose(f);
    return 1;
}
static int load_world(void) {
    FILE *f = fopen(SFILE, "rb");
    if (!f) return 0;
    SaveHdr h;
    if (fread(&h, sizeof(h), 1, f) != 1 || memcmp(h.magic, "MORON03", 8)) { fclose(f); return 0; }
    u8 buf[4096]; int i = 0, run = -1; size_t r;
    while (i < NW && (r = fread(buf, 1, sizeof(buf), f)) > 0)
        for (size_t k = 0; k < r && i < NW; k++) {
            if (run < 0) run = buf[k];
            else { int n = run < NW - i ? run : NW - i; memset(world + i, buf[k], n); i += n; run = -1; }
        }
    fclose(f);
    if (i < NW) return 0;
    seed = h.seed; dayT = h.t; pl.x = h.px; pl.y = h.py; pl.z = h.pz; yaw = h.yaw; pitch = h.pitch;
    spawnx = h.px; spawny = h.py; spawnz = h.pz;
    hp = h.hp; mode = h.mode; hot = h.hot; memcpy(inv, h.inv, sizeof(inv));
    pl.vx = pl.vy = pl.vz = 0; flying = 0;
    wqh = wqt = 0;
    memset(mobs, 0, sizeof(mobs)); memset(items, 0, sizeof(items)); memset(parts, 0, sizeof(parts));
    for (int z = 0; z < WZ; z++) for (int x = 0; x < WX; x++) update_top(x, z);
    rebuild_all();
    gameReady = 1;
    return 1;
}

/* ---- ray ---- */
static void look_dir(float *dx, float *dy, float *dz) {
    *dx = -sinf(yaw) * cosf(pitch); *dy = sinf(pitch); *dz = -cosf(yaw) * cosf(pitch);
}
static Ray cast(float reach) {
    Ray r; memset(&r, 0, sizeof(r));
    float dx, dy, dz; look_dir(&dx, &dy, &dz);
    float ex = pl.x, ey = pl.y + 1.62f, ez = pl.z;
    int lx = (int)floorf(ex), ly = (int)floorf(ey), lz = (int)floorf(ez);
    for (float t = 0; t < reach; t += 0.04f) {
        int bx = (int)floorf(ex + dx * t), by = (int)floorf(ey + dy * t), bz = (int)floorf(ez + dz * t);
        u8 b = gb(bx, by, bz);
        if (b != AIR && !ISW(b)) {
            r.hit = 1; r.x = bx; r.y = by; r.z = bz; r.px = lx; r.py = ly; r.pz = lz; r.dist = t;
            return r;
        }
        lx = bx; ly = by; lz = bz;
    }
    return r;
}
static int mob_ray(float reach, float *dist) {
    float dx, dy, dz; look_dir(&dx, &dy, &dz);
    float ex = pl.x, ey = pl.y + 1.62f, ez = pl.z;
    for (float t = 0.3f; t < reach; t += 0.1f) {
        float x = ex + dx * t, y = ey + dy * t, z = ez + dz * t;
        for (int i = 0; i < MAXMOB; i++) if (mobs[i].alive) {
            float h = mobs[i].type ? 1.8f : 0.9f, w = mobs[i].type ? 0.35f : 0.45f;
            if (fabsf(x - mobs[i].e.x) < w && fabsf(z - mobs[i].e.z) < w && y > mobs[i].e.y && y < mobs[i].e.y + h) { *dist = t; return i; }
        }
    }
    return -1;
}

static u8 drop_of(u8 b) { return b == STONE ? COBBLE : (b == GRASS ? DIRT : b); }
static void do_break(int x, int y, int z) {
    u8 b = gb(x, y, z);
    if (b == AIR || b == BEDROCK) return;
    if (b == TNT) { sb(x, y, z, AIR); explode(x, y, z, 3, 0); return; }
    spawn_parts(x + .5f, y + .5f, z + .5f, b, 8);
    if (mode == 1) {
        if (can_drop(b)) spawn_item(drop_of(b), x + .5f, y + .5f, z + .5f, rndf() * 2 - 1, 3, rndf() * 2 - 1, 0.3f);
        if (BI[b].h > 0) wear(1);
    }
    sb(x, y, z, AIR);
    settle_above(x, y, z);
}
static void drop_hand(void) {
    Slot *s = &inv[hot];
    if (!s->id || !s->n) return;
    float dx, dy, dz; look_dir(&dx, &dy, &dz);
    Item *it = spawn_item(s->id, pl.x + dx * 0.6f, pl.y + 1.4f + dy * 0.6f, pl.z + dz * 0.6f, dx * 6, dy * 6 + 2, dz * 6, 1.2f);
    if (!it) return;
    if (is_tool(s->id)) {
        it->dur = s->n;
        if (mode == 1) { s->id = 0; s->n = 0; }
    } else if (mode == 1 && --s->n == 0) s->id = 0;
}

/* ---- guncelleme ---- */
static int night(void) { return dayf < 0.35f; }

static void update_player(float dt, const SceCtrlData *pad, u32 pr) {
    u32 B = pad->Buttons;
    float sx = (pad->Lx - 128) / 128.0f, sy = (pad->Ly - 128) / 128.0f;
    if (fabsf(sx) < 0.2f) sx = 0;
    if (fabsf(sy) < 0.2f) sy = 0;
    if (!(B & PSP_CTRL_SELECT)) {
        float ls = (1.4f + lookSens * 0.35f) * dt;
        if (B & PSP_CTRL_TRIANGLE) pitch += ls;
        if (B & PSP_CTRL_CROSS) pitch -= ls;
        if (B & PSP_CTRL_SQUARE) yaw += ls;
        if (B & PSP_CTRL_CIRCLE) yaw -= ls;
        pitch = clampf(pitch, -1.5f, 1.5f);
    }
    if (pr & PSP_CTRL_LEFT) { hot = (hot + 8) % 9; nameT = 1.5f; }
    if (pr & PSP_CTRL_RIGHT) { hot = (hot + 1) % 9; nameT = 1.5f; }
    if (pr & PSP_CTRL_UP) sprint = !sprint;
    if (pr & PSP_CTRL_START) {
        if (mode == 0 && gt - lastStart < 0.3f) { flying = !flying; pl.vy = 0; say(flying ? "UCUS ACIK" : "UCUS KAPALI"); }
        lastStart = gt;
    }
    int inw = ISW(gb((int)floorf(pl.x), (int)floorf(pl.y + 0.3f), (int)floorf(pl.z)));
    headW = ISW(gb((int)floorf(pl.x), (int)floorf(pl.y + 1.62f), (int)floorf(pl.z)));
    float mag = clampf(sqrtf(sx * sx + sy * sy), 0, 1);
    if (mag < 0.1f) sprint = 0;
    float fx = -sinf(yaw), fz = -cosf(yaw), rx = cosf(yaw), rz = -sinf(yaw);
    float wx = fx * (-sy) + rx * sx, wz = fz * (-sy) + rz * sx;
    float wl = sqrtf(wx * wx + wz * wz);
    if (wl > 0) { wx /= wl; wz /= wl; }
    float speed = 4.3f;
    if (sprint) speed = 5.8f;
    if (inw) speed = 2.6f;
    if (flying) speed = sprint ? 18.0f : 11.0f;
    float k = flying ? 8 : (pl.ground ? 14 : 4);
    float a = clampf(k * dt, 0, 1);
    pl.vx += (wx * speed * mag - pl.vx) * a;
    pl.vz += (wz * speed * mag - pl.vz) * a;
    int jump = (B & PSP_CTRL_START) != 0;
    if (flying) {
        pl.vy = jump ? 7 : ((B & PSP_CTRL_DOWN) ? -7 : 0);
    } else if (inw) {
        pl.vy -= 5 * dt;
        if (jump) pl.vy += 20 * dt;
        if (jump && !headW) pl.vy = fmaxf(pl.vy, 5.5f);
        pl.vy = clampf(pl.vy, -3, 5.5f);
    } else {
        pl.vy -= 28 * dt;
        if (pl.vy < -40) pl.vy = -40;
        if (jump && pl.ground) pl.vy = 8.5f;
    }
    int was = pl.ground, bl = 0;
    for (int i = 0; i < 2; i++) bl |= phys_move(&pl, 0.3f, 1.8f, dt * 0.5f);
    /* otomatik basamak: 1 blokluk engelin ustune ziplar */
    if (bl && pl.ground && mag > 0.3f && !flying && !inw && !jump) {
        if (!box_hit(pl.x + wx * 0.5f, pl.y + 1.0f, pl.z + wz * 0.5f, 0.3f, 1.8f)) pl.vy = 8.5f;
    }
    if (pl.ground && !was && mode == 1 && !flying && !inw && pl.impact < -13) hurt((-pl.impact - 13) * 0.7f);
    if (pl.y < -20) { pl.x = spawnx; pl.y = spawny; pl.z = spawnz; hurt(4); }
    if (inv_t > 0) inv_t -= dt;
    if (mode == 1) {
        if (headW) { airt -= dt; if (airt < 0) { airt = 0; hurt(2 * dt * 2); } }
        else airt = fminf(10, airt + dt * 4);
        if (hp < 20) hp = fminf(20, hp + 0.4f * dt);
        if (touch_cactus()) hurt(1);
    } else { hp = 20; airt = 10; }
    /* FOV: kosarken genisler */
    float tf = fov + ((sprint && mag > 0.3f) ? 8.0f : 0.0f);
    fovCur += (tf - fovCur) * clampf(8 * dt, 0, 1);

    atkcd -= dt; brkcd -= dt; placecd -= dt;
    Ray r = cast(5.0f);
    gRay = r;
    if (B & PSP_CTRL_LTRIGGER) {
        float md = 0; int mi = mob_ray(4.0f, &md);
        if (mi >= 0 && (!r.hit || md < r.dist)) {
            brk_p = 0;
            if (atkcd <= 0) {
                atkcd = 0.45f;
                Mob *m = &mobs[mi];
                m->hp -= attack_dmg(); m->hurt = 0.35f;
                wear(1);
                float dx, dy, dz; look_dir(&dx, &dy, &dz);
                m->e.vx = dx * 7; m->e.vz = dz * 7; m->e.vy = 5;
                spawn_parts(m->e.x, m->e.y + 0.8f, m->e.z, m->type ? DIAMOND : DIRT, 4);
                if (m->hp <= 0) {
                    if (m->type == 1 && mode == 1) spawn_item(IT_STICK, m->e.x, m->e.y + .5f, m->e.z, 0, 3, 0, 0.3f);
                    m->alive = 0;
                }
            }
        } else if (r.hit && gb(r.x, r.y, r.z) != BEDROCK) {
            if (r.x != brk_x || r.y != brk_y || r.z != brk_z) { brk_x = r.x; brk_y = r.y; brk_z = r.z; brk_p = 0; }
            if (mode == 0) { if (brkcd <= 0) { do_break(r.x, r.y, r.z); brkcd = 0.22f; } }
            else {
                brk_p += dt;
                if (brk_p >= break_time(gb(r.x, r.y, r.z))) { do_break(r.x, r.y, r.z); brk_p = 0; }
            }
        } else brk_p = 0;
    } else { brk_p = 0; brk_x = -1; }
    if ((B & PSP_CTRL_RTRIGGER) && placecd <= 0 && r.hit) {
        placecd = 0.22f;
        u8 id = inv[hot].id;
        if (id && id < NB && inv[hot].n > 0) {
            u8 pb = gb(r.px, r.py, r.pz);
            int ov = fabsf(pl.x - (r.px + .5f)) < 0.8f && fabsf(pl.z - (r.pz + .5f)) < 0.8f && pl.y < r.py + 1 && pl.y + 1.8f > r.py;
            if ((pb == AIR || ISW(pb)) && !ov && inb(r.px, r.py, r.pz)) {
                sb(r.px, r.py, r.pz, id);
                settle(r.px, r.py, r.pz);
                if (mode == 1 && --inv[hot].n == 0) inv[hot].id = 0;
            }
        }
    }
}

static void spawn_mob(int type, float x, float y, float z) {
    for (int i = 0; i < MAXMOB; i++) if (!mobs[i].alive) {
        memset(&mobs[i], 0, sizeof(Mob));
        mobs[i].alive = 1; mobs[i].type = type; mobs[i].hp = type ? 20 : 10;
        mobs[i].e.x = x; mobs[i].e.y = y; mobs[i].e.z = z;
        return;
    }
}
static void try_spawn(void) {
    int pigs = 0, cnt = 0;
    for (int i = 0; i < MAXMOB; i++) if (mobs[i].alive) { cnt++; if (!mobs[i].type) pigs++; }
    if (cnt >= MAXMOB) return;
    float a = rndf() * 2 * PI, d = 14 + rndf() * 22;
    int x = (int)(pl.x + cosf(a) * d), z = (int)(pl.z + sinf(a) * d);
    if (x < 2 || z < 2 || x >= WX - 2 || z >= WZ - 2) return;
    int y = topy[x + WX * z];
    if (y < 0 || gb(x, y + 1, z) != AIR || gb(x, y + 2, z) != AIR) return;
    if (mode == 1 && night() && rndf() < 0.7f) spawn_mob(1, x + .5f, y + 1, z + .5f);
    else if (pigs < 8 && !night() && gb(x, y, z) == GRASS) spawn_mob(0, x + .5f, y + 1, z + .5f);
}
static void update_mobs(float dt) {
    spawnT -= dt;
    if (spawnT <= 0) { spawnT = 3; try_spawn(); }
    for (int i = 0; i < MAXMOB; i++) {
        Mob *m = &mobs[i];
        if (!m->alive) continue;
        float dx = pl.x - m->e.x, dz = pl.z - m->e.z, d = sqrtf(dx * dx + dz * dz) + 0.001f;
        if (d > 80) { m->alive = 0; continue; }
        if (m->hurt > 0) m->hurt -= dt;
        float wx = 0, wz = 0, sp = 1.1f;
        if (m->type == 1) {
            sp = 2.6f;
            if (d < 28) { wx = dx / d; wz = dz / d; }
            m->atk -= dt;
            if (d < 1.1f && fabsf(pl.y - m->e.y) < 1.6f && m->atk <= 0) {
                m->atk = 1; hurt(3);
                pl.vx += dx / d * 6; pl.vz += dz / d * 6; pl.vy = 4;
            }
            if (dayf > 0.6f && lit((int)m->e.x, (int)m->e.y + 1, (int)m->e.z)) { m->hp -= dt * 2; m->hurt = 0.1f; if (m->hp <= 0) m->alive = 0; }
        } else {
            m->timer -= dt;
            if (m->timer <= 0) {
                m->timer = 2 + rndf() * 4;
                if (rndf() < 0.6f) { float a = rndf() * 2 * PI; m->dx = cosf(a); m->dz = sinf(a); } else m->dx = m->dz = 0;
            }
            wx = m->dx; wz = m->dz;
        }
        if (wx || wz) m->yaw = atan2f(-wx, -wz);
        float kk = clampf(8 * dt, 0, 1);
        m->e.vx += (wx * sp - m->e.vx) * kk;
        m->e.vz += (wz * sp - m->e.vz) * kk;
        int inw = ISW(gb((int)floorf(m->e.x), (int)floorf(m->e.y + 0.2f), (int)floorf(m->e.z)));
        m->e.vy -= (inw ? 4 : 26) * dt;
        if (inw) m->e.vy = fmaxf(m->e.vy, -1.5f) + 12 * dt;
        float hw = m->type ? 0.3f : 0.4f, h = m->type ? 1.8f : 0.9f;
        int bl = phys_move(&m->e, hw, h, dt);
        if (bl && m->e.ground && (wx || wz)) m->e.vy = 7.5f;
        if (m->e.y < -10) m->alive = 0;
    }
}
static void update_items(float dt) {
    for (int i = 0; i < MAXITEM; i++) {
        Item *it = &items[i];
        if (!it->alive) continue;
        it->age += dt;
        if (it->age > 300) { it->alive = 0; continue; }
        it->e.vy -= 20 * dt;
        if (it->e.ground) { it->e.vx *= 0.8f; it->e.vz *= 0.8f; }
        phys_move(&it->e, 0.15f, 0.3f, dt);
        if (it->e.y < -10) { it->alive = 0; continue; }
        if (it->age > it->delay) {
            float dx = pl.x - it->e.x, dy = pl.y + 0.8f - it->e.y, dz = pl.z - it->e.z;
            if (dx * dx + dy * dy + dz * dz < 2.0f) {
                int ok = is_tool(it->id) ? add_tool(it->id, it->dur ? it->dur : maxdur(it->id)) == 0
                                         : add_item(it->id, 1) == 0;
                if (ok) it->alive = 0;
            }
        }
    }
}
static void update_time(float dt) {
    if (timeMode == 0) dayT += dt / 600.0f;
    else dayT = timeMode == 1 ? 0.25f : 0.75f;
    if (dayT >= 1) dayT -= 1;
    dayf = clampf(sinf(dayT * 2 * PI) * 2.0f + 0.4f, 0, 1);
}

/* ---------------- kamera / frustum ---------------- */
static float cam_f[3], cam_r[3], cam_u[3], cam_e[3];
static float tanH, tanV, secH, secV, focal;
static void setup_camera(void) {
    float cp = cosf(pitch), sp = sinf(pitch), cyw = cosf(yaw), syw = sinf(yaw);
    cam_f[0] = -syw * cp; cam_f[1] = sp; cam_f[2] = -cyw * cp;
    cam_r[0] = cyw; cam_r[1] = 0; cam_r[2] = -syw;
    cam_u[0] = syw * sp; cam_u[1] = cp; cam_u[2] = cyw * sp;
    cam_e[0] = pl.x; cam_e[1] = pl.y + 1.62f; cam_e[2] = pl.z;
    float tv = tanf(fovCur * 0.5f * PI / 180.0f);
    tanV = tv; tanH = tv * 16.0f / 9.0f;
    secV = sqrtf(1 + tv * tv); secH = sqrtf(1 + tanH * tanH);
    focal = 136.0f / tv;
}
static int sphere_vis(float cx, float cy, float cz, float R, float far_) {
    float vx = cx - cam_e[0], vy = cy - cam_e[1], vz = cz - cam_e[2];
    float z = vx * cam_f[0] + vy * cam_f[1] + vz * cam_f[2];
    if (z < -R || z > far_ + R) return 0;
    float x = vx * cam_r[0] + vz * cam_r[2];
    if (fabsf(x) > z * tanH + R * secH) return 0;
    float y = vx * cam_u[0] + vy * cam_u[1] + vz * cam_u[2];
    if (fabsf(y) > z * tanV + R * secV) return 0;
    return 1;
}
static int project(float dx, float dy, float dz, int *sx, int *sy) {   /* yon -> ekran */
    float z = dx * cam_f[0] + dy * cam_f[1] + dz * cam_f[2];
    if (z < 0.05f) return 0;
    float xr = dx * cam_r[0] + dz * cam_r[2];
    float yu = dx * cam_u[0] + dy * cam_u[1] + dz * cam_u[2];
    *sx = (int)(240 + xr * focal / z);
    *sy = (int)(136 - yu * focal / z);
    return 1;
}

/* ---------------- 3D cizim ---------------- */
static const int BQ[6][4] = {{1,3,7,5},{4,6,2,0},{2,6,7,3},{0,1,5,4},{4,5,7,6},{1,0,2,3}};
static const float BSH[6] = {0.78f, 0.78f, 1.0f, 0.5f, 0.88f, 0.88f};
static void box(float cx, float cy, float cz, float hx, float hy, float hz, float yw, int r, int g, int b) {
    V3 *v = sceGuGetMemory(36 * sizeof(V3));
    float s = sinf(yw), c = cosf(yw), px[8], py[8], pz[8];
    for (int i = 0; i < 8; i++) {
        float lx = (i & 1) ? hx : -hx, ly = (i & 2) ? hy : -hy, lz = (i & 4) ? hz : -hz;
        px[i] = cx + lx * c + lz * s; py[i] = cy + ly; pz[i] = cz - lx * s + lz * c;
    }
    static const int T[6] = {0, 1, 2, 0, 2, 3};
    int k = 0;
    for (int f = 0; f < 6; f++) {
        float sh = BSH[f];
        u32 cc = RGBA(cl((int)(r * sh)), cl((int)(g * sh)), cl((int)(b * sh)), 255);
        for (int t = 0; t < 6; t++) {
            int i = BQ[f][T[t]];
            v[k].u = 0; v[k].v = 0; v[k].c = cc; v[k].x = px[i]; v[k].y = py[i]; v[k].z = pz[i]; k++;
        }
    }
    sceGumDrawArray(GU_TRIANGLES, VT3, 36, 0, v);
}
static void draw_mobs(void) {
    for (int i = 0; i < MAXMOB; i++) {
        Mob *m = &mobs[i];
        if (!m->alive) continue;
        float dx = m->e.x - pl.x, dz = m->e.z - pl.z;
        if (dx * dx + dz * dz > 3600) continue;
        if (!sphere_vis(m->e.x, m->e.y + 0.9f, m->e.z, 1.5f, 200)) continue;
        int f = m->hurt > 0;
        float x = m->e.x, y = m->e.y, z = m->e.z, w = m->yaw;
        float fx = -sinf(w), fz = -cosf(w);
        if (m->type == 1) {
            box(x, y + 0.45f, z, 0.25f, 0.45f, 0.15f, w, f ? 255 : 40, f ? 60 : 60, f ? 60 : 150);
            box(x, y + 1.2f, z, 0.25f, 0.3f, 0.15f, w, f ? 255 : 0, f ? 60 : 160, f ? 60 : 160);
            box(x, y + 1.65f, z, 0.25f, 0.25f, 0.25f, w, f ? 255 : 80, f ? 60 : 140, f ? 60 : 70);
            box(x + fx * 0.3f, y + 1.3f, z + fz * 0.3f, 0.5f, 0.1f, 0.1f, w, f ? 255 : 80, f ? 60 : 140, f ? 60 : 70);
        } else {
            box(x, y + 0.5f, z, 0.3f, 0.25f, 0.5f, w, f ? 255 : 235, f ? 60 : 150, f ? 60 : 160);
            box(x + fx * 0.55f, y + 0.65f, z + fz * 0.55f, 0.22f, 0.22f, 0.2f, w, f ? 255 : 240, f ? 60 : 165, f ? 60 : 170);
            box(x, y + 0.12f, z, 0.25f, 0.12f, 0.4f, w, 200, f ? 40 : 120, f ? 40 : 130);
        }
    }
    for (int i = 0; i < MAXITEM; i++) {
        Item *it = &items[i];
        if (!it->alive) continue;
        float bob = sinf(gt * 3 + i) * 0.05f;
        int r, g, b; item_rgb(it->id, &r, &g, &b);
        box(it->e.x, it->e.y + 0.2f + bob, it->e.z, 0.14f, 0.14f, 0.14f, gt * 2, r, g, b);
    }
    for (int i = 0; i < MAXPART; i++) {
        Part *p = &parts[i];
        if (p->life <= 0) continue;
        box(p->x, p->y, p->z, 0.05f, 0.05f, 0.05f, 0, p->r, p->g, p->b);
    }
}
static void draw_clouds(void) {
    if (!clouds) return;
    const float CELL = 14.0f, H = WY + 12.0f;
    float off = gt * 1.3f;
    int base = (int)floorf(off / CELL);
    float fr = off - base * CELL;
    int cx0 = (int)floorf(pl.x / CELL), cz0 = (int)floorf(pl.z / CELL);
    static unsigned char cf[17][17];
    int n = 0;
    for (int j = 0; j < 17; j++) for (int i = 0; i < 17; i++) {
        int ix = cx0 + i - 8, iz = cz0 + j - 8;
        cf[j][i] = vn2((ix + base) * 0.28f, iz * 0.28f) > 0.55f;
        n += cf[j][i];
    }
    if (!n) return;
    V3 *v = sceGuGetMemory(n * 6 * sizeof(V3));
    int c = (int)(70 + 185 * dayf);
    u32 col = RGBA(c, c, cl(c + 8), 190);
    int k = 0;
    for (int j = 0; j < 17; j++) for (int i = 0; i < 17; i++) {
        if (!cf[j][i]) continue;
        float x0 = (cx0 + i - 8) * CELL - fr, z0 = (cz0 + j - 8) * CELL, x1 = x0 + CELL, z1 = z0 + CELL;
        float X[4] = {x0, x1, x1, x0}, Z[4] = {z0, z0, z1, z1};
        static const int T[6] = {0, 1, 2, 0, 2, 3};
        for (int t = 0; t < 6; t++) {
            v[k].u = 0; v[k].v = 0; v[k].c = col; v[k].x = X[T[t]]; v[k].y = H; v[k].z = Z[T[t]]; k++;
        }
    }
    sceGumDrawArray(GU_TRIANGLES, VT3, k, 0, v);
}
static void outline(int x, int y, int z) {
    V3 *v = sceGuGetMemory(24 * sizeof(V3));
    static const int E[12][2] = {{0,1},{2,3},{4,5},{6,7},{0,2},{1,3},{4,6},{5,7},{0,4},{1,5},{2,6},{3,7}};
    int k = 0;
    for (int e = 0; e < 12; e++) for (int j = 0; j < 2; j++) {
        int i = E[e][j];
        v[k].u = 0; v[k].v = 0; v[k].c = RGBA(0, 0, 0, 255);
        v[k].x = x + ((i & 1) ? 1.003f : -0.003f);
        v[k].y = y + ((i & 2) ? 1.003f : -0.003f);
        v[k].z = z + ((i & 4) ? 1.003f : -0.003f);
        k++;
    }
    sceGumDrawArray(GU_LINES, VT3, 24, 0, v);
}
static void draw_svb(SVB *b) {
    int n = b->n, off = 0;
    while (n > 0) {
        int k = n > 60000 ? 60000 : n;
        sceGumDrawArray(GU_TRIANGLES, VT3, k, 0, b->v + off);
        off += k; n -= k;
    }
}

/* ---------------- HUD ---------------- */
static const char *TI[5][8] = {
    {"..HHHH..", ".H...SH.", "....S..H", "...S....", "..S.....", ".S......", "S.......", "........"},
    {"..HHH...", ".HHHHS..", ".HHH.S..", ".....S..", "....S...", "...S....", "..S.....", ".S......"},
    {".....HH.", "....HHH.", "....HHS.", "...S.H..", "..S.....", ".S......", "S.......", "........"},
    {"......HH", ".....HH.", "....HH..", ".H.HH...", "..HH....", ".SH.....", "S.S.....", "........"},
    {"......S.", ".....S..", "....S...", "...S....", "..S.....", ".S......", "S.......", "........"}
};
static void tool_icon(int x, int y, int s, u8 id) {
    int pat = id == IT_STICK ? 4 : tool_type(id);
    int c = s / 8; if (c < 1) c = 1;
    int ox = x + (s - 8 * c) / 2, oy = y + (s - 8 * c) / 2;
    u32 hc = id == IT_STICK ? RGBA(120, 85, 50, 255) : RGBA(TIERC[tool_tier(id) - 1][0], TIERC[tool_tier(id) - 1][1], TIERC[tool_tier(id) - 1][2], 255);
    u32 sc = RGBA(120, 85, 50, 255);
    for (int r = 0; r < 8; r++) for (int k = 0; k < 8; k++) {
        char ch = TI[pat][r][k];
        if (ch == 'H') rect(ox + k * c, oy + r * c, c, c, hc);
        else if (ch == 'S') rect(ox + k * c, oy + r * c, c, c, sc);
    }
}
static void icon(int x, int y, int s, u8 id) {
    if (!id) return;
    if (id < NB) tex_icon(x, y, s, TT[id][1]);
    else tool_icon(x, y, s, id);
}
static void slot_draw(int x, int y, int s, Slot *sl, int selected, int held) {
    rect(x, y, s, s, RGBA(0, 0, 0, 150));
    if (selected) { rect(x - 2, y - 2, s + 4, 2, 0xFFFFFFFF); rect(x - 2, y + s, s + 4, 2, 0xFFFFFFFF);
                    rect(x - 2, y, 2, s, 0xFFFFFFFF); rect(x + s, y, 2, s, 0xFFFFFFFF); }
    if (held) rect(x, y, s, s, RGBA(255, 200, 0, 120));
    if (!sl->id) return;
    icon(x + 3, y + 3, s - 6, sl->id);
    if (is_tool(sl->id)) {
        int mx = maxdur(sl->id);
        if (sl->n < mx) {
            float f = (float)sl->n / mx;
            rect(x + 3, y + s - 4, s - 6, 2, RGBA(0, 0, 0, 255));
            rect(x + 3, y + s - 4, (int)((s - 6) * f), 2, f > 0.5f ? 0xFF00DD00 : (f > 0.25f ? 0xFF00DDDD : 0xFF0000EE));
        }
    } else if (sl->n > 1 && !(mode == 0 && sl->n == 64)) {
        char b[8]; snprintf(b, sizeof(b), "%d", sl->n);
        ptext(x + s - 4 * (int)strlen(b) - 2, y + s - 7, 1, 0xFFFFFFFF, b);
    }
}
static void draw_hud(float fps) {
    rect(SCR_W / 2 - 6, SCR_H / 2 - 1, 12, 2, RGBA(255, 255, 255, 200));
    rect(SCR_W / 2 - 1, SCR_H / 2 - 6, 2, 12, RGBA(255, 255, 255, 200));
    int hx = (SCR_W - 9 * 24) / 2, hy = SCR_H - 28;
    rect(hx - 3, hy - 3, 9 * 24 + 4, 28, RGBA(0, 0, 0, 90));
    for (int i = 0; i < 9; i++) slot_draw(hx + i * 24, hy, 22, &inv[i], i == hot, 0);
    if (nameT > 0 && inv[hot].id) ctext(SCR_W / 2, hy - 28 - (mode == 1 ? 12 : 0), 1, 0xFFFFFFFF, iname(inv[hot].id));
    if (mode == 1) {
        for (int i = 0; i < 10; i++) {
            int x = hx + i * 9, y = hy - 11;
            rect(x, y, 8, 7, RGBA(60, 0, 0, 220));
            if (hp >= i * 2 + 2) rect(x, y, 8, 7, RGBA(230, 30, 30, 255));
            else if (hp >= i * 2 + 1) rect(x, y, 4, 7, RGBA(230, 30, 30, 255));
        }
        if (headW || airt < 10)
            for (int i = 0; i < (int)ceilf(airt); i++) rect(hx + 216 - 9 - i * 9, hy - 11, 7, 7, RGBA(150, 200, 255, 230));
    }
    if (brk_p > 0 && brk_x >= 0) {
        float need = break_time(gb(brk_x, brk_y, brk_z));
        if (need > 0) { rect(SCR_W / 2 - 20, SCR_H / 2 + 14, 40, 3, RGBA(0, 0, 0, 160)); rect(SCR_W / 2 - 20, SCR_H / 2 + 14, (int)(40 * clampf(brk_p / need, 0, 1)), 3, 0xFF00FF00); }
    }
    char b[96];
    int hh = (int)(dayT * 24 + 6) % 24, mm = (int)(dayT * 24 * 60) % 60;
    snprintf(b, sizeof(b), "X%d Y%d Z%d  %02d:%02d  FPS %d", (int)pl.x, (int)pl.y, (int)pl.z, hh, mm, (int)fps);
    ptext(4, 4, 1, 0xFFFFFFFF, b);
    ptext(4, 12, 1, 0xFFAAFFAA, mode == 0 ? (flying ? "YARATICI - UCUYOR" : "YARATICI") : "HAYATTA KALMA");
    if (msgT > 0) ctext(SCR_W / 2, 40, 2, 0xFF55FFFF, msg);
}

#define NMENU 14
static const char *MENU_N[NMENU] = {"DEVAM ET", "OYUN MODU", "ZAMAN", "GORUS MESAFESI", "BAKIS HIZI", "GORUS ACISI",
                                    "BULUTLAR", "YUZ ELEME", "KONTROLLER", "DUNYAYI KAYDET", "DUNYAYI YUKLE",
                                    "YENI DUNYA", "ANA MENU", "OYUNDAN CIK"};
static void draw_menu(void) {
    rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 0, 150));
    ctext(SCR_W / 2, 6, 3, 0xFF55FF55, "MORONCRAFT");
    for (int i = 0; i < NMENU; i++) {
        int y = 28 + i * 15;
        char b[64];
        const char *tt = MENU_N[i];
        if (i == 1) snprintf(b, sizeof(b), "%s: %s", tt, mode ? "HAYATTA KALMA" : "YARATICI");
        else if (i == 2) snprintf(b, sizeof(b), "%s: %s", tt, timeMode == 0 ? "DONGU" : (timeMode == 1 ? "GUNDUZ" : "GECE"));
        else if (i == 3) snprintf(b, sizeof(b), "%s: < %d >", tt, rdist);
        else if (i == 4) snprintf(b, sizeof(b), "%s: < %d >", tt, lookSens);
        else if (i == 5) snprintf(b, sizeof(b), "%s: < %d >", tt, fov);
        else if (i == 6) snprintf(b, sizeof(b), "%s: %s", tt, clouds ? "ACIK" : "KAPALI");
        else if (i == 7) snprintf(b, sizeof(b), "%s: %s", tt, cullOn ? "ACIK" : "KAPALI");
        else snprintf(b, sizeof(b), "%s", tt);
        if (i == menuSel) rect(SCR_W / 2 - 140, y - 2, 280, 14, RGBA(255, 255, 255, 60));
        ctext(SCR_W / 2, y, 2, i == menuSel ? 0xFF55FFFF : 0xFFFFFFFF, b);
    }
    ctext(SCR_W / 2, SCR_H - 8, 1, 0xFFAAAAAA, "D-PAD: SEC   X: ONAY   O: GERI");
}
static void draw_help(void) {
    rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 0, 200));
    ctext(SCR_W / 2, 10, 2, 0xFF55FF55, "KONTROLLER");
    static const char *L[] = {
        "ANALOG: YURU", "UCGEN / X: YUKARI / ASAGI BAK", "KARE / DAIRE: SOLA / SAGA BAK",
        "START: ZIPLA (CIFT BAS: UCUS)", "SELECT 2 KEZ: MENU", "SELECT + KARE: ESYA AT",
        "SELECT + UCGEN: ENVANTER", "L: KIR / SALDIR   R: BLOK KOY", "D-PAD SOL/SAG: HOTBAR",
        "D-PAD YUKARI: KOSU   ASAGI: ALCAL(UCARKEN)"
    };
    for (int i = 0; i < 10; i++) ptext(30, 40 + i * 18, 1, 0xFFFFFFFF, L[i]);
    ctext(SCR_W / 2, SCR_H - 14, 1, 0xFFAAAAAA, "GERI: HERHANGI BIR TUS");
}

static int vis_to_slot(int c) { return c < 27 ? 9 + c : c - 27; }
static void draw_inv(void) {
    rect(0, 0, SCR_W, SCR_H, RGBA(0, 0, 0, 170));
    const char *t0 = mode == 0 ? "BLOKLAR" : "URETIM";
    rect(SCR_W / 2 - 110, 8, 105, 16, invTab == 0 ? RGBA(255,255,255,90) : RGBA(255,255,255,25));
    rect(SCR_W / 2 + 5, 8, 105, 16, invTab == 1 ? RGBA(255,255,255,90) : RGBA(255,255,255,25));
    ctext(SCR_W / 2 - 57, 12, 1, 0xFFFFFFFF, t0);
    ctext(SCR_W / 2 + 57, 12, 1, 0xFFFFFFFF, "ENVANTER");
    ctext(SCR_W / 2, 28, 1, 0xFFAAAAAA, "L / R: SEKME   X: SEC   O: KAPAT");
    if (invTab == 1) {
        for (int c = 0; c < 36; c++) {
            int row = c / 9, col = c % 9;
            int x = 100 + col * 31, y = 50 + row * 31 + (row == 3 ? 8 : 0);
            int s = vis_to_slot(c);
            slot_draw(x, y, 28, &inv[s], c == invCur, s == invHeld);
        }
        int s = vis_to_slot(invCur);
        if (inv[s].id) ctext(SCR_W / 2, 200, 2, 0xFFFFFF55, iname(inv[s].id));
    } else if (mode == 0) {
        for (int i = 0; i < NPAL; i++) {
            int x = 108 + (i % 8) * 33, y = 40 + (i / 8) * 33;
            Slot sl; sl.id = PAL[i]; sl.n = is_tool(PAL[i]) ? maxdur(PAL[i]) : 64;
            slot_draw(x, y, 28, &sl, i == palCur, 0);
        }
        ctext(SCR_W / 2, 212, 2, 0xFFFFFF55, iname(PAL[palCur]));
        for (int i = 0; i < 9; i++) slot_draw(132 + i * 24, 238, 22, &inv[i], i == hot, 0);
    } else {
        if (recCur < recTop) recTop = recCur;
        if (recCur >= recTop + 8) recTop = recCur - 7;
        for (int j = 0; j < 8 && recTop + j < NREC; j++) {
            int i = recTop + j;
            const Rec *r = &REC[i];
            int ok = count_item(r->a) >= r->an && (!r->b || count_item(r->b) >= r->bn);
            int y = 44 + j * 22;
            if (i == recCur) rect(40, y - 3, 400, 20, RGBA(255, 255, 255, 60));
            char b[112];
            if (r->b) snprintf(b, sizeof(b), "%d %s + %d %s = %d %s", r->an, iname(r->a), r->bn, iname(r->b), r->on, iname(r->out));
            else snprintf(b, sizeof(b), "%d %s = %d %s", r->an, iname(r->a), r->on, iname(r->out));
            ptext(48, y, 2, ok ? 0xFF55FF55 : 0xFF7777FF, b);
        }
        char b[24]; snprintf(b, sizeof(b), "%d / %d", recCur + 1, NREC);
        ctext(SCR_W / 2, 226, 1, 0xFFAAAAAA, b);
    }
}

/* ---------------- kare cizimi ---------------- */
static void begin_list(void) {
    sceGuStart(GU_DIRECT, list);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexImage(0, 128, 128, 128, atlas);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);
    sceGuTexWrap(GU_CLAMP, GU_CLAMP);
    sceGuTexScale(1.0f, 1.0f);
    sceGuTexOffset(0.0f, 0.0f);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuDisable(GU_CULL_FACE);
    sceGuDisable(GU_FOG);
}
static void end_list(void) {
    flush2d();
    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

static void frame(float dt, float fps) {
    setup_camera();
    static const u8 DT[3] = {60, 120, 230}, DH[3] = {150, 205, 240}, NT[3] = {2, 3, 12}, NH[3] = {10, 14, 34}, DUSK[3] = {255, 140, 70};
    float a = dayT * 2 * PI, sunh = sinf(a);
    float dk = clampf(1 - fabsf(sunh) / 0.4f, 0, 1) * 0.6f;
    u8 tc[3], hc[3];
    for (int i = 0; i < 3; i++) {
        tc[i] = (u8)lerp(NT[i], DT[i], dayf);
        float h = lerp(NH[i], DH[i], dayf);
        hc[i] = (u8)lerp(h, DUSK[i], dk);
    }
    u32 topc = RGBA(tc[0], tc[1], tc[2], 255), horc = RGBA(hc[0], hc[1], hc[2], 255);
    u32 botc = RGBA(hc[0] * 85 / 100, hc[1] * 85 / 100, hc[2] * 85 / 100, 255);

    begin_list();
    sceGuClearColor(topc);
    sceGuClearDepth(0);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuEnable(GU_BLEND);
    /* gokyuzu gradyani + yildiz / gunes / ay (kamera ile birlikte doner) */
    int hy = (int)clampf(136 + tanf(pitch) * focal, -300, 600);
    quad_grad(hy - 230, hy, topc, horc);
    quad_grad(hy, hy + 300, horc, botc);
    if (dayf < 0.9f) {
        int sa = (int)((1 - dayf) * 255);
        for (int i = 0; i < 60; i++) {
            float ux = hf(i, 11, 3) * 2 - 1, uy = hf(i, 12, 3) * 0.9f + 0.1f, uz = hf(i, 13, 3) * 2 - 1;
            float l = sqrtf(ux * ux + uy * uy + uz * uz);
            int sx, sy;
            if (project(ux / l, uy / l, uz / l, &sx, &sy)) rect(sx, sy, 2, 2, RGBA(255, 255, 255, sa));
        }
    }
    {
        float dx = cosf(a), dy = sinf(a), dz = 0.3f, l = sqrtf(dx * dx + dy * dy + dz * dz);
        int sx, sy;
        if (project(dx / l, dy / l, dz / l, &sx, &sy)) {
            rect(sx - 14, sy - 14, 28, 28, RGBA(255, 220, 80, 255));
            rect(sx - 9, sy - 9, 18, 18, RGBA(255, 250, 180, 255));
        }
        if (project(-dx / l, -dy / l, -dz / l, &sx, &sy)) {
            rect(sx - 10, sy - 10, 20, 20, RGBA(225, 230, 240, 255));
            rect(sx - 5, sy - 6, 4, 4, RGBA(190, 195, 210, 255));
            rect(sx + 2, sy + 1, 5, 5, RGBA(190, 195, 210, 255));
        }
    }
    flush2d();

    /* 3D dunya */
    sceGuEnable(GU_DEPTH_TEST); sceGuDisable(GU_BLEND);
    sceGuEnable(GU_FOG);
    float fogfar = headW ? 18.0f : rdist * CS - 4.0f;
    sceGuFog(fogfar * 0.45f, fogfar, headW ? RGBA(20, 60, 160, 255) : horc);
    sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity();
    sceGumPerspective(fovCur, 16.0f / 9.0f, 0.25f, 300.0f);
    sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
    sceGumRotateX(-pitch); sceGumRotateY(-yaw);
    ScePspFVector3 tr = {-cam_e[0], -cam_e[1], -cam_e[2]};
    sceGumTranslate(&tr);
    sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();

    int rebuilt = 0;
    for (int i = 0; i < NSEC && rebuilt < 6; i++)
        if (sec[i].dirty) {
            int cx = i % NCX, cz = (i / NCX) % NCZ, cy = i / (NCX * NCZ);
            build_sec(cx, cy, cz); rebuilt++;
        }
    if (rebuilt) sceKernelDcacheWritebackAll();

    int vis_[NSEC], nv = 0;
    float R2 = (rdist * CS + 14.0f) * (rdist * CS + 14.0f);
    for (int cy = 0; cy < NCY; cy++) for (int cz = 0; cz < NCZ; cz++) for (int cx = 0; cx < NCX; cx++) {
        int i = SI(cx, cy, cz);
        if (!sec[i].op.n && !sec[i].tr.n) continue;
        float mx = cx * CS + 8, my = cy * CS + 8, mz = cz * CS + 8;
        float dx = mx - pl.x, dz = mz - pl.z;
        if (dx * dx + dz * dz > R2) continue;
        if (!sphere_vis(mx, my, mz, 14.0f, rdist * CS + 16.0f)) continue;
        vis_[nv++] = i;
    }
    sceGuEnable(GU_TEXTURE_2D);
    if (cullOn) sceGuEnable(GU_CULL_FACE);
    for (int i = 0; i < nv; i++) if (sec[vis_[i]].op.n) draw_svb(&sec[vis_[i]].op);
    sceGuDisable(GU_CULL_FACE);
    sceGuDisable(GU_TEXTURE_2D);
    draw_mobs();
    if (state == ST_PLAY && gRay.hit) outline(gRay.x, gRay.y, gRay.z);
    sceGuEnable(GU_TEXTURE_2D);
    sceGuEnable(GU_BLEND); sceGuDepthMask(GU_TRUE);
    for (int i = 0; i < nv; i++) if (sec[vis_[i]].tr.n) draw_svb(&sec[vis_[i]].tr);
    sceGuDisable(GU_TEXTURE_2D);
    draw_clouds();
    sceGuDepthMask(GU_FALSE);

    /* 2D bindirme */
    sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_FOG);
    if (dayf < 0.95f) rect(0, 0, SCR_W, SCR_H, RGBA(5, 8, 40, (int)((1 - dayf) * 105)));
    if (headW) rect(0, 0, SCR_W, SCR_H, RGBA(20, 60, 160, 110));
    if (inv_t > 0.25f) rect(0, 0, SCR_W, SCR_H, RGBA(255, 0, 0, 70));
    draw_hud(fps);
    if (state == ST_MENU) draw_menu();
    else if (state == ST_INV) draw_inv();
    else if (state == ST_HELP) draw_help();
    else if (state == ST_DEAD) {
        rect(0, 0, SCR_W, SCR_H, RGBA(120, 0, 0, 160));
        ctext(SCR_W / 2, 100, 4, 0xFFFFFFFF, "OLDUN!");
        ctext(SCR_W / 2, 150, 2, 0xFFFFFFFF, "X: YENIDEN DOGUN");
    }
    end_list();
}

/* ---------------- ana menu ---------------- */
static const char *SPL[] = {"BLOKLARIN EFENDISI!", "PSP DE CALISIR!", "TNT YE DOKUNMA!", "KAKTUSA SARILMA!",
                            "ARTIK DAHA HIZLI!", "MORONLAR ICIN!", "SU AKIYOR!", "KAZ KAZ KAZ!"};
#define NSPL 8
static void logo(int cx, int y, int s) {
    static const char *L = "MORONCRAFT";
    static const u32 C[10] = {0xFF3C3CFF, 0xFF3C8CFF, 0xFF3CD2FF, 0xFF3CF0C8, 0xFF3CE05A,
                              0xFFE0C83C, 0xFFFF8C3C, 0xFFFF3C8C, 0xFFE03CFF, 0xFFFFFFFF};
    int w = 10 * 4 * s, x = cx - w / 2;
    for (int i = 0; i < 10; i++) {
        char ch[2] = {L[i], 0};
        text(x + i * 4 * s + s, y + s, s, RGBA(0, 0, 0, 220), ch);
        text(x + i * 4 * s, y, s, C[i], ch);
    }
}
static void title_frame(void) {
    begin_list();
    sceGuClearColor(RGBA(90, 150, 235, 255));
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuEnable(GU_BLEND);
    quad_grad(0, 200, RGBA(60, 120, 230, 255), RGBA(170, 215, 245, 255));
    quad_grad(200, 272, RGBA(170, 215, 245, 255), RGBA(150, 195, 230, 255));
    float off = gt * 6.0f;
    for (int i = 0; i < 5; i++) {                                 /* kayan bulutlar */
        int x = (int)fmodf(i * 130 + off * (0.6f + i * 0.15f), 600) - 80, y = 30 + (i * 37) % 90;
        rect(x, y, 70, 14, RGBA(255, 255, 255, 200)); rect(x + 12, y - 8, 40, 10, RGBA(255, 255, 255, 200));
    }
    for (int row = 0; row < 3; row++)                            /* zemin seridi */
        for (int col = 0; col < 15; col++)
            tex_icon(col * 32, SCR_H - 96 + row * 32, 32, row == 0 ? 0 : (row == 1 ? 2 : 3));
    logo(SCR_W / 2, 24, 7);
    int by = (int)(sinf(gt * 3) * 2);
    ctext(SCR_W / 2, 74 + by, 2, 0xFF00F0FF, SPL[splashIdx % NSPL]);
    static const char *TN[4] = {"YENI DUNYA", "OYUN MODU", "KAYITLI DUNYA", "CIKIS"};
    for (int i = 0; i < 4; i++) {
        int y = 104 + i * 24;
        char b[48];
        if (i == 1) snprintf(b, sizeof(b), "%s: %s", TN[i], mode ? "HAYATTA KALMA" : "YARATICI");
        else snprintf(b, sizeof(b), "%s", TN[i]);
        rect(SCR_W / 2 - 110, y - 4, 220, 20, i == titleSel ? RGBA(255, 255, 255, 90) : RGBA(0, 0, 0, 90));
        ctext(SCR_W / 2, y, 2, i == titleSel ? 0xFF55FFFF : 0xFFFFFFFF, b);
    }
    if (msgT > 0) ctext(SCR_W / 2, 214, 2, 0xFF55FFFF, msg);
    ptext(4, 4, 1, 0xFFFFFFFF, "V3.0");
    end_list();
}
static void loading_screen(const char *t) {
    begin_list();
    sceGuClearColor(RGBA(20, 20, 30, 255));
    sceGuClear(GU_COLOR_BUFFER_BIT);
    sceGuDisable(GU_DEPTH_TEST); sceGuEnable(GU_BLEND);
    logo(SCR_W / 2, 90, 7);
    ctext(SCR_W / 2, 160, 2, 0xFFFFFFFF, t);
    end_list();
}

static void menu_action(void) {
    switch (menuSel) {
    case 0: state = ST_PLAY; break;
    case 1: set_mode(!mode); break;
    case 2: timeMode = (timeMode + 1) % 3; break;
    case 6: clouds = !clouds; break;
    case 7: cullOn = !cullOn; break;
    case 8: state = ST_HELP; break;
    case 9: say(save_world() ? "DUNYA KAYDEDILDI" : "KAYIT BASARISIZ"); state = ST_PLAY; break;
    case 10: loading_screen("YUKLENIYOR..."); say(load_world() ? "DUNYA YUKLENDI" : "KAYIT BULUNAMADI"); state = ST_PLAY; break;
    case 11: loading_screen("DUNYA OLUSTURULUYOR..."); new_game((u32)time(NULL)); state = ST_PLAY; say("YENI DUNYA"); break;
    case 12: state = ST_TITLE; titleSel = 0; break;
    case 13: sceKernelExitGame(); break;
    }
}

int main(void) {
    setup_callbacks();
    scePowerSetClockFrequency(333, 333, 166);        /* tam hiz: 333 MHz */
    init_gu();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    init_recipes();
    init_palette();
    gen_atlas();
    splashIdx = (int)(time(NULL) % NSPL);
    mode = 0;

    SceCtrlData pad; memset(&pad, 0, sizeof(pad));
    u32 prev = 0;
    u64 last = sceKernelGetSystemTimeWide();
    float fpsAcc = 0, fps = 60; int fpsN = 0;
    int selPrev = 0, selCombo = 0; float selHold = 0, lastTap = -9;

    while (1) {
        u64 now = sceKernelGetSystemTimeWide();
        float dt = (now - last) / 1000000.0f;
        last = now;
        if (dt > 0.05f) dt = 0.05f;
        if (dt < 0.001f) dt = 0.001f;
        gt += dt;
        fpsAcc += dt; fpsN++;
        if (fpsAcc >= 0.5f) { fps = fpsN / fpsAcc; fpsAcc = 0; fpsN = 0; }

        sceCtrlPeekBufferPositive(&pad, 1);
        u32 B = pad.Buttons, pr = B & ~prev;
        int selDown = (B & PSP_CTRL_SELECT) != 0;

        /* SELECT: cift tik = menu, basili + kare = at, basili + ucgen = envanter */
        if (selDown && !selPrev) { selHold = 0; selCombo = 0; }
        if (selDown) {
            selHold += dt;
            if (pr & PSP_CTRL_SQUARE) { if (state == ST_PLAY) drop_hand(); selCombo = 1; }
            if (pr & PSP_CTRL_TRIANGLE) {
                if (state == ST_PLAY) { state = ST_INV; invHeld = -1; invTab = mode == 0 ? 0 : 1; }
                else if (state == ST_INV) state = ST_PLAY;
                selCombo = 1;
            }
        }
        if (!selDown && selPrev && !selCombo && selHold < 0.35f && state != ST_TITLE) {
            if (gt - lastTap < 0.4f) {
                if (state == ST_PLAY || state == ST_INV) { state = ST_MENU; menuSel = 0; }
                else if (state == ST_MENU || state == ST_HELP) state = ST_PLAY;
                lastTap = -9;
            } else lastTap = gt;
        }
        selPrev = selDown;
        if (selDown) pr &= ~(PSP_CTRL_SQUARE | PSP_CTRL_TRIANGLE);

        if (msgT > 0) msgT -= dt;
        if (nameT > 0) nameT -= dt;

        switch (state) {
        case ST_TITLE:
            if (pr & PSP_CTRL_UP) titleSel = (titleSel + 3) % 4;
            if (pr & PSP_CTRL_DOWN) titleSel = (titleSel + 1) % 4;
            if (titleSel == 1 && (pr & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT))) set_mode(!mode);
            if (pr & PSP_CTRL_CROSS) {
                if (titleSel == 0) { loading_screen("DUNYA OLUSTURULUYOR..."); new_game((u32)time(NULL)); state = ST_PLAY; }
                else if (titleSel == 1) set_mode(!mode);
                else if (titleSel == 2) {
                    loading_screen("YUKLENIYOR...");
                    if (load_world()) state = ST_PLAY; else say("KAYIT BULUNAMADI");
                } else sceKernelExitGame();
            }
            break;
        case ST_PLAY:
            update_time(dt);
            update_player(dt, &pad, pr);
            update_mobs(dt);
            update_items(dt);
            update_parts(dt);
            wtimer += dt;
            if (wtimer >= 0.15f) { wtimer = 0; water_step(300); }
            break;
        case ST_MENU:
            if (pr & PSP_CTRL_UP) menuSel = (menuSel + NMENU - 1) % NMENU;
            if (pr & PSP_CTRL_DOWN) menuSel = (menuSel + 1) % NMENU;
            if (pr & (PSP_CTRL_LEFT | PSP_CTRL_RIGHT)) {
                int d = (pr & PSP_CTRL_RIGHT) ? 1 : -1;
                if (menuSel == 1) set_mode(!mode);
                else if (menuSel == 2) timeMode = (timeMode + 3 + d) % 3;
                else if (menuSel == 3) { rdist += d; if (rdist < 3) rdist = 3; if (rdist > 7) rdist = 7; }
                else if (menuSel == 4) { lookSens += d; if (lookSens < 1) lookSens = 1; if (lookSens > 5) lookSens = 5; }
                else if (menuSel == 5) { fov += d * 5; if (fov < 60) fov = 60; if (fov > 90) fov = 90; }
                else if (menuSel == 6) clouds = !clouds;
                else if (menuSel == 7) cullOn = !cullOn;
            }
            if (pr & PSP_CTRL_CROSS) menu_action();
            if (pr & PSP_CTRL_CIRCLE) state = ST_PLAY;
            break;
        case ST_HELP:
            if (pr & (PSP_CTRL_CROSS | PSP_CTRL_CIRCLE | PSP_CTRL_START)) state = ST_MENU;
            break;
        case ST_DEAD:
            if (pr & PSP_CTRL_CROSS) respawn();
            break;
        case ST_INV:
            if (pr & (PSP_CTRL_LTRIGGER | PSP_CTRL_RTRIGGER)) invTab = !invTab;
            if (invTab == 1) {
                int r = invCur / 9, c = invCur % 9;
                if (pr & PSP_CTRL_UP) r = (r + 3) % 4;
                if (pr & PSP_CTRL_DOWN) r = (r + 1) % 4;
                if (pr & PSP_CTRL_LEFT) c = (c + 8) % 9;
                if (pr & PSP_CTRL_RIGHT) c = (c + 1) % 9;
                invCur = r * 9 + c;
                if (pr & PSP_CTRL_CROSS) {
                    int s = vis_to_slot(invCur);
                    if (invHeld < 0) { if (inv[s].id) invHeld = s; }
                    else { Slot t = inv[s]; inv[s] = inv[invHeld]; inv[invHeld] = t; invHeld = -1; }
                }
                if (pr & PSP_CTRL_CIRCLE) { if (invHeld >= 0) invHeld = -1; else state = ST_PLAY; }
            } else if (mode == 0) {
                if (pr & PSP_CTRL_LEFT) palCur = (palCur + NPAL - 1) % NPAL;
                if (pr & PSP_CTRL_RIGHT) palCur = (palCur + 1) % NPAL;
                if (pr & PSP_CTRL_UP) palCur = palCur >= 8 ? palCur - 8 : palCur;
                if (pr & PSP_CTRL_DOWN) palCur = palCur + 8 < NPAL ? palCur + 8 : palCur;
                if (pr & PSP_CTRL_CROSS) {
                    inv[hot].id = PAL[palCur];
                    inv[hot].n = is_tool(PAL[palCur]) ? maxdur(PAL[palCur]) : 64;
                }
                if (pr & PSP_CTRL_SQUARE) hot = (hot + 1) % 9;
                if (pr & PSP_CTRL_CIRCLE) state = ST_PLAY;
            } else {
                if (pr & PSP_CTRL_UP) recCur = (recCur + NREC - 1) % NREC;
                if (pr & PSP_CTRL_DOWN) recCur = (recCur + 1) % NREC;
                if (pr & PSP_CTRL_CROSS) {
                    const Rec *r = &REC[recCur];
                    if (count_item(r->a) >= r->an && (!r->b || count_item(r->b) >= r->bn)) {
                        remove_item(r->a, r->an);
                        if (r->b) remove_item(r->b, r->bn);
                        add_item(r->out, r->on);
                    } else say("MALZEME YETERSIZ");
                }
                if (pr & PSP_CTRL_CIRCLE) state = ST_PLAY;
            }
            break;
        }
        prev = B;
        if (state == ST_TITLE || !gameReady) title_frame();
        else frame(dt, fps);
    }
    return 0;
}
