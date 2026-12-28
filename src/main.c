/* Fox Hollow - build a fox civilisation among mountains and valleys. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "audio.h"
#include "fx.h"
#include "gfx.h"
#include "input.h"
#include "logo.h"
#include "sim.h"
#include "view.h"

#define FADE 0.9f
#define LOGO_TIME 7.5f
#define CREDITS_TIME 6.0f

typedef enum { ST_LOGO, ST_CREDITS, ST_MENU, ST_HELP, ST_PLAY, ST_PAUSE } State;
enum { START_NONE, START_NEW, START_LOAD };

static State state = ST_LOGO, next_state;
static float state_t, trans = -1.0f, clock_s, banner_t, autosave_t;
static char banner[96];
static int menu_sel, n_players = 2, fullscreen = 1, music_vol = 7, sound_vol = 8, speed = 1;
static int start_mode;
static bool running = true, loaded, has_save, confirm_new;
static Sim sim;
static Cursor cur[MAX_PLAYERS];

static const SDL_Color WHITE = { 229, 233, 240, 255 }, DIM = { 120, 128, 145, 255 },
                       ACCENT = { 155, 89, 182, 255 }, ICE = { 136, 192, 208, 255 },
                       ORANGE = { 232, 140, 60, 255 }, GOLD = { 255, 215, 90, 255 };
static const char *save_path(void)
{
    static char path[512];
    const char *data = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    char dir[480];
    if (data && *data) snprintf(dir, sizeof dir, "%s", data);
    else {
        snprintf(dir, sizeof dir, "%s/.local", home ? home : "/tmp");
        mkdir(dir, 0755);
        snprintf(dir, sizeof dir, "%s/.local/share", home ? home : "/tmp");
    }
    mkdir(dir, 0755);
    snprintf(path, sizeof path, "%s/snowfox-hollow.cfg", dir);
    return path;
}

static void draw_snow(void)
{
    for (int i = 0; i < 140; i++) {
        float speed = 18 + (i % 7) * 9;
        int x = (int)(fmodf(i * 193.7f + sinf(clock_s * 0.6f + i) * 24 + 1280, 1280));
        int y = (int)fmodf(i * 87.3f + clock_s * speed, 740) - 20;
        gfx_char(x, y, i % 5 == 0 ? '*' : '.', gfx_shade(WHITE, 0.15f + (i % 7) * 0.07f), 1);
    }
}

static float ramp(float t, float in, float hold_end, float out)
{
    float a = fminf(t / in, 1);
    if (t > hold_end) a = 1 - (t - hold_end) / out;
    return fmaxf(0, fminf(a, 1));
}

static void draw_logo(void)
{
    int rows = (int)(sizeof LOGO / sizeof *LOGO);
    float a = ramp(state_t, 1.5f, LOGO_TIME - 1.5f, 1.5f);
    draw_snow();
    gfx_glow(SCREEN_W / 2, 310, 420, ORANGE, 0.14f * a);
    for (int r = 0; r < rows; r++) {
        float reveal = fmaxf(0, fminf(1, state_t * 0.9f - r * 0.1f));
        gfx_text((SCREEN_W - 80 * CW) / 2, 140 + r * CH, LOGO[r], gfx_shade(ORANGE, a * reveal), 1);
    }
    float late = fmaxf(0, fminf(1, state_t - 2.2f));
    gfx_center(140 + rows * CH + 40, "S N O W F O X   O S", gfx_shade(WHITE, a * late), 2);
    gfx_center(680, "press any button to skip", gfx_shade(DIM, a * 0.5f), 1);
}

static void draw_credits(void)
{
    float a = ramp(state_t, 1.4f, CREDITS_TIME - 1.3f, 1.3f);
    draw_snow();
    gfx_glow(SCREEN_W / 2, 350, 380, ACCENT, 0.18f * a);
    gfx_center(270, "a game by", gfx_shade(DIM, a), 1);
    gfx_center(315, "Alexander Valentin Ludwig", gfx_shade(WHITE, a * fmaxf(0, fminf(1, state_t - 0.6f))), 2);
    gfx_center(375, "Xr7-Code", gfx_shade(ACCENT, a * fmaxf(0, fminf(1, state_t - 1.4f))), 2);
}

static const char *world_path(void)
{
    static char p[560];
    snprintf(p, sizeof p, "%s", save_path());
    char *dot = strrchr(p, '.');
    if (dot) snprintf(dot, sizeof p - (size_t)(dot - p), ".world");
    return p;
}

static void config_load(void)
{
    FILE *f = fopen(save_path(), "r");
    if (f) {
        int p, full, m, s;
        if (fscanf(f, "%d %d %d %d", &p, &full, &m, &s) == 4) {
            n_players = SDL_clamp(p, 1, MAX_PLAYERS);
            fullscreen = full != 0;
            music_vol = SDL_clamp(m, 0, 10);
            sound_vol = SDL_clamp(s, 0, 10);
        }
        fclose(f);
    }
    FILE *w = fopen(world_path(), "r");
    has_save = w != NULL;
    if (w) fclose(w);
}

static void config_store(void)
{
    FILE *f = fopen(save_path(), "w");
    if (!f) return;
    fprintf(f, "%d %d %d %d\n", n_players, fullscreen, music_vol, sound_vol);
    fclose(f);
}

static void world_store(void)
{
    if (loaded && sim_save(&sim, world_path())) has_save = true;
}

static void say(const char *msg) { snprintf(banner, sizeof banner, "%s", msg); banner_t = 4; }

static void apply_fullscreen(void)
{
    SDL_SetWindowFullscreen(SDL_RenderGetWindow(ren), fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

static void go(State st)
{
    if (trans >= 0) return;
    next_state = st;
    trans = 0;
}

static void enter_world(void)
{
    if (start_mode == START_NEW || !sim_load(&sim, world_path())) {
        sim_new(&sim, (unsigned)time(NULL));
        say("A new hollow. Welcome, little foxes.");
    } else
        say("Welcome home");
    loaded = true;
    speed = 1;
    autosave_t = 0;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        cur[i] = (Cursor){ .x = sim.start_x - 3 + i * 3, .y = sim.start_y + 3, .sel = -1 };
        cur[i].camx = (float)cur[i].x;
        cur[i].camy = (float)cur[i].y;
    }
    fx_clear();
    world_store();
}

static const int BUILD_ORDER[] = {
    B_ROAD, B_BURROW, B_WOODCUTTER, B_GATHERER, B_MOUSER, B_QUARRY, B_MARKET, B_STORE, B_LOOKOUT,
    B_HOWL, B_FLUFF, B_WEAVER, B_HERBALIST, B_PRESS, B_CRYSTALDIG, B_LANTERN };
#define BUILD_COUNT ((int)(sizeof BUILD_ORDER / sizeof BUILD_ORDER[0]))

static void note(Cursor *c, const char *msg)
{
    snprintf(c->note, sizeof c->note, "%s", msg);
    c->note_t = 2.0f;
}

static void cycle(Cursor *c, int dir)
{
    int at = 0;                              /* 0 = look mode */
    for (int i = 0; i < BUILD_COUNT; i++)
        if (c->sel == BUILD_ORDER[i]) at = i + 1;
    do
        at = (at + dir + BUILD_COUNT + 1) % (BUILD_COUNT + 1);
    while (at && !sim_unlocked(&sim, (Kind)BUILD_ORDER[at - 1]));
    c->sel = at ? BUILD_ORDER[at - 1] : -1;
    c->note_t = 0;
    audio_sfx(SFX_MOVE, 0);
}

