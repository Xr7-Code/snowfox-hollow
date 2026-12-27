#ifndef ART_H
#define ART_H

#include <SDL.h>

enum {
    G_WOOD, G_STONE, G_FOOD, G_FLUFF, G_BLANKET,
    G_REMEDY, G_JUICE, G_CRYSTAL, G_LANTERN,
    G_COUNT
};

enum {
    B_DEN, B_BURROW, B_GATHERER, B_WOODCUTTER, B_MOUSER,
    B_QUARRY, B_STORE, B_LOOKOUT, B_HOWL, B_FLUFF,
    B_WEAVER, B_HERBALIST, B_PRESS, B_CRYSTALDIG, B_LANTERN,
    B_MARKET,
    B_COUNT
};

enum {
    SP_TREE0, SP_TREE1, SP_TREE2, SP_TREE3,
    SP_BUSH, SP_BERRY,
    SP_THISTLE_BARE, SP_THISTLE,
    SP_HERB_BARE, SP_HERB,
    SP_ROCK, SP_MOUNTAIN, SP_PEAK, SP_CRYSTAL,
    SP_TUFT, SP_FLOWER,
    SP_ROAD,
    SP_ROAD_END = SP_ROAD + 15,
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
void art_draw_road(int mask, int x, int y, int w, int h);

#endif
