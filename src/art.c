/* Every sprite is painted here from a few simple shapes. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "art.h"
#include "gfx.h"

#define N 20                             /* largest canvas side */
static Uint32 cv[N][N];
static int cw, ch_;
static SDL_Texture *tex[SP_COUNT];
static SDL_Texture *road_tex[256];       /* 4 edges + 4 gated corners */

enum {
    INK = 0x24171c, WHITE = 0xf7f5f2, SNOW = 0xe6effa, SILVER = 0xc3cbd6, GREY = 0x8d95a5,
    SLATE = 0x5c6478, WOOD = 0xb07848, DARKWOOD = 0x73492c, TAN = 0xe3bc82, EARTH = 0x8b5e3c,
    RED = 0xe24d59, BERRY = 0xd13b6a, PINK = 0xf38ec0, ORANGE = 0xf28d35, GOLD = 0xffd152,
    GREEN = 0x58ab5d, DARKGREEN = 0x327347, LIME = 0xa8e072, BLUE = 0x5890e3, SKY = 0x9adbff,
    CYAN = 0x78f0f5, PURPLE = 0x9756c7, LILAC = 0xd8b7f7, CREAM = 0xf8e7c4, MOSS = 0x6f9e4c
};

static void begin(int w, int h) { cw = w; ch_ = h; memset(cv, 0, sizeof cv); }
static void px(int x, int y, int c)                 /* c < 0 erases */
{
    if (x >= 0 && y >= 0 && x < cw && y < ch_)
        cv[y][x] = c < 0 ? 0 : 0xff000000u | (Uint32)c;
}
static void box(int x, int y, int w, int h, int c)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) px(i, j, c);
}
static void disc(float cx, float cy, float r, int c)
{
    for (int y = 0; y < ch_; y++)
        for (int x = 0; x < cw; x++)
            if ((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy) <= r * r)
                px(x, y, c);
}
static void ell(float cx, float cy, float rx, float ry, int c)
{
    for (int y = 0; y < ch_; y++)
        for (int x = 0; x < cw; x++) {
            float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry;
            if (dx * dx + dy * dy <= 1.0f) px(x, y, c);
        }
}
/* isosceles triangle: apex (cx,y), base width w at the bottom, height h */
static void tri(int cx, int y, int w, int h, int c)
{
    for (int j = 0; j < h; j++) {
        int half = (j + 1) * w / (2 * h);
        box(cx - half, y + j, half * 2, 1, c);
    }
}
static void line(int x0, int y0, int x1, int y1, int c)
{
    int n = SDL_max(abs(x1 - x0), abs(y1 - y0));
    for (int i = 0; i <= n; i++)
        px(x0 + (n ? (x1 - x0) * i / n : 0), y0 + (n ? (y1 - y0) * i / n : 0), c);
}
static void outline(void)                  /* soft dark rim: shapes stay readable */
{
    static Uint32 copy[N][N];
    memcpy(copy, cv, sizeof cv);
    for (int y = 0; y < ch_; y++)
        for (int x = 0; x < cw; x++)
            if (!copy[y][x] && ((x && copy[y][x - 1]) || (x < cw - 1 && copy[y][x + 1]) ||
                                (y && copy[y - 1][x]) || (y < ch_ - 1 && copy[y + 1][x])))
                cv[y][x] = 0xb8000000u | INK;
}
static void finish_tex(SDL_Texture **out)
{
    SDL_Texture *t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, cw, ch_);
    if (!t) return;
    SDL_UpdateTexture(t, NULL, cv, cw * (int)sizeof(Uint32));
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
#if SDL_VERSION_ATLEAST(3, 0, 0)
    SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
#endif
    *out = t;
}
static void finish(int id)
{
    finish_tex(&tex[id]);
}