static void sparkle(int x, int y, SDL_Color c, const char *chars, int n)
{
    fx_burst(x + 1.0f, y + 1.0f, n, 7, chars, c);
}

static const char *shiny_text(int money)
{
    static char t[24];
    snprintf(t, sizeof t, "+%d shinies", money);
    return t;
}

/* a road tile, quietly: used when painting with the button held */
static void pave(int x, int y)
{
    if (sim_build(&sim, B_ROAD, x, y)) {
        audio_sfx(SFX_LAND, 0);
        fx_burst(x + 0.5f, y + 0.5f, 5, 3, ".'", (SDL_Color){ 220, 180, 130, 255 });
    }
}

static void market_turn(Cursor *c, const Act *a)
{
    if (a->dy) { c->row = (c->row + G_COUNT + a->dy) % G_COUNT; audio_sfx(SFX_MOVE, 0); }
    if (a->dx) {                              /* off, 0, 10, 20 ... 200 */
        int k = sim.keep[c->row];
        k = a->dx > 0 ? (k == KEEP_OFF ? 0 : k + 10) : (k == 0 ? KEEP_OFF : k == KEEP_OFF ? KEEP_OFF : k - 10);
        sim.keep[c->row] = k > 200 ? 200 : k;
        audio_sfx(SFX_MOVE, 0);
    }
    if (a->place) {
        int money = sim_sell(&sim, (Good)c->row, 10);
        if (money) { audio_sfx(SFX_CRYSTAL, 4); fx_text(c->x + 1.0f, (float)c->y, shiny_text(money), (SDL_Color){ 255, 215, 90, 255 }); }
        else audio_sfx(SFX_HURT, 0);
    }
    if (a->cancel || a->prev || a->next) { c->panel = false; audio_sfx(SFX_MOVE, 0); }
}

