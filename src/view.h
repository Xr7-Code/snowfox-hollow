#ifndef VIEW_H
#define VIEW_H
#include <SDL.h>
#include "input.h"
#include "sim.h"

typedef struct {
    int x, y;                /* cursor, in tiles          */
    float camx, camy;
    int sel;                 /* building kind, -1 = look  */
    bool panel;              /* market window open        */
    int row;                 /* selected good in there    */
    char note[64];
    float note_t;
    SDL_Rect area;           /* where the view was drawn  */
    int rot;                 /* camera turned by 90 deg steps */
    int zig;                 /* alternates straight moves */
    bool drag;               /* drawing a road from (ax, ay) */
    int ax, ay;
} Cursor;

/* world <-> turned camera: directions, points and the tiles of a footprint */
static inline void turn_vec(int r, float *x, float *y)
{
    float a = *x, b = *y;
    if ((r & 3) == 1) { *x = -b; *y = a; }
    else if ((r & 3) == 2) { *x = -a; *y = -b; }
    else if ((r & 3) == 3) { *x = b; *y = -a; }
}
static inline void turn_point(int r, float *x, float *y)
{
    float a = *x, b = *y;
    if ((r & 3) == 1) { *x = MH - b; *y = a; }
    else if ((r & 3) == 2) { *x = MW - a; *y = MH - b; }
    else if ((r & 3) == 3) { *x = b; *y = MW - a; }
}
/* top tile, as seen, of a footprint that starts at world tile (x, y) */
static inline void turn_tile(int r, int size, int x, int y, int *u, int *v)
{
    *u = (r & 3) == 1 ? MH - size - y : (r & 3) == 2 ? MW - size - x : (r & 3) == 3 ? y : x;
    *v = (r & 3) == 1 ? x : (r & 3) == 2 ? MH - size - y : (r & 3) == 3 ? MW - size - x : y;
}
static inline void unturn_tile(int r, int size, int u, int v, int *x, int *y)
{
    *x = (r & 3) == 1 ? v : (r & 3) == 2 ? MW - size - u : (r & 3) == 3 ? MW - size - v : u;
    *y = (r & 3) == 1 ? MH - size - u : (r & 3) == 2 ? MH - size - v : (r & 3) == 3 ? u : v;
}
/* the road a drag would lay: along the longer side first; returns its length */
static inline int road_line(int ax, int ay, int bx, int by, int i, int *x, int *y)
{
    int dx = bx - ax, dy = by - ay, lx = dx < 0 ? -dx : dx, ly = dy < 0 ? -dy : dy;
    int sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1;
    if (lx >= ly) {
        *x = ax + sx * (i < lx ? i : lx);
        *y = ay + sy * (i < lx ? 0 : i - lx);
    } else {
        *y = ay + sy * (i < ly ? i : ly);
        *x = ax + sx * (i < ly ? 0 : i - ly);
    }
    return lx + ly + 1;
}

void view_init(void);
void view_quit(void);
/* draws the whole game screen */
void view_draw(const Sim *s, Cursor *c, int n_players, float clock);
/* mouse position (logical) to tile; false if outside the view */
bool view_pick(const Cursor *c, int mx, int my, int *tx, int *ty);
#endif
