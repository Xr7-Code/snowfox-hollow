/* Every sprite is painted here from a few simple shapes, in isometric view. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "art.h"
#include "gfx.h"

#define N 120                            /* largest canvas side */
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
static void iso_floor(void)
{
    static Uint32 flat[RT][RT];
    for (int y = 0; y < RT; y++) memcpy(flat[y], cv[y], sizeof flat[y]);
    begin(40, 20);
    for (int y = 0; y < 20; y++) {
        int half = y < 10 ? 2 * y + 1 : 39 - 2 * y;
        for (int x = 20 - half; x < 20 + half; x++) {
            float X = (x + 0.5f - 20) / 20, Y = (y + 0.5f) / 10;
            int u = (int)((X + Y) * 0.5f * RT), v = (int)((Y - X) * 0.5f * RT);
            cv[y][x] = flat[SDL_clamp(v, 0, RT - 1)][SDL_clamp(u, 0, RT - 1)];
        }
    }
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
static void poly4(float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy, int c)
{
    poly3(ax, ay, bx, by, cx, cy, c);
    poly3(ax, ay, cx, cy, dx, dy, c);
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

/* ---- isometric building kit -------------------------------------------- *
 * Ground coordinates (u, v) run 0..1 across the footprint: u down to the
 * right, v down to the left; z is the height in pixels.                     */
static float IX(float u, float v) { return cw * 0.5f + (u - v) * cw * 0.5f; }
static float IY(float u, float v, float z) { return ch_ - cw * 0.5f + (u + v) * cw * 0.25f - z; }
static void face4(float u0, float v0, float z0, float u1, float v1, float z1,
                  float u2, float v2, float z2, float u3, float v3, float z3, int c)
{
    poly4(IX(u0, v0), IY(u0, v0, z0), IX(u1, v1), IY(u1, v1, z1),
          IX(u2, v2), IY(u2, v2, z2), IX(u3, v3), IY(u3, v3, z3), c);
}
/* a patch of the front-left (side 0) or front-right (side 1) wall */
static void on_wall(int side, float u1, float v1, float a, float b, float z0, float z1, int c)
{
    if (side == 0) face4(a, v1, z0, b, v1, z0, b, v1, z1, a, v1, z1, c);
    else face4(u1, a, z0, u1, b, z0, u1, b, z1, u1, a, z1, c);
}
static void floor_patch(float u0, float v0, float u1, float v1, int c)
{
    layer(); face4(u0, v0, 0, u1, v0, 0, u1, v1, 0, u0, v1, 0, c); stick();
}
static void block(float u0, float v0, float u1, float v1, float z0, float z1, int left, int right, int top)
{
    layer();
    on_wall(0, u1, v1, u0, u1, z0, z1, left);
    on_wall(1, u1, v1, v0, v1, z0, z1, right);
    face4(u0, v0, z1, u1, v0, z1, u1, v1, z1, u0, v1, z1, top);
    stick();
}
/* house body with timber corners and a stone footing */
static void body(float u0, float v0, float u1, float v1, float h, int left, int right)
{
    block(u0, v0, u1, v1, 0, h, left, right, left);
    layer();
    on_wall(0, u1, v1, u0, u1, 0, 5, 0xc8a26e); on_wall(1, u1, v1, v0, v1, 0, 5, 0xa9845a);
    on_wall(0, u1, v1, u1 - 0.04f, u1, 0, h, WOOD); on_wall(1, u1, v1, v1 - 0.04f, v1, 0, h, DARKWOOD);
    stick();
}
/* arched door and round window, lying flat on a wall */
static void idoor(int side, float u1, float v1, float at, float w, float h)
{
    layer();
    on_wall(side, u1, v1, at - w / 2, at + w / 2, 0, h - 4, DARKWOOD);
    on_wall(side, u1, v1, at - w * 0.38f, at + w * 0.38f, h - 4, h - 1, DARKWOOD);
    on_wall(side, u1, v1, at - w * 0.2f, at + w * 0.2f, h - 1, h + 1, DARKWOOD);
    on_wall(side, u1, v1, at - 0.01f, at + 0.015f, 1, h - 2, WOOD);
    on_wall(side, u1, v1, at + (side ? -0.09f : 0.06f), at + (side ? -0.05f : 0.10f), h * 0.4f, h * 0.4f + 3, GOLD);
    stick();
}
static void iwindow(int side, float u1, float v1, float at, float z)
{
    layer();
    on_wall(side, u1, v1, at - 0.09f, at + 0.09f, z - 1, z + 10, DARKWOOD);
    on_wall(side, u1, v1, at - 0.06f, at + 0.06f, z + 1, z + 8, GOLD);
    on_wall(side, u1, v1, at - 0.008f, at + 0.012f, z + 1, z + 8, DARKWOOD);
    on_wall(side, u1, v1, at - 0.06f, at + 0.06f, z + 4, z + 5, DARKWOOD);
    stick();
}
/* pyramid roof with shingle courses */
static void hip(float u0, float v0, float u1, float v1, float z, float h, int left, int right, int trim)
{
    float mu = (u0 + u1) / 2, mv = (v0 + v1) / 2;
    float ax = IX(mu, mv), ay = IY(mu, mv, z + h);
    float lx = IX(u0, v1), ly = IY(u0, v1, z), fx = IX(u1, v1), fy = IY(u1, v1, z), rx = IX(u1, v0), ry = IY(u1, v0, z);
    float bx = IX(u0, v0), by = IY(u0, v0, z);
    layer();
    poly3(bx, by, lx, ly, ax, ay, left); poly3(bx, by, rx, ry, ax, ay, right);
    poly3(lx, ly, fx, fy, ax, ay, left); poly3(fx, fy, rx, ry, ax, ay, right);
    for (float t = 0.22f; t < 0.9f; t += 0.22f) {
        for (float s = 0.06f; s < 0.95f; s += 0.2f) {
            float x0 = lx + (fx - lx) * s, y0 = ly + (fy - ly) * s, x1 = fx + (rx - fx) * s, y1 = fy + (ry - fy) * s;
            box((int)(x0 + (ax - x0) * t), (int)(y0 + (ay - y0) * t), 3, 1, trim);
            box((int)(x1 + (ax - x1) * t), (int)(y1 + (ay - y1) * t), 3, 1, trim);
        }
    }
    line((int)fx, (int)fy - 1, (int)ax, (int)ay, trim);
    line((int)lx, (int)ly, (int)fx, (int)fy - 1, trim); line((int)fx, (int)fy - 1, (int)rx, (int)ry, trim);
    line((int)lx, (int)ly + 1, (int)fx, (int)fy, trim); line((int)fx, (int)fy, (int)rx, (int)ry + 1, trim);
    stick();
}
/* round den: a soft dome standing on an isometric circle */
static void mound(float u, float v, float r, float h, int c, int shade, int hi)
{
    float x = IX(u, v), y = IY(u, v, 0), rx = r * cw * 0.707f, ry = rx * 0.5f;
    layer();
    for (int j = 0; j < ch_; j++)
        for (int i = 0; i < cw; i++) {
            float dx = (i + 0.5f - x) / rx, dy = j + 0.5f - y, q = 1 - dx * dx;
            if (q <= 0 || dy > ry * sqrtf(q) || dy < -h * sqrtf(q)) continue;
            px(i, j, dx > 0.42f ? shade : c);
            int course = (int)(-dy - ry * sqrtf(q) * 0.0f) + (int)(dx * dx * 7);
            if (course > 4 && course % 9 == 0 && (i + course) % 8 < 4) px(i, j, dx > 0.42f ? c : shade);
        }
    ell(x - rx * 0.45f, y - h * 0.6f, rx * 0.2f, h * 0.15f, hi);
    stick();
}

/* ---- isometric landscape (drawn 1:1, feet at the tile centre) ---------- */
static void diamond(void)
{
    begin(40, 20);
    for (int j = 0; j < 20; j++) {
        int half = j < 10 ? 2 * j + 1 : 39 - 2 * j;       /* tiles exactly */
        box(20 - half, j, half * 2, 1, 0xffffff);
    }
    finish(SP_TILE);
}

static void terrain(void)
{
    static const int leaf[4][3] = {
        { GREEN, LIME, 0x3f8a4c }, { 0x46914f, GREEN, DARKGREEN },
        { ORANGE, GOLD, 0xc9661f }, { 0x6f9b92, SNOW, 0x467268 } };
    diamond();
    for (int s = 0; s < 4; s++) {                       /* chubby round trees */
        begin(32, 40);
        ell(16, 35, 10, 3.6f, 0x3f3128);
        box(14, 26, 5, 10, DARKWOOD); box(14, 26, 2, 10, WOOD);
        ell(16, 19, 13, 11, leaf[s][2]); ell(14.5f, 17, 11.5f, 9.5f, leaf[s][0]);
        ell(16, 9, 8.5f, 7.5f, leaf[s][0]);
        ell(11.5f, 14, 5.5f, 4.5f, leaf[s][1]); ell(14, 7, 4.5f, 3.5f, leaf[s][1]);
        if (s == 3) { ell(16, 6, 7.5f, 4, SNOW); ell(10, 15, 5, 2.5f, WHITE); ell(23, 17, 4, 2, SNOW); }
        outline();
        finish(SP_TREE0 + s);
    }
    for (int bare = 0; bare < 2; bare++) {
        begin(32, 24);
        ell(16, 19, 13, 4, 0x3f3128);
        ell(10, 15, 7.5f, 6.5f, bare ? SLATE : DARKGREEN); ell(22, 15, 7.5f, 6.5f, bare ? SLATE : DARKGREEN);
        ell(16, 12, 9, 8, bare ? GREY : GREEN);
        if (bare) { ell(16, 7, 6, 3, SNOW); ell(9, 11, 3, 1.5f, SNOW); }
        else {
            ell(13, 9, 4, 3, LIME);
            static const int b[][2] = { {8,15}, {15,14}, {22,11}, {19,18}, {11,19}, {25,17} };
            for (int i = 0; i < 6; i++) { disc(b[i][0], b[i][1], 2.3f, i % 2 ? RED : BERRY); px(b[i][0] - 1, b[i][1] - 1, WHITE); }
        }
        outline();
        finish(bare ? SP_BUSH : SP_BERRY);

        begin(32, 24);                                  /* thistles */
        for (int k = 0; k < 4; k++) {
            int x = 7 + k * 6, y = 9 + (k % 2) * 5;
            line(x, y + 8, x, y, MOSS); line(x, y + 5, x - 3, y + 2, GREEN); line(x, y + 6, x + 3, y + 3, GREEN);
            if (!bare) { disc(x + 0.5f, y, 2.8f, k % 2 ? LILAC : PURPLE); px(x, y - 1, WHITE); }
        }
        outline();
        finish(bare ? SP_THISTLE_BARE : SP_THISTLE);

        begin(32, 24);                                  /* herbs */
        for (int k = 0; k < 5; k++) {
            int x = 6 + k * 5, y = 12 + (k % 2) * 4;
            line(x, y + 7, x, y, bare ? GREY : GREEN);
            ell(x - 2, y + 4, 2.5f, 1.5f, bare ? GREY : LIME); ell(x + 3, y + 2, 2.5f, 1.5f, bare ? GREY : LIME);
            if (!bare) disc(x + 0.5f, y, 1.8f, CREAM);
        }
        outline();
        finish(bare ? SP_HERB_BARE : SP_HERB);
    }
    begin(32, 24);
    ell(16, 19, 12, 4, 0x3f3128);
    poly4(5, 18, 9, 7, 16, 6, 20, 19, SILVER); poly4(16, 6, 22, 10, 24, 18, 20, 19, SLATE);
    poly4(18, 20, 22, 13, 27, 15, 28, 19, GREY);
    outline(); finish(SP_ROCK);
    for (int peak = 0; peak < 2; peak++) {              /* two-sided mountains */
        int h = peak ? 52 : 38, ch = h + 12;
        begin(40, ch);
        int base = ch - 20;                             /* top corner of the tile */
        poly3(0, base + 10, 17, ch - h - 11.0f + 11, 20, base + 20, peak ? 0x9ea6b8 : 0x8b8a9c);
        poly3(20, base + 20, 17, 0.5f, 40, base + 10, peak ? 0x6f7790 : 0x5d5b70);
        poly3(0, base + 10, 17, 0.5f, 20, base + 20, peak ? 0x9ea6b8 : 0x8b8a9c);
        poly3(17, 0.5f, 25, ch * 0.34f, 19, ch * 0.28f, peak ? 0x9aa0b4 : 0x77768a);
        poly4(17, 0, 9, ch * 0.26f, 14, ch * 0.23f, 18, ch * 0.31f, peak ? WHITE : SILVER);
        poly4(17, 0, 18, ch * 0.31f, 22, ch * 0.22f, 26, ch * 0.27f, peak ? SNOW : GREY);
        finish(peak ? SP_PEAK : SP_MOUNTAIN);
    }
    begin(32, 32);
    ell(16, 27, 11, 4, 0x3f3128);
    crystal(9, 28, 14, CYAN); crystal(23, 28, 16, SKY); crystal(16, 30, 26, CYAN);
    outline(); finish(SP_CRYSTAL);
    begin(16, 10); line(4, 8, 3, 3, LIME); line(6, 8, 6, 2, GREEN); line(8, 8, 10, 4, LIME); line(12, 9, 13, 6, GREEN); finish(SP_TUFT);
    begin(16, 12);
    for (int k = 0; k < 2; k++) {
        int x = 4 + k * 7, y = 4 + k * 2, c = k ? WHITE : PINK;
        line(x, y + 2, x, y + 5, GREEN); box(x - 1, y - 1, 3, 3, c); px(x, y, GOLD);
    }
    finish(SP_FLOWER);

    for (int m = 0; m < 256; m++) {
        road_tile(m);
        iso_floor();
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

/* ---- the fox village ---------------------------------------------------- */
#define AT(u, v) (int)(IX(u, v) + 0.5f), (int)(IY(u, v, 0) + 0.5f)
static void yard(int c) { floor_patch(0.03f, 0.03f, 0.97f, 0.97f, c); }
/* a cottage: walls, door, window, pointed roof with fox ears */
static void house(float u0, float v0, float u1, float v1, float wall, float roofh,
                  int left, int right, int rl, int rr, int trim)
{
    float mu = (u0 + u1) / 2, mv = (v0 + v1) / 2;
    body(u0, v0, u1, v1, wall, left, right);
    idoor(0, u1, v1, u0 + (u1 - u0) * 0.5f, 0.2f, 18);
    iwindow(1, u1, v1, v0 + (v1 - v0) * 0.5f, 7);
    ears((int)IX(mu, mv), (int)IY(mu, mv, wall + roofh * 0.45f), (int)((u1 - u0 + v1 - v0) * cw * 0.13f),
         (int)(cw * 0.16f), (int)(cw * 0.22f), FUR);
    hip(u0 - 0.07f, v0 - 0.07f, u1 + 0.07f, v1 + 0.07f, wall, roofh, rl, rr, trim);
}

static void den(void)
{
    yard(0xc8a878);
    int x = cw / 2;
    tail(x + 27, 72, 1);
    ears(x, 40, 19, 17, 24, FUR);
    mound(0.48f, 0.48f, 0.46f, 50, FUR, FURD, 0xffb768);
    layer(); ell(x - 13, 71, 14, 9, WHITE); ell(x + 13, 71, 14, 9, WHITE); ell(x, 75, 15, 8, WHITE); stick();
    face(x, 57);
    door(x, 82, 17, 19);
    layer(); box(x - 1, 2, 2, 20, DARKWOOD); box(x + 1, 3, 15, 10, PURPLE); box(x + 16, 6, 3, 4, PURPLE);
    disc(x + 8, 8, 3, GOLD); stick();
    lantern_hang(9, 68); lantern_hang(70, 68);
    flowers(16, 82, 3); flowers(55, 83, 3);
}
static void burrow(int tier)
{
    static const int l[] = { 0x6fbf5e, 0x5f97e6, 0xe9697b }, r[] = { 0x4f9a48, 0x4377c4, 0xc24c62 },
                     t[] = { 0xa8e072, 0x9adbff, 0xffb0b8 };
    yard(tier == 2 ? 0xd8b98a : 0x8fb063);
    if (tier) { block(0.2f, 0.45f, 0.32f, 0.57f, 20, 54, BRICK, 0x94402f, STONE);
                layer(); disc(IX(0.25f, 0.5f) + 2, IY(0.25f, 0.5f, 62), 3.2f, SNOW); stick(); }
    house(0.18f, 0.18f, 0.78f, 0.78f, 24 + tier * 3, 26 + tier * 3, CREAM, TAN, l[tier], r[tier], t[tier]);
    if (tier) iwindow(0, 0.78f, 0.78f, 0.28f, 8);
    tail((int)IX(0.86f, 0.3f) + 1, (int)IY(0.86f, 0.3f, 6), 1);
    flowers((int)IX(0.2f, 0.93f), (int)IY(0.2f, 0.93f, 3), 3 + tier);
    if (tier == 2) {
        int x = cw / 2, y = 14;
        layer(); poly3(x, y - 10, x - 4, y + 2, x + 4, y + 2, GOLD); poly3(x, y + 6, x - 8, y - 4, x, y, GOLD);
        poly3(x, y + 6, x + 8, y - 4, x, y, GOLD); px(x, y - 3, WHITE); stick();
    }
}
static void gatherer(void)
{
    yard(0x8fb063);
    house(0.1f, 0.12f, 0.62f, 0.7f, 22, 27, CREAM, TAN, RED, 0xbc3643, 0xff8f95);
    layer(); box(35, 24, 2, 8, GREEN); ell(41, 25, 5, 2.6f, LIME); stick();
    kit(AT(0.8f, 0.74f));
    int x = (int)IX(0.86f, 0.42f), y = (int)IY(0.86f, 0.42f, 0);
    layer(); box(x - 8, y - 7, 15, 8, WOOD); box(x - 8, y - 4, 15, 1, DARKWOOD);
    disc(x - 4, y - 9, 3, RED); disc(x + 3, y - 9, 3, BERRY); disc(x, y - 12, 3, RED); stick();
}
static void woodcutter(void)
{
    yard(0xb99a6c);
    house(0.1f, 0.1f, 0.64f, 0.66f, 24, 26, WOOD, 0x8d5c38, 0x4f8a5a, 0x396e45, 0x79b86a);
    log_end((int)IX(0.2f, 0.9f), (int)IY(0.2f, 0.9f, 4)); log_end((int)IX(0.3f, 0.94f), (int)IY(0.3f, 0.94f, 4));
    log_end((int)IX(0.25f, 0.92f), (int)IY(0.25f, 0.92f, 10));
    kit(AT(0.78f, 0.76f));
    int x = (int)IX(0.9f, 0.45f), y = (int)IY(0.9f, 0.45f, 0);
    layer(); ell(x, y - 3, 7, 4, DARKWOOD); box(x - 7, y - 8, 14, 5, WOOD); ell(x, y - 8, 7, 3.5f, TAN); stick();
    layer(); line(x, y - 9, x + 3, y - 24, DARKWOOD); line(x + 1, y - 9, x + 4, y - 24, DARKWOOD);
    box(x - 4, y - 25, 7, 8, SILVER); box(x - 4, y - 25, 2, 8, WHITE); stick();
}
static void mouser(void)
{
    yard(0x93b366);
    house(0.14f, 0.1f, 0.68f, 0.68f, 23, 27, CREAM, TAN, PURPLE, 0x743a9e, LILAC);
    face((int)IX(0.68f, 0.68f) - 1, (int)IY(0.68f, 0.68f, 34));
    kit(AT(0.82f, 0.68f));
    int x = (int)IX(0.42f, 0.9f), y = (int)IY(0.42f, 0.9f, 0);
    layer(); ell(x, y - 3, 6, 4, SILVER); disc(x + 5, y - 5, 3.4f, SILVER); disc(x + 4, y - 9, 2.4f, PINK);
    px(x + 7, y - 5, INK); px(x + 8, y - 3, PINK); line(x - 6, y - 2, x - 10, y - 7, PINK); stick();
}
static void quarry(void)
{
    yard(0x9b96a0);
    ears(36, 42, 14, 14, 18, STONE);
    mound(0.4f, 0.4f, 0.37f, 36, STONE, GREY, SILVER);
    door(38, 70, 15, 20);
    block(0.72f, 0.12f, 0.95f, 0.36f, 0, 12, SILVER, GREY, WHITE);
    block(0.1f, 0.72f, 0.34f, 0.95f, 0, 10, SILVER, GREY, WHITE);
    block(0.14f, 0.76f, 0.3f, 0.9f, 10, 18, SILVER, GREY, WHITE);
    kit(AT(0.78f, 0.74f));
    int x = (int)IX(0.78f, 0.74f), y = (int)IY(0.78f, 0.74f, 0);
    layer(); ell(x, y - 15.5f, 7, 3.5f, GOLD); box(x - 8, y - 14, 16, 2, GOLD); disc(x, y - 17, 1.6f, WHITE); stick();
    layer(); box(x + 9, y - 18, 2, 18, DARKWOOD); box(x + 5, y - 20, 10, 3, SLATE); px(x + 5, y - 17, SLATE); px(x + 14, y - 17, SLATE); stick();
}
static void store(void)
{
    yard(0xb99a6c);
    body(0.1f, 0.14f, 0.82f, 0.74f, 28, BRICK, 0x94402f);
    layer(); on_wall(0, 0.82f, 0.74f, 0.26f, 0.66f, 0, 22, 0x3a241c);
    on_wall(0, 0.82f, 0.74f, 0.3f, 0.45f, 1, 12, CREAM); on_wall(0, 0.82f, 0.74f, 0.48f, 0.62f, 1, 15, TAN);
    on_wall(0, 0.82f, 0.74f, 0.26f, 0.66f, 21, 24, CREAM); stick();
    iwindow(1, 0.82f, 0.74f, 0.44f, 10);
    ears(40, 34, 17, 15, 20, FUR);
    hip(0.03f, 0.07f, 0.89f, 0.81f, 28, 30, DARKWOOD, 0x553420, WOOD);
    face((int)IX(0.89f, 0.81f) - 1, (int)IY(0.89f, 0.81f, 42));
    block(0.78f, 0.78f, 0.96f, 0.96f, 0, 13, TAN, WOOD, CREAM);
    layer(); ell(14, 80, 7, 6.5f, 0xd4be9a); box(11, 72, 7, 4, 0xd4be9a); box(10, 74, 9, 1, DARKWOOD); stick();
}
static void lookout(void)
{
    yard(0x93b366);
    floor_patch(0.2f, 0.2f, 0.8f, 0.8f, 0xb99a6c);
    for (int k = 0; k < 4; k++) {                               /* stilts */
        float u = k & 1 ? 0.7f : 0.3f, v = k & 2 ? 0.7f : 0.3f;
        block(u - 0.03f, v - 0.03f, u + 0.03f, v + 0.03f, 0, 42, WOOD, DARKWOOD, TAN);
    }
    line((int)IX(.3f,.73f), (int)IY(.3f,.73f,6), (int)IX(.7f,.73f), (int)IY(.7f,.73f,36), DARKWOOD);
    line((int)IX(.73f,.7f), (int)IY(.73f,.7f,6), (int)IX(.73f,.3f), (int)IY(.73f,.3f,36), DARKWOOD);
    block(0.22f, 0.22f, 0.78f, 0.78f, 42, 46, WOOD, DARKWOOD, TAN);
    kit(40, (int)IY(0.5f, 0.5f, 46) + 2);
    layer(); on_wall(0, 0.78f, 0.78f, 0.22f, 0.78f, 52, 55, TAN); on_wall(1, 0.78f, 0.78f, 0.22f, 0.78f, 52, 55, WOOD);
    on_wall(0, 0.78f, 0.78f, 0.22f, 0.26f, 46, 53, DARKWOOD); on_wall(0, 0.78f, 0.78f, 0.74f, 0.78f, 46, 53, DARKWOOD);
    on_wall(1, 0.78f, 0.78f, 0.22f, 0.26f, 46, 53, DARKWOOD); stick();
    layer(); box(18, 4, 2, 36, DARKWOOD); poly3(20, 4, 20, 17, 37, 10, ORANGE); disc(24, 10.5f, 2.4f, CREAM); stick();
    layer(); box(49, 34, 12, 4, DARKWOOD); box(60, 33, 3, 6, GOLD); px(62, 35, SKY); stick();
}
static void howl(void)
{
    yard(0x9aa878);
    layer(); disc(61, 20, 14, 0xfff1b8); disc(56, 15, 3, 0xf2dc90); disc(66, 25, 3.6f, 0xf2dc90); stick();
    px(10, 14, WHITE); px(20, 6, WHITE); px(8, 34, WHITE); px(72, 44, WHITE); px(15, 26, GOLD);
    mound(0.5f, 0.5f, 0.45f, 24, GREY, SLATE, SILVER);
    mound(0.44f, 0.44f, 0.26f, 40, STONE, GREY, SILVER);
    tail(52, 42, 1);
    layer(); ell(40, 39, 8, 10, FUR); ell(38, 42, 4.2f, 6.5f, CREAM); box(34, 47, 4, 3, DARKWOOD); box(43, 46, 4, 3, DARKWOOD); stick();
    ears(41, 20, 5, 8, 10, FUR);
    layer(); ell(40, 24, 9, 8, FUR); poly3(32, 24, 41, 18, 33, 9, FUR); ell(36, 24, 5, 4.5f, WHITE);
    box(32, 9, 3, 3, INK); line(39, 23, 42, 20, INK); line(42, 20, 45, 23, INK); box(44, 26, 3, 2, BLUSH); stick();
    flowers(16, 76, 3); flowers(52, 80, 4);
}
static void fluff(void)
{
    yard(0x93b366);
    body(0.12f, 0.12f, 0.66f, 0.68f, 23, CREAM, TAN);
    idoor(0, 0.66f, 0.68f, 0.4f, 0.2f, 18); iwindow(1, 0.66f, 0.68f, 0.4f, 7);
    ears(37, 38, 15, 13, 18, FUR);
    layer(); disc(24, 46, 11, SNOW); disc(52, 46, 11, SNOW); disc(38, 50, 12, SNOW); disc(31, 37, 11, WHITE);
    disc(46, 37, 11, WHITE); disc(38, 33, 12, WHITE); disc(30, 42, 4, LILAC); disc(48, 45, 4, LILAC); stick();
    kit(AT(0.8f, 0.72f));
    int x = (int)IX(0.86f, 0.42f), y = (int)IY(0.86f, 0.42f, 0);
    layer(); disc(x - 2, y - 5, 5, LILAC); disc(x + 4, y - 4, 4, WHITE); disc(x + 1, y - 10, 4, WHITE); stick();
}
static void weaver(void)
{
    yard(0xb99a6c);
    house(0.08f, 0.1f, 0.6f, 0.66f, 23, 25, CREAM, TAN, BLUE, 0x3f6fb8, SKY);
    block(0.82f, 0.12f, 0.87f, 0.17f, 0, 34, WOOD, DARKWOOD, TAN);
    block(0.82f, 0.62f, 0.87f, 0.67f, 0, 34, WOOD, DARKWOOD, TAN);
    layer(); on_wall(1, 0.85f, 0, 0.17f, 0.62f, 32, 33, TAN);
    on_wall(1, 0.85f, 0, 0.22f, 0.57f, 10, 32, BLUE); on_wall(1, 0.85f, 0, 0.22f, 0.57f, 24, 27, GOLD);
    on_wall(1, 0.85f, 0, 0.22f, 0.57f, 16, 19, CREAM); stick();
    kit(AT(0.66f, 0.82f));
    int x = (int)IX(0.86f, 0.82f), y = (int)IY(0.86f, 0.82f, 0);
    layer(); disc(x, y - 4, 5, PINK); line(x - 4, y - 5, x + 3, y - 2, BERRY); line(x - 2, y, x + 3, y - 7, BERRY); stick();
}
static void herbalist(void)
{
    yard(0x93b366);
    house(0.1f, 0.12f, 0.64f, 0.68f, 23, 27, SNOW, SILVER, DARKGREEN, 0x255c38, LIME);
    layer(); disc(36, 38, 7, WHITE); box(35, 33, 3, 11, GREEN); box(31, 37, 11, 3, GREEN); stick();
    kit(AT(0.8f, 0.72f));
    block(0.82f, 0.18f, 0.96f, 0.56f, 0, 7, WOOD, DARKWOOD, 0x5a3c28);
    flowers((int)IX(0.86f, 0.24f) - 3, (int)IY(0.86f, 0.24f, 9), 2);
    flowers((int)IX(0.9f, 0.44f) - 3, (int)IY(0.9f, 0.44f, 9), 2);
    int x = (int)IX(0.3f, 0.92f), y = (int)IY(0.3f, 0.92f, 0);
    layer(); box(x - 3, y - 10, 7, 10, LIME); box(x - 1, y - 13, 3, 3, TAN); box(x - 3, y - 6, 7, 3, WHITE); stick();
}
static void press(void)
{
    yard(0xb99a6c);
    ears(34, 36, 14, 14, 18, FUR);
    mound(0.4f, 0.4f, 0.36f, 40, WOOD, 0x8d5c38, TAN);
    layer(); ell(34, 58, 22, 3, SLATE); ell(34, 41, 20, 3, SLATE); stick();
    face(34, 46);
    door(34, 71, 13, 15);
    kit(AT(0.82f, 0.68f));
    block(0.14f, 0.76f, 0.34f, 0.94f, 0, 12, PURPLE, 0x743a9e, LILAC);
    int x = (int)IX(0.56f, 0.9f), y = (int)IY(0.56f, 0.9f, 0);
    layer(); box(x - 3, y - 10, 7, 10, SNOW); box(x - 2, y - 6, 5, 5, PURPLE); line(x + 2, y - 15, x, y - 8, RED); stick();
}
static void crystaldig(void)
{
    yard(0x8d8894);
    ears(38, 42, 17, 16, 21, SLATE);
    mound(0.42f, 0.42f, 0.4f, 42, SLATE, 0x454c5e, GREY);
    layer(); disc(36, 58, 11, INK); box(25, 58, 22, 13, INK); stick();
    layer(); box(23, 50, 26, 4, WOOD); box(23, 53, 4, 19, WOOD); box(45, 53, 4, 19, DARKWOOD); stick();
    crystal(32, 72, 13, CYAN); crystal(40, 72, 8, SKY); crystal(11, 74, 18, CYAN); crystal(56, 40, 16, LILAC);
    kit(AT(0.82f, 0.68f));
    int x = (int)IX(0.82f, 0.68f), y = (int)IY(0.82f, 0.68f, 0);
    layer(); ell(x, y - 15.5f, 7, 3.5f, GOLD); box(x - 8, y - 14, 16, 2, GOLD); disc(x, y - 17, 2, CYAN); stick();
}
static void lantern_maker(void)
{
    yard(0xb99a6c);
    house(0.1f, 0.1f, 0.66f, 0.68f, 24, 27, 0x8a6a9a, 0x664c78, 0xe08030, 0xb45f20, GOLD);
    lantern_hang(9, 62);
    kit(AT(0.82f, 0.68f));
    int x = (int)IX(0.92f, 0.36f), y = (int)IY(0.92f, 0.36f, 0);
    layer(); box(x, y - 32, 2, 32, DARKWOOD); box(x - 6, y - 32, 6, 2, DARKWOOD); box(x - 9, y - 29, 9, 12, GOLD);
    box(x - 7, y - 26, 4, 6, WHITE); box(x - 9, y - 30, 9, 2, BRICK); box(x - 9, y - 18, 9, 2, BRICK); stick();
}

/* one market stall: counter, goods, fox merchant and a striped awning */
static void stall(float u, float v, int col, int goods, bool merchant)
{
    float a = 0.14f;
    block(u - a, v - a, u - a + 0.025f, v - a + 0.025f, 0, 32, WOOD, DARKWOOD, TAN);
    block(u + a - 0.025f, v - a, u + a, v - a + 0.025f, 0, 32, WOOD, DARKWOOD, TAN);
    block(u - a, v + a - 0.025f, u - a + 0.025f, v + a, 0, 32, WOOD, DARKWOOD, TAN);
    if (merchant) kit((int)IX(u - 0.02f, v - 0.02f), (int)IY(u - 0.02f, v - 0.02f, 9));
    block(u - a, v, u + a, v + a, 0, 10, WOOD, DARKWOOD, TAN);
    for (int i = 0; i < 3; i++) {                               /* wares */
        int x = (int)IX(u - 0.085f + i * 0.085f, v + 0.09f), y = (int)IY(u - 0.085f + i * 0.085f, v + 0.09f, 13);
        layer();
        if (goods == 0) disc(x, y, 3.2f, i % 2 ? RED : BERRY);
        else if (goods == 1) { box(x - 3, y - 3, 6, 6, i % 2 ? LILAC : BLUE); box(x - 3, y - 1, 6, 1, SKY); }
        else if (goods == 2) { box(x - 2, y - 5, 5, 8, i % 2 ? LIME : PURPLE); box(x - 1, y - 7, 3, 2, TAN); }
        else disc(x, y, 3.2f, i % 2 ? GOLD : ORANGE);
        stick();
    }
    block(u + a - 0.025f, v + a - 0.025f, u + a, v + a, 0, 32, WOOD, DARKWOOD, TAN);
    float o = a + 0.035f, u0 = u - o, v0 = v - o, u1 = u + o, v1 = v + o;
    layer();                                                    /* striped tent roof */
    for (int i = 0; i < 5; i++) {
        float s = u0 + (u1 - u0) * i / 5, e = u0 + (u1 - u0) * (i + 1) / 5, t = v0 + (v1 - v0) * i / 5,
              f = v0 + (v1 - v0) * (i + 1) / 5;
        int c = i % 2 ? CREAM : col;
        face4(s, v1, 31, e, v1, 31, u, v, 46, u, v, 46, c);
        face4(u1, t, 31, u1, f, 31, u, v, 46, u, v, 46, i % 2 ? TAN : col);
        face4(s, v1, 26, e, v1, 26, e, v1, 31, s, v1, 31, c);
        face4(u1, t, 26, u1, f, 26, u1, f, 31, u1, t, 31, i % 2 ? TAN : col);
    }
    stick();
    ears((int)IX(u, v), (int)IY(u, v, 42), 6, 7, 9, FUR);
}
static void market(void)
{
    floor_patch(0.01f, 0.01f, 0.99f, 0.99f, 0xd3ad74);
    for (int j = 1; j < 10; j++)                                /* paving */
        for (int i = 1; i < 10; i++)
            box((int)IX(i / 10.0f, j / 10.0f) - 2, (int)IY(i / 10.0f, j / 10.0f, 0), 4, 1, (i + j) % 2 ? 0xbb9260 : 0xe6c690);
    stall(0.25f, 0.23f, 0x5f97e6, 1, true);
    stall(0.23f, 0.72f, 0x6fbf5e, 2, true);
    stall(0.73f, 0.24f, 0xe24d59, 0, true);
    layer(); box(cw / 2 - 1, (int)IY(.5f, .5f, 50), 2, 50, DARKWOOD); stick();
    layer(); disc(cw / 2, IY(.5f, .5f, 52), 6, GOLD); box(cw / 2 - 1, (int)IY(.5f, .5f, 56), 2, 8, WHITE); stick();
    stall(0.73f, 0.73f, ORANGE, 3, true);
    block(0.45f, 0.82f, 0.56f, 0.93f, 0, 11, TAN, WOOD, CREAM);
    layer(); ell(IX(.9f, .48f), IY(.9f, .48f, 6), 6, 6.5f, 0xd4be9a); box((int)IX(.9f, .48f) - 3, (int)IY(.9f, .48f, 14), 6, 3, 0xd4be9a); stick();
    lantern_hang((int)IX(.04f, .96f) + 6, (int)IY(.04f, .96f, 18));
}

static void buildings(void)
{
    static const struct { int kind; void (*paint)(void); } all[] = {
        { B_DEN, den }, { B_GATHERER, gatherer }, { B_WOODCUTTER, woodcutter }, { B_MOUSER, mouser },
        { B_QUARRY, quarry }, { B_STORE, store }, { B_LOOKOUT, lookout }, { B_HOWL, howl },
        { B_FLUFF, fluff }, { B_WEAVER, weaver }, { B_HERBALIST, herbalist }, { B_PRESS, press },
        { B_CRYSTALDIG, crystaldig }, { B_LANTERN, lantern_maker }, { B_MARKET, market } };
    for (int i = 0; i < (int)(sizeof all / sizeof *all); i++) {
        if (all[i].kind == B_MARKET) begin(120, 112);
        else begin(80, 96);
        all[i].paint(); outline(); finish(SP_BUILDING + all[i].kind);
    }
    for (int tier = 0; tier < 3; tier++) {
        begin(80, 96); burrow(tier); outline();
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

void art_size(int s, int *w, int *h)
{
    *w = *h = 0;
    if (s >= 0 && s < SP_COUNT && tex[s]) SDL_QueryTexture(tex[s], NULL, NULL, w, h);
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
