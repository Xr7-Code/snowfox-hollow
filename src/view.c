/* Drawing the valley: terrain, buildings, foxes, HUD and minimap. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "art.h"
#include "fx.h"
#include "gfx.h"
#include "view.h"

#define HW 20                      /* half a tile diamond: 40 x 20 */
#define HH 10
#define TOP 48
#define BAR 74

static const SDL_Color WHITE = { 229, 233, 240, 255 }, DIM = { 130, 138, 155, 255 },
                       ORANGE = { 232, 140, 60, 255 }, ACCENT = { 155, 89, 182, 255 },
                       GOLD = { 255, 215, 90, 255 }, RED = { 240, 95, 95, 255 },
                       GREEN = { 140, 220, 130, 255 };
static const SDL_Color PLAYER[MAX_PLAYERS] = {
    { 232, 140, 60, 255 }, { 110, 190, 255, 255 }, { 140, 220, 130, 255 }, { 225, 120, 200, 255 } };
static SDL_Texture *mini;
static short occ[MH][MW];                  /* building on each tile, -1 none */
static float night;

void view_init(void)
{
    art_init();
    mini = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, MW + MH, (MW + MH) / 2);
}
void view_quit(void) { SDL_DestroyTexture(mini); art_quit(); }

static int rot;                            /* turn of the view being drawn */
static int cam_ox, cam_oy;

/* screen position (before the camera) of a spot in turned coordinates */
static int iso_x(float u, float v) { return (int)floorf((u - v) * HW + 0.5f); }
static int iso_y(float u, float v) { return (int)floorf((u + v) * HH + 0.5f); }
/* top corner on screen of the footprint starting at world tile (x, y) */
static void tile_at(int x, int y, int size, int *px, int *py)
{
    int u, v;
    turn_tile(rot, size, x, y, &u, &v);
    *px = iso_x((float)u, (float)v) - cam_ox;
    *py = iso_y((float)u, (float)v) - cam_oy;
}
static void spot_at(float x, float y, int *px, int *py)
{
    turn_point(rot, &x, &y);
    *px = iso_x(x, y) - cam_ox;
    *py = iso_y(x, y) - cam_oy;
}
/* the neighbour in a direction as seen on screen */
static void seen_step(int x, int y, int du, int dv, int *nx, int *ny)
{
    float a = (float)du, b = (float)dv;
    turn_vec(4 - rot, &a, &b);
    *nx = x + (int)a;
    *ny = y + (int)b;
}

static void line2(int x0, int y0, int x1, int y1, SDL_Color c)
{
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
    SDL_RenderDrawLine(ren, x0, y0, x1, y1);
    SDL_RenderDrawLine(ren, x0, y0 + 1, x1, y1 + 1);
}
/* outline of a size x size footprint whose top corner is (tx, ty) */
static void rhombus(int tx, int ty, int size, int grow, SDL_Color c)
{
    int w = size * HW + grow * 2, h = size * HH + grow, top = ty - grow;
    line2(tx, top, tx + w, top + h, c);
    line2(tx + w, top + h, tx, top + h * 2, c);
    line2(tx, top + h * 2, tx - w, top + h, c);
    line2(tx - w, top + h, tx, top, c);
}

static unsigned hash(int x, int y)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u;
    return (h ^ (h >> 13)) * 1274126177u;
}
static SDL_Color mix(SDL_Color a, SDL_Color b, float k)
{
    return (SDL_Color){ (Uint8)(a.r + (b.r - a.r) * k), (Uint8)(a.g + (b.g - a.g) * k),
                        (Uint8)(a.b + (b.b - a.b) * k), 255 };
}
/* ground colour: valleys are lush, hills dry, peaks bright */
static SDL_Color ground(const Sim *s, int x, int y)
{
    static const SDL_Color low[] = { {30,62,42,255}, {40,66,32,255}, {66,48,26,255}, {105,118,140,255} };
    static const SDL_Color high[] = { {62,84,52,255}, {86,86,42,255}, {92,62,36,255}, {150,162,184,255} };
    int season = sim_season(s);
    float h = s->height[y][x];
    int t = s->t[y][x];
    if (t == T_PEAK) return mix((SDL_Color){150,158,178,255}, (SDL_Color){225,232,245,255}, (h - 0.8f) * 5);
    if (t == T_MOUNTAIN || t == T_CRYSTAL)
        return mix((SDL_Color){62,60,74,255}, (SDL_Color){118,116,134,255}, (h - 0.74f) * 9);
    float k = (h - 0.25f) * 2.3f;
    k = fmaxf(0, fminf(1, (floorf(k * 14) / 14)));
    SDL_Color c = mix(low[season], high[season], k);
    if (s->height[y > 0 ? y - 1 : y][x > 0 ? x - 1 : x] > h + 0.012f)   /* hill shadow */
        c = mix(c, (SDL_Color){0,0,0,255}, 0.08f);
    return c;
}

