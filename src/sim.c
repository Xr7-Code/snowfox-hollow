/* The world and the economy of Fox Hollow. No graphics in here. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sim.h"

/*      name             art                 help                                     wood stone shin unl claim sight out        in       in2      needs      reach full period */
const Def DEF[B_COUNT] = {
  { "Great Den",     {"/^^\\", "[()]"}, "heart of your hollow",                        0, 0,  0,  0, 14, 19, G_NONE,    G_NONE,  G_NONE,  T_GRASS,    0, 0, 0 },
  { "Burrow",        {" /\\ ", "(())"}, "home for foxes, pays shinies",                 10, 0, 0,  0,  0,  5, G_NONE,    G_NONE,  G_NONE,  T_GRASS,    0, 0, 0 },
  { "Berry Farm",    {"", ""}, "grows its own berries, rests in winter",           18, 4, 0,  0,  0,  6, G_FOOD,    G_NONE,  G_NONE,  T_BERRY,    0, 0, 8 },
  { "Woodcutter",    {" /|\\", "[=_]"}, "wood from forest, replants what it cuts",      8, 0, 0,  0,  0,  6, G_WOOD,    G_NONE,  G_NONE,  T_FOREST,   6, 8, 7 },
  { "Mousing Lodge", {"..^ ", "[m_]"}, "food from open meadow, all year",             16, 4, 0,  0,  0,  6, G_FOOD,    G_NONE,  G_NONE,  T_GRASS,    5, 40, 8 },
  { "Stone Digger",  {"oOo ", "[_>]"}, "stone from the mountain beside it",           14, 0, 0,  0,  0,  6, G_STONE,   G_NONE,  G_NONE,  T_MOUNTAIN, 4, 3, 10 },
  { "Store Hollow",  {"====", "[##]"}, "claims new land, more storage",               24, 14, 0,  0, 11, 15, G_NONE,    G_NONE,  G_NONE,  T_GRASS,    0, 0, 0 },
  { "Lookout",       {" |> ", " ][ "}, "reveals the wild far around",                  14, 6, 0,  0,  0, 26, G_NONE,    G_NONE,  G_NONE,  T_GRASS,    0, 0, 0 },
  { "Howling Rock",  {" (o)", "/##\\"}, "Settlers want one nearby",                   20, 30, 50, 12,  0,  8, G_NONE,    G_NONE,  G_NONE,  T_GRASS,    0, 0, 0 },
  { "Fluff Picker",  {"*.* ", "[__]"}, "fluff from thistles, not in winter",          20, 8, 30, 12,  0,  6, G_FLUFF,   G_NONE,  G_NONE,  T_THISTLE,  5, 5, 10 },
  { "Weaver",        {"#=# ", "[%%]"}, "fluff into blankets",                         24, 16, 50, 12,  0,  5, G_BLANKET, G_FLUFF, G_NONE,  T_GRASS,    0, 0, 12 },
  { "Herbalist",     {"\"+\" ", "[__]"}, "remedies from herbs, not in winter",        24, 20, 100, 35,  0,  6, G_REMEDY,  G_NONE,  G_NONE,  T_HERB,     5, 4, 13 },
  { "Berry Press",   {" () ", "[==]"}, "food into berry juice",                       28, 24, 100, 35,  0,  5, G_JUICE,   G_FOOD,  G_NONE,  T_GRASS,    0, 0, 13 },
  { "Crystal Dig",   {"<>  ", "[_<]"}, "crystals from the mountains",                 30, 30, 150, 35,  0,  6, G_CRYSTAL, G_NONE,  G_NONE,  T_CRYSTAL,  4, 2, 14 },
  { "Lantern Maker", {" *  ", "[{}]"}, "crystal and wood into lanterns",              30, 30, 200, 35,  0,  5, G_LANTERN, G_CRYSTAL, G_WOOD, T_GRASS,   0, 0, 16 },
  { "Market",        {"", ""}, "sells goods for shinies",                             24, 10, 0,  0,  0,  6, G_NONE,    G_NONE,  G_NONE,  T_GRASS,    0, 0, 2 },
  { "Road",          {"", ""}, "carriers only walk on roads",                          0, 0,  0,  0,  0,  3, G_NONE,    G_NONE,  G_NONE,  T_GRASS,    0, 0, 0 },
};
const char *const GOOD_NAME[G_COUNT] = { "wood", "stone", "food", "fluff", "blankets", "remedy", "juice", "crystal", "lanterns" };