static void player_turn(int i, float dt, const Mouse *mouse)
{
    Cursor *c = &cur[i];
    Act a;
    input_player(i, n_players, dt, &a);
    c->note_t -= dt;
    if (c->panel) {
        if (!sim_has_market(&sim)) c->panel = false;
        market_turn(c, &a);
        return;
    }
    int size = c->sel >= 0 ? sim_size((Kind)c->sel) : 1;
    if (a.turn) {
        c->rot = (c->rot + a.turn + 4) & 3;
        c->camx = (float)c->x;
        c->camy = (float)c->y;
        audio_sfx(SFX_MOVE, 0);
    }
    if (a.dx || a.dy) {                     /* along the grid, as the view is turned */
        float du = (float)a.dx, dv = (float)a.dy;
        turn_vec(4 - c->rot, &du, &dv);
        c->x = SDL_clamp(c->x + (int)du, 0, MW - size);
        c->y = SDL_clamp(c->y + (int)dv, 0, MH - size);
    }
    if (i == 0 && mouse->moved) {
        int tx, ty;
        if (view_pick(c, mouse->x, mouse->y, &tx, &ty)) { c->x = tx; c->y = ty; }
    }
    if (a.prev) cycle(c, -1);
    if (a.next) cycle(c, 1);
    if (a.cancel) {
        if (c->drag) c->drag = false;            /* first only drop the line */
        else c->sel = -1;
        audio_sfx(SFX_MOVE, 0);
    }
    if (a.home) { c->x = sim.start_x; c->y = sim.start_y + 2; }
    if (c->sel != B_ROAD) c->drag = false;

    if (c->sel == B_ROAD) {
        if (a.place && !c->drag) {               /* press: start of the road */
            c->drag = true;
            c->ax = c->x;
            c->ay = c->y;
        }
        if (c->drag && !a.hold) {                /* release: build it */
            int x, y, len = road_line(c->ax, c->ay, c->x, c->y, 0, &x, &y);
            const char *why = len == 1 ? sim_check(&sim, B_ROAD, x, y) : NULL;
            if (why) note(c, why);
            for (int k = 0; k < len; k++) {
                road_line(c->ax, c->ay, c->x, c->y, k, &x, &y);
                pave(x, y);
            }
            c->drag = false;
        }
    } else if (a.place) {
        int at = sim_at(&sim, c->x, c->y);
        if (c->sel < 0) {
            if (at >= 0 && sim.b[at].kind == B_MARKET) {
                if (sim.b[at].linked) c->panel = true;
                else note(c, "the market needs a road first");
            } else note(c, "pick a building first: LB/RB or Q/E");
        } else {
            const char *why = sim_check(&sim, (Kind)c->sel, c->x, c->y);
            if (!why && sim_build(&sim, (Kind)c->sel, c->x, c->y)) {
                audio_sfx(SFX_LAND, 0);
                audio_sfx(SFX_CRYSTAL, c->sel % 8);
                sparkle(c->x, c->y, GOLD, "*+.'", 22);
                if (DEF[c->sel].claim) fx_text(c->x + 1.0f, (float)c->y, "new land!", GOLD);
                if (c->sel != B_LOOKOUT && !sim.b[sim_at(&sim, c->x, c->y)].linked)
                    note(c, "now connect it with a road!");
            } else {
                note(c, why ? why : "no room for more buildings");
                audio_sfx(SFX_HURT, 0);
            }
        }
    }
    if (a.demolish) {
        int x = c->x, y = c->y;
        if (sim_demolish(&sim, x, y)) {
            audio_sfx(SFX_SHADE, 0);
            sparkle(x - 1, y - 1, DIM, "x:.", 12);
        } else
            note(c, "nothing to remove here");
    }
    /* the camera follows once the cursor leaves the middle (isometric pixels) */
    float mx = (n_players == 1 ? 440.0f : 180.0f), my = (n_players <= 2 ? 200.0f : 80.0f);
    float du = c->x - c->camx, dv = c->y - c->camy;
    turn_vec(c->rot, &du, &dv);
    float sx = (du - dv) * 20, sy = (du + dv) * 10;
    float ex = sx > mx ? sx - mx : sx < -mx ? sx + mx : 0, ey = sy > my ? sy - my : sy < -my ? sy + my : 0;
    du = (ex / 20 + ey / 10) / 2;
    dv = (ey / 10 - ex / 20) / 2;
    turn_vec(4 - c->rot, &du, &dv);
    c->camx += du * fminf(1, dt * 10);
    c->camy += dv * fminf(1, dt * 10);
}