/* which of the eight neighbours, as seen, does paving or water flow into? */
static int flow_mask(const Sim *s, int x, int y, bool water)
{
    static const int off[8][2] = { {0,-1}, {1,0}, {0,1}, {-1,0}, {1,-1}, {1,1}, {-1,1}, {-1,-1} };
    int m = 0;
    for (int d = 0; d < 8; d++) {
        int nx, ny;
        seen_step(x, y, off[d][0], off[d][1], &nx, &ny);
        bool in = nx >= 0 && ny >= 0 && nx < MW && ny < MH;
        if (water ? !in || s->t[ny][nx] == T_WATER : in && (s->road[ny][nx] || occ[ny][nx] >= 0))
            m |= 1 << d;
    }
    return m;
}

/* (px, py) is the top corner of the tile's diamond */
static void draw_ground(const Sim *s, int x, int y, int px, int py, float clock)
{
    bool own = s->claimed[y][x], winter = sim_season(s) == 3, water = s->t[y][x] == T_WATER;
    SDL_Color g = ground(s, x, y), shade = { 6, 8, 20, 255 };
    if (!own) g = mix(g, shade, 0.42f);
    art_tint(SP_TILE, px - HW, py, HW * 2, HH * 2, g, 0);
    SDL_Color c = winter ? (SDL_Color){ 215, 230, 250, 255 } : (SDL_Color){ 255, 255, 255, 255 };
    if (!own) c = mix(c, shade, 0.42f);
    if (water) {
        art_draw_water(flow_mask(s, x, y, true), px - HW, py, HW * 2, HH * 2, c);
        float glint = sinf(clock * 2 + (float)(hash(x, y) % 63) / 10);
        if (!winter && glint > 0.6f)
            gfx_rect(px - 8 + (int)(hash(y, x) % 12), py + 8 + (int)(glint * 3), 6, 1,
                     (SDL_Color){ 220, 245, 255, (Uint8)(200 * (glint - 0.6f) / 0.4f) });
    }
    if (s->road[y][x]) {
        int m = flow_mask(s, x, y, false);
        if (water)
            art_tint((m & 5) && !(m & 10) ? SP_BRIDGE_V : SP_BRIDGE_U, px - HW, py - 12, 40, 32, c, 0);
        else art_draw_road(m, px - HW, py, HW * 2, HH * 2, c);
    }
    if (own) {                                            /* border of your land */
        SDL_Color e = { 232, 170, 90, 170 };
        static const int side[4][6] = {                   /* step, then the edge */
            { -1, 0, 0, 0, -HW, HH }, { 1, 0, HW, HH, 0, HH * 2 },
            { 0, -1, 0, 0, HW, HH },  { 0, 1, -HW, HH, 0, HH * 2 } };
        for (int k = 0; k < 4; k++) {
            int nx, ny;
            seen_step(x, y, side[k][0], side[k][1], &nx, &ny);
            if (nx >= 0 && ny >= 0 && nx < MW && ny < MH && !s->claimed[ny][nx])
                line2(px + side[k][2], py + side[k][3], px + side[k][4], py + side[k][5], e);
        }
    }
}

/* stand a picture on the tile: centred, its foot at `foot` below the top corner */
static void plant(int sprite, int px, int py, int foot, bool own, int flip)
{
    int w, h;
    art_size(sprite, &w, &h);
    SDL_Color c = own ? (SDL_Color){ 255, 255, 255, 255 } : (SDL_Color){ 150, 154, 178, 255 };
    art_tint(sprite, px - w / 2, py + foot - h, w, h, c, flip);
}

static void draw_object(const Sim *s, int x, int y, int px, int py, float clock)
{
    int t = s->t[y][x], season = sim_season(s);
    unsigned h = hash(x, y);
    bool winter = season == 3, own = s->claimed[y][x];
    if (s->road[y][x]) return;
    int jx = (int)(h % 5) - 2;
    switch (t) {
    case T_GRASS:
        if (occ[y][x] >= 0) break;
        if (!winter && h % 13 == 0) plant(SP_TUFT, px + jx * 2, py, 15, own, 0);
        if (season == 0 && h % 61 == 1) plant(SP_FLOWER, px, py, 16, own, 0);
        break;
    case T_FOREST: {
        int sway = (int)(sinf(clock * 1.3f + (float)x * 0.7f) * 1.2f);
        plant(SP_TREE0 + season, px + jx + sway, py, 18 + (int)(h / 7 % 3), own, 0);
        break;
    }
    case T_BERRY: plant(winter ? SP_BUSH : SP_BERRY, px + jx, py, 19, own, h & 1); break;
    case T_THISTLE: plant(winter ? SP_THISTLE_BARE : SP_THISTLE, px, py, 19, own, h & 1); break;
    case T_HERB: plant(winter ? SP_HERB_BARE : SP_HERB, px, py, 19, own, h & 1); break;
    case T_ROCK: plant(SP_ROCK, px + jx, py, 19, own, h & 1); break;
    case T_MOUNTAIN:
    case T_PEAK: {                        /* higher ground, taller rock: ranges with ridges */
        int sprite = t == T_PEAK ? SP_PEAK : SP_MOUNTAIN, w, ht;
        art_size(sprite, &w, &ht);
        float tall = 0.55f + (s->height[y][x] - 0.74f) * 2.6f + (float)(h % 7) * 0.05f;
        if (t == T_PEAK) tall *= 0.9f;
        tall = fminf(1.05f, fmaxf(0.55f, tall));
        int wide = 46 + (int)(h / 11 % 7), high = (int)(ht * tall);
        int shade = 232 + (int)(h / 13 % 4) * 7;
        SDL_Color c = own ? (SDL_Color){ (Uint8)shade, (Uint8)shade, (Uint8)shade, 255 }
                          : (SDL_Color){ 150, 154, 178, 255 };
        art_tint(sprite, px - wide / 2 + jx, py + 26 - high, wide, high, c, h & 1);
        break;
    }
    case T_CRYSTAL: {
        float p = 0.5f + 0.5f * sinf(clock * 2.4f + (float)(h % 7));
        gfx_glow(px, py + HH - 6, (int)(20 * (0.9f + p * 0.5f)), (SDL_Color){ 140, 235, 255, 255 }, 0.2f + 0.3f * p);
        plant(SP_CRYSTAL, px, py, 20, own, h & 1);
        break;
    }
    }
}