/* cosy fox-styled roof & cottage helpers */
static void roof_dome(int cx, int y, int rx, int ry, int main_c, int hi_c)
{
    ell((float)cx, (float)(y + ry), (float)rx, (float)ry, main_c);
    ell((float)cx - 1.2f, (float)(y + ry - 1), rx * 0.65f, ry * 0.55f, hi_c);
}
static void fox_ears(int cx, int y, int spread, int col)
{
    tri(cx - spread, y, 4, 4, col);
    tri(cx + spread, y, 4, 4, col);
    px(cx - spread, y + 2, CREAM);
    px(cx + spread, y + 2, CREAM);
}
static void lantern_hang(int x, int y)
{
    line(x, y - 2, x, y, DARKWOOD);
    disc((float)x, (float)(y + 1.5f), 1.6f, GOLD);
    px(x, y + 1, WHITE);
}
static void cottage(int x, int y, int w, int wall, int roof, int accent)
{
    ell(x + w * 0.5f, y + 15.5f, w * 0.52f, 2.2f, 0x4a3428);
    box(x + 2, y + 8, w - 4, 7, wall);
    roof_dome(x + w / 2, y + 2, w / 2 + 1, 5, roof, accent);
    box(x + w / 2 - 1, y + 11, 3, 4, DARKWOOD);
    px(x + w / 2, y + 12, GOLD);
    box(x + 3, y + 10, 2, 2, GOLD);
    box(x + w - 5, y + 10, 2, 2, GOLD);
}

/* Endless-Horizons-style merged road tile:
 * bits 0..3 = N, E, S, W; bits 4..7 = NE, SE, SW, NW (only active when both edges exist) */
static void road_tile(int mask)
{
    int n = (mask & 1) != 0, e = (mask & 2) != 0, s = (mask & 4) != 0, w = (mask & 8) != 0;
    int ne = n && e && (mask & 16);
    int se = s && e && (mask & 32);
    int sw = s && w && (mask & 64);
    int nw = n && w && (mask & 128);

    begin(10, 10);

    /* Core fill + full bleed into connected neighbors so adjacent roads form plazas */
    box(1, 1, 8, 8, TAN);
    if (n) box(1, 0, 8, 2, TAN);
    if (s) box(1, 8, 8, 2, TAN);
    if (w) box(0, 1, 2, 8, TAN);
    if (e) box(8, 1, 2, 8, TAN);
    if (nw) box(0, 0, 2, 2, TAN);
    if (ne) box(8, 0, 2, 2, TAN);
    if (sw) box(0, 8, 2, 2, TAN);
    if (se) box(8, 8, 2, 2, TAN);

    /* Earthy sub-border only on exposed outer edges */
    if (!n) box(0, 0, 10, 1, EARTH);
    if (!s) box(0, 9, 10, 1, EARTH);
    if (!w) box(0, 0, 1, 10, EARTH);
    if (!e) box(9, 0, 1, 10, EARTH);

    /* Subtle compaction speckles inside merged areas */
    px(3, 3, CREAM);
    px(7, 6, 0xc79a63);
    if (n && s && e && w) px(5, 5, CREAM);

    /* Soft dark rim strictly outside the road network */
    if (!n) for (int x = 0; x < 10; x++) if (!(cv[0][x] & 0xff000000u)) px(x, 0, 0x70000000u | INK);
    if (!s) for (int x = 0; x < 10; x++) if (!(cv[9][x] & 0xff000000u)) px(x, 9, 0x70000000u | INK);
    if (!w) for (int y = 0; y < 10; y++) if (!(cv[y][0] & 0xff000000u)) px(0, y, 0x70000000u | INK);
    if (!e) for (int y = 0; y < 10; y++) if (!(cv[y][9] & 0xff000000u)) px(9, y, 0x70000000u | INK);
}