#define ROAD_COST 0.5f
#define BRIDGE_COST 3.0f
int sim_price(Good g)
{
    static const int price[G_COUNT] = { 1, 2, 1, 2, 5, 8, 6, 8, 20 };
    return price[g];
}

/* what the next building of this kind costs: each one you own raises the price */
void sim_cost(const Sim *s, Kind k, int *wood, int *stone, int *shinies)
{
    int have = 0;
    for (int i = 0; i < MAX_B; i++) have += s->b[i].used && s->b[i].kind == k;
    float more = 1 + have * (k == B_BURROW ? 0.1f : 0.3f);
    int w = (int)(DEF[k].wood * more), st = (int)(DEF[k].stone * more), sh = (int)(DEF[k].shinies * more);
    *wood = w > 70 ? 70 : w;                    /* must still fit into storage */
    *stone = st > 70 ? 70 : st;
    *shinies = sh > 600 ? 600 : sh;
}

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

static bool rock(int t) { return t == T_MOUNTAIN || t == T_PEAK || t == T_CRYSTAL; }

static void wet(Sim *s, int x, int y)
{
    if (x >= 0 && y >= 0 && x < MW && y < MH) s->t[y][x] = T_WATER;   /* cuts gorges */
}
/* two small meandering rivers: one past the settlement, one further out */
static void rivers(Sim *s)
{
    int prev = -1;
    for (int y = 0; y < MH; y++) {
        int x = s->start_x + 11 + (int)((fbm(y / 17.0f, 3.5f, s->seed + 91) - 0.5f) * 20);
        if (abs(y - s->start_y) < 10 && x < s->start_x + 8) x = s->start_x + 8;
        if (prev < 0) prev = x;
        for (int i = x < prev ? x : prev; i <= (x > prev ? x : prev); i++) wet(s, i, y);
        prev = x;
    }
    int base = s->start_y < MH / 2 ? s->start_y + 30 : s->start_y - 30;
    prev = -1;
    for (int x = 0; x < MW; x++) {
        int y = base + (int)((fbm(x / 19.0f, 8.5f, s->seed + 92) - 0.5f) * 22);
        if (prev < 0) prev = y;
        for (int i = y < prev ? y : prev; i <= (y > prev ? y : prev); i++) wet(s, x, i);
        prev = y;
    }
}

static void generate(Sim *s, bool with_rivers)
{
    unsigned seed = s->seed;
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) {
            /* broad hills plus ridges that form mountain chains and valleys */
            float base = fbm(x / 34.0f, y / 28.0f, seed);
            float ridge = 1 - fabsf(fbm(x / 46.0f, y / 40.0f, seed + 9) * 2 - 1);
            float h = base * 0.65f + ridge * ridge * ridge * 0.45f;
            float damp = fbm(x / 17.0f, y / 17.0f, seed + 21);
            float herb = fbm(x / 7.0f, y / 7.0f, seed + 44);
            float thistle = fbm(x / 7.0f, y / 7.0f, seed + 55);
            float r = lattice(x, y, seed + 77);
            int t = T_GRASS;
            if (h > 0.85f) t = T_PEAK;
            else if (h > 0.74f) t = T_MOUNTAIN;
            else if (damp > 0.57f) t = r < 0.85f ? T_FOREST : T_GRASS;
            else if (thistle > 0.71f) t = r < 0.5f ? T_THISTLE : T_GRASS;
            else if (herb > 0.72f) t = r < 0.5f ? T_HERB : T_GRASS;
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
            int f = count_in(s, x, y, 12, T_FOREST), m = count_in(s, x, y, 12, T_MOUNTAIN);
            int score = grass + (f > 40 ? 40 : f) * 3 + (m > 30 ? 30 : m) * 7 -
                        abs(x - MW / 2) / 2 - abs(y - MH / 2) / 2;
            /* the mountains with their crystals should be within a few stores */
            int c = count_in(s, x, y, 30, T_CRYSTAL);
            score += c >= 4 ? 120 : c * 25;
            if (score > best) { best = score; s->start_x = x; s->start_y = y; }
        }
    if (with_rivers) rivers(s);
    /* there is always stone within reach */
    if (count_in(s, s->start_x, s->start_y, 11, T_MOUNTAIN) < 4)
        for (int j = 0; j < 3; j++)
            for (int i = 0; i < 4; i++) s->t[s->start_y - 8 + j][s->start_x - 9 + i] = T_MOUNTAIN;
    for (int y = s->start_y - 3; y <= s->start_y + 4; y++)
        for (int x = s->start_x - 3; x <= s->start_x + 4; x++) s->t[y][x] = T_GRASS;
}