static int building_sprite(int kind, int tier)
{
    if (kind == B_BURROW && tier) return SP_BURROW1 + tier - 1;
    return SP_BUILDING + kind;
}

/* (px, py) is the top corner of the footprint */
static void draw_building(const Building *b, int px, int py, float clock)
{
    int sprite = building_sprite(b->kind, b->tier), size = sim_size(b->kind), w, h;
    art_size(sprite, &w, &h);
    int top = py + size * HH * 2 - h;
    int big = size == 3;
    art_draw(sprite, px - w / 2, top, w, h);
    if (b->level == 2) art_draw(big ? SP_YARD3 : SP_YARD2, px - w / 2, top, w, h);
    if (b->level) art_draw((big ? SP_COSY3 : SP_COSY2) + (b->level - 1) * 2, px - w / 2, top, w, h);
    static const int flue[][3] = {   /* kind, chimney in the picture */
        { B_DEN, 58, 28 }, { B_WOODCUTTER, 47, 40 }, { B_MOUSER, 52, 42 }, { B_STORE, 52, 36 },
        { B_FLUFF, 47, 41 }, { B_WEAVER, 45, 40 }, { B_HERBALIST, 48, 39 }, { B_PRESS, 45, 41 },
        { B_LANTERN, 48, 38 }, { B_GATHERER, 62, 42 } };
    int fx = 0, fy = 0;
    if (b->kind == B_BURROW && b->residents > 0) {
        fx = b->tier == 0 ? 51 : b->tier == 1 ? 53 : 58;
        fy = b->tier == 0 ? 41 : b->tier == 1 ? 37 : 32;
    } else if (b->status == ST_OK)
        for (int i = 0; i < (int)(sizeof flue / sizeof *flue); i++)
            if (flue[i][0] == (int)b->kind) { fx = flue[i][1]; fy = flue[i][2]; }
    for (int i = 0; fx && i < 3; i++) {
        float p = fmodf(clock * 0.35f + i / 3.0f + (float)(b->x % 7) / 7, 1.0f);
        int size = 5 + (int)(p * 7);
        art_tint(SP_PUFF, px - w / 2 + fx - size / 2 + (int)(p * 9), top + fy - size - (int)(p * 20), size, size,
                 (SDL_Color){ 255, 255, 255, (Uint8)(190 * (1 - p)) }, 0);
    }
    int bob = (int)(sinf(clock * 4) * 2), icon = -1;
    if (b->status == ST_NO_ROAD && b->kind != B_LOOKOUT && b->kind != B_HOWL) icon = SP_NOROAD;
    else if (b->status == ST_NO_INPUT || b->status == ST_NO_LAND || b->status == ST_NO_WORKERS) icon = SP_ALERT;
    else if (b->status == ST_WINTER) icon = SP_SLEEP;
    if (icon >= 0) art_draw(icon, px - 10, top - 6 + bob, 20, 20);
    else if (b->status == ST_FULL && DEF[b->kind].out != G_NONE)
        art_draw(SP_ICON + DEF[b->kind].out, px - 10, top - 4 + bob, 20, 20);
}

#define MINI_W (MW + MH)
#define MINI_H ((MW + MH) / 2)
static void draw_minimap(const Sim *s, const Cursor *cur, int n, int who, SDL_Rect dst)
{
    static Uint32 px[MINI_H][MINI_W];
    static float last = -1;
    static int drawn = -1;
    int r = cur[who].rot, shift = r & 1 ? MW : MH;
    if (fabsf(s->time - last) > 0.5f || r != drawn) {
        last = s->time;
        drawn = r;
        for (int j = 0; j < MINI_H; j++)
            for (int i = 0; i < MINI_W; i++) {
                int e = i - shift, u = (2 * j + e) >> 1, v = (2 * j - e) >> 1, x, y;
                unturn_tile(r, 1, u, v, &x, &y);
                SDL_Color c = { 12, 12, 18, 255 };
                if (x >= 0 && y >= 0 && x < MW && y < MH && s->seen[y][x]) {
                    c = ground(s, x, y);
                    int t = s->t[y][x];
                    if (t == T_FOREST) c = mix(c, (SDL_Color){20,110,50,255}, 0.6f);
                    if (t == T_CRYSTAL) c = (SDL_Color){120,240,255,255};
                    if (s->claimed[y][x]) c = mix(c, ORANGE, 0.22f);
                    if (t == T_WATER) c = (SDL_Color){80,160,225,255};
                    if (s->road[y][x]) c = (SDL_Color){230,195,140,255};
                    if (occ[y][x] >= 0) c = (SDL_Color){255,255,255,255};
                }
                px[j][i] = 0xff000000u | ((Uint32)c.r << 16) | ((Uint32)c.g << 8) | c.b;
            }
        SDL_UpdateTexture(mini, NULL, px, MINI_W * 4);
    }
    gfx_rect(dst.x - 2, dst.y - 2, dst.w + 4, dst.h + 4, ACCENT);
    SDL_RenderCopy(ren, mini, NULL, &dst);
    for (int i = 0; i < n; i++) {
        int u, v;
        turn_tile(r, 1, cur[i].x, cur[i].y, &u, &v);
        gfx_rect(dst.x + (u - v + shift) * dst.w / MINI_W - 2, dst.y + (u + v) / 2 * dst.h / MINI_H - 2, 5, 5,
                 PLAYER[i]);
    }
}

