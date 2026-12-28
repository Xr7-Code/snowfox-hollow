/* Drawing the valley: terrain, buildings, foxes, HUD and minimap. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "art.h"
#include "fx.h"
#include "gfx.h"
#include "view.h"

#define TS 20
#define TOP 48
#define BAR 74

static const SDL_Color WHITE = { 229, 233, 240, 255 }, DIM = { 130, 138, 155, 255 },
                       ORANGE = { 232, 140, 60, 255 }, ACCENT = { 155, 89, 182, 255 },
                       GOLD = { 255, 215, 90, 255 }, RED = { 240, 95, 95, 255 },
                       GREEN = { 140, 220, 130, 255 };
static const SDL_Color PLAYER[MAX_PLAYERS] = {
    { 232, 140, 60, 255 }, { 110, 190, 255, 255 }, { 140, 220, 130, 255 }, { 225, 120, 200, 255 } };
static SDL_Texture *mini;
static float night;

void view_init(void)
{
    art_init();
    mini = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, MW, MH);
}
void view_quit(void) { SDL_DestroyTexture(mini); art_quit(); }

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
        return mix((SDL_Color){62,60,74,255}, (SDL_Color){118,116,134,255}, (h - 0.69f) * 9);
    float k = (h - 0.25f) * 2.3f;
    k = fmaxf(0, fminf(1, (floorf(k * 6) / 6)));          /* terraces */
    SDL_Color c = mix(low[season], high[season], k);
    if (s->height[y > 0 ? y - 1 : y][x > 0 ? x - 1 : x] > h + 0.012f)   /* hill shadow */
        c = mix(c, (SDL_Color){0,0,0,255}, 0.18f);
    return c;
}

/* which of the eight neighbours does the paving flow into? */
static int road_mask(const Sim *s, int x, int y)
{
    static const int off[8][2] = { {0,-1}, {1,0}, {0,1}, {-1,0}, {1,-1}, {1,1}, {-1,1}, {-1,-1} };
    int m = 0;
    for (int d = 0; d < 8; d++) {
        int nx = x + off[d][0], ny = y + off[d][1];
        if (nx >= 0 && ny >= 0 && nx < MW && ny < MH && (s->road[ny][nx] || sim_at(s, nx, ny) >= 0))
            m |= 1 << d;
    }
    return m;
}

static void draw_tile(const Sim *s, int x, int y, int px, int py, float clock)
{
    int t = s->t[y][x], season = sim_season(s);
    unsigned h = hash(x, y);
    bool winter = season == 3;
    gfx_rect(px, py, TS, TS, ground(s, x, y));
    if (s->road[y][x]) {
        SDL_Color c = winter ? (SDL_Color){ 215, 225, 245, 255 } : (SDL_Color){ 255, 255, 255, 255 };
        art_draw_road(road_mask(s, x, y), px, py, TS, TS, c);
        return;
    }
    switch (t) {
    case T_GRASS:
        if (!winter && h % 6 == 0) art_draw(SP_TUFT, px, py, TS, TS);
        if (season == 0 && h % 47 == 1) art_draw(SP_FLOWER, px, py, TS, TS);
        break;
    case T_FOREST: {
        int sway = (int)(sinf(clock * 1.3f + (float)x * 0.7f) * 1.2f);
        art_draw(SP_TREE0 + season, px + sway + (int)(h % 3) - 1, py - 5, TS, TS + 4);
        break;
    }
    case T_BERRY: art_draw(winter ? SP_BUSH : SP_BERRY, px, py, TS, TS); break;
    case T_THISTLE: art_draw(winter ? SP_THISTLE_BARE : SP_THISTLE, px, py, TS, TS); break;
    case T_HERB: art_draw(winter ? SP_HERB_BARE : SP_HERB, px, py, TS, TS); break;
    case T_ROCK: art_tint(SP_ROCK, px, py, TS, TS, (SDL_Color){ 255, 255, 255, 255 }, h & 1); break;
    case T_MOUNTAIN: art_draw(SP_MOUNTAIN, px, py - 3 - (int)(h % 3), TS, TS + 3); break;
    case T_PEAK: art_draw(SP_PEAK, px, py - 5 - (int)(h % 3), TS, TS + 5); break;
    case T_CRYSTAL: {
        float p = 0.5f + 0.5f * sinf(clock * 2.4f + (float)(h % 7));
        gfx_glow(px + TS / 2, py + TS / 2, (int)(TS * (0.9f + p * 0.5f)), (SDL_Color){ 140, 235, 255, 255 },
                 0.2f + 0.3f * p);
        art_draw(SP_CRYSTAL, px, py, TS, TS);
        break;
    }
    }
}