/* ── buildings ────────────────────────────────────────────── */
int sim_size(Kind k) { return k == B_MARKET || k == B_GATHERER ? 3 : k == B_ROAD ? 1 : 2; }

int sim_at(const Sim *s, int x, int y)
{
    for (int i = 0; i < MAX_B; i++) {
        const Building *b = &s->b[i];
        if (b->used && x >= b->x && y >= b->y && x < b->x + sim_size(b->kind) && y < b->y + sim_size(b->kind))
            return i;
    }
    return -1;
}

static bool is_depot(Kind k) { return k == B_DEN || k == B_STORE; }

/* the road tiles that touch a building */
#define AROUND 12
static int around(const Building *b, int *out)
{
    int n = 0, size = sim_size(b->kind);
    for (int i = 0; i < size * 4; i++) {
        int side = i / size, k = i % size;
        int x = b->x + (side == 0 ? k : side == 1 ? k : side == 2 ? -1 : size);
        int y = b->y + (side == 0 ? size : side == 1 ? -1 : k);
        if (x >= 0 && y >= 0 && x < MW && y < MH) out[n++] = y * MW + x;
    }
    return n;
}

static const int STEP[4][2] = { {0,-1}, {1,0}, {0,1}, {-1,0} };

/* breadth first from every depot: how far is it along the roads? */
static void network(Sim *s)
{
    static int queue[MW * MH];
    int head = 0, tail = 0, near[AROUND];
    for (int y = 0; y < MH; y++)
        for (int x = 0; x < MW; x++) s->dist[y][x] = -1;
    for (int i = 0; i < MAX_B; i++) {
        if (!s->b[i].used || !is_depot(s->b[i].kind)) continue;
        int n = around(&s->b[i], near);
        for (int k = 0; k < n; k++) {
            int x = near[k] % MW, y = near[k] / MW;
            if (s->road[y][x] && s->dist[y][x] < 0) { s->dist[y][x] = 0; queue[tail++] = near[k]; }
        }
    }
    while (head < tail) {
        int x = queue[head] % MW, y = queue[head] / MW;
        head++;
        for (int d = 0; d < 4; d++) {
            int nx = x + STEP[d][0], ny = y + STEP[d][1];
            if (nx < 0 || ny < 0 || nx >= MW || ny >= MH || !s->road[ny][nx] || s->dist[ny][nx] >= 0) continue;
            s->dist[ny][nx] = (short)(s->dist[y][x] + 1);
            queue[tail++] = ny * MW + nx;
        }
    }
    for (int i = 0; i < MAX_B; i++) {
        Building *b = &s->b[i];
        if (!b->used) continue;
        b->linked = is_depot(b->kind);
        b->door = -1;
        int n = around(b, near), best = 32000;
        for (int k = 0; k < n; k++) {
            int d = s->dist[near[k] / MW][near[k] % MW];
            if (d >= 0 && d < best) { best = d; b->door = near[k]; b->linked = true; }
        }
    }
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
    network(s);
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
            if (tx < 0 || ty < 0 || tx >= MW || ty >= MH) continue;
            if (d->needs == T_MOUNTAIN ? !rock(s->t[ty][tx]) : s->t[ty][tx] != d->needs) continue;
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
    if (k == B_ROAD) {
        if (x < 0 || y < 0 || x >= MW || y >= MH) return "edge of the world";
        if (!s->claimed[y][x]) return "outside your land";
        if (rock(s->t[y][x])) return "too steep";
        if (sim_at(s, x, y) >= 0 || s->road[y][x]) return "occupied";
        if (s->stock[G_WOOD] < (s->t[y][x] == T_WATER ? BRIDGE_COST : ROAD_COST)) return "not enough wood";
        return NULL;
    }
    int size = sim_size(k);
    if (x < 0 || y < 0 || x + size > MW || y + size > MH) return "edge of the world";
    for (int j = 0; j < size; j++)
        for (int i = 0; i < size; i++) {
            int t = s->t[y + j][x + i];
            if (!s->claimed[y + j][x + i]) return "outside your land";
            if (rock(t)) return "too steep";
            if (t == T_WATER) return "too wet";
            if (sim_at(s, x + i, y + j) >= 0) return "occupied";
            if (s->road[y + j][x + i]) return "a road is in the way";
        }
    int wood, stone, shinies;
    sim_cost(s, k, &wood, &stone, &shinies);
    if (s->stock[G_WOOD] < wood) return "not enough wood";
    if (s->stock[G_STONE] < stone) return "not enough stone";
    if (s->shinies < shinies) return "not enough shinies";
    if (d->reach && sim_yield_tiles(s, k, x, y) == 0) return "nothing to work on nearby";
    return NULL;
}

