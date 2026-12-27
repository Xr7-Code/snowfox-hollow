#ifndef SIM_H
#define SIM_H
#include <stdbool.h>

#define MW 192
#define MH 144
#define MAX_B 600
#define MAX_WALK 96
#define SEASON_LEN 100.0f

typedef enum { T_GRASS, T_FOREST, T_BERRY, T_THISTLE, T_HERB, T_ROCK,
               T_MOUNTAIN, T_PEAK, T_CRYSTAL, T_COUNT } Terrain;

typedef enum { G_WOOD, G_STONE, G_FOOD, G_FLUFF, G_BLANKET, G_REMEDY, G_JUICE,
               G_CRYSTAL, G_LANTERN, G_COUNT, G_NONE = -1 } Good;

typedef enum { B_DEN, B_BURROW, B_GATHERER, B_WOODCUTTER, B_MOUSER, B_QUARRY,
               B_STORE, B_LOOKOUT, B_HOWL, B_FLUFF, B_WEAVER, B_HERBALIST,
               B_PRESS, B_CRYSTALDIG, B_LANTERN, B_COUNT } Kind;

typedef struct {
    const char *name, *art[2], *help;
    int wood, stone, shinies;
    int unlock;              /* residents needed       */
    int claim, sight;        /* territory / view radius */
    Good out, in, in2;
    Terrain needs;           /* terrain it works on     */
    int reach, full;         /* radius and tiles for 100 % */
    float period;            /* seconds per unit        */
} Def;

extern const Def DEF[B_COUNT];
extern const char *const GOOD_NAME[G_COUNT];

typedef struct {
    bool used;
    Kind kind;
    int x, y;                /* top left of the 2x2 footprint */
    int tier, residents;     /* burrows only */
    float timer, mood;
    float eff;               /* 0..1, for the info line */
    int status;              /* ST_*                    */
} Building;

enum { ST_OK, ST_NO_LAND, ST_NO_INPUT, ST_FULL, ST_WINTER, ST_NO_WORKERS };

typedef struct { bool used; float x, y, tx, ty; int good; } Walker;

typedef struct {
    unsigned seed;
    unsigned char t[MH][MW];
    float height[MH][MW];
    bool claimed[MH][MW], seen[MH][MW];
    Building b[MAX_B];
    Walker w[MAX_WALK];
    float stock[G_COUNT], shinies, time;
    int residents, jobs, by_tier[3], goal;
    int start_x, start_y;
} Sim;

typedef enum { EV_NONE, EV_GOAL, EV_UPGRADE, EV_SEASON, EV_UNLOCK } Event;

void sim_new(Sim *s, unsigned seed);
void sim_step(Sim *s, float dt);
/* NULL if it can be built there, otherwise the reason */
const char *sim_check(const Sim *s, Kind k, int x, int y);
bool sim_build(Sim *s, Kind k, int x, int y);
bool sim_demolish(Sim *s, int x, int y);
int sim_at(const Sim *s, int x, int y);        /* building index or -1 */
int sim_yield_tiles(const Sim *s, Kind k, int x, int y);
int sim_cap(const Sim *s);
int sim_season(const Sim *s);                  /* 0 spring .. 3 winter */
bool sim_unlocked(const Sim *s, Kind k);
const char *sim_goal_text(const Sim *s);
Event sim_event(char *msg, int n);             /* queued messages */
bool sim_save(const Sim *s, const char *path);
bool sim_load(Sim *s, const char *path);
#endif
