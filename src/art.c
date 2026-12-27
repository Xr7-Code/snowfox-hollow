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

enum { INK = 0x1a1418, WHITE = 0xf2f4f8, SNOW = 0xdfe8f4, SILVER = 0xb4bcc8, GREY = 0x838997,
       SLATE = 0x565c6c, WOOD = 0x9a6a40, DARKWOOD = 0x6b4529, TAN = 0xd0a46c, EARTH = 0x7c5638,
       RED = 0xd9414e, BERRY = 0xc8335f, PINK = 0xe879b0, ORANGE = 0xe8842c, GOLD = 0xf6c945,
       GREEN = 0x4f9d55, DARKGREEN = 0x2f6b42, LIME = 0x9ad66a, BLUE = 0x4d83d9, SKY = 0x8fd4ff,
       CYAN = 0x6fe8f0, PURPLE = 0x8c4bb8, LILAC = 0xcba6ee };

static void begin(int w, int h) { cw = w; ch_ = h; memset(cv, 0, sizeof cv); }
static void px(int x, int y, int c)                 /* c < 0 erases */
{
    if (x >= 0 && y >= 0 && x < cw && y < ch_) cv[y][x] = c < 0 ? 0 : 0xff000000u | (Uint32)c;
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
            if ((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy) <= r * r) px(x, y, c);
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
static void outline(void)                  /* dark rim: shapes stay readable */
{
    static Uint32 copy[N][N];
    memcpy(copy, cv, sizeof cv);
    for (int y = 0; y < ch_; y++)
        for (int x = 0; x < cw; x++)
            if (!copy[y][x] && ((x && copy[y][x - 1]) || (x < cw - 1 && copy[y][x + 1]) ||
                                (y && copy[y - 1][x]) || (y < ch_ - 1 && copy[y + 1][x])))
                cv[y][x] = 0xc0000000u | INK;
}
static void finish(int id)
{
    tex[id] = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, cw, ch_);
    if (!tex[id]) return;
    SDL_UpdateTexture(tex[id], NULL, cv, N * 4);
    SDL_SetTextureBlendMode(tex[id], SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(tex[id], SDL_ScaleModeNearest);
}

/* a house: walls, gabled roof, door */
static void house(int x, int y, int w, int wall, int roof)
{
    box(x + 1, y + 5, w - 2, 6, wall);
    tri(x + w / 2, y, w + 2, 5, roof);
    box(x + w / 2 - 1, y + 7, 3, 4, INK);
}

static void terrain(void)
{
    static const int leaf[4][2] = { { GREEN, LIME }, { DARKGREEN, GREEN }, { 0xc9661f, ORANGE }, { 0x3f6a5c, SNOW } };
    for (int s = 0; s < 4; s++) {
        begin(10, 12);
        box(4, 9, 2, 3, DARKWOOD);
        tri(5, 0, 7, 5, leaf[s][1]);
        tri(5, 3, 10, 7, leaf[s][0]);
        if (s == 3) { tri(5, 0, 5, 3, SNOW); box(2, 7, 3, 1, SNOW); }
        outline();
        finish(SP_TREE0 + s);
    }
    for (int bare = 0; bare < 2; bare++) {
        begin(10, 10);
        disc(3.5f, 6, 3.2f, bare ? SLATE : DARKGREEN);
        disc(6.5f, 5.5f, 3.4f, bare ? SLATE : GREEN);
        if (bare) { px(5, 3, SNOW); px(3, 5, SNOW); px(7, 5, SNOW); }
        else { box(2, 5, 2, 2, BERRY); box(6, 3, 2, 2, RED); box(5, 7, 2, 2, BERRY); }
        outline();
        finish(bare ? SP_BUSH : SP_BERRY);

        begin(10, 10);
        line(3, 9, 3, 4, GREEN); line(6, 9, 7, 3, GREEN); line(3, 7, 6, 9, GREEN);
        if (!bare) { disc(3, 3, 2, LILAC); disc(7, 2.5f, 2, WHITE); }
        finish(bare ? SP_THISTLE_BARE : SP_THISTLE);

        begin(10, 10);
        for (int k = 0; k < 3; k++) {
            int x = 2 + k * 3;
            line(x, 9, x, 4 + k % 2, bare ? GREY : LIME);
            px(x - 1, 6, bare ? GREY : GREEN); px(x + 1, 5, bare ? GREY : GREEN);
            if (!bare) px(x, 3 + k % 2, WHITE);
        }
        finish(bare ? SP_HERB_BARE : SP_HERB);
    }
    begin(10, 10);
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

    /* road shapes: bit 0 up, 1 right, 2 down, 3 left */
    for (int m = 0; m < 16; m++) {
        begin(10, 10);
        for (int pass = 0; pass < 2; pass++) {
            int r = pass ? 3 : 4, c = pass ? TAN : EARTH;
            box(5 - r, 5 - r, r * 2, r * 2, c);
            if (m & 1) box(5 - r, 0, r * 2, 5, c);
            if (m & 2) box(5, 5 - r, 5, r * 2, c);
            if (m & 4) box(5 - r, 5, r * 2, 5, c);
            if (m & 8) box(0, 5 - r, 5, r * 2, c);
        }
        px(4, 4, 0xbd9058); px(6, 6, 0xe0b87e);
        finish(SP_ROAD + m);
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
    box(0, 3, 3, 3, ORANGE); px(0, 3, WHITE); px(0, 4, WHITE);
    box(3, 4, 5, 3, ORANGE); box(7, 2, 4, 4, ORANGE); px(7, 1, ORANGE); px(10, 1, ORANGE);
    box(9, 4, 3, 2, WHITE); px(9, 3, INK); px(11, 4, INK);
    px(3, 7, INK); px(4, 7, DARKWOOD); px(7, 7, INK); px(6, 7, DARKWOOD);
    outline(); finish(SP_FOX);
    begin(10, 10); box(0, 4, 10, 3, TAN); line(1, 1, 8, 9, RED); line(2, 1, 9, 9, RED); line(8, 1, 1, 9, RED); line(9, 1, 2, 9, RED); outline(); finish(SP_NOROAD);
    begin(10, 10); disc(5, 5, 4.5f, RED); box(4, 2, 2, 4, WHITE); box(4, 7, 2, 2, WHITE); outline(); finish(SP_ALERT);
    begin(10, 10); line(1, 1, 5, 1, WHITE); line(5, 1, 1, 5, WHITE); line(1, 5, 5, 5, WHITE); line(5, 6, 8, 6, SKY); line(8, 6, 5, 9, SKY); line(5, 9, 8, 9, SKY); outline(); finish(SP_SLEEP);
}

static void buildings(void)
{
#define BEGIN begin(20, 20); box(1, 17, 18, 2, 0x4a3a2c);
#define END(k) outline(); finish(SP_BUILDING + (k));
    BEGIN                                   /* Great Den: mound, ears, banner */
    disc(10, 17, 9, EARTH); disc(10, 15, 6.5f, 0x8f6644); box(0, 19, 20, 1, -1);
    tri(5, 4, 6, 6, ORANGE); tri(14, 4, 6, 6, ORANGE); tri(5, 7, 2, 3, WHITE); tri(14, 7, 2, 3, WHITE);
    disc(10, 16, 3.6f, INK); box(7, 16, 7, 3, INK); px(8, 16, GOLD); px(11, 16, GOLD);
    box(10, 1, 1, 8, DARKWOOD); box(11, 1, 5, 4, PURPLE); px(13, 2, GOLD);
    END(B_DEN)
    for (int tier = 0; tier < 3; tier++) {  /* Burrow: cosy house, roof by tier */
        static const int roof[] = { GREEN, BLUE, GOLD };
        BEGIN
        box(4, 10, 12, 8, TAN); tri(10, 2, 18, 9, roof[tier]); box(14, 3, 2, 5, SLATE);
        disc(10, 15, 2.6f, INK); box(8, 15, 5, 3, INK); box(5, 12, 2, 2, GOLD); box(13, 12, 2, 2, GOLD);
        if (tier) tri(10, 2, 4, 2, WHITE);
        if (tier == 2) box(9, 0, 2, 2, RED);
        outline(); finish(tier ? SP_BURROW1 + tier - 1 : SP_BUILDING + B_BURROW);
    }
    BEGIN                                   /* Berry Gatherer: basket of berries */
    box(4, 11, 12, 7, WOOD); line(4, 13, 15, 13, DARKWOOD); line(4, 15, 15, 15, DARKWOOD);
    disc(7, 9, 3, RED); disc(13, 9, 3, BERRY); disc(10, 7, 3.2f, RED); px(6, 8, WHITE); px(9, 5, WHITE); px(12, 8, WHITE);
    box(9, 2, 2, 3, GREEN); box(11, 2, 3, 2, LIME);
    END(B_GATHERER)
    BEGIN                                   /* Woodcutter: log pile and axe */
    for (int i = 0; i < 3; i++) { disc(4 + i * 4, 15, 2.4f, TAN); px(3 + i * 4, 15, DARKWOOD); }
    for (int i = 0; i < 2; i++) { disc(6 + i * 4, 11, 2.4f, TAN); px(5 + i * 4, 11, DARKWOOD); }
    line(13, 14, 17, 3, DARKWOOD); line(14, 14, 18, 3, WOOD); box(13, 2, 5, 4, SILVER); box(12, 3, 1, 2, WHITE);
    END(B_WOODCUTTER)
    BEGIN                                   /* Mousing Lodge: hut and a mouse */
    house(2, 3, 11, TAN, 0x8d5a9a);
    disc(14.5f, 15, 3, SILVER); disc(17, 14, 2, SILVER); px(16, 11, PINK); px(15, 11, PINK); px(18, 14, INK);
    line(11, 17, 8, 16, PINK);
    END(B_MOUSER)
    BEGIN                                   /* Stone Digger: blocks and pickaxe */
    box(2, 13, 6, 5, GREY); box(8, 13, 6, 5, SILVER); box(5, 8, 6, 5, SILVER); box(2, 13, 6, 1, SILVER); box(5, 8, 6, 1, WHITE);
    line(11, 14, 17, 6, DARKWOOD); line(12, 14, 18, 6, WOOD); line(12, 3, 16, 4, SLATE); line(16, 4, 19, 9, SLATE); line(13, 3, 17, 5, SILVER);
    END(B_QUARRY)
    BEGIN                                   /* Store Hollow: barn with crates */
    box(2, 8, 16, 10, 0xa8473a); tri(10, 1, 20, 8, DARKWOOD); box(6, 11, 8, 7, INK);
    box(7, 14, 3, 4, TAN); box(10, 14, 3, 4, TAN); box(8, 11, 4, 3, WOOD); px(8, 15, DARKWOOD); px(11, 15, DARKWOOD);
    box(9, 4, 2, 2, GOLD);
    END(B_STORE)
    BEGIN                                   /* Lookout: tower with flag */
    line(6, 17, 8, 7, WOOD); line(13, 17, 11, 7, WOOD); line(7, 13, 12, 10, DARKWOOD); line(7, 10, 12, 13, DARKWOOD);
    box(5, 6, 10, 2, TAN); box(5, 3, 1, 3, WOOD); box(14, 3, 1, 3, WOOD); box(9, 0, 1, 6, DARKWOOD); box(10, 0, 5, 3, RED);
    END(B_LOOKOUT)
    BEGIN                                   /* Howling Rock: fox under the moon */
    disc(16, 4, 2.8f, SNOW); disc(14.6f, 3, 2.2f, -1);
    tri(8, 10, 16, 8, GREY); box(5, 10, 7, 1, SILVER);
    box(5, 7, 5, 3, ORANGE); box(8, 4, 3, 4, ORANGE); box(10, 2, 2, 3, ORANGE); px(11, 1, ORANGE); px(8, 3, ORANGE); box(3, 8, 2, 2, WHITE); px(9, 8, WHITE);
    END(B_HOWL)
    BEGIN                                   /* Fluff Picker: sack of fluff */
    box(4, 10, 12, 8, 0xc7b08a); box(6, 9, 8, 1, DARKWOOD);
    disc(7, 7, 3.2f, WHITE); disc(13, 7, 3.2f, WHITE); disc(10, 4.5f, 3.4f, LILAC); disc(10, 8, 2.8f, WHITE);
    line(3, 17, 2, 6, GREEN); disc(2, 5, 1.8f, LILAC);
    END(B_FLUFF)
    BEGIN                                   /* Weaver: loom with blue cloth */
    box(3, 3, 2, 15, WOOD); box(15, 3, 2, 15, WOOD); box(3, 3, 14, 2, DARKWOOD);
    for (int x = 6; x < 15; x += 2) line(x, 5, x, 10, SNOW);
    box(5, 10, 10, 6, BLUE); box(5, 11, 10, 1, SKY); box(5, 13, 10, 1, SKY);
    END(B_WEAVER)
    BEGIN                                   /* Herbalist: hut with green cross */
    box(3, 9, 14, 9, SNOW); tri(10, 2, 18, 8, DARKGREEN); box(9, 4, 2, 6, WHITE); box(7, 6, 6, 2, WHITE);
    box(5, 12, 3, 6, INK); disc(13, 13, 2.2f, LIME); box(12, 15, 3, 3, EARTH);
    END(B_HERBALIST)
    BEGIN                                   /* Berry Press: barrel and screw */
    box(5, 9, 10, 9, WOOD); box(4, 11, 12, 1, SLATE); box(4, 15, 12, 1, SLATE);
    box(9, 2, 2, 7, SILVER); box(5, 2, 10, 2, DARKWOOD); box(6, 7, 8, 2, DARKWOOD);
    disc(17, 16, 2, PURPLE); px(15, 13, PURPLE); px(15, 14, PURPLE);
    END(B_PRESS)
    BEGIN                                   /* Crystal Dig: mine mouth, crystal */
    disc(9, 16, 9, SLATE); box(0, 19, 20, 1, -1); box(5, 10, 9, 8, INK); box(4, 9, 11, 2, WOOD); box(4, 10, 2, 8, WOOD); box(13, 10, 2, 8, WOOD);
    tri(16, 8, 6, 4, WHITE); box(13, 12, 6, 6, CYAN); box(16, 12, 3, 6, SKY);
    END(B_CRYSTALDIG)
    BEGIN                                   /* Lantern Maker: a big lantern */
    box(8, 0, 4, 2, DARKWOOD); box(5, 2, 10, 3, SLATE); box(6, 5, 8, 10, GOLD); box(8, 7, 4, 6, WHITE);
    box(5, 5, 1, 10, SLATE); box(14, 5, 1, 10, SLATE); box(5, 15, 10, 3, SLATE);
    px(2, 6, GOLD); px(17, 6, GOLD); px(1, 10, GOLD); px(18, 10, GOLD);
    END(B_LANTERN)
    BEGIN                                   /* Market: striped awning and coins */
    box(2, 8, 1, 10, DARKWOOD); box(17, 8, 1, 10, DARKWOOD);
    for (int i = 0; i < 6; i++) { box(1 + i * 3, 3, 3, 6, i % 2 ? WHITE : RED); box(2 + i * 3, 9, 1, 1, i % 2 ? WHITE : RED); }
    box(3, 13, 14, 5, WOOD); box(3, 13, 14, 1, TAN);
    disc(6, 11.5f, 2, GOLD); disc(10, 11.5f, 2, RED); disc(14, 11.5f, 2, GOLD); px(6, 11, WHITE); px(14, 11, WHITE);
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
    for (int i = 0; i < SP_COUNT; i++) SDL_DestroyTexture(tex[i]);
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