static const char *status_text(int st)
{
    static const char *t[] = { "working", "nothing left to work on", "waiting for goods",
                               "storage full", "asleep for winter", "needs more foxes", "NEEDS A ROAD" };
    return t[st];
}

/* the line that explains what is under the cursor */
static void describe_thing(const Sim *s, const Cursor *c, char *out, int n)
{
    static const char *terrain[] = { "Meadow", "Forest", "Berry bushes", "Thistles", "Herbs",
                                     "Rocks", "Mountain", "Snow peak", "Crystals", "River" };
    if (!s->seen[c->y][c->x]) { snprintf(out, (size_t)n, "Unexplored wild"); return; }
    int i = sim_at(s, c->x, c->y);
    if (i < 0 && s->road[c->y][c->x]) {
        snprintf(out, (size_t)n, "Road%s", s->dist[c->y][c->x] < 0 ? " - not connected to the Den or a Store" : "");
        return;
    }
    if (i < 0) {
        snprintf(out, (size_t)n, "%s%s", terrain[s->t[c->y][c->x]], s->claimed[c->y][c->x] ? "" : "  (not your land)");
        return;
    }
    const Building *b = &s->b[i];
    if (b->kind == B_MARKET)
        snprintf(out, (size_t)n, b->linked ? "Market: press Build to trade" : "Market: NEEDS A ROAD");
    else if (b->kind == B_BURROW && !b->linked)
        snprintf(out, (size_t)n, "Burrow: NEEDS A ROAD, no food arrives");
    else if (b->kind == B_BURROW) {
        static const char *tier[] = { "Wanderers", "Settlers", "Elders" };
        static const char *want[] = {
            "wants: food | to rise: full, a Howling Rock, blankets",
            "wants: food, blankets, rock | to rise: remedy, juice, lanterns",
            "wants: food, blankets, remedy, juice, lanterns" };
        snprintf(out, (size_t)n, "%s x%d%s  %s", tier[b->tier], b->residents,
                 b->status == ST_NO_INPUT ? " HUNGRY" : b->eff < 1 ? " unhappy" : "", want[b->tier]);
    } else if (DEF[b->kind].out != G_NONE)
        snprintf(out, (size_t)n, "%s: %s  %d%%", DEF[b->kind].name, status_text(b->status), (int)(b->eff * 100));
    else
        snprintf(out, (size_t)n, "%s: %s", DEF[b->kind].name, DEF[b->kind].help);
}

static void describe(const Sim *s, const Cursor *c, char *out, int n)
{
    describe_thing(s, c, out, n);
    int i = s->seen[c->y][c->x] ? sim_at(s, c->x, c->y) : -1;
    if (i < 0 || !sim_grows(s->b[i].kind) || !s->b[i].linked) return;
    const Building *b = &s->b[i];
    static const char *name[] = { "new", "cosy", "grand" };
    char next[64] = "";
    if (b->level < 2) {
        Growth g = sim_growth(b);
        if (b->age < g.seconds)
            snprintf(next, sizeof next, ", %s in %d min", name[b->level + 1], (int)(g.seconds - b->age) / 60 + 1);
        else if (g.extra == G_NONE)
            snprintf(next, sizeof next, ", needs spare %d wood %d stone", g.wood * 2, g.stone * 2);
        else
            snprintf(next, sizeof next, ", needs %d %s, spare wood+stone", g.count, GOOD_NAME[g.extra]);
    }
    char head[110];                              /* short: name, level, next step */
    snprintf(head, sizeof head, "%s (%s%s)", b->kind == B_BURROW ? "Burrow" : DEF[b->kind].name, name[b->level], next);
    size_t used = strlen(out);
    char rest[160];
    char *colon = strchr(out, ':');
    snprintf(rest, sizeof rest, "%s", b->kind == B_BURROW ? out : colon && used ? colon + 1 : "");
    snprintf(out, (size_t)n, "%.70s  %.80s", head, rest);
}

