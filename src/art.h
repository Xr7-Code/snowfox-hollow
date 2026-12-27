/* Small pixel graphics, painted by code at start-up. No image files. */
#ifndef ART_H
#define ART_H
#include <SDL.h>
#include "sim.h"

typedef enum {
    SP_TREE0, SP_TREE1, SP_TREE2, SP_TREE3,        /* one per season */
    SP_BERRY, SP_BUSH, SP_THISTLE, SP_THISTLE_BARE, SP_HERB, SP_HERB_BARE,
    SP_ROCK, SP_MOUNTAIN, SP_PEAK, SP_CRYSTAL, SP_TUFT, SP_FLOWER,
    SP_ROAD,                                       /* + 16 neighbour shapes */
    SP_ICON = SP_ROAD + 16,                        /* + G_COUNT goods      */
    SP_COIN = SP_ICON + G_COUNT, SP_FOX, SP_NOROAD, SP_ALERT, SP_SLEEP,
    SP_BUILDING,                                   /* + B_COUNT            */
    SP_BURROW1 = SP_BUILDING + B_COUNT, SP_BURROW2,
    SP_COUNT
} Sprite;

void art_init(void);
void art_quit(void);
void art_draw(int sprite, int x, int y, int w, int h);
void art_tint(int sprite, int x, int y, int w, int h, SDL_Color c, int flip);
#endif
