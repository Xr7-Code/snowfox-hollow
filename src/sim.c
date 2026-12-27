/* The world and the economy of Fox Hollow. No graphics in here. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sim.h"

/*      name             art                 help                                     wood stone shin unl claim sight out        in       in2      needs      reach full period */
const Def DEF[B_COUNT] = {
  { "Great Den",     {"/^^\\", "[()]"}, "heart of your hollow",                        0, 0,  0,  0, 14, 19, G_NONE,    G_NONE,  G_NONE,  T_GRASS,    0, 0, 0 },
  { "Burrow",        {" /\\ ", "(())"}, "home for foxes, pays shinies",                 6, 0,  0,  0,  0,  5, G_NONE,    G_NONE,  G_NONE,  T_GRASS,    0, 0, 0 },
  { "Berry Gatherer",{"o%o ", "[__]"}, "food from berry bushes, not in winter",        8, 0,  0,  0,  0,  6, G_FOOD,    G_NONE,  G_NONE,  T_BERRY,    5, 6, 5 },
  { "Woodcutter",    {" /|\\", "[=_]"}, "wood from forest",                             5, 0,  0,  0,  0,  6, G_WOOD,    G_NONE,  G_NONE,  T_FOREST,   5, 10, 5 },
  { "Mousing Lodge", {"..^ ", "[m_]"}, "food from open meadow, all year",             10, 0,  0,  0,  0,  6, G_FOOD,    G_NONE,  G_NONE,  T_GRASS,    5, 40, 6 },
  { "Stone Digger",  {"oOo ", "[_>]"}, "stone from rocks",                            10, 0,  0,  0,  0,  6, G_STONE,   G_NONE,  G_NONE,  T_ROCK,     4, 5, 7 },
  { "Store Hollow",  {"====", "[##]"}, "claims new land, more storage",               12, 4,  0,  0, 11, 15, G_NONE,    G_NONE,  G_NONE,  T_GRASS,    0, 0, 0 },
  { "Lookout",       {" |> ", " ][ "}, "reveals the wild far around",                  8, 2,  0,  0,  0, 26, G_NONE,    G_NONE,  G_NONE,  T_GRASS,    0, 0, 0 },
  { "Howling Rock",  {" (o)", "/##\\"}, "Settlers want one nearby",                   10, 12, 20, 12,  0,  8, G_NONE,    G_NONE,  G_NONE,  T_GRASS,    0, 0, 0 },
  { "Fluff Picker",  {"*.* ", "[__]"}, "fluff from thistles, not in winter",          10, 2,  10, 12,  0,  6, G_FLUFF,   G_NONE,  G_NONE,  T_THISTLE,  5, 5, 7 },
  { "Weaver",        {"#=# ", "[%%]"}, "fluff into blankets",                         12, 6,  20, 12,  0,  5, G_BLANKET, G_FLUFF, G_NONE,  T_GRASS,    0, 0, 9 },
  { "Herbalist",     {"\"+\" ", "[__]"}, "remedies from herbs, not in winter",        12, 8,  40, 35,  0,  6, G_REMEDY,  G_NONE,  G_NONE,  T_HERB,     5, 4, 10 },
  { "Berry Press",   {" () ", "[==]"}, "food into berry juice",                       14, 10, 40, 35,  0,  5, G_JUICE,   G_FOOD,  G_NONE,  T_GRASS,    0, 0, 10 },
  { "Crystal Dig",   {"<>  ", "[_<]"}, "crystals from the mountains",                 15, 12, 60, 35,  0,  6, G_CRYSTAL, G_NONE,  G_NONE,  T_CRYSTAL,  4, 2, 10 },
  { "Lantern Maker", {" *  ", "[{}]"}, "crystal and wood into lanterns",              15, 15, 80, 35,  0,  5, G_LANTERN, G_CRYSTAL, G_WOOD, T_GRASS,   0, 0, 12 },
};
const char *const GOOD_NAME[G_COUNT] = { "wood", "stone", "food", "fluff", "blankets", "remedy", "juice", "crystal", "lanterns" };