/* the build strip: pictures of everything you can place */
static void draw_strip(const Sim *s, const Cursor *c, int w, int y)
{
    static const int order[] = {
        B_ROAD, B_BURROW, B_WOODCUTTER, B_GATHERER, B_MOUSER, B_QUARRY, B_MARKET, B_STORE, B_LOOKOUT,
        B_HOWL, B_FLUFF, B_WEAVER, B_HERBALIST, B_PRESS, B_CRYSTALDIG, B_LANTERN };
    int count = (int)(sizeof order / sizeof *order), at = 0, have = 0, list[17];
    list[have++] = -1;
    for (int i = 0; i < count; i++)
        if (sim_unlocked(s, (Kind)order[i])) {
            if (order[i] == c->sel) at = have;
            list[have++] = order[i];
        }
    int fit = (w - 16) / 30;
    if (fit > have) fit = have;
    int first = at - fit / 2;
    if (first > have - fit) first = have - fit;
    if (first < 0) first = 0;
    for (int i = 0; i < fit; i++) {
        int k = list[first + i], x = 8 + i * 30;
        gfx_rect(x, y, 28, 28, (SDL_Color){ 40, 36, 52, 255 });
        if (first + i == at) {
            gfx_rect(x, y, 28, 28, (SDL_Color){ 255, 215, 90, 255 });
            gfx_rect(x + 2, y + 2, 24, 24, (SDL_Color){ 62, 54, 76, 255 });
        }
        if (k < 0) gfx_text(x + 9, y + 4, "?", WHITE, 1);        /* look */
        else if (k == B_ROAD) art_draw_road(2 | 8, x + 1, y + 8, 26, 13, (SDL_Color){ 255, 255, 255, 255 });
        else if (k == B_MARKET) art_small(SP_BUILDING + k, x, y, 28, 27);
        else art_small(SP_BUILDING + k, x + 2, y, 24, 28);
    }
}

static void draw_bar(const Sim *s, const Cursor *c, int idx, int w, int y)
{
    char a[160], b[160];
    int room = w / CW - 2;
    gfx_rect(0, y, w, BAR, (SDL_Color){ 8, 8, 14, 235 });
    gfx_rect(0, y, w, 2, PLAYER[idx]);
    draw_strip(s, c, w, y + 5);
    SDL_Color second = DIM;
    if (c->sel < 0) {
        snprintf(a, sizeof a, "P%d  Look   (LB/RB or Q/E: build)", idx + 1);
        describe(s, c, b, sizeof b);
        second = WHITE;
    } else {
        const Def *d = &DEF[c->sel];
        char cost[48] = "";
        int len = 0;
        int wood, stone, shinies;
        sim_cost(s, (Kind)c->sel, &wood, &stone, &shinies);
        if (wood) len += snprintf(cost + len, sizeof cost - (size_t)len, " %d wood", wood);
        if (stone) len += snprintf(cost + len, sizeof cost - (size_t)len, " %d stone", stone);
        if (shinies) snprintf(cost + len, sizeof cost - (size_t)len, " %d shinies", shinies);
        if (c->sel == B_ROAD) snprintf(cost, sizeof cost, " 1 wood = 2 tiles, bridge 3");
        if (c->sel == B_ROAD && c->drag) {
            int x, y;
            snprintf(cost, sizeof cost, " %d tiles - release to build", road_line(c->ax, c->ay, c->x, c->y, 0, &x, &y));
        }
        snprintf(a, sizeof a, "P%d  %s  %s", idx + 1, d->name, cost);
        const char *why = sim_check(s, (Kind)c->sel, c->x, c->y);
        if (why) { snprintf(b, sizeof b, "%s - %s", why, d->help); second = RED; }
        else if (d->reach) {
            int t = sim_yield_tiles(s, (Kind)c->sel, c->x, c->y);
            snprintf(b, sizeof b, "yield %d%% - %s", t >= d->full ? 100 : t * 100 / d->full, d->help);
            second = GREEN;
        } else { snprintf(b, sizeof b, "%s", d->help); second = GREEN; }
    }
    if (c->note_t > 0) { snprintf(b, sizeof b, "%s", c->note); second = GOLD; }
    if (room < 150) {                       /* narrow split view */
        char *dash = strstr(b, " - ");
        if (dash && (int)strlen(b) > room) *dash = 0;
        a[room] = 0;
        b[room] = 0;
    }
    gfx_text(10, y + 34, a, PLAYER[idx], 1);
    gfx_text(10, y + 53, b, second, 1);
}

static void draw_market(const Sim *s, const Cursor *c, int w, int h)
{
    int bw = 440, bh = 268, x = (w - bw) / 2, y = (h - BAR - bh) / 2;
    if (y < 0) y = 0;
    char t[64];
    gfx_rect(x - 2, y - 2, bw + 4, bh + 4, GOLD);
    gfx_rect(x, y, bw, bh, (SDL_Color){ 16, 13, 24, 250 });
    art_small(SP_BUILDING + B_MARKET, x + 6, y + 1, 46, 43);
    gfx_text(x + 56, y + 6, "MARKET", GOLD, 1);
    gfx_text(x + 56, y + 24, "good       price  stock  sell above", DIM, 1);
    for (int g = 0; g < G_COUNT; g++) {
        int ry = y + 46 + g * 20;
        if (g == c->row) gfx_rect(x + 4, ry, bw - 8, 20, (SDL_Color){ 70, 55, 95, 255 });
        art_draw(SP_ICON + g, x + 24, ry, 20, 20);
        char keep[16];
        if (s->keep[g] == KEEP_OFF) snprintf(keep, sizeof keep, "off");
        else snprintf(keep, sizeof keep, "< %d >", s->keep[g]);
        snprintf(t, sizeof t, "%-10s %4d  %5d   %s", GOOD_NAME[g], sim_price((Good)g), (int)s->stock[g], keep);
        gfx_text(x + 56, ry, t, g == c->row ? WHITE : DIM, 1);
    }
    gfx_text(x + 10, y + bh - 36, "left/right: auto-sell   build: sell 10 now", GREEN, 1);
    gfx_text(x + 10, y + bh - 18, "close: B / C / right click", DIM, 1);
}

