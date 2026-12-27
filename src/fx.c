#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "fx.h"
#include "gfx.h"

#define PARTS 900
#define TEXTS 16
typedef struct { float x, y, vx, vy, g, life, max; char ch; SDL_Color c; } Part;
typedef struct { float x, y, life; char s[24]; SDL_Color c; } Text;
static Part part[PARTS];
static Text text[TEXTS];
static int next_part, next_text;

void fx_clear(void) { memset(part, 0, sizeof part); memset(text, 0, sizeof text); }

void fx_spawn(float x, float y, float vx, float vy, float g, float life, char ch, SDL_Color c)
{
    part[next_part] = (Part){ x, y, vx, vy, g, life, life, ch, c };
    next_part = (next_part + 1) % PARTS;
}

void fx_burst(float x, float y, int n, float speed, const char *chars, SDL_Color c)
{
    int len = (int)strlen(chars);
    for (int i = 0; i < n; i++) {
        float a = i * 6.2831853f / n + (rand() % 100) / 200.0f;
        float v = speed * (0.4f + (rand() % 100) / 140.0f);
        fx_spawn(x, y, cosf(a) * v, sinf(a) * v, 6, 0.4f + (rand() % 100) / 160.0f,
                 chars[rand() % len], c);
    }
}

void fx_text(float x, float y, const char *s, SDL_Color c)
{
    Text *t = &text[next_text];
    next_text = (next_text + 1) % TEXTS;
    t->x = x; t->y = y; t->life = 1.3f; t->c = c;
    SDL_strlcpy(t->s, s, sizeof t->s);
}

void fx_update(float dt)
{
    for (int i = 0; i < PARTS; i++) {
        Part *p = &part[i];
        if (p->life <= 0) continue;
        p->life -= dt;
        p->vy += p->g * dt;
        p->vx *= 1 - 1.5f * dt;
        p->x += p->vx * dt;
        p->y += p->vy * dt;
    }
    for (int i = 0; i < TEXTS; i++)
        if (text[i].life > 0) { text[i].life -= dt; text[i].y -= dt * 1.2f; }
}

void fx_draw(float ox, float oy, int tile)
{
    for (int i = 0; i < PARTS; i++) {
        Part *p = &part[i];
        if (p->life <= 0) continue;
        SDL_Color c = p->c;
        c.a = (Uint8)(c.a * fminf(1, p->life / p->max * 1.6f));
        int w = tile / 2;
        gfx_glyph((int)((p->x - ox) * tile) - w / 2, (int)((p->y - oy) * tile) - tile / 2, w, tile, p->ch, c);
    }
    for (int i = 0; i < TEXTS; i++) {
        Text *t = &text[i];
        if (t->life <= 0) continue;
        SDL_Color c = t->c;
        c.a = (Uint8)(255 * fminf(1, t->life * 2));
        int x = (int)((t->x - ox) * tile) - (int)strlen(t->s) * CW / 2;
        gfx_text(x, (int)((t->y - oy) * tile) - CH, t->s, c, 1);
    }
}