static void terrain(void)
{
    static const int leaf[4][3] = {
        { GREEN, LIME, MOSS },
        { DARKGREEN, GREEN, LIME },
        { 0xc9661f, ORANGE, GOLD },
        { 0x467268, SNOW, WHITE }
    };
    for (int s = 0; s < 4; s++) {
        begin(10, 12);
        ell(5, 10.5f, 3.2f, 1.2f, 0x4a3428);
        box(4, 8, 2, 3, DARKWOOD);
        ell(5, 5.5f, 4.2f, 3.2f, leaf[s][0]);
        ell(4, 3.8f, 3.0f, 2.4f, leaf[s][1]);
        ell(6.5f, 4.8f, 2.3f, 1.9f, leaf[s][2]);
        if (s == 3) { ell(5, 3.2f, 3.2f, 1.6f, SNOW); px(4, 2, WHITE); }
        outline();
        finish(SP_TREE0 + s);
    }
    for (int bare = 0; bare < 2; bare++) {
        begin(10, 10);
        ell(5, 8.8f, 3.8f, 1.1f, 0x4a3428);
        disc(3.5f, 6, 3.1f, bare ? SLATE : DARKGREEN);
        disc(6.5f, 5.5f, 3.3f, bare ? SLATE : GREEN);
        if (bare) { px(5, 3, SNOW); px(3, 5, SNOW); px(7, 5, SNOW); }
        else { disc(2.8f, 6.2f, 1.2f, BERRY); disc(6.8f, 4.5f, 1.2f, RED); disc(5.8f, 7.2f, 1.1f, BERRY); }
        outline();
        finish(bare ? SP_BUSH : SP_BERRY);

        begin(10, 10);
        line(3, 9, 3, 4, MOSS); line(6, 9, 7, 3, GREEN); line(3, 7, 6, 9, GREEN);
        if (!bare) { disc(3, 3, 2, LILAC); disc(7, 2.5f, 2, CREAM); }
        finish(bare ? SP_THISTLE_BARE : SP_THISTLE);

        begin(10, 10);
        for (int k = 0; k < 3; k++) {
            int x = 2 + k * 3;
            line(x, 9, x, 4 + k % 2, bare ? GREY : LIME);
            px(x - 1, 6, bare ? GREY : GREEN); px(x + 1, 5, bare ? GREY : GREEN);
            if (!bare) px(x, 3 + k % 2, CREAM);
        }
        finish(bare ? SP_HERB_BARE : SP_HERB);
    }
    begin(10, 10);
    ell(5, 8.6f, 3.6f, 1.2f, 0x4a3428);
    disc(3.5f, 6.5f, 3, GREY); disc(7, 7, 2.5f, SLATE); disc(6, 4, 2.2f, SILVER);
    outline(); finish(SP_ROCK);
    for (int peak = 0; peak < 2; peak++) {
        begin(10, 10);
        tri(5, 1, 10, 9, peak ? SILVER : GREY);
        for (int y = 3; y < 10; y++) box(5, y, (y - 1) / 2 + 1, 1, peak ? GREY : SLATE);
        tri(5, 1, peak ? 6 : 3, peak ? 5 : 2, WHITE);
        finish(peak ? SP_PEAK : SP_MOUNTAIN);
    }
    begin(10, 10);
    tri(5, 1, 4, 3, WHITE); box(3, 4, 4, 5, CYAN); box(5, 4, 2, 5, SKY);
    tri(2, 4, 3, 2, WHITE); box(1, 6, 2, 3, SKY); box(7, 6, 2, 3, CYAN);
    outline(); finish(SP_CRYSTAL);
    begin(10, 10); px(2, 7, LIME); px(3, 6, LIME); px(4, 7, LIME); px(7, 3, GREEN); px(7, 4, GREEN); finish(SP_TUFT);
    begin(10, 10); px(4, 4, PINK); px(6, 4, PINK); px(5, 3, PINK); px(5, 5, PINK); px(5, 4, GOLD); px(5, 6, GREEN); finish(SP_FLOWER);

    for (int m = 0; m < 256; m++) {
        road_tile(m);
        finish_tex(&road_tex[m]);
        if (m < 16) tex[SP_ROAD + m] = road_tex[m];
    }
}

