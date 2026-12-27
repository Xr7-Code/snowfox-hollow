#ifndef GFX_H
#define GFX_H
#include <SDL.h>
#include <stdbool.h>

#define SCREEN_W 1280
#define SCREEN_H 720
#define CW 10
#define CH 20

extern SDL_Renderer *ren;
bool gfx_init(void);
void gfx_quit(void);
void gfx_glyph(int x, int y, int w, int h, char ch, SDL_Color c);
/* soft additive light */
void gfx_glow(int cx, int cy, int radius, SDL_Color c, float strength);
void gfx_char(int px, int py, char ch, SDL_Color c, int scale);
void gfx_text(int px, int py, const char *s, SDL_Color c, int scale);
void gfx_center(int py, const char *s, SDL_Color c, int scale);
void gfx_rect(int x, int y, int w, int h, SDL_Color c);
SDL_Color gfx_shade(SDL_Color c, float k);
#endif