static Building *place(Sim *s, Kind k, int x, int y)
{
    for (int i = 0; i < MAX_B; i++)
        if (!s->b[i].used) {
            s->b[i] = (Building){ .used = true, .kind = k, .x = x, .y = y, .door = -1 };
            for (int j = 0; j < sim_size(k); j++)       /* clear the ground */
                for (int n = 0; n < sim_size(k); n++) s->t[y + j][x + n] = T_GRASS;
            if (k == B_BURROW) s->b[i].residents = 2;
            reclaim(s);
            return &s->b[i];
        }
    return NULL;
}

static void lay(Sim *s, int x, int y)
{
    s->road[y][x] = 1;
    if (s->t[y][x] != T_WATER) s->t[y][x] = T_GRASS;      /* on water: a bridge */
}

bool sim_build(Sim *s, Kind k, int x, int y)
{
    if (k == B_ROAD) {
        if (sim_check(s, k, x, y)) return false;
        s->stock[G_WOOD] -= s->t[y][x] == T_WATER ? BRIDGE_COST : ROAD_COST;
        lay(s, x, y);
        circle(s->seen, x, y, DEF[B_ROAD].sight);
        network(s);
        return true;
    }
    int wood, stone, shinies;
    sim_cost(s, k, &wood, &stone, &shinies);          /* before it counts itself */
    if (sim_check(s, k, x, y) || !place(s, k, x, y)) return false;
    s->stock[G_WOOD] -= wood;
    s->stock[G_STONE] -= stone;
    s->shinies -= shinies;
    return true;
}

bool sim_demolish(Sim *s, int x, int y)
{
    int i = sim_at(s, x, y);
    if (i < 0 && x >= 0 && y >= 0 && x < MW && y < MH && s->road[y][x]) {
        s->road[y][x] = 0;
        network(s);
        return true;
    }
    if (i < 0 || s->b[i].kind == B_DEN) return false;
    s->stock[G_WOOD] += DEF[s->b[i].kind].wood / 2;
    s->stock[G_STONE] += DEF[s->b[i].kind].stone / 2;
    s->b[i].used = false;
    reclaim(s);
    return true;
}

static void start(Sim *s, unsigned seed, bool with_rivers)
{
    memset(s, 0, sizeof *s);
    s->seed = seed ? seed : 1;
    generate(s, with_rivers);
    s->stock[G_WOOD] = 30;
    s->stock[G_STONE] = 4;
    s->stock[G_FOOD] = 30;
    s->shinies = 10;
    for (int i = 0; i < G_COUNT; i++) s->keep[i] = KEEP_OFF;
    place(s, B_DEN, s->start_x, s->start_y);
    for (int x = -2; x <= 3; x++) lay(s, s->start_x + x, s->start_y + 2);   /* first path */
    network(s);
    s->residents = 4;
    q_len = 0;
}