static void play(float dt, const Mouse *mouse)
{
    for (int i = 0; i < n_players; i++) player_turn(i, dt, mouse);
    for (int i = 0; i < speed; i++) sim_step(&sim, dt);
    char msg[96];
    Event e;
    while ((e = sim_event(msg, sizeof msg)) != EV_NONE) {
        say(msg);
        audio_sfx(e == EV_GOAL ? SFX_STAR : e == EV_SEASON ? SFX_SELECT : SFX_GATE, 0);
        if (e == EV_GOAL) {
            for (int i = 0; i < n_players; i++)
                fx_burst((float)cur[i].x, (float)cur[i].y, 30, 10, "*+.", GOLD);
            if (sim.goal >= SIM_GOALS) say("THE GREAT HOWL! Your hollow is a legend.");
        }
    }
    audio_track(1 + sim_season(&sim));
    fx_update(dt);
    banner_t -= dt;
    autosave_t += dt;
    if (autosave_t > 45) { autosave_t = 0; world_store(); }
}

/* ── menus ─────────────────────────────────────────────────── */
static void draw_items(const char (*items)[48], int n, int y, int gap)
{
    for (int i = 0; i < n; i++) {
        char line[64];
        snprintf(line, sizeof line, i == menu_sel ? ">  %s  <" : "%s", items[i]);
        if (i == menu_sel) gfx_glow(SCREEN_W / 2, y + i * gap + 16, 150, ICE, 0.16f);
        gfx_center(y + i * gap, line, i == menu_sel ? WHITE : DIM, i == menu_sel ? 2 : 1);
    }
}

#define MENU_ITEMS 8
static void draw_menu(void)
{
    draw_snow();
    static const char *title[] = {
        " _____ _____  __  _   _  ___  _     _     _____        __",
        "|  ___/ _ \\ \\/ / | | | |/ _ \\| |   | |   / _ \\ \\      / /",
        "| |_ | | | \\  /  | |_| | | | | |   | |  | | | \\ \\ /\\ / / ",
        "|  _|| |_| /  \\  |  _  | |_| | |___| |__| |_| |\\ V  V /  ",
        "|_|   \\___/_/\\_\\ |_| |_|\\___/|_____|_____\\___/  \\_/\\_/   " };
    for (int i = 0; i < 5; i++)
        gfx_text((SCREEN_W - 58 * CW) / 2, 50 + i * CH, title[i],
                 gfx_shade(ORANGE, 0.82f + 0.18f * sinf(clock_s * 1.5f + i * 0.5f)), 1);
    gfx_center(175, "    /\\            /\\       /\\          ", DIM, 2);
    gfx_center(210, "  /    \\  /\\    /    \\   /    \\   /\\   ", DIM, 2);
    bool blink = fmodf(clock_s, 4.0f) > 3.85f;
    gfx_center(248, "/\\_/\\", ORANGE, 1);
    gfx_center(266, blink ? "( -.- )" : "( o.o )", ORANGE, 1);
    gfx_center(284, "> ^ <", ORANGE, 1);
    gfx_center(302, "%&*   /^^\\   =====[()]=====   /\\   *&%", DIM, 1);
    char items[MENU_ITEMS][48];
    snprintf(items[0], sizeof items[0], "%s", has_save ? "Continue" : "Continue  (no save yet)");
    snprintf(items[1], sizeof items[1], "%s", confirm_new ? "Really? Old hollow is lost" : "New Hollow");
    snprintf(items[2], sizeof items[2], "Players  < %d >", n_players);
    snprintf(items[3], sizeof items[3], "Music  < %d >", music_vol);
    snprintf(items[4], sizeof items[4], "Sound  < %d >", sound_vol);
    snprintf(items[5], sizeof items[5], "Fullscreen  %s", fullscreen ? "on" : "off");
    snprintf(items[6], sizeof items[6], "How to Play");
    snprintf(items[7], sizeof items[7], "Quit");
    draw_items((const char (*)[48])items, MENU_ITEMS, 340, 38);
    char info[64];
    snprintf(info, sizeof info, "controllers: %d", input_pad_count());
    gfx_center(680, info, DIM, 1);
}

