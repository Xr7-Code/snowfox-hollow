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
static SDL_Texture *water_tex[256];      /* rivers flow together the same way */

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
static void water_tile(int mask)
{
    static const int wave[][2] = { {3,4}, {12,9}, {6,15}, {15,17} };
    begin(RT, RT);
    for (int y = 0; y < RT; y++)
        for (int x = 0; x < RT; x++) {
            if (!road_inside(mask, x, y)) continue;
            int bank = 0;
            for (int r = 1; r <= 2 && !bank; r++)
                if ((x >= r && !road_inside(mask, x - r, y)) || (x < RT - r && !road_inside(mask, x + r, y)) ||
                    (y >= r && !road_inside(mask, x, y - r)) || (y < RT - r && !road_inside(mask, x, y + r)))
                    bank = r;
            px(x, y, bank == 1 ? 0xc9b27e : bank == 2 ? 0x7cc4e4 : 0x4a95d0);
        }
    for (int k = 0; k < 4; k++)
        for (int i = 0; i < 4; i++)
            if (cv[wave[k][1]][wave[k][0] + i] == (0xff000000u | 0x4a95d0)) px(wave[k][0] + i, wave[k][1], 0x6fb6e6);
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
/* a small chibi fox standing with its feet at (x, y) */
static void tail(int x, int y, int dir)
{
    layer();
    ell((float)x, (float)y, 5, 3.6f, FUR);
    ell(x + dir * 3.5f, y - 3.5f, 3.8f, 4.2f, FUR);
    ell(x + dir * 3.8f, y - 6.5f, 2.8f, 2.8f, WHITE);
    stick();
}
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

/* a wooden bridge; along u (down right) or along v (down left) */
static void deck(float a0, float b0, float a1, float b1, int along_u, int c)
{
    if (along_u) face4(a0, b0, 2, a1, b0, 2, a1, b1, 2, a0, b1, 2, c);
    else face4(b0, a0, 2, b1, a0, 2, b1, a1, 2, b0, a1, 2, c);
}
static void bridge(int along_u)
{
    begin(40, 32);
    deck(0, 0.12f, 1, 0.88f, along_u, 0xc4925c);
    for (int i = 1; i < 6; i++) deck(i / 6.0f, 0.12f, i / 6.0f + 0.03f, 0.88f, along_u, DARKWOOD);
    for (int side = 0; side < 2; side++) {
        float v = side ? 0.86f : 0.14f;
        for (int i = 0; i < 2; i++) {
            float u = i ? 0.9f : 0.1f;
            int x = (int)IX(along_u ? u : v, along_u ? v : u), y = (int)IY(along_u ? u : v, along_u ? v : u, 2);
            box(x - 1, y - 8, 3, 8, DARKWOOD); box(x - 1, y - 8, 3, 2, TAN);
        }
        line((int)IX(along_u ? 0.1f : v, along_u ? v : 0.1f), (int)IY(along_u ? 0.1f : v, along_u ? v : 0.1f, 8),
             (int)IX(along_u ? 0.9f : v, along_u ? v : 0.9f), (int)IY(along_u ? 0.9f : v, along_u ? v : 0.9f, 8), WOOD);
    }
    outline();
    finish(along_u ? SP_BRIDGE_U : SP_BRIDGE_V);
}

static void terrain(void)
{
    static const int leaf[4][3] = {
        { GREEN, LIME, 0x3f8a4c }, { 0x46914f, GREEN, DARKGREEN },
        { ORANGE, GOLD, 0xc9661f }, { 0x6f9b92, SNOW, 0x467268 } };
    diamond();
    bridge(1); bridge(0);
    begin(8, 8); disc(4, 4, 3.8f, 0xe9ecf2); disc(3, 3, 2, WHITE); finish(SP_PUFF);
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
    for (int peak = 0; peak < 2; peak++) {              /* broad, two-shouldered massifs */
        int ch = peak ? 58 : 46, b = ch - 12;
        int lit = peak ? 0xa9a7b4 : 0x9a949c, dim = peak ? 0x7d7b8e : 0x716b78;
        begin(48, ch);
        float t = peak ? 2 : 6;
        poly4(1, b, 9, b - 17.0f, 18, t, 24, b + 11.0f, lit);
        poly4(18, t, 27, t + 11, 31, b + 2.0f, 24, b + 11.0f, dim);
        poly4(24, b + 11.0f, 27, t + 17, 35, t + 8, 47, b, lit);
        poly3(35, t + 8, 47, b, 24, b + 11.0f, dim);
        line(18, (int)t + 3, 14, b - 8, dim); line(14, b - 8, 17, b - 2, dim);
        line(35, (int)t + 12, 38, b - 6, 0x5d5866); line(9, b - 6, 13, b + 1, dim);
        if (peak) {
            poly4(18, t, 11.5f, t + 14, 16, t + 11, 21, t + 17, WHITE);
            poly4(18, t, 21, t + 17, 24, t + 10, 27, t + 12, SNOW);
            poly4(35, t + 8, 30, t + 17, 34, t + 15, 38, t + 19, SNOW);
        }
        ell(12, b + 4.0f, 6, 3, MOSS); ell(37, b + 4.0f, 5, 2.5f, MOSS);
        outline();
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
        water_tile(m);
        iso_floor();
        finish_tex(&water_tex[m]);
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

/* ---- the fox village: earth dens under little grassy hills ------------- */
#define AT(u, v) (int)(IX(u, v) + 0.5f), (int)(IY(u, v, 0) + 0.5f)
enum { TURF = 0x74a84e, TURF_D = 0x58883e, TURF_L = 0x9cc766, SOIL = 0x8b5e3c, SOIL_D = 0x6a452c };

/* a rounded hill on an isometric footprint, with grass and an earthy foot */
static void hill(int x, int y, int rx, int h, int c, int shade, int hi)
{
    float ry = rx * 0.5f;
    layer();
    for (int j = 0; j < ch_; j++)
        for (int i = 0; i < cw; i++) {
            float dx = (i + 0.5f - x) / rx, dy = j + 0.5f - y, q = 1 - dx * dx;
            if (q <= 0) continue;
            float foot = ry * sqrtf(q), top = h * powf(q, 0.62f);
            if (dy > foot || dy < -top) continue;
            px(i, j, dx > 0.35f ? shade : c);
            if (dy > foot - 3) px(i, j, dx > 0.35f ? SOIL_D : SOIL);
            else if ((i * 7 + j * 13) % 29 == 0) { px(i, j, dx > 0.35f ? c : hi); px(i, j - 1, dx > 0.35f ? c : hi); }
            else if (dy < -top + 2.5f && dx < 0.35f) px(i, j, hi);
        }
    stick();
}
/* the way in: a ring of stones or timber around a dark, warm opening */
static void entrance(int x, int bottom, int w, int h, int frame, bool open)
{
    layer();
    disc((float)x, bottom - h + w / 2.0f, w / 2.0f + 2.5f, frame); box(x - w / 2 - 2, bottom - h + w / 2, w + 4, h - w / 2, frame);
    stick();
    if (open) {
        layer();
        disc((float)x, bottom - h + w / 2.0f, w / 2.0f, 0x2e1c18); box(x - w / 2, bottom - h + w / 2, w, h - w / 2, 0x2e1c18);
        box(x - w / 2 + 2, bottom - 2, w - 4, 2, 0x8a4a28);
        stick();
    } else
        door(x, bottom, w, h);
}
static void window(int cx, int cy, int r)
{
    layer();
    disc((float)cx, (float)cy, (float)r + 1, SOIL_D);
    disc((float)cx, (float)cy, r - 0.6f, GOLD);
    box(cx - r + 1, cy, r * 2 - 1, 1, DARKWOOD); box(cx, cy - r + 1, 1, r * 2 - 1, DARKWOOD);
    px(cx - 2, cy - 2, WHITE);
    stick();
}
static void chimney(int x, int y)
{
    layer(); box(x - 3, y, 7, 11, BRICK); box(x + 1, y, 3, 11, 0x94402f); box(x - 4, y - 2, 9, 3, STONE); box(x - 1, y - 2, 3, 1, INK); stick();
}
static void meadow(void) { floor_patch(0.04f, 0.04f, 0.96f, 0.96f, 0x86ad5a); }
/* the little trodden path in front of a den */
static void path(int x, int y) { layer(); ell((float)x, (float)y, 9, 4, 0xc9a672); stick(); }

/* the usual home: hill, chimney, round door, round window */
static void home(int x, int y, int rx, int h, bool open)
{
    hill(x, y, rx, h, TURF, TURF_D, TURF_L);
    chimney(x + rx / 2 - 1, y - h - 3);
    path(x - 8, y + rx / 2);
    entrance(x - 8, y + rx / 2 - 2, 12, 16, SOIL_D, open);
    window(x + 11, y - 2, 5);
}

static void den(void)
{
    meadow();
    hill(40, 72, 36, 42, TURF, TURF_D, TURF_L);
    hill(19, 74, 15, 18, TURF, TURF_D, TURF_L);
    hill(62, 74, 15, 18, TURF, TURF_D, TURF_L);
    chimney(58, 30);
    layer(); box(38, 18, 4, 14, DARKWOOD); ell(40, 15, 11, 9, DARKGREEN); ell(38, 12, 8, 7, GREEN); ell(36, 10, 4, 3, LIME); stick();
    path(40, 88);
    entrance(40, 89, 17, 23, STONE, false);
    window(19, 72, 4); window(61, 72, 4); window(58, 55, 5);
    layer(); box(19, 30, 2, 28, DARKWOOD); box(6, 31, 13, 10, PURPLE); poly3(12, 33, 8, 39, 16, 39, FUR); box(9, 33, 2, 3, FUR); box(13, 33, 2, 3, FUR); stick();
    lantern_hang(27, 72); lantern_hang(53, 72);
    flowers(12, 84, 3); flowers(58, 86, 3);
}
static void burrow(int tier)
{
    meadow();
    if (tier == 0) {
        home(40, 73, 25, 27, true);
        flowers(52, 85, 2);
    } else if (tier == 1) {
        home(40, 73, 29, 31, false);
        window(33, 55, 4);
        flowers(16, 83, 3); flowers(52, 86, 3);
    } else {
        hill(20, 70, 16, 22, TURF, TURF_D, TURF_L);
        home(44, 73, 30, 36, false);
        window(36, 52, 5); window(20, 68, 4);
        lantern_hang(24, 80);
        layer(); box(43, 27, 2, 12, DARKWOOD); poly3(45, 27, 45, 35, 56, 31, RED); stick();
        flowers(10, 80, 3); flowers(56, 86, 4);
    }
}
static void gatherer(void)                                  /* the berry farm, 3 x 3 */
{
    floor_patch(0.02f, 0.02f, 0.98f, 0.98f, 0x86ad5a);
    floor_patch(0.08f, 0.4f, 0.92f, 0.94f, 0x8a6040);
    hill(52, 70, 23, 26, TURF, TURF_D, TURF_L);
    chimney(62, 44); entrance(46, 80, 11, 15, SOIL_D, false); window(63, 68, 4);
    for (int row = 0; row < 3; row++) {                     /* neat rows of bushes */
        float v = 0.52f + row * 0.17f;
        for (int i = 0; i < 5; i++) {
            float u = 0.17f + i * 0.165f;
            int x = (int)IX(u, v), y = (int)IY(u, v, 0);
            layer(); ell((float)x, y - 4.0f, 6, 5, DARKGREEN); ell(x - 1.0f, y - 5.0f, 4, 3.4f, GREEN);
            px(x - 3, y - 4, RED); px(x - 2, y - 4, RED); px(x + 2, y - 6, BERRY); px(x + 3, y - 6, BERRY);
            px(x, y - 2, RED); px(x + 1, y - 2, RED); stick();
        }
    }
    kit((int)IX(0.88f, 0.34f), (int)IY(0.88f, 0.34f, 0));
    int x = (int)IX(0.78f, 0.25f), y = (int)IY(0.78f, 0.25f, 0);
    layer(); box(x - 7, y - 6, 13, 7, WOOD); box(x - 7, y - 3, 13, 1, DARKWOOD); disc(x - 3, y - 7, 2.8f, RED);
    disc(x + 3, y - 7, 2.8f, BERRY); disc(x, y - 10, 2.8f, RED); stick();
}
static void woodcutter(void)
{
    meadow();
    home(36, 71, 25, 28, true);
    log_end(52, 84); log_end(60, 82); log_end(56, 77);
    kit(68, 74);
    layer(); ell(19, 85, 7, 4, DARKWOOD); box(12, 80, 14, 5, WOOD); ell(19, 80, 7, 3.5f, TAN); stick();
    layer(); line(19, 79, 23, 66, DARKWOOD); line(20, 79, 24, 66, DARKWOOD); box(16, 63, 7, 7, SILVER); box(16, 63, 2, 7, WHITE); stick();
}
static void mouser(void)
{
    meadow();
    home(40, 72, 26, 27, true);
    for (int i = 0; i < 4; i++) block(0.86f, 0.12f + i * 0.2f, 0.9f, 0.16f + i * 0.2f, 0, 9, WOOD, DARKWOOD, TAN);
    kit(64, 84);
    layer(); ell(17, 85, 6, 4, SILVER); disc(22, 83, 3.4f, SILVER); disc(21, 79, 2.4f, PINK); px(24, 83, INK);
    px(25, 85, PINK); line(11, 86, 7, 81, PINK); stick();
}
static void quarry(void)
{
    floor_patch(0.04f, 0.04f, 0.96f, 0.96f, 0x9b968c);
    hill(38, 72, 28, 34, 0x9aa0ac, 0x757b8a, SILVER);
    entrance(32, 85, 15, 19, WOOD, true);
    layer(); box(22, 66, 21, 3, DARKWOOD); stick();
    window(52, 70, 4);
    block(0.72f, 0.14f, 0.92f, 0.34f, 0, 10, SILVER, GREY, WHITE);
    block(0.14f, 0.72f, 0.34f, 0.92f, 0, 9, SILVER, GREY, WHITE);
    kit(63, 84);
    layer(); ell(63, 68.5f, 7, 3.5f, GOLD); box(55, 70, 16, 2, GOLD); disc(63, 67, 1.6f, WHITE); stick();
}
static void lookout(void)
{
    meadow();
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
    meadow();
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
static void store(void)
{
    meadow();
    hill(40, 72, 35, 33, TURF, TURF_D, TURF_L);
    entrance(36, 89, 20, 23, WOOD, false);
    layer(); box(35, 68, 2, 20, DARKWOOD); box(30, 78, 2, 2, GOLD); stick();
    window(58, 68, 4); chimney(52, 38);
    block(0.76f, 0.7f, 0.94f, 0.88f, 0, 12, TAN, WOOD, CREAM);
    layer(); ell(14, 80, 7, 6.5f, 0xd4be9a); box(11, 72, 7, 4, 0xd4be9a); box(10, 74, 9, 1, DARKWOOD); stick();
    layer(); ell(66, 72, 6, 5.5f, 0xd4be9a); box(63, 65, 6, 3, 0xd4be9a); stick();
}
static void fluff(void)
{
    meadow();
    home(36, 71, 25, 27, true);
    layer(); disc(25, 45, 7, SNOW); disc(36, 41, 9, WHITE); disc(46, 46, 6, SNOW); disc(30, 39, 4, LILAC); stick();
    kit(64, 83);
    layer(); disc(52, 82, 5, LILAC); disc(57, 84, 4, WHITE); disc(55, 77, 4, WHITE); stick();
}
static void weaver(void)
{
    meadow();
    home(34, 71, 24, 28, false);
    block(0.84f, 0.14f, 0.89f, 0.19f, 0, 26, WOOD, DARKWOOD, TAN);
    block(0.84f, 0.66f, 0.89f, 0.71f, 0, 26, WOOD, DARKWOOD, TAN);
    layer(); on_wall(1, 0.87f, 0, 0.19f, 0.66f, 24, 25, TAN);
    on_wall(1, 0.87f, 0, 0.26f, 0.59f, 7, 24, BLUE); on_wall(1, 0.87f, 0, 0.26f, 0.59f, 17, 20, GOLD);
    on_wall(1, 0.87f, 0, 0.26f, 0.59f, 10, 13, CREAM); stick();
    kit(46, 90);
    layer(); disc(58, 86, 4.5f, PINK); line(54, 85, 62, 88, BERRY); line(56, 90, 61, 83, BERRY); stick();
}
static void herbalist(void)
{
    meadow();
    home(36, 71, 26, 29, false);
    layer(); disc(33, 49, 7, WHITE); box(32, 44, 3, 11, GREEN); box(28, 48, 11, 3, GREEN); stick();
    block(0.8f, 0.2f, 0.95f, 0.6f, 0, 6, WOOD, DARKWOOD, 0x5a3c28);
    flowers((int)IX(0.84f, 0.26f) - 3, (int)IY(0.84f, 0.26f, 8), 2);
    flowers((int)IX(0.9f, 0.46f) - 3, (int)IY(0.9f, 0.46f, 8), 2);
    kit(62, 86);
    layer(); box(12, 76, 7, 10, LIME); box(14, 73, 3, 3, TAN); box(12, 80, 7, 3, WHITE); stick();
}
static void press(void)
{
    meadow();
    home(34, 71, 24, 27, false);
    layer(); ell(62, 76, 10, 11, WOOD); box(52, 72, 20, 8, WOOD); box(53, 70, 18, 2, SLATE); box(53, 81, 18, 2, SLATE);
    ell(62, 66, 8, 3.5f, PURPLE); stick();
    kit(46, 89);
    layer(); box(56, 82, 7, 9, SNOW); box(57, 85, 5, 5, PURPLE); line(62, 77, 59, 85, RED); stick();
}
static void crystaldig(void)
{
    floor_patch(0.04f, 0.04f, 0.96f, 0.96f, 0x8d8894);
    hill(38, 72, 29, 38, 0x646b80, 0x4a5064, GREY);
    entrance(32, 86, 16, 21, WOOD, true);
    crystal(28, 85, 11, CYAN); crystal(35, 85, 7, SKY); crystal(58, 66, 17, LILAC); crystal(12, 76, 16, CYAN);
    kit(62, 85);
    layer(); ell(62, 69.5f, 7, 3.5f, GOLD); box(54, 71, 16, 2, GOLD); disc(62, 68, 2, CYAN); stick();
}
static void lantern_maker(void)
{
    meadow();
    home(36, 71, 26, 30, false);
    lantern_hang(19, 72); lantern_hang(35, 48);
    kit(56, 89);
    layer(); box(68, 46, 2, 36, DARKWOOD); box(62, 46, 6, 2, DARKWOOD); box(59, 49, 9, 12, GOLD);
    box(61, 52, 4, 6, WHITE); box(59, 48, 9, 2, BRICK); box(59, 60, 9, 2, BRICK); stick();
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

/* a flower bed, a fence post, a bunting pole */
static void bed(float u, float v)
{
    int x = (int)IX(u, v), y = (int)IY(u, v, 0);
    layer(); ell((float)x, y - 1.0f, 6, 3, 0x6a452c); stick();
    flowers(x - 4, y - 4, 3);
}
static void post(float u, float v, int h)
{
    int x = (int)IX(u, v), y = (int)IY(u, v, 0);
    layer(); box(x - 1, y - h, 3, h, WOOD); box(x - 1, y - h, 3, 2, TAN); stick();
}
/* what long, comfortable years add around a home */
static void yard_stones(void)                  /* a paved terrace along the front */
{
    floor_patch(0.84f, 0.02f, 0.99f, 0.99f, 0xc9c3b4);
    floor_patch(0.02f, 0.84f, 0.99f, 0.99f, 0xc9c3b4);
    for (int i = 1; i < 13; i++) {
        float t = i / 13.0f;
        box((int)IX(t, 0.915f) - 1, (int)IY(t, 0.915f, 0), 3, 1, 0x8f897e);
        box((int)IX(0.915f, t) - 1, (int)IY(0.915f, t, 0), 3, 1, 0x8f897e);
    }
}
static void cosy(void)
{
    for (int i = 0; i < 4; i++) {                       /* a little fence */
        post(0.97f, 0.08f + i * 0.13f, 8);
        if (i) line((int)IX(.97f, .08f + (i - 1) * .13f), (int)IY(.97f, .08f + (i - 1) * .13f, 5),
                    (int)IX(.97f, .08f + i * .13f), (int)IY(.97f, .08f + i * .13f, 5), TAN);
    }
    bed(0.14f, 0.92f);
    bed(0.6f, 0.95f);
    post(0.96f, 0.62f, 14);
    int x = (int)IX(0.96f, 0.62f), y = (int)IY(0.96f, 0.62f, 18);
    layer(); disc((float)x, (float)y, 3.4f, GOLD); px(x - 1, y - 1, WHITE); box(x - 2, y - 5, 5, 2, BRICK); stick();
}
static void grand(void)
{
    cosy();
    bed(0.93f, 0.8f);
    post(0.06f, 0.96f, 38);
    post(0.96f, 0.06f, 38);
    int x0 = (int)IX(0.06f, 0.96f), x1 = (int)IX(0.96f, 0.06f), y0 = (int)IY(0.06f, 0.96f, 37);
    int flags = (x1 - x0) / 8, px0 = x0, py0 = y0;
    for (int i = 1; i <= flags; i++) {                  /* one long string of pennants */
        float t = (float)i / flags;
        int x = x0 + (int)((x1 - x0) * t), y = y0 + (int)(sinf(t * 3.14159f) * 7);
        line(px0, py0, x, y, DARKWOOD);
        if (i < flags) {
            int c = i % 3 == 0 ? GOLD : i % 3 == 1 ? RED : SKY;
            box(x - 2, y + 1, 5, 2, c); box(x - 1, y + 3, 3, 2, c); px(x, y + 5, c);
        }
        px0 = x;
        py0 = y;
    }
}
static void growth(void)
{
    for (int big = 0; big < 2; big++) {
        int w = big ? 120 : 80, h = big ? 112 : 96;
        begin(w, h); yard_stones(); finish(SP_YARD2 + big);       /* goes over the lawn */
        begin(w, h); cosy(); outline(); finish(SP_COSY2 + big);
        begin(w, h); grand(); outline(); finish(SP_GRAND2 + big);
    }
}

static void buildings(void)
{
    static const struct { int kind; void (*paint)(void); } all[] = {
        { B_DEN, den }, { B_GATHERER, gatherer }, { B_WOODCUTTER, woodcutter }, { B_MOUSER, mouser },
        { B_QUARRY, quarry }, { B_STORE, store }, { B_LOOKOUT, lookout }, { B_HOWL, howl },
        { B_FLUFF, fluff }, { B_WEAVER, weaver }, { B_HERBALIST, herbalist }, { B_PRESS, press },
        { B_CRYSTALDIG, crystaldig }, { B_LANTERN, lantern_maker }, { B_MARKET, market } };
    for (int i = 0; i < (int)(sizeof all / sizeof *all); i++) {
        if (all[i].kind == B_MARKET || all[i].kind == B_GATHERER) begin(120, 112);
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
    growth();
    carrier();
}

void art_quit(void)
{
    for (int i = 0; i < 256; i++) {
        if (road_tex[i]) SDL_DestroyTexture(road_tex[i]);
        if (water_tex[i]) SDL_DestroyTexture(water_tex[i]);
        water_tex[i] = NULL;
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

void art_draw_water(int mask, int x, int y, int w, int h, SDL_Color c)
{
    SDL_Texture *t = water_tex[(unsigned char)mask];
    if (!t) return;
    SDL_Rect dst = { x, y, w, h };
    SDL_SetTextureColorMod(t, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(t, c.a);
    SDL_RenderCopy(ren, t, NULL, &dst);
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