static int building_sprite(int kind, int tier)
{
    if (kind == B_BURROW && tier) return SP_BURROW1 + tier - 1;
    return SP_BUILDING + kind;
}

static void draw_building(const Building *b, int px, int py, float clock)
{
    art_draw(building_sprite(b->kind, b->tier), px - 4, py - 16, 48, 56);
    int bob = (int)(sinf(clock * 4) * 2), icon = -1;
    if (b->status == ST_NO_ROAD && b->kind != B_LOOKOUT && b->kind != B_HOWL) icon = SP_NOROAD;
    else if (b->status == ST_NO_INPUT || b->status == ST_NO_LAND || b->status == ST_NO_WORKERS) icon = SP_ALERT;
    else if (b->status == ST_WINTER) icon = SP_SLEEP;
    if (icon >= 0) art_draw(icon, px + TS - 10, py - 30 + bob, 20, 20);
    else if (b->status == ST_FULL && DEF[b->kind].out != G_NONE)
        art_draw(SP_ICON + DEF[b->kind].out, px + TS - 10, py - 28 + bob, 20, 20);
}

static void draw_minimap(const Sim *s, const Cursor *cur, int n, SDL_Rect dst)
{
    static Uint32 px[MH][MW];
    static float last = -1;
    if (fabsf(s->time - last) > 0.5f) {
        last = s->time;
        for (int y = 0; y < MH; y++)
            for (int x = 0; x < MW; x++) {
                SDL_Color c = { 12, 12, 18, 255 };
                if (s->seen[y][x]) {
                    c = ground(s, x, y);
                    int t = s->t[y][x];
                    if (t == T_FOREST) c = mix(c, (SDL_Color){20,110,50,255}, 0.6f);
                    if (t == T_BERRY) c = (SDL_Color){200,70,110,255};
                    if (t == T_ROCK) c = (SDL_Color){170,170,180,255};
                    if (t == T_CRYSTAL) c = (SDL_Color){120,240,255,255};
                    if (s->claimed[y][x]) c = mix(c, ORANGE, 0.22f);
                    if (s->road[y][x]) c = (SDL_Color){230,195,140,255};
                }
                px[y][x] = 0xff000000u | ((Uint32)c.r << 16) | ((Uint32)c.g << 8) | c.b;
            }
        for (int i = 0; i < MAX_B; i++)
            if (s->b[i].used)
                for (int y = 0; y < 2; y++)
                    for (int x = 0; x < 2; x++) px[s->b[i].y + y][s->b[i].x + x] = 0xffffffffu;
        SDL_UpdateTexture(mini, NULL, px, MW * 4);
    }
    gfx_rect(dst.x - 2, dst.y - 2, dst.w + 4, dst.h + 4, ACCENT);
    SDL_RenderCopy(ren, mini, NULL, &dst);
    for (int i = 0; i < n; i++)
        gfx_rect(dst.x + cur[i].x * dst.w / MW - 2, dst.y + cur[i].y * dst.h / MH - 2, 5, 5, PLAYER[i]);
}

