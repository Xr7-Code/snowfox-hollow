#ifndef ART_H
#define ART_H

#include <SDL.h>
#include "sim.h"

enum {
    SP_TREE0, SP_TREE1, SP_TREE2, SP_TREE3,
    SP_BUSH, SP_BERRY,
    SP_THISTLE_BARE, SP_THISTLE,
    SP_HERB_BARE, SP_HERB,
    SP_ROCK, SP_MOUNTAIN, SP_PEAK, SP_CRYSTAL,
    SP_TUFT, SP_FLOWER,
    SP_BRIDGE_U, SP_BRIDGE_V, SP_PUFF,
    SP_YARD2, SP_YARD3,          /* paving of grand homes, 2x2 and 3x3 */
    SP_COSY2, SP_COSY3, SP_GRAND2, SP_GRAND3,          /* decorations */
    SP_TILE,                 /* white ground diamond, tinted when drawn */
    SP_ICON,
    SP_ICON_END = SP_ICON + G_COUNT - 1,
    SP_COIN, SP_FOX, SP_NOROAD, SP_ALERT, SP_SLEEP,
    SP_BUILDING,
    SP_BUILDING_END = SP_BUILDING + B_COUNT - 1,
    SP_BURROW1, SP_BURROW2,
    SP_COUNT
};

void art_init(void);
void art_quit(void);
void art_tint(int s, int x, int y, int w, int h, SDL_Color c, int flip);
void art_draw(int s, int x, int y, int w, int h);
void art_size(int s, int *w, int *h);
void art_small(int s, int x, int y, int w, int h);
/* mask: bits 0..3 = N,E,S,W neighbours, bits 4..7 = NE,SE,SW,NW */
void art_draw_water(int mask, int x, int y, int w, int h, SDL_Color c);
void art_draw_road(int mask, int x, int y, int w, int h, SDL_Color c);

#endif