static void draw_help(void)
{
    static const char *line[] = {
        "Grow a hollow of 200 foxes among mountains and valleys.",
        "",
        "Build ROADS from the Great Den: without a road nothing is delivered.",
        "Burrows bring foxes. Foxes need FOOD (berries, mice) and staff your buildings.",
        "Berry farms grow food. Woodcutters need forest, stone diggers a mountain.",
        "Roads over a river become bridges. Hold Build and move to draw a road.",
        "Market: look at it and press Build to choose what to sell.",
        "Store Hollows claim new land. Lookouts reveal the wild.",
        "Winter: bushes and herbs sleep, so keep a stock and mousers.",
        "A full burrow near a Howling Rock, with blankets, becomes SETTLERS.",
        "Settlers with remedy, juice and lanterns become ELDERS.",
        "Every further building of a kind costs more. Old, supplied homes grow finer.",
        "",
                "Up moves along the grid to the upper right, right to the lower right.",
        "              Controller      Keyboard 1     Keyboard 2     Mouse (P1)",
        "Turn view     R-stick/Select  F / G          ; / '",
        "Cursor        stick / d-pad   W A S D        arrows         move",
        "Build         A (drag: road)  Space          R-Ctrl         left",
        "Choose        LB / RB         Q / E          , / .          wheel",
        "Look mode     B               C              -              right",
        "Remove        X               X              R-Shift        middle",
        "Go home       Y               R              Backspace",
        "Pause         Start           Esc            Esc" };
    draw_snow();
    gfx_center(60, "HOW TO PLAY", ICE, 3);
    for (int i = 0; i < (int)(sizeof line / sizeof *line); i++)
        gfx_text(200, 104 + i * 26, line[i], strstr(line[i], "Keyboard 1") ? GOLD : WHITE, 1);
    gfx_center(670, "press any button", DIM, 1);
}

static bool adjust(const Menu *m, int *value)
{
    int d = m->right - m->left;
    if (!d) return false;
    *value = SDL_clamp(*value + d, 0, 10);
    audio_volume(music_vol, sound_vol);
    audio_sfx(SFX_MOVE, 0);
    config_store();
    return true;
}

static void update_menu(const Menu *m)
{
    if (m->up) menu_sel = (menu_sel + MENU_ITEMS - 1) % MENU_ITEMS;
    if (m->down) menu_sel = (menu_sel + 1) % MENU_ITEMS;
    if (m->up || m->down) { audio_sfx(SFX_MOVE, 0); confirm_new = false; }
    if (menu_sel == 2 && (m->left || m->right || m->ok)) {
        n_players = m->left ? (n_players > 1 ? n_players - 1 : MAX_PLAYERS) : n_players % MAX_PLAYERS + 1;
        audio_sfx(SFX_MOVE, 0);
        config_store();
        return;
    }
    if (menu_sel == 3) adjust(m, &music_vol);
    if (menu_sel == 4) adjust(m, &sound_vol);
    if (!m->ok) return;
    audio_sfx(SFX_SELECT, 0);
    if (menu_sel == 0 && has_save) { start_mode = START_LOAD; go(ST_PLAY); }
    if (menu_sel == 1) {
        if (has_save && !confirm_new) confirm_new = true;
        else { confirm_new = false; start_mode = START_NEW; go(ST_PLAY); }
    }
    if (menu_sel == 5) { fullscreen = !fullscreen; apply_fullscreen(); config_store(); }
    if (menu_sel == 6) state = ST_HELP;
    if (menu_sel == 7) running = false;
}

#define PAUSE_ITEMS 5
static void draw_pause(void)
{
    char items[PAUSE_ITEMS][48];
    snprintf(items[0], sizeof items[0], "Resume");
    snprintf(items[1], sizeof items[1], "Game speed  < %dx >", speed);
    snprintf(items[2], sizeof items[2], "Music  < %d >", music_vol);
    snprintf(items[3], sizeof items[3], "Sound  < %d >", sound_vol);
    snprintf(items[4], sizeof items[4], "Save and Main Menu");
    gfx_rect(0, 0, SCREEN_W, SCREEN_H, (SDL_Color){ 0, 0, 0, 195 });
    gfx_center(190, "PAUSED", ICE, 3);
    draw_items((const char (*)[48])items, PAUSE_ITEMS, 300, 48);
}