/* ── messages ─────────────────────────────────────────────── */
static struct { Event e; char s[80]; } queue[8];
static int q_head, q_len;
static void tell(Event e, const char *msg)
{
    if (q_len == 8) { q_head = (q_head + 1) % 8; q_len--; }
    int i = (q_head + q_len++) % 8;
    queue[i].e = e;
    snprintf(queue[i].s, sizeof queue[i].s, "%s", msg);
}
Event sim_event(char *msg, int n)
{
    if (!q_len) return EV_NONE;
    Event e = queue[q_head].e;
    snprintf(msg, (size_t)n, "%s", queue[q_head].s);
    q_head = (q_head + 1) % 8;
    q_len--;
    return e;
}

/* ── landscape ────────────────────────────────────────────── */
static float lattice(int x, int y, unsigned seed)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffff) / 65535.0f;
}
static float noise(float x, float y, unsigned seed)
{
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    float a = lattice(xi, yi, seed), b = lattice(xi + 1, yi, seed);
    float c = lattice(xi, yi + 1, seed), d = lattice(xi + 1, yi + 1, seed);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
static float fbm(float x, float y, unsigned seed)
{
    return noise(x, y, seed) * 0.57f + noise(x * 2.1f, y * 2.1f, seed + 1) * 0.29f +
           noise(x * 4.3f, y * 4.3f, seed + 2) * 0.14f;
}

static int count_in(const Sim *s, int cx, int cy, int r, Terrain t)
{
    int n = 0;
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++)
            if (x >= 0 && y >= 0 && x < MW && y < MH && s->t[y][x] == t &&
                (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r)
                n++;
    return n;
}

static void generate(Sim *s)
{
    unsigned seed = s->seed;
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            /* broad hills plus ridges that form mountain chains and valleys */
            float base = fbm(x / 34.0f, y / 28.0f, seed);
            float ridge = 1 - fabsf(fbm(x / 46.0f, y / 40.0f, seed + 9) * 2 - 1);
            float h = base * 0.65f + ridge * ridge * ridge * 0.45f;
            float wet = fbm(x / 17.0f, y / 17.0f, seed + 21);
            float patch = fbm(x / 6.0f, y / 6.0f, seed + 33);
            float herb = fbm(x / 7.0f, y / 7.0f, seed + 44);
            float thistle = fbm(x / 7.0f, y / 7.0f, seed + 55);
            float r = lattice(x, y, seed + 77);
            int t = T_GRASS;
            if (h > 0.80f) t = T_PEAK;
            else if (h > 0.69f) t = T_MOUNTAIN;
            else if (h > 0.62f) t = r < 0.45f ? T_ROCK : T_GRASS;
            else if (wet > 0.57f) t = r < 0.85f ? T_FOREST : T_GRASS;
            else if (patch > 0.66f) t = r < 0.6f ? T_BERRY : T_GRASS;
            else if (thistle > 0.69f) t = r < 0.6f ? T_THISTLE : T_GRASS;
            else if (herb > 0.71f) t = r < 0.55f ? T_HERB : T_GRASS;
            else if (r < 0.012f) t = T_ROCK;
            s->t[y][x] = (unsigned char)t;
            s->height[y][x] = h;
        }
    /* crystals sit on the flanks of the mountains */
    for (int y = 1; y < MH - 1; y++)
        for (int x = 1; x < MW - 1; x++)
            if (s->t[y][x] == T_MOUNTAIN && lattice(x, y, seed + 88) < 0.13f &&
                (s->t[y][x - 1] < T_MOUNTAIN || s->t[y][x + 1] < T_MOUNTAIN ||
                 s->t[y - 1][x] < T_MOUNTAIN || s->t[y + 1][x] < T_MOUNTAIN))
                s->t[y][x] = T_CRYSTAL;

    /* start in a friendly valley */
    int best = -1000000;
    for (int y = 30; y < MH - 30; y += 3)
        for (int x = 40; x < MW - 40; x += 3) {
            int grass = count_in(s, x, y, 7, T_GRASS);
            int f = count_in(s, x, y, 12, T_FOREST), b = count_in(s, x, y, 12, T_BERRY),
                r = count_in(s, x, y, 13, T_ROCK);
            int score = grass + (f > 40 ? 40 : f) * 3 + (b > 18 ? 18 : b) * 7 + (r > 12 ? 12 : r) * 8 -
                        abs(x - MW / 2) / 2 - abs(y - MH / 2) / 2;
            /* the mountains with their crystals should be within a few stores */
            int c = count_in(s, x, y, 30, T_CRYSTAL);
            score += c >= 4 ? 120 : c * 25;
            if (score > best) { best = score; s->start_x = x; s->start_y = y; }
        }
    for (int y = s->start_y - 3; y <= s->start_y + 4; y++)
        for (int x = s->start_x - 3; x <= s->start_x + 4; x++) s->t[y][x] = T_GRASS;
}