static void icons(void)
{
#define ICON(id) begin(10, 10);
    ICON(G_WOOD) box(1, 3, 8, 5, WOOD); box(1, 3, 3, 5, TAN); px(2, 5, DARKWOOD); line(4, 4, 8, 4, DARKWOOD); outline(); finish(SP_ICON + G_WOOD);
    ICON(G_STONE) disc(5, 6, 3.8f, GREY); disc(4, 4.5f, 2.2f, SILVER); outline(); finish(SP_ICON + G_STONE);
    ICON(G_FOOD) disc(3.5f, 6, 2.6f, RED); disc(6.8f, 6.5f, 2.4f, BERRY); box(4, 1, 1, 3, GREEN); box(5, 1, 3, 2, LIME); outline(); finish(SP_ICON + G_FOOD);
    ICON(G_FLUFF) disc(3.5f, 6, 2.6f, WHITE); disc(6.5f, 6, 2.6f, WHITE); disc(5, 3.8f, 2.6f, LILAC); outline(); finish(SP_ICON + G_FLUFF);
    ICON(G_BLANKET) box(1, 2, 8, 6, BLUE); box(1, 4, 8, 1, SKY); box(1, 6, 8, 1, SKY); box(2, 8, 1, 1, SKY); box(5, 8, 1, 1, SKY); box(7, 8, 1, 1, SKY); outline(); finish(SP_ICON + G_BLANKET);
    ICON(G_REMEDY) box(3, 3, 4, 6, LIME); box(4, 1, 2, 2, TAN); box(4, 5, 2, 3, WHITE); box(3, 6, 4, 1, WHITE); outline(); finish(SP_ICON + G_REMEDY);
    ICON(G_JUICE) box(2, 3, 6, 6, SNOW); box(3, 5, 4, 3, PURPLE); line(6, 1, 5, 4, RED); outline(); finish(SP_ICON + G_JUICE);
    ICON(G_CRYSTAL) tri(5, 1, 6, 3, WHITE); box(2, 4, 6, 2, CYAN); tri(5, 6, 2, 1, SKY); box(3, 6, 4, 2, SKY); box(4, 8, 2, 1, SKY); outline(); finish(SP_ICON + G_CRYSTAL);
    ICON(G_LANTERN) box(3, 2, 4, 1, DARKWOOD); box(4, 1, 2, 1, DARKWOOD); box(3, 3, 4, 5, GOLD); box(4, 4, 2, 3, WHITE); box(3, 8, 4, 1, DARKWOOD); outline(); finish(SP_ICON + G_LANTERN);
#undef ICON
    begin(10, 10); disc(5, 5, 4, GOLD); disc(5, 5, 2.2f, 0xd9a21f); box(4, 3, 1, 4, WHITE); outline(); finish(SP_COIN);
    /* a carrier fox, looking right */
    begin(12, 10);
    box(0, 3, 3, 3, ORANGE); px(0, 3, CREAM); px(0, 4, CREAM);
    box(3, 4, 5, 3, ORANGE); box(7, 2, 4, 4, ORANGE); px(7, 1, ORANGE); px(10, 1, ORANGE);
    box(9, 4, 3, 2, CREAM); px(9, 3, INK); px(11, 4, INK);
    px(3, 7, INK); px(4, 7, DARKWOOD); px(7, 7, INK); px(6, 7, DARKWOOD);
    outline(); finish(SP_FOX);
    begin(10, 10); box(0, 4, 10, 3, TAN); line(1, 1, 8, 9, RED); line(2, 1, 9, 9, RED); line(8, 1, 1, 9, RED); line(9, 1, 2, 9, RED); outline(); finish(SP_NOROAD);
    begin(10, 10); disc(5, 5, 4.5f, RED); box(4, 2, 2, 4, WHITE); box(4, 7, 2, 2, WHITE); outline(); finish(SP_ALERT);
    begin(10, 10); line(1, 1, 5, 1, WHITE); line(5, 1, 1, 5, WHITE); line(1, 5, 5, 5, WHITE); line(5, 6, 8, 6, SKY); line(8, 6, 5, 9, SKY); line(5, 9, 8, 9, SKY); outline(); finish(SP_SLEEP);
}