static void draw_view(const Sim *s, Cursor *cur, int n, int idx, SDL_Rect v, float clock)
{
    Cursor *c = &cur[idx];
    c->area = (SDL_Rect){ v.x, v.y, v.w, v.h - BAR };
    SDL_RenderSetViewport(ren, &v);
    rot = c->rot;
    float cu = c->camx + 0.5f, cv = c->camy + 0.5f;
    turn_point(rot, &cu, &cv);
    cam_ox = iso_x(cu, cv) - v.w / 2;
    cam_oy = iso_y(cu, cv) - (v.h - BAR) / 2;
    int d0 = (int)floorf((float)cam_oy / HH) - 2, d1 = (cam_oy + v.h - BAR) / HH + 1;
    int e0 = (int)floorf((float)cam_ox / HW) - 3, e1 = (cam_ox + v.w) / HW + 3;

    for (int d = d0; d <= d1; d++)                          /* flat things first */
        for (int e = e0 + ((e0 + d) & 1); e <= e1; e += 2) {
            int x, y, px = iso_x((float)((d + e) / 2), (float)((d - e) / 2)) - cam_ox;
            int py = iso_y((float)((d + e) / 2), (float)((d - e) / 2)) - cam_oy;
            unturn_tile(rot, 1, (d + e) / 2, (d - e) / 2, &x, &y);
            if (x < 0 || y < 0 || x >= MW || y >= MH) continue;
            if (s->seen[y][x]) draw_ground(s, x, y, px, py, clock);
            else if (hash(x, y) % 9 == 0)
                gfx_glyph(px - 5 + (int)(sinf(clock * 0.5f + (float)(hash(x, y) % 9)) * 4), py, 10, 20, '.',
                          (SDL_Color){ 60, 66, 88, 255 });
        }

    /* what the building you are about to place would reach */
    int size = c->sel >= 0 ? sim_size((Kind)c->sel) : 1;
    if (c->sel >= 0 && c->sel != B_ROAD) {
        const Def *d = &DEF[c->sel];
        int r = d->claim ? d->claim : d->reach;
        for (int y = c->y + 1 - r; r && y <= c->y + 1 + r; y++)
            for (int x = c->x + 1 - r; x <= c->x + 1 + r; x++) {
                if (x < 0 || y < 0 || x >= MW || y >= MH) continue;
                if ((x - c->x - 1) * (x - c->x - 1) + (y - c->y - 1) * (y - c->y - 1) > r * r) continue;
                bool hit = d->reach && s->t[y][x] == d->needs;
                int px, py;
                tile_at(x, y, 1, &px, &py);
                art_tint(SP_TILE, px - HW, py, HW * 2, HH * 2,
                         (SDL_Color){ 255, 235, 160, (Uint8)(hit ? 80 : 22) }, 0);
            }
    }
    bool ok = c->sel >= 0 && !sim_check(s, (Kind)c->sel, c->x, c->y);
    if (c->sel >= 0)                                        /* footprint */
        for (int j = 0; j < size; j++)
            for (int i = 0; i < size; i++) {
                SDL_Color g = ok ? GREEN : RED;
                g.a = 110;
                int px, py;
                tile_at(c->x + i, c->y + j, 1, &px, &py);
                art_tint(SP_TILE, px - HW, py, HW * 2, HH * 2, g, 0);
            }
    if (c->sel == B_ROAD && c->drag) {                      /* the road to be */
        int x, y, len = road_line(c->ax, c->ay, c->x, c->y, 0, &x, &y);
        for (int k = 0; k < len; k++) {
            int px, py;
            road_line(c->ax, c->ay, c->x, c->y, k, &x, &y);
            tile_at(x, y, 1, &px, &py);
            SDL_Color g = !sim_check(s, B_ROAD, x, y) || s->road[y][x] ? (SDL_Color){ 255, 225, 150, 190 }
                                                                       : (SDL_Color){ 240, 95, 95, 190 };
            art_tint(SP_TILE, px - HW, py, HW * 2, HH * 2, g, 0);
        }
    }

    /* standing things, back to front, one diagonal after the other */
    for (int d = d0; d <= d1 + 10; d++) {
        for (int e = e0 + ((e0 + d) & 1); e <= e1; e += 2) {
            int x, y, u = (d + e) / 2, w = (d - e) / 2;
            unturn_tile(rot, 1, u, w, &x, &y);
            if (x >= 0 && y >= 0 && x < MW && y < MH && s->seen[y][x] && occ[y][x] < 0)
                draw_object(s, x, y, iso_x((float)u, (float)w) - cam_ox, iso_y((float)u, (float)w) - cam_oy, clock);
        }
        for (int size = 2; size <= 3; size++) {             /* buildings whose middle is here */
            int top = d - size + 1;
            for (int e = e0 - 2 + ((e0 + top) & 1); e <= e1 + 2; e += 2) {
                int x, y, u = (top + e) / 2, w = (top - e) / 2, bu, bv;
                unturn_tile(rot, 1, u, w, &x, &y);
                if (x < 0 || y < 0 || x >= MW || y >= MH || occ[y][x] < 0) continue;
                const Building *b = &s->b[occ[y][x]];
                turn_tile(rot, sim_size(b->kind), b->x, b->y, &bu, &bv);
                if (bu == u && bv == w && sim_size(b->kind) == size)
                    draw_building(b, iso_x((float)u, (float)w) - cam_ox, iso_y((float)u, (float)w) - cam_oy, clock);
            }
        }
        for (int i = 0; i < MAX_WALK; i++) {                /* carriers */
            const Walker *w = &s->w[i];
            if (!w->used) continue;
            float u = w->x + 0.5f, t = w->y + 0.5f;
            turn_point(rot, &u, &t);
            if ((int)floorf(u + t) != d) continue;
            int px = iso_x(u, t) - cam_ox, py = iso_y(u, t) - cam_oy - (int)(fabsf(sinf(clock * 11 + i)) * 2);
            float du = (float)(w->next % MW) - w->x, dv = (float)(w->next / MW) - w->y;
            turn_vec(rot, &du, &dv);
            art_tint(SP_FOX, px - 12, py - 17, 24, 20, (SDL_Color){ 255, 255, 255, 255 }, du - dv < 0);
            art_draw(SP_ICON + w->good, px - 7, py - 30, 14, 14);
        }
    }

    if (night > 0.02f) {                                    /* dusk and lit windows */
        gfx_rect(0, 0, v.w, v.h - BAR, (SDL_Color){ 10, 14, 48, (Uint8)(night * 120) });
        for (int i = 0; i < MAX_B; i++) {
            const Building *b = &s->b[i];
            if (!b->used) continue;
            int gx, gy;
            spot_at(b->x + sim_size(b->kind) / 2.0f, b->y + sim_size(b->kind) / 2.0f, &gx, &gy);
            gfx_glow(gx, gy - 12, b->kind == B_DEN ? 120 : 62, (SDL_Color){ 255, 175, 80, 255 }, night * 0.55f);
        }
    }
    fx_draw(spot_at, HW);

    for (int i = 0; i < n; i++) {                           /* cursors */
        const Cursor *o = &cur[i];
        int side = o->sel >= 0 ? sim_size((Kind)o->sel) : 1;
        int px, py;
        tile_at(o->x, o->y, side, &px, &py);
        SDL_Color pc = PLAYER[i];
        if (i == idx && o->sel >= 0) {
            SDL_Color ghost = { 255, 255, 255, 170 };
            if (o->sel == B_ROAD)
                art_draw_road(flow_mask(s, o->x, o->y, false), px - HW, py, HW * 2, HH * 2, ghost);
            else {
                int w, h;
                art_size(SP_BUILDING + o->sel, &w, &h);
                art_tint(SP_BUILDING + o->sel, px - w / 2, py + side * HH * 2 - h, w, h, ghost, 0);
            }
        }
        rhombus(px, py, side, 2 + (int)(sinf(clock * 6) * 1.5f), pc);
        if (i != idx) { char tag[8]; snprintf(tag, sizeof tag, "P%d", i % 4 + 1); gfx_text(px - CW, py - 22, tag, pc, 1); }
    }
    draw_bar(s, c, idx, v.w, v.h - BAR);
    if (c->panel) draw_market(s, c, v.w, v.h);
    SDL_RenderSetViewport(ren, NULL);
}