/* ── buildings ────────────────────────────────────────────── */
int sim_at(const Sim *s, int x, int y)
{
    for (int i = 0; i < MAX_B; i++)
        if (s->b[i].used && x >= s->b[i].x && x < s->b[i].x + 2 && y >= s->b[i].y && y < s->b[i].y + 2)
            return i;
    return -1;
}

static void circle(bool map[MH][MW], int cx, int cy, int r)
{
    for (int y = cy - r; y <= cy + r; y++)
        for (int x = cx - r; x <= cx + r; x++)
            if (x >= 0 && y >= 0 && x < MW && y < MH && (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r)
                map[y][x] = true;
}

static void reclaim(Sim *s)
{
    memset(s->claimed, 0, sizeof s->claimed);
    for (int i = 0; i < MAX_B; i++) {
        const Building *b = &s->b[i];
        if (!b->used) continue;
        if (DEF[b->kind].claim) circle(s->claimed, b->x + 1, b->y + 1, DEF[b->kind].claim);
        circle(s->seen, b->x + 1, b->y + 1, DEF[b->kind].sight);
    }
}

int sim_season(const Sim *s) { return (int)(s->time / SEASON_LEN) % 4; }
bool sim_unlocked(const Sim *s, Kind k) { return s->residents >= DEF[k].unlock; }

int sim_cap(const Sim *s)
{
    int n = 80;
    for (int i = 0; i < MAX_B; i++)
        if (s->b[i].used && s->b[i].kind == B_STORE) n += 60;
    return n;
}

int sim_yield_tiles(const Sim *s, Kind k, int x, int y)
{
    const Def *d = &DEF[k];
    if (!d->reach) return 0;
    int n = 0;
    for (int ty = y + 1 - d->reach; ty <= y + 1 + d->reach; ty++)
        for (int tx = x + 1 - d->reach; tx <= x + 1 + d->reach; tx++) {
            if (tx < 0 || ty < 0 || tx >= MW || ty >= MH || s->t[ty][tx] != d->needs) continue;
            if ((tx - x - 1) * (tx - x - 1) + (ty - y - 1) * (ty - y - 1) > d->reach * d->reach) continue;
            if (d->needs == T_GRASS && sim_at(s, tx, ty) >= 0) continue;
            n++;
        }
    return n;
}

const char *sim_check(const Sim *s, Kind k, int x, int y)
{
    const Def *d = &DEF[k];
    if (!sim_unlocked(s, k)) return "not unlocked yet";
    if (x < 0 || y < 0 || x + 1 >= MW || y + 1 >= MH) return "edge of the world";
    for (int j = 0; j < 2; j++)
        for (int i = 0; i < 2; i++) {
            int t = s->t[y + j][x + i];
            if (!s->claimed[y + j][x + i]) return "outside your land";
            if (t == T_MOUNTAIN || t == T_PEAK || t == T_CRYSTAL) return "too steep";
            if (sim_at(s, x + i, y + j) >= 0) return "occupied";
        }
    if (s->stock[G_WOOD] < d->wood) return "not enough wood";
    if (s->stock[G_STONE] < d->stone) return "not enough stone";
    if (s->shinies < d->shinies) return "not enough shinies";
    if (d->reach && sim_yield_tiles(s, k, x, y) == 0) return "nothing to work on nearby";
    return NULL;
}

static Building *place(Sim *s, Kind k, int x, int y)
{
    for (int i = 0; i < MAX_B; i++)
        if (!s->b[i].used) {
            s->b[i] = (Building){ .used = true, .kind = k, .x = x, .y = y };
            for (int j = 0; j < 2; j++)                 /* clear the ground */
                for (int n = 0; n < 2; n++) s->t[y + j][x + n] = T_GRASS;
            if (k == B_BURROW) s->b[i].residents = 2;
            reclaim(s);
            return &s->b[i];
        }
    return NULL;
}

bool sim_build(Sim *s, Kind k, int x, int y)
{
    if (sim_check(s, k, x, y) || !place(s, k, x, y)) return false;
    s->stock[G_WOOD] -= DEF[k].wood;
    s->stock[G_STONE] -= DEF[k].stone;
    s->shinies -= DEF[k].shinies;
    return true;
}

bool sim_demolish(Sim *s, int x, int y)
{
    int i = sim_at(s, x, y);
    if (i < 0 || s->b[i].kind == B_DEN) return false;
    s->stock[G_WOOD] += DEF[s->b[i].kind].wood / 2;
    s->stock[G_STONE] += DEF[s->b[i].kind].stone / 2;
    s->b[i].used = false;
    reclaim(s);
    return true;
}

void sim_new(Sim *s, unsigned seed)
{
    memset(s, 0, sizeof *s);
    s->seed = seed ? seed : 1;
    generate(s);
    s->stock[G_WOOD] = 40;
    s->stock[G_STONE] = 8;
    s->stock[G_FOOD] = 30;
    s->shinies = 20;
    place(s, B_DEN, s->start_x, s->start_y);
    s->residents = 4;
    q_len = 0;
}

/* ── goals: a gentle thread through the game ─────────────── */
static int count_kind(const Sim *s, Kind k)
{
    int n = 0;
    for (int i = 0; i < MAX_B; i++) n += s->b[i].used && s->b[i].kind == k;
    return n;
}
#define GOALS 12
static const char *const GOAL[GOALS] = {
    "Build a Woodcutter next to the forest", "Build a Berry Gatherer next to bushes",
    "Build 3 Burrows", "Build a Mousing Lodge before winter", "Reach 16 foxes",
    "Claim new land with a Store Hollow", "Raise your first Settler burrow", "Reach 50 foxes",
    "Build a Crystal Dig in the mountains", "Raise your first Elder burrow", "Reach 120 foxes",
    "The Great Howl: 200 foxes, 8 Elder burrows" };
static bool goal_done(const Sim *s, int g)
{
    switch (g) {
    case 0: return count_kind(s, B_WOODCUTTER) > 0;
    case 1: return count_kind(s, B_GATHERER) > 0;
    case 2: return count_kind(s, B_BURROW) >= 3;
    case 3: return count_kind(s, B_MOUSER) > 0;
    case 4: return s->residents >= 16;
    case 5: return count_kind(s, B_STORE) > 0;
    case 6: return s->by_tier[1] + s->by_tier[2] > 0;
    case 7: return s->residents >= 50;
    case 8: return count_kind(s, B_CRYSTALDIG) > 0;
    case 9: return s->by_tier[2] > 0;
    case 10: return s->residents >= 120;
    case 11: return s->residents >= 200 && s->by_tier[2] >= 8;
    default: return false;
    }
}
const char *sim_goal_text(const Sim *s)
{
    return s->goal < GOALS ? GOAL[s->goal] : "Your hollow is a legend. Keep building!";
}

/* ── economy ──────────────────────────────────────────────── */
static bool take(Sim *s, Good g, float n)
{
    if (s->stock[g] < n) { s->stock[g] = 0; return false; }
    s->stock[g] -= n;
    return true;
}

static bool howl_near(const Sim *s, const Building *h)
{
    for (int i = 0; i < MAX_B; i++)
        if (s->b[i].used && s->b[i].kind == B_HOWL &&
            abs(s->b[i].x - h->x) <= 12 && abs(s->b[i].y - h->y) <= 12)
            return true;
    return false;
}

static void send_walker(Sim *s, const Building *from, Good g)
{
    float best = 1e9f, tx = 0, ty = 0;
    for (int i = 0; i < MAX_B; i++) {
        const Building *b = &s->b[i];
        if (!b->used || (b->kind != B_DEN && b->kind != B_STORE)) continue;
        float d = hypotf((float)(b->x - from->x), (float)(b->y - from->y));
        if (d < best) { best = d; tx = b->x + 0.5f; ty = b->y + 1; }
    }
    for (int i = 0; i < MAX_WALK; i++)
        if (!s->w[i].used) { s->w[i] = (Walker){ true, from->x + 0.5f, from->y + 1.0f, tx, ty, g }; return; }
}

/* one burrow: eat, grow, pay, move up */
static void burrow(Sim *s, Building *b, float dt)
{
    float minutes = dt / 60.0f, n = (float)b->residents;
    bool winter = sim_season(s) == 3;
    bool fed = take(s, G_FOOD, n * 0.6f * (winter ? 1.2f : 1.0f) * minutes);
    bool comfy = true, noble = true;
    if (b->tier >= 1) comfy = take(s, G_BLANKET, n * 0.12f * minutes) && howl_near(s, b);
    if (b->tier >= 2) {
        noble = take(s, G_REMEDY, n * 0.08f * minutes);
        noble = take(s, G_JUICE, n * 0.12f * minutes) && noble;
        noble = take(s, G_LANTERN, n * 0.05f * minutes) && noble;
    }
    int cap = b->tier == 0 ? 3 : b->tier == 1 ? 6 : 10;
    static const float pay[] = { 0.6f, 1.2f, 2.4f };
    s->shinies += n * pay[b->tier] * minutes * (fed && comfy && noble ? 1.0f : 0.4f);

    /* can this burrow move up? */
    bool wants = false;
    if (b->tier == 0)
        wants = fed && b->residents >= cap && s->stock[G_BLANKET] >= 3 && howl_near(s, b);
    else if (b->tier == 1)
        wants = fed && comfy && b->residents >= cap && s->stock[G_REMEDY] >= 3 &&
                s->stock[G_JUICE] >= 3 && s->stock[G_LANTERN] >= 2;
    if (!fed) b->mood -= dt;
    else if (wants) b->mood += dt;
    else b->mood += b->mood < 0 ? dt : -b->mood * fminf(1, dt);

    if (b->mood < -20) {                                  /* hungry: leave */
        b->mood = 0;
        if (b->residents > 1) b->residents--;
        else if (b->tier) b->tier--;
    } else if (b->tier < 2 && b->mood > 30) {
        b->mood = 0;
        b->tier++;
        tell(EV_UPGRADE, b->tier == 1 ? "A burrow now houses Settlers" : "A burrow now houses Elders");
    }
    if (fed && b->residents < cap) {
        b->timer += dt;
        if (b->timer > 15) { b->timer = 0; b->residents++; }
    }
    if (b->tier && !comfy && b->residents > 4) b->eff = 0.5f; else b->eff = fed ? 1 : 0;
    b->status = fed ? ST_OK : ST_NO_INPUT;
}

static void workshop(Sim *s, Building *b, float staff, float dt)
{
    const Def *d = &DEF[b->kind];
    int season = sim_season(s);
    b->eff = 0;
    b->status = ST_OK;
    if (season == 3 && (d->needs == T_BERRY || d->needs == T_THISTLE || d->needs == T_HERB)) {
        b->status = ST_WINTER;
        return;
    }
    float land = 1;
    if (d->reach) {
        land = fminf(1, (float)sim_yield_tiles(s, b->kind, b->x, b->y) / d->full);
        if (land <= 0) { b->status = ST_NO_LAND; return; }
    }
    if (s->stock[d->out] >= sim_cap(s)) { b->status = ST_FULL; return; }
    /* workshops that turn goods into goods need input, but leave food to eat */
    if (d->in != G_NONE && s->stock[d->in] < (d->in == G_FOOD ? 8 : 1)) { b->status = ST_NO_INPUT; return; }
    if (d->in2 != G_NONE && s->stock[d->in2] < 1) { b->status = ST_NO_INPUT; return; }
    if (staff < 0.5f) b->status = ST_NO_WORKERS;
    b->eff = land * staff;
    b->timer += dt * b->eff;
    if (b->timer >= d->period) {
        b->timer -= d->period;
        if (d->in != G_NONE) take(s, d->in, 1);
        if (d->in2 != G_NONE) take(s, d->in2, 1);
        s->stock[d->out] += 1;
        send_walker(s, b, d->out);
    }
}

void sim_step(Sim *s, float dt)
{
    int season = sim_season(s);
    s->time += dt;
    if (sim_season(s) != season) {
        static const char *const msg[] = { "Spring returns", "Summer warms the valleys",
                                           "Autumn - stock up for winter", "Winter - bushes and herbs sleep" };
        tell(EV_SEASON, msg[sim_season(s)]);
    }
    int before = s->residents;
    s->residents = 4;                                   /* the founders */
    s->jobs = 0;
    s->by_tier[0] = s->by_tier[1] = s->by_tier[2] = 0;
    for (int i = 0; i < MAX_B; i++) {
        Building *b = &s->b[i];
        if (!b->used) continue;
        if (b->kind == B_BURROW) { s->residents += b->residents; s->by_tier[b->tier]++; }
        else if (DEF[b->kind].out != G_NONE) s->jobs += 2;
    }
    float staff = s->jobs ? fminf(1, (float)s->residents / s->jobs) : 1;
    for (int i = 0; i < MAX_B; i++) {
        Building *b = &s->b[i];
        if (!b->used) continue;
        if (b->kind == B_BURROW) burrow(s, b, dt);
        else if (DEF[b->kind].out != G_NONE) {
            s->shinies = fmaxf(0, s->shinies - dt / 60.0f);   /* upkeep */
            workshop(s, b, staff, dt);
        }
    }
    /* the founders tax nothing but forage a little, so nobody gets stuck */
    if (s->stock[G_FOOD] < 10) s->stock[G_FOOD] += dt / 6;
    if (s->stock[G_WOOD] < 8) s->stock[G_WOOD] += dt / 10;

    for (int i = 0; i < MAX_WALK; i++) {
        Walker *w = &s->w[i];
        if (!w->used) continue;
        float dx = w->tx - w->x, dy = w->ty - w->y, d = hypotf(dx, dy);
        if (d < 0.2f) w->used = false;
        else { w->x += dx / d * 3.5f * dt; w->y += dy / d * 3.5f * dt; }
    }
    static const int unlock[] = { 12, 35 };
    for (int i = 0; i < 2; i++)
        if (before < unlock[i] && s->residents >= unlock[i] && before > 4)
            tell(EV_UNLOCK, "New buildings unlocked!");
    while (s->goal < GOALS && goal_done(s, s->goal)) {
        s->goal++;
        s->shinies += 15;
        s->stock[G_WOOD] += 8;
        tell(EV_GOAL, "Goal reached!  +15 shinies, +8 wood");
    }
}

/* ── save game ────────────────────────────────────────────── */
bool sim_save(const Sim *s, const char *path)
{
    char tmp[600];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return false;
    fprintf(f, "HOLLOW1 %u %f %f %d\n", s->seed, s->shinies, s->time, s->goal);
    for (int i = 0; i < G_COUNT; i++) fprintf(f, "%f ", s->stock[i]);
    fputc('\n', f);
    for (int i = 0; i < MAX_B; i++) {
        const Building *b = &s->b[i];
        if (b->used) fprintf(f, "%d %d %d %d %d\n", b->kind, b->x, b->y, b->tier, b->residents);
    }
    bool ok = !ferror(f);
    ok = fclose(f) == 0 && ok;
    return ok && rename(tmp, path) == 0;
}

bool sim_load(Sim *s, const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return false;
    unsigned seed;
    float shin, time;
    int goal;
    if (fscanf(f, "HOLLOW1 %u %f %f %d", &seed, &shin, &time, &goal) != 4) { fclose(f); return false; }
    sim_new(s, seed);
    memset(s->b, 0, sizeof s->b);
    for (int i = 0; i < G_COUNT; i++)
        if (fscanf(f, "%f", &s->stock[i]) != 1) { fclose(f); return false; }
    int k, x, y, tier, res;
    while (fscanf(f, "%d %d %d %d %d", &k, &x, &y, &tier, &res) == 5) {
        if (k < 0 || k >= B_COUNT || x < 0 || y < 0 || x >= MW - 1 || y >= MH - 1 || tier < 0 || tier > 2) continue;
        Building *b = place(s, (Kind)k, x, y);
        if (b) { b->tier = tier; b->residents = res < 0 ? 0 : res > 10 ? 10 : res; }
    }
    fclose(f);
    s->shinies = shin;
    s->time = time;
    s->goal = goal < 0 ? 0 : goal;
    s->residents = 4;
    for (int i = 0; i < MAX_B; i++)
        if (s->b[i].used && s->b[i].kind == B_BURROW) s->residents += s->b[i].residents;
    return true;
}