static void buildings(void)
{
#define BEGIN begin(20, 20); ell(10, 18.2f, 8.8f, 1.6f, 0x4a3428);
#define END(k) outline(); finish(SP_BUILDING + (k));
    BEGIN                                   /* Great Den: cosy fox-ear mound & banner */
    roof_dome(10, 10, 8.5f, 7.5f, EARTH, TAN);
    fox_ears(6, 5, 2, ORANGE); fox_ears(14, 5, 2, ORANGE);
    ell(10, 16.5f, 3.6f, 2.5f, INK); box(7, 16, 6, 2, INK); px(8, 16, GOLD); px(11, 16, GOLD);
    line(10, 1, 10, 9, DARKWOOD); box(11, 1, 5, 4, PURPLE); px(13, 2, GOLD);
    lantern_hang(3, 12); lantern_hang(17, 12);
    END(B_DEN)
    for (int tier = 0; tier < 3; tier++) {  /* Burrow: rounded cottage with tier roof */
        static const int roof[] = { GREEN, BLUE, GOLD };
        static const int hi[]   = { LIME, SKY, CREAM };
        BEGIN
        cottage(3, 3, 14, CREAM, roof[tier], hi[tier]);
        fox_ears(10, 1, 3, ORANGE);
        if (tier >= 1) box(14, 4, 2, 4, SLATE);
        if (tier == 2) { line(10, 0, 10, 2, DARKWOOD); px(11, 0, RED); }
        outline(); finish(tier ? SP_BURROW1 + tier - 1 : SP_BUILDING + B_BURROW);
    }
    BEGIN                                   /* Berry Gatherer: woven basket & berries */
    ell(10, 14, 6.2f, 4.2f, WOOD); line(4, 13, 15, 13, DARKWOOD); line(4, 15, 15, 15, DARKWOOD);
    disc(6.8f, 9.5f, 3.0f, RED); disc(13.2f, 9.5f, 3.0f, BERRY); disc(10, 7.5f, 3.2f, RED);
    px(6, 8, WHITE); px(9, 5, WHITE); px(12, 8, WHITE);
    box(9, 2, 2, 3, GREEN); box(11, 2, 3, 2, LIME);
    END(B_GATHERER)
    BEGIN                                   /* Woodcutter: stacked logs & axe */
    for (int i = 0; i < 3; i++) { disc(4 + i * 4, 15.2f, 2.3f, TAN); px(3 + i * 4, 15, DARKWOOD); }
    for (int i = 0; i < 2; i++) { disc(6 + i * 4, 11.4f, 2.3f, TAN); px(5 + i * 4, 11, DARKWOOD); }
    line(13, 14, 17, 3, DARKWOOD); line(14, 14, 18, 3, WOOD); box(13, 2, 5, 4, SILVER); box(12, 3, 1, 2, WHITE);
    END(B_WOODCUTTER)
    BEGIN                                   /* Mousing Lodge: tiny cottage & friendly mouse */
    cottage(1, 3, 12, CREAM, PURPLE, LILAC);
    disc(15.2f, 15.5f, 2.6f, SILVER); disc(17.2f, 14.5f, 1.8f, SILVER);
    px(16, 12, PINK); px(15, 12, PINK); px(18, 14, INK); line(12, 17, 9, 16, PINK);
    END(B_MOUSER)
    BEGIN                                   /* Stone Digger: neat blocks & pickaxe */
    box(2, 13, 6, 5, GREY); box(8, 13, 6, 5, SILVER); box(5, 8, 6, 5, SILVER);
    box(2, 13, 6, 1, SILVER); box(5, 8, 6, 1, WHITE);
    line(11, 14, 17, 6, DARKWOOD); line(12, 14, 18, 6, WOOD);
    box(13, 3, 5, 2, SLATE); line(16, 4, 19, 9, SLATE); px(14, 3, WHITE);
    END(B_QUARRY)
    BEGIN                                   /* Store Hollow: warm barn & crates */
    box(2, 9, 16, 9, 0xb84e3f); roof_dome(10, 2, 9.2f, 6.5f, DARKWOOD, WOOD);
    box(6, 12, 8, 6, INK); box(7, 15, 3, 3, CREAM); box(10, 15, 3, 3, CREAM);
    box(9, 5, 2, 2, GOLD); lantern_hang(4, 10);
    END(B_STORE)
    BEGIN                                   /* Lookout: timber tower & fox pennant */
    line(6, 17, 8, 7, WOOD); line(13, 17, 11, 7, WOOD);
    line(7, 13, 12, 10, DARKWOOD); line(7, 10, 12, 13, DARKWOOD);
    box(5, 6, 10, 2, CREAM); box(5, 3, 1, 3, WOOD); box(14, 3, 1, 3, WOOD);
    line(9, 0, 9, 6, DARKWOOD); box(10, 0, 5, 3, ORANGE); px(14, 1, GOLD);
    END(B_LOOKOUT)
    BEGIN                                   /* Howling Rock: fox silhouette under crescent moon */
    disc(16, 4, 2.8f, SNOW); disc(14.6f, 3, 2.2f, -1);
    roof_dome(8, 10, 7.5f, 7.0f, GREY, SILVER);
    box(5, 7, 5, 3, ORANGE); box(8, 4, 3, 4, ORANGE); fox_ears(9, 1, 1, ORANGE);
    box(3, 8, 2, 2, CREAM); px(9, 8, WHITE);
    END(B_HOWL)
    BEGIN                                   /* Fluff Picker: sack with soft lilac puffs */
    ell(10, 15, 6.0f, 3.2f, 0xd4be9a); box(6, 10, 8, 2, DARKWOOD);
    disc(7, 7.5f, 3.2f, WHITE); disc(13, 7.5f, 3.2f, WHITE);
    disc(10, 4.8f, 3.4f, LILAC); disc(10, 8.2f, 2.8f, CREAM);
    line(3, 17, 2, 6, GREEN); disc(2, 5, 1.8f, LILAC);
    END(B_FLUFF)
    BEGIN                                   /* Weaver: loom with sky-blue cloth */
    box(3, 3, 2, 15, WOOD); box(15, 3, 2, 15, WOOD); box(3, 3, 14, 2, DARKWOOD);
    for (int x = 6; x < 15; x += 2) line(x, 5, x, 10, CREAM);
    box(5, 10, 10, 6, BLUE); box(5, 11, 10, 1, SKY); box(5, 13, 10, 1, GOLD);
    END(B_WEAVER)
    BEGIN                                   /* Herbalist: cosy apothecary with cross */
    cottage(3, 3, 14, SNOW, DARKGREEN, LIME);
    box(9, 5, 2, 4, WHITE); box(8, 6, 4, 2, WHITE);
    disc(14, 14, 2.0f, LIME);
    END(B_HERBALIST)
    BEGIN                                   /* Berry Press: barrel & glowing drop */
    box(5, 9, 10, 9, WOOD); box(4, 11, 12, 1, SLATE); box(4, 15, 12, 1, SLATE);
    box(9, 2, 2, 7, SILVER); box(5, 2, 10, 2, DARKWOOD); box(6, 7, 8, 2, DARKWOOD);
    disc(17, 16, 2, PURPLE); px(16.5f, 15.5f, LILAC);
    END(B_PRESS)
    BEGIN                                   /* Crystal Dig: timber mine & cyan cluster */
    roof_dome(9, 10, 8.5f, 7.5f, SLATE, GREY);
    box(5, 10, 9, 8, INK); box(4, 9, 11, 2, WOOD); box(4, 10, 2, 8, WOOD); box(13, 10, 2, 8, WOOD);
    tri(16, 8, 6, 4, WHITE); box(13, 12, 6, 6, CYAN); box(16, 12, 3, 6, SKY);
    END(B_CRYSTALDIG)
    BEGIN                                   /* Lantern Maker: warm glowing lantern */
    box(8, 0, 4, 2, DARKWOOD); box(5, 2, 10, 3, SLATE);
    box(6, 5, 8, 10, GOLD); box(8, 7, 4, 6, CREAM);
    box(5, 5, 1, 10, SLATE); box(14, 5, 1, 10, SLATE); box(5, 15, 10, 3, SLATE);
    px(2, 6, GOLD); px(17, 6, GOLD); px(1, 10, GOLD); px(18, 10, GOLD);
    END(B_LANTERN)
    BEGIN                                   /* Market: striped awning & goods */
    box(2, 8, 1, 10, DARKWOOD); box(17, 8, 1, 10, DARKWOOD);
    for (int i = 0; i < 6; i++) {
        int col = (i % 2) ? CREAM : ORANGE;
        box(1 + i * 3, 3, 3, 6, col);
        ell(2.5f + i * 3, 9.2f, 1.5f, 1.2f, col);
    }
    box(3, 13, 14, 5, WOOD); box(3, 13, 14, 1, TAN);
    disc(6, 11.5f, 2, GOLD); disc(10, 11.5f, 2, RED); disc(14, 11.5f, 2, GOLD);
    END(B_MARKET)
#undef BEGIN
#undef END
}

