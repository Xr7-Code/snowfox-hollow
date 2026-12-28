#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "fx.h"
#include "gfx.h"

#define PARTS 900
#define TEXTS 16
typedef struct { float ax, ay, x, y, vx, vy, g, life, max; char ch; SDL_Color c; } Part;
typedef struct { float x, y, rise, life; char s[24]; SDL_Color c; } Text;
static Part part[PARTS];
static Text text[TEXTS];
static int next_part, next_text;

void fx_clear(void) { memset(part, 0, sizeof part); memset(text, 0, sizeof text); }

void fx_spawn(float x, float y, float vx, float vy, float g, float life, char ch, SDL_Color c)
{
    part[next_part] = (Part){ x, y, 0, 0, vx, vy, g, life, life, ch, c };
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
    t->x = x; t->y = y; t->rise = 0; t->life = 1.3f; t->c = c;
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
        if (text[i].life > 0) { text[i].life -= dt; text[i].rise += dt * 1.2f; }
}

void fx_draw(void (*project)(float x, float y, int *sx, int *sy), int unit)
{
    int x, y;
    for (int i = 0; i < PARTS; i++) {
        Part *p = &part[i];
        if (p->life <= 0) continue;
        SDL_Color c = p->c;
        c.a = (Uint8)(c.a * fminf(1, p->life / p->max * 1.6f));
        project(p->ax, p->ay, &x, &y);
        gfx_glyph(x + (int)(p->x * unit) - unit / 2, y + (int)(p->y * unit) - unit / 2, unit, unit, p->ch, c);
    }
    for (int i = 0; i < TEXTS; i++) {
        Text *t = &text[i];
        if (t->life <= 0) continue;
        SDL_Color c = t->c;
        c.a = (Uint8)(255 * fminf(1, t->life * 2));
        project(t->x, t->y, &x, &y);
        gfx_text(x - (int)strlen(t->s) * CW / 2, y - (int)(t->rise * unit) - CH, t->s, c, 1);
    }
}