static const char *status_text(int st)
{
    static const char *t[] = { "working", "nothing left to work on", "waiting for goods",
                               "storage full", "asleep for winter", "needs more foxes", "NEEDS A ROAD" };
    return t[st];
}

/* the line that explains what is under the cursor */
static void describe(const Sim *s, const Cursor *c, char *out, int n)
{
    static const char *terrain[] = { "Meadow", "Forest", "Berry bushes", "Thistles", "Herbs",
                                     "Rocks", "Mountain", "Snow peak", "Crystals" };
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
        else if (k == B_ROAD) art_draw_road(2 | 8, x + 4, y + 4, 20, 20, (SDL_Color){ 255, 255, 255, 255 });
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
        if (d->wood) len += snprintf(cost + len, sizeof cost - (size_t)len, " %d wood", d->wood);
        if (d->stone) len += snprintf(cost + len, sizeof cost - (size_t)len, " %d stone", d->stone);
        if (d->shinies) snprintf(cost + len, sizeof cost - (size_t)len, " %d shinies", d->shinies);
        if (c->sel == B_ROAD) snprintf(cost, sizeof cost, " 1 wood = 4 tiles");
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
    art_small(SP_BUILDING + B_MARKET, x + 8, y + 2, 36, 42);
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
    int ox = (int)(c->camx * TS) - v.w / 2, oy = (int)(c->camy * TS) - (v.h - BAR) / 2;
    int x0 = ox / TS - 1, y0 = oy / TS - 1, x1 = (ox + v.w) / TS + 1, y1 = (oy + v.h) / TS + 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= MW) x1 = MW - 1;
    if (y1 >= MH) y1 = MH - 1;

    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            int px = x * TS - ox, py = y * TS - oy;
            if (!s->seen[y][x]) {
                unsigned h = hash(x, y);
                if (h % 9 == 0)
                    gfx_glyph(px + (int)(sinf(clock * 0.5f + (float)(h % 9)) * 4), py, TS / 2, TS, '.',
                              (SDL_Color){ 60, 66, 88, 255 });
                continue;
            }
            draw_tile(s, x, y, px, py, clock);
            if (!s->claimed[y][x]) gfx_rect(px, py, TS, TS, (SDL_Color){ 6, 8, 20, 105 });
            else {                                            /* border of your land */
                SDL_Color e = { 232, 170, 90, 150 };
                if (x > 0 && !s->claimed[y][x - 1]) gfx_rect(px, py, 2, TS, e);
                if (x < MW - 1 && !s->claimed[y][x + 1]) gfx_rect(px + TS - 2, py, 2, TS, e);
                if (y > 0 && !s->claimed[y - 1][x]) gfx_rect(px, py, TS, 2, e);
                if (y < MH - 1 && !s->claimed[y + 1][x]) gfx_rect(px, py + TS - 2, TS, 2, e);
            }
        }

    /* what the building you are about to place would reach */
    if (c->sel >= 0 && c->sel != B_ROAD) {
        const Def *d = &DEF[c->sel];
        int r = d->claim ? d->claim : d->reach;
        for (int y = c->y + 1 - r; r && y <= c->y + 1 + r; y++)
            for (int x = c->x + 1 - r; x <= c->x + 1 + r; x++) {
                if (x < 0 || y < 0 || x >= MW || y >= MH) continue;
                if ((x - c->x - 1) * (x - c->x - 1) + (y - c->y - 1) * (y - c->y - 1) > r * r) continue;
                bool hit = d->reach && s->t[y][x] == d->needs;
                gfx_rect(x * TS - ox, y * TS - oy, TS, TS,
                         (SDL_Color){ 255, 235, 160, (Uint8)(hit ? 70 : 18) });
            }
    }

    for (int y = y0 > 1 ? y0 - 1 : 0; y <= y1 + 1 && y < MH; y++)    /* back to front */
        for (int x = x0 > 1 ? x0 - 1 : 0; x <= x1; x++) {
            int i = sim_at(s, x, y);
            if (i >= 0 && s->b[i].x == x && s->b[i].y == y)
                draw_building(&s->b[i], x * TS - ox, y * TS - oy, clock);
        }
    for (int i = 0; i < MAX_WALK; i++) {                    /* carriers */
        const Walker *w = &s->w[i];
        if (!w->used) continue;
        int px = (int)(w->x * TS) - ox, py = (int)(w->y * TS) - oy - (int)(fabsf(sinf(clock * 11 + i)) * 2);
        art_tint(SP_FOX, px - 2, py, 24, 20, (SDL_Color){ 255, 255, 255, 255 }, w->next % MW < w->x);
        art_draw(SP_ICON + w->good, px + 3, py - 12, 14, 14);
    }

    if (night > 0.02f) {                                    /* dusk and lit windows */
        gfx_rect(0, 0, v.w, v.h - BAR, (SDL_Color){ 10, 14, 48, (Uint8)(night * 120) });
        for (int i = 0; i < MAX_B; i++) {
            const Building *b = &s->b[i];
            if (!b->used) continue;
            gfx_glow(b->x * TS - ox + TS, b->y * TS - oy + TS, b->kind == B_DEN ? 100 : 48,
                     (SDL_Color){ 255, 175, 80, 255 }, night * 0.55f);
        }
    }
    fx_draw((float)ox / TS, (float)oy / TS, TS);

    for (int i = 0; i < n; i++) {                           /* cursors */
        const Cursor *o = &cur[i];
        int size = o->sel >= 0 && o->sel != B_ROAD ? 2 : 1, px = o->x * TS - ox, py = o->y * TS - oy;
        SDL_Color pc = PLAYER[i];
        if (i == idx && o->sel >= 0) {
            bool ok = !sim_check(s, (Kind)o->sel, o->x, o->y);
            SDL_Color g = ok ? GREEN : RED;
            g.a = 80;
            gfx_rect(px, py, TS * size, TS * size, g);
            SDL_Color ghost = { 255, 255, 255, 170 };
            if (o->sel == B_ROAD) art_draw_road(road_mask(s, o->x, o->y), px, py, TS, TS, ghost);
            else art_tint(SP_BUILDING + o->sel, px - 4, py - 16, 48, 56, ghost, 0);
        }
        int pad = 2 + (int)(sinf(clock * 6) * 1.5f), side = TS * size;
        for (int k = 0; k < 4; k++) {
            int cx = k % 2 ? px + side + pad - 8 : px - pad, cy = k / 2 ? py + side + pad - 2 : py - pad;
            gfx_rect(cx, cy, 8, 2, pc);
            gfx_rect(k % 2 ? cx + 6 : cx, k / 2 ? cy - 6 : cy, 2, 8, pc);
        }
        if (i != idx) { char tag[8]; snprintf(tag, sizeof tag, "P%d", i % 4 + 1); gfx_text(px, py - 22, tag, pc, 1); }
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
        draw_minimap(s, c, n, (SDL_Rect){ w * 3 / 4 - 192, TOP + h * 3 / 4 - 144, 384, 288 });
    } else if (n == 1)
        draw_minimap(s, c, n, (SDL_Rect){ w - 202, TOP + 10, 192, 144 });
    else
        draw_minimap(s, c, n, (SDL_Rect){ w / 2 - 72, TOP + 6, 144, 108 });
}

bool view_pick(const Cursor *c, int mx, int my, int *tx, int *ty)
{
    const SDL_Rect v = c->area;
    if (mx < v.x || my < v.y || mx >= v.x + v.w || my >= v.y + v.h) return false;
    *tx = (mx - v.x + (int)(c->camx * TS) - v.w / 2) / TS;
    *ty = (my - v.y + (int)(c->camy * TS) - v.h / 2) / TS;
    return *tx >= 0 && *ty >= 0 && *tx < MW - 1 && *ty < MH - 1;
}