static void update_pause(const Menu *m)
{
    if (m->up) menu_sel = (menu_sel + PAUSE_ITEMS - 1) % PAUSE_ITEMS;
    if (m->down) menu_sel = (menu_sel + 1) % PAUSE_ITEMS;
    if (m->up || m->down) audio_sfx(SFX_MOVE, 0);
    if (menu_sel == 1 && (m->left || m->right || m->ok))
        speed = m->left ? (speed > 1 ? speed - 1 : 3) : speed % 3 + 1;
    if (menu_sel == 2) adjust(m, &music_vol);
    if (menu_sel == 3) adjust(m, &sound_vol);
    if (m->back || (m->ok && menu_sel == 0)) state = ST_PLAY;
    else if (m->ok && menu_sel == 4 && trans < 0) { world_store(); menu_sel = 0; go(ST_MENU); }
}

static void draw_transition(void)
{
    if (trans < 0) return;
    float cover = trans < FADE / 2 ? trans / (FADE / 2) : (FADE - trans) / (FADE / 2);
    static const char flakes[] = "*.+:'";
    for (int y = 0; y < SCREEN_H / CH; y++)
        for (int x = 0; x < SCREEN_W / (CW * 2); x++) {
            unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u;
            h = (h ^ (h >> 13)) * 1274126177u;
            float th = (h % 1000) / 1000.0f * 0.6f;
            if (cover > th) {
                Uint8 a = (Uint8)(255 * fminf(1, (cover - th) / 0.35f));
                gfx_rect(x * CW * 2, y * CH, CW * 2, CH, (SDL_Color){ 6, 7, 12, a });
                if (cover - th < 0.3f) gfx_char(x * CW * 2 + 5, y * CH, flakes[h % 5], WHITE, 1);
            }
        }
}

static void frame(const Menu *m, const Mouse *mouse, float dt)
{
    clock_s += dt;
    state_t += dt;
    if (trans >= 0) {
        float before = trans;
        trans += dt;
        if (before < FADE / 2 && trans >= FADE / 2) {
            if (next_state == ST_PLAY) enter_world();
            if (next_state == ST_MENU) audio_track(0);
            state = next_state;
            state_t = 0;
        }
        if (trans >= FADE) trans = -1;
    }
    switch (state) {
    case ST_LOGO:
        if ((m->any && state_t > 0.3f) || state_t > LOGO_TIME) { state = ST_CREDITS; state_t = 0; }
        break;
    case ST_CREDITS:
        if ((m->any && state_t > 0.3f) || state_t > CREDITS_TIME) go(ST_MENU);
        break;
    case ST_MENU:
        if (trans < 0) update_menu(m);
        break;
    case ST_HELP:
        if (m->any) state = ST_MENU;
        break;
    case ST_PLAY:
        if (m->pause && trans < 0) { state = ST_PAUSE; menu_sel = 0; }
        else if (trans < 0) play(dt, mouse);
        break;
    case ST_PAUSE:
        update_pause(m);
        break;
    }

    SDL_SetRenderDrawColor(ren, 6, 7, 12, 255);
    SDL_RenderClear(ren);
    if (state == ST_LOGO) draw_logo();
    else if (state == ST_CREDITS) draw_credits();
    else if (state == ST_MENU) draw_menu();
    else if (state == ST_HELP) draw_help();
    else {
        view_draw(&sim, cur, n_players, clock_s);
        if (banner_t > 0 && state == ST_PLAY) {
            SDL_Color c = WHITE;
            c.a = (Uint8)(255 * fminf(1, banner_t));
            int w = (int)strlen(banner) * CW * 2 + 40;
            gfx_rect((SCREEN_W - w) / 2, 170, w, 56, (SDL_Color){ 10, 8, 18, (Uint8)(c.a * 0.8f) });
            gfx_center(178, banner, c, 2);
        }
        if (state == ST_PAUSE) draw_pause();
    }
    draw_transition();
}

