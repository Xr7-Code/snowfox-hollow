/* Every sprite is painted here from a few simple shapes. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "art.h"
#include "gfx.h"

#define N 56                             /* largest canvas side */
#define BW 48                            /* building sprites, drawn 1:1 */
#define BH 56
static Uint32 cv[N][N];
static int cw, ch_;
static SDL_Texture *tex[SP_COUNT];
static SDL_Texture *road_tex[256];       /* 4 sides + 4 corners */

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
    SDL_UpdateTexture(t, NULL, cv, (int)sizeof cv[0]);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
    *out = t;
}
static void finish(int id)
{
    finish_tex(&tex[id]);
}

/* Roads are one connected surface, as in Unknown Horizons: neighbouring road
 * tiles melt together, so two roads side by side become one broad street.
 * mask bits 0..3 = N, E, S, W; bits 4..7 = NE, SE, SW, NW. */
#define RT 20
#define RM 3                              /* grass margin on open sides */
static bool road_inside(int mask, int x, int y)
{
    float fx = x + 0.5f, fy = y + 0.5f;
    int sx = fx < RM ? -1 : fx > RT - RM ? 1 : 0, sy = fy < RM ? -1 : fy > RT - RM ? 1 : 0;
    bool n = mask & 1, e = mask & 2, s = mask & 4, w = mask & 8;
    bool h = sx < 0 ? w : e, v = sy < 0 ? n : s;
    if (sx && sy) {
        int bit = sy < 0 ? (sx < 0 ? 128 : 16) : (sx < 0 ? 64 : 32);
        if (!h || !v) return false;
        if (mask & bit) return true;
        float dx = sx < 0 ? fx : RT - fx, dy = sy < 0 ? fy : RT - fy;
        return dx * dx + dy * dy > RM * RM;          /* soft inner corner */
    }
    if (sx) return h;
    if (sy) return v;
    /* round the outer corners of the network */
    float rx = fx < RT / 2 ? fx : RT - fx, ry = fy < RT / 2 ? fy : RT - fy;
    bool openx = fx < RT / 2 ? !w : !e, openy = fy < RT / 2 ? !n : !s;
    if (openx && openy && rx < 9 && ry < 9)
        return (9 - rx) * (9 - rx) + (9 - ry) * (9 - ry) <= 36;
    return true;
}
static void road_tile(int mask)
{
    static const int stone[][2] = { {4,3}, {13,2}, {18,8}, {8,9}, {2,14}, {13,13}, {8,18} };
    begin(RT, RT);
    for (int y = 0; y < RT; y++)
        for (int x = 0; x < RT; x++)
            if (road_inside(mask, x, y)) px(x, y, 0xd3ad74);
    /* cobbles wrap around the tile edge, so the paving has no seams */
    for (int k = 0; k < 7; k++)
        for (int dy = -1; dy <= 1; dy++)
            for (int dx = -2; dx <= 2; dx++) {
                if (dy && (dx < -1 || dx > 1)) continue;
                int x = (stone[k][0] + dx + RT) % RT, y = (stone[k][1] + dy + RT) % RT;
                if (cv[y][x]) px(x, y, dy > 0 ? 0xbb9260 : k % 3 ? 0xe3c28c : 0xdcb880);
            }
    for (int y = 0; y < RT; y++)                       /* earthy kerb */
        for (int x = 0; x < RT; x++) {
            if (!road_inside(mask, x, y)) continue;
            if ((x > 0 && !road_inside(mask, x - 1, y)) || (x < RT - 1 && !road_inside(mask, x + 1, y)) ||
                (y > 0 && !road_inside(mask, x, y - 1)) || (y < RT - 1 && !road_inside(mask, x, y + 1)))
                px(x, y, 0x8f6a45);
        }
    outline();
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
    begin(10, 10); box(0, 4, 10, 3, TAN); line(1, 1, 8, 9, RED); line(2, 1, 9, 9, RED); line(8, 1, 1, 9, RED); line(9, 1, 2, 9, RED); outline(); finish(SP_NOROAD);
    begin(10, 10); disc(5, 5, 4.5f, RED); box(4, 2, 2, 4, WHITE); box(4, 7, 2, 2, WHITE); outline(); finish(SP_ALERT);
    begin(10, 10); line(1, 1, 5, 1, WHITE); line(5, 1, 1, 5, WHITE); line(1, 5, 5, 5, WHITE); line(5, 6, 8, 6, SKY); line(8, 6, 5, 9, SKY); line(5, 9, 8, 9, SKY); outline(); finish(SP_SLEEP);
}

