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
    int px, py;              /* last tile, to paint roads */
    char note[64];
    float note_t;
    SDL_Rect area;           /* where the view was drawn  */
} Cursor;

void view_init(void);
void view_quit(void);
/* draws the whole game screen */
void view_draw(const Sim *s, Cursor *c, int n_players, float clock);
/* mouse position (logical) to tile; false if outside the view */
bool view_pick(const Cursor *c, int mx, int my, int *tx, int *ty);
#endif