/* render fixed scenes to BMP files (used for testing without a display) */
static int screenshots(const char *dir)
{
    static const struct { int players, season; const char *name; } shot[] = {
        { 1, 0, "one" }, { 2, 2, "two" }, { 4, 3, "four" }, { 3, 1, "three" }, { 0, 0, "menu" } };
    Menu none = { 0 };
    Mouse still = { 0 };
    for (int i = 0; i < 5; i++) {
        n_players = shot[i].players ? shot[i].players : 2;
        start_mode = START_NEW;
        enter_world();
        int sx = sim.start_x, sy = sim.start_y, placed = 0;
        sim.stock[G_WOOD] = 200;
        sim.stock[G_STONE] = 100;
        static const Kind want[] = { B_WOODCUTTER, B_GATHERER, B_BURROW, B_BURROW, B_BURROW, B_MOUSER, B_QUARRY };
        for (int w = 0; w < 7; w++)
            for (int r = 3; r < 13 && placed == w; r++)
                for (int y = sy - r; y <= sy + r && placed == w; y += 2)
                    for (int x = sx - r; x <= sx + r && placed == w; x += 3)
                        if (sim_build(&sim, want[w], x, y)) placed++;
        for (int x = sx - 10; x <= sx + 11; x++) sim_build(&sim, B_ROAD, x, sy + 2);
        for (int y = sy - 8; y <= sy + 9; y++) { sim_build(&sim, B_ROAD, sx - 3, y); sim_build(&sim, B_ROAD, sx + 4, y); }
        for (int w = 0; w < 1; w++)
            for (int y = sy + 3; y < sy + 9; y += 1)
                for (int x = sx - 2; x < sx + 4; x++)
                    if (!sim_has_market(&sim)) sim_build(&sim, B_MARKET, x, y);
        sim.time = SEASON_LEN * shot[i].season + 5;
        for (int k = 0; k < 40; k++) sim_step(&sim, 0.25f);
        for (int p = 0; p < 4; p++) cur[p].sel = p == 0 ? B_GATHERER : -1;
        if (shot[i].players == 2) { cur[1].panel = true; sim.keep[G_WOOD] = 50; }
        state = shot[i].players ? ST_PLAY : ST_MENU;
        banner_t = 0;
        trans = -1;
        frame(&none, &still, 0.001f);
        SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, SCREEN_W, SCREEN_H, 32, SDL_PIXELFORMAT_ARGB8888);
        char path[512];
        snprintf(path, sizeof path, "%s/%s.bmp", dir, shot[i].name);
        if (!s || SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch) ||
            SDL_SaveBMP(s, path)) return 1;
        SDL_FreeSurface(s);
    }
    loaded = false;
    return 0;
}