static void draw_hud(const Sim *s)
{
    static const char *season[] = { "Spring", "Summer", "Autumn", "Winter" };
    char t[96];
    gfx_rect(0, 0, SCREEN_W, TOP, (SDL_Color){ 10, 9, 16, 255 });
    int x = 8, cap = sim_cap(s);
    for (int i = 0; i < G_COUNT; i++) {
        bool late = i >= G_REMEDY ? s->residents < 35 && s->stock[i] < 1
                  : i >= G_FLUFF && s->residents < 12 && s->stock[i] < 1;
        if (late) continue;
        snprintf(t, sizeof t, "%d", (int)s->stock[i]);
        art_draw(SP_ICON + i, x, 3, 20, 20);
        gfx_text(x + 23, 3, t, s->stock[i] >= cap ? GOLD : WHITE, 1);
        x += 23 + (int)strlen(t) * CW + 14;
    }
    snprintf(t, sizeof t, "%d   foxes %d", (int)s->shinies, s->residents);
    int tx = SCREEN_W - (int)strlen(t) * CW - 10;
    art_draw(SP_COIN, tx - 24, 3, 20, 20);
    gfx_text(tx, 3, t, GOLD, 1);
    snprintf(t, sizeof t, "Goal: %s", sim_goal_text(s));
    gfx_text(10, 25, t, WHITE, 1);
    int left = (int)(SEASON_LEN - fmodf(s->time, SEASON_LEN));
    snprintf(t, sizeof t, "Year %d  %s  %d:%02d", 1 + (int)(s->time / (SEASON_LEN * 4)),
             season[sim_season(s)], left / 60, left % 60);
    gfx_text(SCREEN_W - (int)strlen(t) * CW - 10, 25, t, sim_season(s) == 3 ? (SDL_Color){170,210,255,255} : DIM, 1);
    gfx_rect(0, TOP - 2, SCREEN_W, 2, ACCENT);
}