/* ---- cute fox architecture -------------------------------------------- */
enum { FUR = 0xf4953c, FURD = 0xd96f22, BLUSH = 0xf58f8a, STONE = 0xaab1c0, BRICK = 0xc25a46 };

/* parts are painted on their own layer, get a rim, then go on top */
static Uint32 under[N][N];
static void layer(void) { memcpy(under, cv, sizeof cv); memset(cv, 0, sizeof cv); }
static void stick(void)
{
    outline();
    for (int y = 0; y < ch_; y++)
        for (int x = 0; x < cw; x++) {
            if (!cv[y][x]) cv[y][x] = under[y][x];
            else if ((cv[y][x] >> 24) != 0xff && (under[y][x] >> 24) == 0xff) {   /* rim over paint */
                Uint32 u = under[y][x];
                cv[y][x] = 0xff000000u | ((u >> 2) & 0x3f3f3f) | 0x120a0e;
            }
        }
}
static void poly3(float ax, float ay, float bx, float by, float cx, float cy, int c)
{
    for (int y = 0; y < ch_; y++)
        for (int x = 0; x < cw; x++) {
            float px_ = x + 0.5f, py_ = y + 0.5f;
            float d1 = (px_ - bx) * (ay - by) - (ax - bx) * (py_ - by);
            float d2 = (px_ - cx) * (by - cy) - (bx - cx) * (py_ - cy);
            float d3 = (px_ - ax) * (cy - ay) - (cx - ax) * (py_ - ay);
            if (!((d1 < 0 || d2 < 0 || d3 < 0) && (d1 > 0 || d2 > 0 || d3 > 0))) px(x, y, c);
        }
}
/* a pair of big fox ears, bases at (cx +- spread, y) */
static void ears(int cx, int y, int spread, int w, int h, int col)
{
    for (int k = -1; k <= 1; k += 2) {
        float m = (float)(cx + k * spread), tip = m + k * w * 0.2f;
        layer();
        poly3(m - w / 2.0f, (float)y, m + w / 2.0f, (float)y, tip, (float)(y - h), col);
        poly3(m - w / 4.0f, (float)y - 1, m + w / 4.0f, (float)y - 1, tip - k * 0.5f, y - h * 0.65f, CREAM);
        poly3(tip - w * 0.17f, y - h * 0.72f, tip + w * 0.17f, y - h * 0.72f, tip, (float)(y - h), DARKWOOD);
        stick();
    }
}
/* curled tail with a white tip; dir = 1 sweeps to the right */
static void tail(int x, int y, int dir)
{
    layer();
    ell((float)x, (float)y, 5, 3.6f, FUR);
    ell(x + dir * 3.5f, y - 3.5f, 3.8f, 4.2f, FUR);
    ell(x + dir * 3.8f, y - 6.5f, 2.8f, 2.8f, WHITE);
    stick();
}
/* sleepy happy fox face, used on gables and doors */
static void face(int cx, int cy)
{
    for (int k = -1; k <= 1; k += 2) {
        int x = cx + k * 5 - (k > 0);
        px(x - 1, cy, INK); px(x, cy - 1, INK); px(x + 1, cy - 1, INK); px(x + 2, cy, INK);
        box(cx + k * 8 - 1, cy + 2, 3, 2, BLUSH);
    }
    box(cx - 2, cy + 2, 4, 2, INK); px(cx - 1, cy + 4, INK); px(cx, cy + 4, INK);
}
/* a small chibi fox standing with its feet at (x, y) */
static void kit(int x, int y)
{
    layer();                                  /* tail */
    ell(x + 6.0f, y - 4.0f, 3.6f, 3.0f, FUR); ell(x + 7.5f, y - 6.5f, 2.2f, 2.4f, WHITE);
    stick();
    layer();                                  /* body */
    ell((float)x, y - 4.0f, 4.0f, 4.2f, FUR); ell((float)x, y - 3.0f, 2.2f, 3.0f, CREAM);
    box(x - 3, y - 1, 2, 1, DARKWOOD); box(x + 1, y - 1, 2, 1, DARKWOOD);
    stick();
    ears(x, y - 14, 4, 5, 5, FUR);
    layer();                                  /* head */
    ell((float)x, y - 11.0f, 6.5f, 5.0f, FUR);
    ell(x - 3.0f, y - 9.0f, 3.2f, 2.4f, WHITE); ell(x + 3.0f, y - 9.0f, 3.2f, 2.4f, WHITE);
    box(x - 4, y - 12, 2, 2, INK); box(x + 2, y - 12, 2, 2, INK);
    px(x - 4, y - 12, WHITE); px(x + 2, y - 12, WHITE);
    box(x - 1, y - 9, 2, 1, INK);
    px(x - 5, y - 9, BLUSH); px(x + 4, y - 9, BLUSH);
    stick();
}
static void shadow(void) { ell(24, 52.5f, 22, 3.2f, 0x4a3428); }
static void walls(int x, int y, int w, int h, int c, int shade)
{
    layer();
    box(x, y + 2, w, h - 2, c); box(x + 2, y, w - 4, 2, c);
    box(x, y + h - 3, w, 3, shade);
    stick();
}
/* round, soft roof with shingle rows */
static void dome(int cx, int base, int rx, int h, int c, int hi)
{
    layer();
    for (int j = 0; j < h; j++) {
        int half = (int)(rx * sqrtf(1.0f - ((float)(h - 1 - j) / h) * ((float)(h - 1 - j) / h)) + 0.5f);
        box(cx - half, base - h + j, half * 2, 1, c);
        if (j > 1 && j % 4 == 0)
            for (int x = cx - half + 2 + (j % 8 ? 3 : 0); x < cx + half - 2; x += 6) box(x, base - h + j, 3, 1, hi);
    }
    ell(cx - rx * 0.45f, base - h * 0.62f, rx * 0.22f, h * 0.16f, hi);
    box(cx - rx - 1, base - 2, rx * 2 + 2, 3, hi);
    stick();
}
static void door(int cx, int bottom, int w, int h)
{
    layer();
    disc((float)cx, bottom - h + w / 2.0f, w / 2.0f, DARKWOOD);
    box(cx - w / 2, bottom - h + w / 2, w, h - w / 2, DARKWOOD);
    box(cx, bottom - h + 2, 1, h - 2, WOOD);
    box(cx + w / 2 - 3, bottom - h / 2, 2, 2, GOLD);
    stick();
}
static void window(int cx, int cy, int r)
{
    layer();
    disc((float)cx, (float)cy, (float)r, DARKWOOD);
    disc((float)cx, (float)cy, r - 1.4f, GOLD);
    box(cx - r + 1, cy, r * 2 - 2, 1, DARKWOOD); box(cx, cy - r + 1, 1, r * 2 - 2, DARKWOOD);
    px(cx - 2, cy - 2, WHITE);
    stick();
}
static void flowers(int x, int y, int n)
{
    for (int i = 0; i < n; i++) {
        int c = i % 3 == 0 ? PINK : i % 3 == 1 ? WHITE : GOLD, fx = x + i * 4, fy = y + (i & 1);
        px(fx, fy + 1, GREEN); px(fx - 1, fy, c); px(fx + 1, fy, c); px(fx, fy - 1, c); px(fx, fy, ORANGE);
    }
}
static void log_end(int x, int y)
{
    layer(); disc((float)x, (float)y, 3.6f, WOOD); disc((float)x, (float)y, 2.4f, TAN); px(x - 1, y - 1, WOOD);
    px(x, y, DARKWOOD); stick();
}
static void crystal(int x, int y, int h, int c)
{
    layer();
    poly3(x - 3.0f, (float)(y - h + 4), x + 3.0f, (float)(y - h + 4), (float)x, (float)(y - h), c);
    box(x - 3, y - h + 4, 6, h - 4, c); box(x - 2, y - h + 4, 2, h - 5, WHITE);
    stick();
}

