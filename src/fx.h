/* particles, floating texts and soft light glows */
#ifndef FX_H
#define FX_H
#include <SDL.h>

void fx_clear(void);
void fx_update(float dt);
/* gravity > 0 falls, < 0 rises; positions in tiles */
void fx_spawn(float x, float y, float vx, float vy, float gravity, float life, char ch, SDL_Color c);
void fx_burst(float x, float y, int n, float speed, const char *chars, SDL_Color c);
void fx_text(float x, float y, const char *s, SDL_Color c);
/* project turns a tile position into screen pixels */
void fx_draw(void (*project)(float x, float y, int *sx, int *sy), int unit);
#endif