/* butterflies, falling leaves, snow - in screen space */
static void weather(const Sim *s, float clock)
{
    int season = sim_season(s), count = season == 3 ? 160 : season == 2 ? 50 : 22;
    for (int i = 0; i < count; i++) {
        unsigned h = hash(i, 4242);
        float v = 0.6f + (float)(h % 9) / 10;
        float x = (float)(h % SCREEN_W), y = (float)((h >> 12) % SCREEN_H);
        char ch = '.';
        SDL_Color c = WHITE;
        if (season == 3) { y += clock * 34 * v; x += sinf(clock * v + i) * 20; ch = i % 5 ? '.' : '*'; }
        else if (season == 2) { y += clock * 26 * v; x += clock * 14 + sinf(clock * 2 * v + i) * 24; ch = i % 2 ? ',' : '\''; c = ORANGE; }
        else { x += sinf(clock * 0.4f * v + i) * 90; y += cosf(clock * 0.55f * v + i) * 50;
               ch = night > 0.4f ? '.' : i % 3 ? '.' : fmodf(clock * 4 + i, 2) > 1 ? 'w' : 'v';
               c = night > 0.4f ? GOLD : (SDL_Color){ 250, 215, 235, 255 }; }
        c.a = 170;
        int px = (int)fmodf(x, SCREEN_W), py = TOP + (int)fmodf(y, SCREEN_H - TOP - BAR);
        if (px < 0) px += SCREEN_W;
        gfx_char(px, py, ch, c, 1);
    }
}

void view_draw(const Sim *s, Cursor *c, int n, float clock)
{
    float day = sinf(s->time * 6.2831853f / 150.0f);            /* day and night */
    night = fmaxf(0, fminf(1, (-day - 0.2f) * 1.8f));
    int w = SCREEN_W, h = SCREEN_H - TOP;
    memset(occ, -1, sizeof occ);
    for (int i = 0; i < MAX_B; i++)
        if (s->b[i].used)
            for (int y = 0; y < sim_size(s->b[i].kind); y++)
                for (int x = 0; x < sim_size(s->b[i].kind); x++) occ[s->b[i].y + y][s->b[i].x + x] = (short)i;
    if (n == 1) draw_view(s, c, n, 0, (SDL_Rect){ 0, TOP, w, h }, clock);
    else if (n == 2) {
        draw_view(s, c, n, 0, (SDL_Rect){ 0, TOP, w / 2, h }, clock);
        draw_view(s, c, n, 1, (SDL_Rect){ w / 2, TOP, w / 2, h }, clock);
    } else
        for (int i = 0; i < n; i++)
            draw_view(s, c, n, i, (SDL_Rect){ (i % 2) * w / 2, TOP + (i / 2) * h / 2, w / 2, h / 2 }, clock);
    weather(s, clock);
    if (n > 1) gfx_rect(w / 2 - 1, TOP, 2, h, ACCENT);
    if (n > 2) gfx_rect(0, TOP + h / 2 - 1, w, 2, ACCENT);
    draw_hud(s);
    if (n == 3) {
        gfx_rect(w / 2 + 1, TOP + h / 2 + 1, w / 2, h / 2, (SDL_Color){ 10, 9, 16, 255 });
        draw_minimap(s, c, n, 0, (SDL_Rect){ w * 3 / 4 - 192, TOP + h * 3 / 4 - 144, 384, 288 });
    } else if (n == 1)
        draw_minimap(s, c, n, 0, (SDL_Rect){ w - 202, TOP + 10, 192, 144 });
    else
        draw_minimap(s, c, n, 0, (SDL_Rect){ w / 2 - 72, TOP + 6, 144, 108 });
}

bool view_pick(const Cursor *c, int mx, int my, int *tx, int *ty)
{
    const SDL_Rect v = c->area;
    if (mx < v.x || my < v.y || mx >= v.x + v.w || my >= v.y + v.h) return false;
    float cu = c->camx + 0.5f, cw = c->camy + 0.5f;
    turn_point(c->rot, &cu, &cw);
    float X = (float)(mx - v.x - v.w / 2 + iso_x(cu, cw)) / HW;
    float Y = (float)(my - v.y - v.h / 2 + iso_y(cu, cw)) / HH;
    int size = c->sel >= 0 ? sim_size((Kind)c->sel) : 1;
    unturn_tile(c->rot, size, (int)floorf((X + Y) / 2), (int)floorf((Y - X) / 2), tx, ty);
    return *tx >= 0 && *ty >= 0 && *tx <= MW - size && *ty <= MH - size;
}