void art_init(void)
{
    terrain();
    icons();
    buildings();
}

void art_quit(void)
{
    for (int m = 0; m < 16; m++) tex[SP_ROAD + m] = NULL;
    for (int i = 0; i < 256; i++) {
        if (road_tex[i]) SDL_DestroyTexture(road_tex[i]);
        road_tex[i] = NULL;
    }
    for (int i = 0; i < SP_COUNT; i++) {
        if (tex[i]) SDL_DestroyTexture(tex[i]);
        tex[i] = NULL;
    }
}

void art_tint(int s, int x, int y, int w, int h, SDL_Color c, int flip)
{
    if (s < 0 || s >= SP_COUNT || !tex[s]) return;
    SDL_Rect dst = { x, y, w, h };
    SDL_SetTextureColorMod(tex[s], c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(tex[s], c.a);
    SDL_RenderCopyEx(ren, tex[s], NULL, &dst, 0, NULL, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}

void art_draw(int s, int x, int y, int w, int h)
{
    art_tint(s, x, y, w, h, (SDL_Color){ 255, 255, 255, 255 }, 0);
}

void art_draw_road(int mask, int x, int y, int w, int h)
{
    SDL_Texture *t = road_tex[(unsigned char)mask];
    if (!t) {
        art_draw(SP_ROAD + (mask & 15), x, y, w, h);
        return;
    }
    SDL_Rect dst = { x, y, w, h };
    SDL_SetTextureColorMod(t, 255, 255, 255);
    SDL_SetTextureAlphaMod(t, 255);
    SDL_RenderCopy(ren, t, NULL, &dst);
}