/* check worlds are playable and saving works */
static int selftest(void)
{
    int bad = 0;
    static Sim copy;
    for (unsigned seed = 1; seed <= 20; seed++) {
        sim_new(&sim, seed * 7919u);
        int have[T_COUNT] = { 0 };
        for (int y = sim.start_y - 30; y <= sim.start_y + 30; y++)
            for (int x = sim.start_x - 30; x <= sim.start_x + 30; x++)
                if (x >= 0 && y >= 0 && x < MW && y < MH) have[sim.t[y][x]]++;
        for (int t = 0; t < T_COUNT; t++)
            if (!have[t] && (t == T_FOREST || t == T_MOUNTAIN || t == T_THISTLE || t == T_WATER)) { printf("seed %u: terrain %d missing near start\n", seed, t); bad++; }
    }
    for (unsigned seed = 1; seed <= 20; seed++) {        /* a quarry fits somewhere at home */
        sim_new(&sim, seed * 7919u);
        sim.stock[G_WOOD] = 50;
        int spot = 0;
        for (int y = sim.start_y - 14; y <= sim.start_y + 14; y++)
            for (int x = sim.start_x - 14; x <= sim.start_x + 14; x++)
                spot |= !sim_check(&sim, B_QUARRY, x, y);
        if (!spot) { printf("seed %u: no place for a stone digger\n", seed); bad++; }
    }
    sim_new(&sim, 42);
    int sx = sim.start_x, sy = sim.start_y;
    sim.stock[G_WOOD] = 60;
    if (!sim_build(&sim, B_BURROW, sx + 6, sy)) { puts("cannot build"); bad++; }
    int at = sim_at(&sim, sx + 6, sy);
    if (sim.b[at].linked) { puts("linked without road"); bad++; }
    for (int x = sx + 4; x <= sx + 6; x++) sim_build(&sim, B_ROAD, x, sy + 2);
    if (!sim.b[at].linked) { puts("road does not link"); bad++; }
    sim_demolish(&sim, sx + 4, sy + 2);
    if (sim.b[at].linked) { puts("broken road still links"); bad++; }
    if (sim_sell(&sim, G_WOOD, 5)) { puts("sold without market"); bad++; }
    const char *tmp = "/tmp/hollow-selftest.world";
    sim_new(&sim, 42);
    sim.stock[G_WOOD] = 77;
    if (!sim_build(&sim, B_BURROW, sim.start_x + 3, sim.start_y)) { puts("cannot build"); bad++; }
    if (!sim_save(&sim, tmp) || !sim_load(&copy, tmp) || copy.residents != 6 ||
        (int)copy.stock[G_WOOD] != 67 || sim_at(&copy, sim.start_x + 3, sim.start_y) < 0 ||
        !copy.road[sim.start_y + 2][sim.start_x]) { puts("save/load broken"); bad++; }
    int house = sim_at(&sim, sim.start_x + 3, sim.start_y);
    sim.b[house].level = 2;
    sim.b[house].age = 33;
    if (!sim_save(&sim, tmp) || !sim_load(&copy, tmp) ||
        copy.b[sim_at(&copy, sim.start_x + 3, sim.start_y)].level != 2) { puts("level not saved"); bad++; }
    int w1, w2, st, sh;
    sim_cost(&sim, B_BURROW, &w2, &st, &sh);
    sim.b[house].used = false;
    sim_cost(&sim, B_BURROW, &w1, &st, &sh);
    if (w2 <= w1) { puts("price does not rise"); bad++; }
    remove(tmp);
    FILE *old = fopen(tmp, "w");                 /* 0.3 save: 2x2 market beside a burrow */
    if (old) {
        sim_new(&sim, 42);
        int x = sim.start_x, y = sim.start_y;
        fprintf(old, "HOLLOW2 42 100 0 0 0\n-1 -1 -1 -1 -1 -1 -1 -1 -1\n50 0 0 0 0 0 0 0 0\n"
                     "0 %d %d 0 0\n15 %d %d 0 0\n1 %d %d 0 3\n", x, y, x - 3, y, x - 3, y + 2);
        fclose(old);
        int markets = 0, clash = 0;
        if (!sim_load(&copy, tmp)) { puts("old save does not load"); bad++; }
        for (int i = 0; i < MAX_B; i++)
            if (copy.b[i].used && copy.b[i].kind == B_MARKET) {
                markets++;
                for (int n = 0; n < 9; n++)
                    clash += sim_at(&copy, copy.b[i].x + n % 3, copy.b[i].y + n / 3) != i;
            }
        if (markets != 1 || clash) { puts("old market not moved properly"); bad++; }
    }
    remove(tmp);
    printf("selftest: %d problems\n", bad);
    return bad != 0;
}

int main(int argc, char **argv)
{
    bool windowed = false;
    if (argc > 1 && !strcmp(argv[1], "--selftest")) return selftest();
    if (argc > 1 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) {
        puts("usage: snowfox-hollow [--windowed | --fullscreen | --selftest | --help]");
        return 0;
    }
    if (!gfx_init()) return 1;
    view_init();
    SDL_ShowCursor(SDL_ENABLE);
    if (argc > 2 && !strcmp(argv[1], "--screenshots")) {
        int rc = screenshots(argv[2]);
        view_quit();
        gfx_quit();
        return rc;
    }
    config_load();
    if (argc > 1 && !strcmp(argv[1], "--windowed")) windowed = true;
    if (argc > 1 && !strcmp(argv[1], "--fullscreen")) fullscreen = 1;
    if (!windowed) apply_fullscreen();
    audio_init();
    audio_volume(music_vol, sound_vol);
    Uint64 last = SDL_GetPerformanceCounter();
    while (running) {
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)(now - last) / (float)SDL_GetPerformanceFrequency();
        last = now;
        if (dt > 0.05f) dt = 0.05f;
        Menu m;
        Mouse mouse;
        input_poll(&m, &mouse);
        if (m.quit) running = false;
        frame(&m, &mouse, dt);
        SDL_RenderPresent(ren);
        if (dt < 0.004f) SDL_Delay(4);
    }
    world_store();
    config_store();
    audio_quit();
    input_close();
    view_quit();
    gfx_quit();
    return 0;
}