static void lantern_hang(int x, int y)
{
    layer(); box(x, y - 5, 1, 5, DARKWOOD); disc(x + 0.5f, y + 2.5f, 3.4f, GOLD); box(x - 1, y - 1, 3, 1, BRICK);
    box(x - 1, y + 1, 2, 2, WHITE); stick();
}
static void den(void)
{
    tail(39, 46, 1);
    ears(24, 22, 14, 14, 17, FUR);
    dome(24, 50, 22, 34, FUR, FURD);
    layer(); ell(14, 43, 11, 7.5f, WHITE); ell(34, 43, 11, 7.5f, WHITE); ell(24, 45, 12, 6, WHITE); stick();
    face(24, 31);
    door(24, 51, 13, 14);
    layer(); box(23, 5, 2, 13, DARKWOOD); box(25, 5, 10, 7, PURPLE); box(35, 7, 2, 3, PURPLE);
    disc(29.5f, 8.5f, 2, GOLD); stick();
    lantern_hang(5, 40); lantern_hang(42, 40);
}
static void burrow(int tier)
{
    static const int roof[] = { 0x6fbf5e, 0x5f97e6, 0xe9697b }, hi[] = { 0xa8e072, 0x9adbff, 0xffb0b8 };
    if (tier >= 1) { layer(); box(33, 14, 6, 12, BRICK); box(32, 13, 8, 2, STONE); stick();
                     disc(37, 9, 2.5f, SILVER); disc(40, 4.5f, 3, SNOW); }
    tail(tier == 2 ? 7 : 40, 46, tier == 2 ? -1 : 1);
    walls(8, 30, 32, 21, CREAM, TAN);
    ears(24, 20, 11, 11, 14, FUR);
    dome(24, 33, 21, 20, roof[tier], hi[tier]);
    door(tier ? 17 : 24, 51, 10, 14);
    if (tier) window(32, 41, 6); else { window(13, 41, 4); window(35, 41, 4); }
    if (tier) flowers(27, 48, 4); else flowers(10, 49, 2);
    if (tier == 2) {
        layer(); poly3(24, 3, 20, 14, 30, 8, GOLD); poly3(24, 16, 18, 7, 30, 8, GOLD); box(21, 7, 6, 5, GOLD);
        px(23, 9, WHITE); stick();
    }
}
static void gatherer(void)
{
    walls(5, 30, 28, 21, CREAM, TAN);
    ears(19, 21, 10, 10, 13, FUR);
    dome(19, 33, 18, 19, RED, 0xff8f95);
    for (int i = 0; i < 4; i++) { px(9 + i * 7, 22 + (i & 1) * 4, CREAM); px(10 + i * 7, 22 + (i & 1) * 4, CREAM); }
    layer(); box(18, 9, 2, 6, GREEN); ell(23, 10, 4, 2.2f, LIME); stick();
    door(14, 51, 10, 14); window(26, 41, 4);
    kit(36, 52);
    layer(); box(25, 46, 10, 6, WOOD); box(25, 48, 10, 1, DARKWOOD); disc(27.5f, 45, 2.4f, RED);
    disc(32.5f, 45, 2.4f, BERRY); disc(30, 43.5f, 2.4f, RED); stick();
}
static void woodcutter(void)
{
    walls(4, 28, 30, 23, WOOD, DARKWOOD);
    for (int y = 34; y < 48; y += 5) box(4, y, 30, 1, DARKWOOD);
    ears(19, 20, 10, 10, 13, FUR);
    dome(19, 31, 19, 18, 0x4f8a5a, 0x79b86a);
    door(17, 51, 11, 15); window(28, 39, 4);
    log_end(6, 49); log_end(13, 49); log_end(9, 43);
    kit(37, 52);
    layer(); box(44, 31, 2, 20, DARKWOOD); box(39, 31, 6, 7, SILVER); box(39, 31, 2, 7, WHITE); stick();
}
static void mouser(void)
{
    tail(6, 47, -1);
    walls(7, 30, 28, 21, CREAM, TAN);
    ears(21, 21, 10, 11, 14, FUR);
    dome(21, 33, 18, 19, PURPLE, LILAC);
    face(21, 23);
    door(18, 51, 11, 15);
    kit(36, 52);
    layer(); ell(8, 49, 5, 3.5f, SILVER); disc(12, 47, 3, SILVER); disc(12, 43.5f, 2, PINK); px(13, 47, INK);
    px(15, 48, PINK); line(3, 49, 1, 46, PINK); stick();
}
static void quarry(void)
{
    ears(22, 24, 11, 12, 14, STONE);
    dome(22, 50, 20, 30, STONE, SILVER);
    for (int y = 28; y < 46; y += 7)
        for (int x = 8 + (y % 2) * 4; x < 36; x += 10) { box(x, y, 5, 1, GREY); box(x + 5, y - 3, 1, 3, GREY); }
    door(18, 51, 13, 17);
    kit(36, 52);
    layer(); ell(36, 37.5f, 7, 3.5f, GOLD); box(29, 39, 15, 2, GOLD); disc(36, 36, 1.6f, WHITE); stick();
    layer(); box(44, 34, 2, 17, DARKWOOD); box(40, 32, 8, 3, SLATE); px(40, 35, SLATE); px(47, 35, SLATE); stick();
    layer(); box(3, 45, 8, 7, SILVER); box(3, 45, 8, 2, WHITE); box(10, 47, 6, 5, GREY); stick();
}
static void store(void)
{
    walls(6, 27, 36, 24, BRICK, 0x94402f);
    ears(24, 19, 13, 13, 15, FUR);
    dome(24, 31, 23, 20, DARKWOOD, WOOD);
    face(24, 21);
    layer(); box(15, 34, 18, 17, 0x3a241c); box(16, 35, 16, 1, DARKWOOD); line(15, 34, 8, 37, CREAM);
    box(17, 42, 6, 9, CREAM); box(25, 44, 7, 7, TAN); disc(20, 40, 3, RED); box(27, 39, 4, 5, BLUE); stick();
    layer(); box(2, 42, 11, 10, TAN); line(2, 42, 12, 51, WOOD); line(12, 42, 2, 51, WOOD); stick();
    layer(); ell(40, 46, 6, 6, 0xd4be9a); box(37, 39, 6, 3, 0xd4be9a); box(36, 41, 8, 1, DARKWOOD); stick();
}
static void lookout(void)
{
    layer(); line(11, 52, 16, 26, WOOD); line(12, 52, 17, 26, WOOD); line(36, 52, 31, 26, WOOD); line(37, 52, 32, 26, WOOD);
    line(14, 45, 33, 32, DARKWOOD); line(14, 32, 33, 45, DARKWOOD); stick();
    kit(23, 28);
    layer(); box(9, 25, 30, 4, WOOD); box(9, 21, 2, 5, DARKWOOD); box(37, 21, 2, 5, DARKWOOD);
    box(9, 20, 8, 2, TAN); box(31, 20, 8, 2, TAN); stick();
    layer(); box(31, 16, 10, 3, DARKWOOD); box(39, 15, 3, 5, GOLD); px(41, 16, SKY); stick();
    layer(); box(8, 3, 2, 18, DARKWOOD); poly3(10, 3, 10, 12, 23, 7, ORANGE); disc(13, 7.5f, 1.8f, CREAM); stick();
}
static void howl(void)
{
    layer(); disc(36, 12, 10, 0xfff1b8); disc(33, 9, 2, 0xf2dc90); disc(39, 15, 2.6f, 0xf2dc90); stick();
    px(6, 8, WHITE); px(12, 4, WHITE); px(5, 22, WHITE); px(44, 27, WHITE); px(9, 16, GOLD);
    dome(24, 52, 22, 20, GREY, SILVER);
    dome(19, 40, 12, 10, STONE, SILVER);
    tail(31, 31, 1);
    layer(); ell(23, 28, 7, 8, FUR); ell(21, 30, 3.6f, 5, CREAM); box(19, 34, 3, 2, DARKWOOD); stick();
    ears(24, 14, 4, 6, 8, FUR);
    layer(); ell(23, 17, 7, 6, FUR); poly3(17, 17, 24, 13, 18, 7, FUR); ell(20, 17, 4, 3.5f, WHITE);
    box(17, 7, 3, 2, INK); line(23, 16, 25, 14, INK); line(25, 14, 27, 16, INK); px(27, 19, BLUSH); px(28, 19, BLUSH); stick();
    flowers(8, 48, 3); flowers(33, 49, 3);
}
static void fluff(void)
{
    walls(5, 31, 28, 20, CREAM, TAN);
    ears(19, 18, 10, 10, 13, FUR);
    layer(); disc(9, 27, 8, WHITE); disc(29, 27, 8, WHITE); disc(19, 21, 11, WHITE); disc(19, 29, 8, SNOW);
    disc(14, 20, 3, LILAC); disc(27, 25, 3, LILAC); stick();
    door(14, 51, 10, 14); window(26, 42, 4);
    kit(36, 52);
    layer(); disc(29, 46, 4, LILAC); disc(34, 47, 3.5f, WHITE); disc(31, 43, 3, WHITE); stick();
    layer(); box(45, 36, 1, 16, GREEN); disc(45, 34, 2.6f, LILAC); stick();
}
static void weaver(void)
{
    walls(4, 29, 27, 22, CREAM, TAN);
    ears(17, 20, 9, 10, 13, FUR);
    dome(17, 32, 17, 18, BLUE, SKY);
    door(12, 51, 10, 14); window(24, 40, 4);
    layer(); box(44, 25, 2, 27, DARKWOOD); line(31, 27, 44, 28, TAN); stick();
    layer(); box(33, 29, 10, 13, BLUE); box(33, 32, 10, 2, GOLD); box(33, 37, 10, 2, CREAM);
    for (int x = 33; x < 43; x += 2) box(x, 42, 1, 2, SKY);
    stick();
    kit(32, 52);
    layer(); disc(42, 49, 4, PINK); line(39, 48, 45, 50, BERRY); line(40, 51, 44, 46, BERRY); stick();
}
static void herbalist(void)
{
    walls(6, 30, 28, 21, SNOW, SILVER);
    ears(20, 21, 10, 11, 14, FUR);
    dome(20, 33, 18, 19, DARKGREEN, LIME);
    layer(); disc(20, 23, 6, WHITE); box(19, 19, 3, 9, GREEN); box(16, 22, 9, 3, GREEN); stick();
    door(16, 51, 10, 14); window(28, 41, 4);
    kit(37, 52);
    flowers(32, 39, 3);
    layer(); box(2, 44, 6, 8, LIME); box(3, 41, 4, 3, TAN); box(3, 47, 4, 2, WHITE); stick();
}
static void press(void)
{
    ears(20, 22, 10, 11, 13, FUR);
    layer(); ell(20, 37, 17, 17, WOOD); box(5, 22, 30, 30, WOOD);
    for (int x = 10; x < 34; x += 6) box(x, 22, 1, 30, DARKWOOD);
    box(5, 28, 30, 3, SLATE); box(5, 45, 30, 3, SLATE); stick();
    dome(20, 24, 17, 9, PURPLE, LILAC);
    face(20, 35);
    door(20, 52, 9, 10);
    kit(39, 52);
    layer(); box(29, 43, 6, 8, SNOW); box(30, 46, 4, 4, PURPLE); line(33, 39, 31, 45, RED); stick();
}
static void crystaldig(void)
{
    ears(22, 25, 12, 13, 15, SLATE);
    dome(22, 50, 21, 31, SLATE, GREY);
    layer(); disc(20, 40, 10, INK); box(10, 40, 20, 11, INK); stick();
    layer(); box(9, 33, 22, 3, WOOD); box(9, 36, 3, 15, WOOD); box(28, 36, 3, 15, WOOD); stick();
    crystal(17, 51, 11, CYAN); crystal(24, 51, 7, SKY); crystal(6, 47, 13, CYAN); crystal(36, 27, 12, LILAC);
    kit(37, 52);
    layer(); ell(37, 37.5f, 7, 3.5f, GOLD); box(30, 39, 15, 2, GOLD); disc(37, 36, 2, CYAN); stick();
}
static void lantern_maker(void)
{
    walls(6, 29, 28, 22, 0x8a6a9a, 0x664c78);
    ears(20, 20, 10, 11, 14, FUR);
    dome(20, 32, 18, 19, 0xd9702c, GOLD);
    door(16, 51, 10, 15); window(28, 40, 5);
    lantern_hang(5, 36);
    kit(37, 52);
    layer(); line(44, 50, 44, 24, DARKWOOD); line(44, 24, 40, 24, DARKWOOD); box(37, 26, 7, 9, GOLD);
    box(39, 28, 3, 5, WHITE); box(37, 25, 7, 2, BRICK); box(37, 34, 7, 2, BRICK); stick();
}
static void market(void)
{
    layer(); box(5, 22, 3, 30, DARKWOOD); box(40, 22, 3, 30, DARKWOOD); box(8, 26, 32, 14, 0x6a4636); stick();
    kit(24, 42);
    layer(); box(3, 38, 42, 14, WOOD); box(2, 37, 44, 3, TAN);
    for (int x = 10; x < 42; x += 8) box(x, 41, 1, 11, DARKWOOD);
    stick();
    layer(); disc(9, 35, 3.4f, RED); disc(15, 35, 3.4f, BERRY); disc(12, 31.5f, 3, RED); stick();
    layer(); box(32, 33, 11, 5, BLUE); box(32, 35, 11, 1, SKY); box(34, 29, 7, 4, LILAC); stick();
    layer(); disc(22, 45.5f, 4, GOLD); box(21, 43, 2, 5, WHITE); stick();
    ears(24, 14, 13, 12, 13, FUR);
    layer();
    for (int i = 0; i < 6; i++) {
        int col = i % 2 ? CREAM : ORANGE;
        poly3(2 + i * 7.34f, 21, 2 + (i + 1) * 7.34f, 21, 10 + (i + 1) * 4.67f, 11, col);
        poly3(2 + i * 7.34f, 21, 10 + (i + 1) * 4.67f, 11, 10 + i * 4.67f, 11, col);
        box((int)(2 + i * 7.34f), 21, (int)(9.34f + i * 7.34f) - (int)(2 + i * 7.34f), 4, col);
        ell(5.67f + i * 7.34f, 25, 3.67f, 2.6f, col);
    }
    stick();
}