void sim_new(Sim *s, unsigned seed) { start(s, seed, true); }

/* ── goals: a gentle thread through the game ─────────────── */
static int count_kind(const Sim *s, Kind k)
{
    int n = 0;
    for (int i = 0; i < MAX_B; i++) n += s->b[i].used && s->b[i].kind == k;
    return n;
}
static const char *const GOAL[SIM_GOALS] = {
    "Build a Woodcutter by the forest and give it a road", "Connect a Berry Farm by road",
    "Build 3 Burrows on a road", "Build a Mousing Lodge before winter", "Reach 16 foxes",
    "Build a Market and sell something (look at it, press build)", "Claim new land with a Store Hollow",
    "Raise your first Settler burrow", "Reach 50 foxes", "Build a Crystal Dig in the mountains",
    "Raise your first Elder burrow", "Earn 500 shinies", "Reach 120 foxes",
    "The Great Howl: 200 foxes, 8 Elder burrows" };
static int count_linked(const Sim *s, Kind k)
{
    int n = 0;
    for (int i = 0; i < MAX_B; i++) n += s->b[i].used && s->b[i].kind == k && s->b[i].linked;
    return n;
}
static bool goal_done(const Sim *s, int g)
{
    switch (g) {
    case 0: return count_linked(s, B_WOODCUTTER) > 0;
    case 1: return count_linked(s, B_GATHERER) > 0;
    case 2: return count_linked(s, B_BURROW) >= 3;
    case 3: return count_linked(s, B_MOUSER) > 0;
    case 4: return s->residents >= 16;
    case 5: return s->earned > 0;
    case 6: return count_kind(s, B_STORE) > 0;
    case 7: return s->by_tier[1] + s->by_tier[2] > 0;
    case 8: return s->residents >= 50;
    case 9: return count_kind(s, B_CRYSTALDIG) > 0;
    case 10: return s->by_tier[2] > 0;
    case 11: return s->earned >= 500;
    case 12: return s->residents >= 120;
    case 13: return s->residents >= 200 && s->by_tier[2] >= 8;
    default: return false;
    }
}
const char *sim_goal_text(const Sim *s)
{
    return s->goal < SIM_GOALS ? GOAL[s->goal] : "Your hollow is a legend. Keep building!";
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

/* a carrier takes the waiting goods along the road to the next depot */
static void send_walker(Sim *s, Building *from)
{
    if (from->door < 0 || !from->pending) return;
    for (int i = 0; i < MAX_WALK; i++)
        if (!s->w[i].used) {
            s->w[i] = (Walker){ true, (float)(from->door % MW), (float)(from->door / MW),
                                from->door, DEF[from->kind].out, from->pending };
            from->pending = 0;
            return;
        }
}

static void walk(Sim *s, float dt)
{
    for (int i = 0; i < MAX_WALK; i++) {
        Walker *w = &s->w[i];
        if (!w->used) continue;
        int x = w->next % MW, y = w->next / MW;
        float dx = x - w->x, dy = y - w->y, d = hypotf(dx, dy), go = 3.5f * dt;
        if (d > go) { w->x += dx / d * go; w->y += dy / d * go; continue; }
        w->x = (float)x;
        w->y = (float)y;
        int here = s->dist[y][x], next = -1;
        for (int k = 0; k < 4 && here > 0; k++) {
            int nx = x + STEP[k][0], ny = y + STEP[k][1];
            if (nx >= 0 && ny >= 0 && nx < MW && ny < MH && s->dist[ny][nx] == here - 1) next = ny * MW + nx;
        }
        if (next >= 0) { w->next = next; continue; }
        /* arrived (or the road was torn up: the fox finds its own way) */
        s->stock[w->good] = fminf(s->stock[w->good] + w->amount, (float)sim_cap(s));
        w->used = false;
    }
}

bool sim_has_market(const Sim *s)
{
    for (int i = 0; i < MAX_B; i++)
        if (s->b[i].used && s->b[i].kind == B_MARKET && s->b[i].linked) return true;
    return false;
}

int sim_sell(Sim *s, Good g, int n)
{
    if (!sim_has_market(s) || g < 0 || g >= G_COUNT) return 0;
    if (n > (int)s->stock[g]) n = (int)s->stock[g];
    if (n <= 0) return 0;
    int money = n * sim_price(g);
    s->stock[g] -= n;
    s->shinies += money;
    s->earned += money;
    return money;
}

/* each market sells one unit of a surplus good every few seconds */
static void trade(Sim *s, Building *b, float dt)
{
    b->status = b->linked ? ST_OK : ST_NO_ROAD;
    if (!b->linked) return;
    b->timer += dt;
    if (b->timer < DEF[B_MARKET].period) return;
    b->timer = 0;
    for (int k = 0; k < G_COUNT; k++) {
        int g = (b->pending + k) % G_COUNT;               /* take turns */
        if (s->keep[g] != KEEP_OFF && s->stock[g] >= s->keep[g] + 1) {
            sim_sell(s, (Good)g, 1);
            b->pending = g + 1;
            return;
        }
    }
}

bool sim_grows(Kind k) { return k == B_BURROW || (k != B_ROAD && DEF[k].out != G_NONE); }

Growth sim_growth(const Building *b)
{
    if (b->level == 0) return (Growth){ 240, 8, 6, G_NONE, 0 };
    return (Growth){ 720, 14, 12, b->kind == B_BURROW ? G_BLANKET : G_JUICE, 3 };
}

/* a building that has lived well for long improves itself - from surplus only,
 * so the foxes never take what you are saving up */
static void mature(Sim *s, Building *b, float dt)
{
    if (b->level >= 2) return;
    Growth g = sim_growth(b);
    if (b->age < g.seconds) { b->age += dt; return; }
    if (s->stock[G_WOOD] < g.wood * 2 || s->stock[G_STONE] < g.stone * 2) return;
    if (g.extra != G_NONE && s->stock[g.extra] < g.count) return;
    s->stock[G_WOOD] -= g.wood;
    s->stock[G_STONE] -= g.stone;
    if (g.extra != G_NONE) s->stock[g.extra] -= g.count;
    b->level++;
    b->age = 0;
    tell(EV_UPGRADE, b->level == 1 ? "A den has grown cosy" : "A den has grown grand");
}

/* one burrow: eat, grow, pay, move up */
static void burrow(Sim *s, Building *b, float dt)
{
    float minutes = dt / 60.0f, n = (float)b->residents;
    bool winter = sim_season(s) == 3;
    bool fed = b->linked && take(s, G_FOOD, n * 0.6f * (winter ? 1.2f : 1.0f) * minutes);
    bool comfy = true, noble = true;
    if (b->tier >= 1) comfy = take(s, G_BLANKET, n * 0.12f * minutes) && howl_near(s, b);
    if (b->tier >= 2) {
        noble = take(s, G_REMEDY, n * 0.08f * minutes);
        noble = take(s, G_JUICE, n * 0.12f * minutes) && noble;
        noble = take(s, G_LANTERN, n * 0.05f * minutes) && noble;
    }
    int cap = b->tier == 0 ? 3 : b->tier == 1 ? 6 : 10;
    static const float pay[] = { 0.6f, 1.2f, 2.4f };
    s->shinies += n * pay[b->tier] * minutes * (fed && comfy && noble ? 1.0f : 0.4f) * (1 + 0.25f * b->level);
    if (fed && comfy) mature(s, b, dt);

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
    b->status = !b->linked ? ST_NO_ROAD : fed ? ST_OK : ST_NO_INPUT;
}

static void workshop(Sim *s, Building *b, float staff, float dt)
{
    const Def *d = &DEF[b->kind];
    int season = sim_season(s);
    b->eff = 0;
    b->status = ST_OK;
    if (!b->linked) { b->status = ST_NO_ROAD; return; }
    send_walker(s, b);                        /* if one was waiting */
    if (b->pending >= 4) { b->status = ST_FULL; return; }
    if (season == 3 && (d->needs == T_BERRY || d->needs == T_THISTLE || d->needs == T_HERB)) {
        b->status = ST_WINTER;
        return;
    }
    float land = 1;
    if (d->reach) {
        land = fminf(1, (float)sim_yield_tiles(s, b->kind, b->x, b->y) / d->full);
        /* gatherers replant: slower without wild plants, but never used up */
        if ((b->kind == B_WOODCUTTER || b->kind == B_FLUFF || b->kind == B_HERBALIST) && land < 0.4f) land = 0.4f;
        if (land <= 0) { b->status = ST_NO_LAND; return; }
    }
    if (s->stock[d->out] >= sim_cap(s)) { b->status = ST_FULL; return; }
    /* workshops that turn goods into goods need input, but leave food to eat */
    if (d->in != G_NONE && s->stock[d->in] < (d->in == G_FOOD ? 8 : 1)) { b->status = ST_NO_INPUT; return; }
    if (d->in2 != G_NONE && s->stock[d->in2] < 1) { b->status = ST_NO_INPUT; return; }
    if (staff < 0.5f) b->status = ST_NO_WORKERS;
    b->eff = land * staff;
    if (staff >= 0.5f) mature(s, b, dt);
    b->timer += dt * b->eff * (1 + 0.2f * b->level);      /* old hands are quicker */
    if (b->timer >= d->period) {
        b->timer -= d->period;
        if (d->in != G_NONE) take(s, d->in, 1);
        if (d->in2 != G_NONE) take(s, d->in2, 1);
        b->pending++;
        send_walker(s, b);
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
        else if (b->kind == B_MARKET) trade(s, b, dt);
        else if (DEF[b->kind].out != G_NONE) {
            s->shinies = fmaxf(0, s->shinies - dt / 60.0f);   /* upkeep */
            workshop(s, b, staff, dt);
        }
    }
    /* the founders tax nothing but forage a little, so nobody gets stuck */
    if (s->stock[G_FOOD] < 10) s->stock[G_FOOD] += dt / 6;
    if (s->stock[G_WOOD] < 14) s->stock[G_WOOD] += dt / 12;

    walk(s, dt);
    static const int unlock[] = { 12, 35 };
    for (int i = 0; i < 2; i++)
        if (before < unlock[i] && s->residents >= unlock[i] && before > 4)
            tell(EV_UNLOCK, "New buildings unlocked!");
    while (s->goal < SIM_GOALS && goal_done(s, s->goal)) {
        s->goal++;
        s->shinies += 8;
        s->stock[G_WOOD] += 4;
        tell(EV_GOAL, "Goal reached!  +8 shinies, +4 wood");
    }
}

/* ── save game ────────────────────────────────────────────── */
bool sim_save(const Sim *s, const char *path)
{
    char tmp[600];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    FILE *f = fopen(tmp, "w");
    if (!f) return false;
    fprintf(f, "HOLLOW5 %u %f %f %d %d\n", s->seed, s->shinies, s->time, s->goal, s->earned);
    for (int i = 0; i < G_COUNT; i++) fprintf(f, "%d ", s->keep[i]);
    fputc('\n', f);
    for (int i = 0; i < G_COUNT; i++) fprintf(f, "%f ", s->stock[i]);
    fputc('\n', f);
    for (int i = 0; i < MAX_B; i++) {
        const Building *b = &s->b[i];
        if (b->used) fprintf(f, "%d %d %d %d %d %d %d\n", b->kind, b->x, b->y, b->tier, b->residents, b->level, (int)b->age);
    }
    for (int y = 0; y < MH; y++)                       /* roads as kind -1 */
        for (int x = 0; x < MW; x++)
            if (s->road[y][x]) fprintf(f, "-1 %d %d 0 0 0 0\n", x, y);
    bool ok = !ferror(f);
    ok = fclose(f) == 0 && ok;
    return ok && rename(tmp, path) == 0;
}

static bool fits(const Sim *s, int x, int y)
{
    if (x < 0 || y < 0 || x + 3 > MW || y + 3 > MH) return false;
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++)
            if (s->road[y + j][x + i] || s->t[y + j][x + i] >= T_MOUNTAIN || sim_at(s, x + i, y + j) >= 0)
                return false;
    return true;
}
/* the closest free 3x3 spot to where the building stood */
static bool settle(Sim *s, Kind k, int x, int y)
{
    for (int r = 0; r <= 8; r++)
        for (int j = -r; j <= r; j++)
            for (int i = -r; i <= r; i++)
                if ((abs(i) > abs(j) ? abs(i) : abs(j)) == r && fits(s, x + i, y + j))
                    return place(s, k, x + i, y + j) != NULL;
    return false;
}

bool sim_load(Sim *s, const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return false;
    unsigned seed;
    float shin, time;
    int goal, earned = 0, version, keep[G_COUNT];
    if (fscanf(f, "HOLLOW%d %u %f %f %d", &version, &seed, &shin, &time, &goal) != 5 ||
        version < 1 || version > 5) { fclose(f); return false; }
    for (int i = 0; i < G_COUNT; i++) keep[i] = KEEP_OFF;
    if (version >= 2) {
        if (fscanf(f, "%d", &earned) != 1) { fclose(f); return false; }
        for (int i = 0; i < G_COUNT; i++)
            if (fscanf(f, "%d", &keep[i]) != 1) { fclose(f); return false; }
    }
    start(s, seed, version >= 4);      /* older valleys had no rivers */
    memset(s->b, 0, sizeof s->b);
    memset(s->road, 0, sizeof s->road);
    for (int i = 0; i < G_COUNT; i++)
        if (fscanf(f, "%f", &s->stock[i]) != 1) { fclose(f); return false; }
    int k, x, y, tier, res, level = 0, age = 0, big = 0, bk[MAX_B], bx[MAX_B], by[MAX_B], bl[MAX_B], ba[MAX_B];
    while (fscanf(f, "%d %d %d %d %d", &k, &x, &y, &tier, &res) == 5) {
        if (version >= 5 && fscanf(f, "%d %d", &level, &age) != 2) break;
        level = level < 0 ? 0 : level > 2 ? 2 : level;
        if (k == -1 && x >= 0 && y >= 0 && x < MW && y < MH) { lay(s, x, y); circle(s->seen, x, y, 3); continue; }
        if (k < 0 || k >= B_ROAD || x < 0 || y < 0 || x > MW - 2 || y > MH - 2 || tier < 0 || tier > 2) continue;
        if (sim_size((Kind)k) == 3) {
            if (big < MAX_B) { bk[big] = k; bx[big] = x; by[big] = y; bl[big] = level; ba[big] = age; big++; }
            continue;
        }
        Building *b = place(s, (Kind)k, x, y);
        if (b) { b->tier = tier; b->residents = res < 0 ? 0 : res > 10 ? 10 : res; b->level = level; b->age = (float)age; }
    }
    for (int i = 0; i < big; i++)
        if (settle(s, (Kind)bk[i], bx[i], by[i])) {
            for (int n = 0; n < MAX_B; n++)          /* place() took the first free slot */
                if (s->b[n].used && (int)s->b[n].kind == bk[i] && !s->b[n].level && !s->b[n].age) {
                    s->b[n].level = bl[i];
                    s->b[n].age = (float)ba[i];
                    break;
                }
        } else {                                            /* no room any more: refund */
            s->stock[G_WOOD] += DEF[bk[i]].wood;
            s->stock[G_STONE] += DEF[bk[i]].stone;
            shin += DEF[bk[i]].shinies;
        }
    fclose(f);
    s->shinies = shin;
    s->time = time;
    s->goal = goal < 0 ? 0 : goal;
    s->earned = earned;
    for (int i = 0; i < G_COUNT; i++) s->keep[i] = keep[i];
    network(s);
    s->residents = 4;
    for (int i = 0; i < MAX_B; i++)
        if (s->b[i].used && s->b[i].kind == B_BURROW) s->residents += s->b[i].residents;
    return true;
}