static void buildings(void)
{
    static const struct { int kind; void (*paint)(void); } all[] = {
        { B_DEN, den }, { B_GATHERER, gatherer }, { B_WOODCUTTER, woodcutter }, { B_MOUSER, mouser },
        { B_QUARRY, quarry }, { B_STORE, store }, { B_LOOKOUT, lookout }, { B_HOWL, howl },
        { B_FLUFF, fluff }, { B_WEAVER, weaver }, { B_HERBALIST, herbalist }, { B_PRESS, press },
        { B_CRYSTALDIG, crystaldig }, { B_LANTERN, lantern_maker }, { B_MARKET, market } };
    for (int i = 0; i < (int)(sizeof all / sizeof *all); i++) {
        begin(BW, BH); shadow(); all[i].paint(); outline(); finish(SP_BUILDING + all[i].kind);
    }
    for (int tier = 0; tier < 3; tier++) {
        begin(BW, BH); shadow(); burrow(tier); outline();
        finish(tier ? SP_BURROW1 + tier - 1 : SP_BUILDING + B_BURROW);
    }
}

/* the little fox that carries goods, looking right */
static void carrier(void)
{
    begin(24, 20);
    layer(); ell(5, 11, 4.5f, 3.2f, FUR); ell(2.5f, 9.5f, 2.6f, 2.6f, WHITE); stick();
    layer(); ell(10, 13, 5.5f, 4, FUR); ell(12, 15, 3, 2, CREAM);
    box(7, 17, 2, 2, DARKWOOD); box(13, 17, 2, 2, DARKWOOD); stick();
    ears(16, 6, 4, 5, 5, FUR);
    layer(); ell(16, 9, 6, 5, FUR); ell(18, 11.5f, 4, 2.6f, WHITE);
    box(16, 8, 2, 2, INK); px(16, 8, WHITE); box(20, 8, 2, 2, INK); px(20, 8, WHITE);
    px(21, 11, INK); px(22, 11, INK); px(15, 11, BLUSH); stick();
    outline(); finish(SP_FOX);
}

void art_init(void)
{
    terrain();
    icons();
    buildings();
    carrier();
}

void art_quit(void)
{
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

void art_draw_road(int mask, int x, int y, int w, int h, SDL_Color c)
{
    SDL_Texture *t = road_tex[(unsigned char)mask];
    if (!t) return;
    SDL_Rect dst = { x, y, w, h };
    SDL_SetTextureColorMod(t, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(t, c.a);
    SDL_RenderCopy(ren, t, NULL, &dst);
}

/* shrunken pictures (build strip) look better smoothed */
void art_small(int s, int x, int y, int w, int h)
{
    if (s < 0 || s >= SP_COUNT || !tex[s]) return;
    SDL_SetTextureScaleMode(tex[s], SDL_ScaleModeLinear);
    art_draw(s, x, y, w, h);
    SDL_SetTextureScaleMode(tex[s], SDL_ScaleModeNearest);
}
