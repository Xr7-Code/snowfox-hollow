/* Controllers (hot-plug), two keyboard layouts and the mouse for player 1. */
#include <stdlib.h>
#include <string.h>
#include "input.h"

enum { A_PLACE, A_CANCEL, A_PREV, A_NEXT, A_DEMOLISH, A_HOME, A_LEFT, A_RIGHT, A_COUNT };

static SDL_GameController *pad[MAX_PLAYERS];
static bool key_hit[2][A_COUNT], pad_hit[MAX_PLAYERS][A_COUNT], mouse_hit[A_COUNT];

static const SDL_Scancode KEYS[2][A_COUNT] = {
    { SDL_SCANCODE_SPACE, SDL_SCANCODE_C, SDL_SCANCODE_Q, SDL_SCANCODE_E, SDL_SCANCODE_X, SDL_SCANCODE_R, SDL_SCANCODE_F, SDL_SCANCODE_G },
    { SDL_SCANCODE_RCTRL, SDL_SCANCODE_SLASH, SDL_SCANCODE_COMMA, SDL_SCANCODE_PERIOD,
      SDL_SCANCODE_RSHIFT, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_SEMICOLON, SDL_SCANCODE_APOSTROPHE } };

static int pad_slot(SDL_JoystickID id)
{
    int seen = 0;
    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (!pad[i]) continue;
        if (SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad[i])) == id) return seen;
        seen++;
    }
    return -1;
}

static void pad_add(int index)
{
    if (!SDL_IsGameController(index)) return;
    if (SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(index))) return;
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (!pad[i]) { pad[i] = SDL_GameControllerOpen(index); return; }
}

static void pad_remove(SDL_JoystickID id)
{
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (pad[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad[i])) == id) {
            SDL_GameControllerClose(pad[i]);
            pad[i] = NULL;
        }
}

int input_pad_count(void)
{
    int n = 0;
    for (int i = 0; i < MAX_PLAYERS; i++) n += pad[i] != NULL;
    return n;
}

void input_close(void)
{
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (pad[i]) SDL_GameControllerClose(pad[i]);
}

void input_poll(Menu *m, Mouse *mouse)
{
    static int stick_x, stick_y;
    SDL_Event e;
    memset(m, 0, sizeof *m);
    memset(key_hit, 0, sizeof key_hit);
    memset(pad_hit, 0, sizeof pad_hit);
    memset(mouse_hit, 0, sizeof mouse_hit);
    mouse->moved = false;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT: m->quit = true; break;
        case SDL_CONTROLLERDEVICEADDED: pad_add(e.cdevice.which); break;
        case SDL_CONTROLLERDEVICEREMOVED: pad_remove(e.cdevice.which); break;
        case SDL_MOUSEMOTION:
            mouse->moved = true; mouse->x = e.motion.x; mouse->y = e.motion.y;
            break;
        case SDL_MOUSEBUTTONDOWN:
            mouse->moved = true; mouse->x = e.button.x; mouse->y = e.button.y;
            m->any = true;
            if (e.button.button == SDL_BUTTON_LEFT) mouse_hit[A_PLACE] = true;
            if (e.button.button == SDL_BUTTON_RIGHT) mouse_hit[A_CANCEL] = true;
            if (e.button.button == SDL_BUTTON_MIDDLE) mouse_hit[A_DEMOLISH] = true;
            break;
        case SDL_MOUSEWHEEL:
            if (e.wheel.y > 0) mouse_hit[A_PREV] = true;
            if (e.wheel.y < 0) mouse_hit[A_NEXT] = true;
            break;
        case SDL_KEYDOWN: {
            SDL_Scancode k = e.key.keysym.scancode;
            if (e.key.repeat) break;
            m->any = true;
            m->up    |= k == SDL_SCANCODE_UP || k == SDL_SCANCODE_W;
            m->down  |= k == SDL_SCANCODE_DOWN || k == SDL_SCANCODE_S;
            m->left  |= k == SDL_SCANCODE_LEFT || k == SDL_SCANCODE_A;
            m->right |= k == SDL_SCANCODE_RIGHT || k == SDL_SCANCODE_D;
            m->ok    |= k == SDL_SCANCODE_RETURN || k == SDL_SCANCODE_SPACE;
            m->back  |= k == SDL_SCANCODE_ESCAPE;
            m->pause |= k == SDL_SCANCODE_ESCAPE;
            for (int l = 0; l < 2; l++)
                for (int a = 0; a < A_COUNT; a++)
                    if (k == KEYS[l][a]) key_hit[l][a] = true;
            break;
        }
        case SDL_CONTROLLERBUTTONDOWN: {
            int p = pad_slot(e.cbutton.which), a = -1;
            m->any = true;
            switch (e.cbutton.button) {
            case SDL_CONTROLLER_BUTTON_DPAD_UP: m->up = true; break;
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN: m->down = true; break;
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT: m->left = true; break;
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: m->right = true; break;
            case SDL_CONTROLLER_BUTTON_A: m->ok = true; a = A_PLACE; break;
            case SDL_CONTROLLER_BUTTON_B: m->back = true; a = A_CANCEL; break;
            case SDL_CONTROLLER_BUTTON_X: a = A_DEMOLISH; break;
            case SDL_CONTROLLER_BUTTON_Y: a = A_HOME; break;
            case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: a = A_PREV; break;
            case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: a = A_NEXT; break;
            case SDL_CONTROLLER_BUTTON_START: m->pause = true; break;
            case SDL_CONTROLLER_BUTTON_BACK: a = A_RIGHT; break;
            default: break;
            }
            if (a >= 0 && p >= 0) pad_hit[p][a] = true;
            break;
        }
        case SDL_CONTROLLERAXISMOTION: {
            static int flick[MAX_PLAYERS];       /* right stick turns the camera */
            if (e.caxis.axis == SDL_CONTROLLER_AXIS_RIGHTX) {
                int p = pad_slot(e.caxis.which);
                int to = e.caxis.value > 22000 ? 1 : e.caxis.value < -22000 ? -1 : 0;
                if (p >= 0 && abs(e.caxis.value) < 10000) flick[p] = 0;
                if (p >= 0 && to && flick[p] != to) { flick[p] = to; pad_hit[p][to > 0 ? A_RIGHT : A_LEFT] = true; }
                break;
            }
            int v = e.caxis.value > 20000 ? 1 : e.caxis.value < -20000 ? -1 : 0;
            if (e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY && v != stick_y) {
                stick_y = v; m->up |= v < 0; m->down |= v > 0;
            }
            if (e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX && v != stick_x) {
                stick_x = v; m->left |= v < 0; m->right |= v > 0;
            }
            break;
        }
        }
    }
}

/* Controller i drives player i; the keyboard layouts go to the first players
 * without a controller. Held directions repeat and speed up. */
void input_player(int p, int n, float dt, Act *out)
{
    static float held[MAX_PLAYERS], wait[MAX_PLAYERS];
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    bool hit[A_COUNT] = { 0 };
    bool hold = false;
    int dx = 0, dy = 0, pads = input_pad_count(), seen = 0;
    SDL_GameController *own = NULL;
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (pad[i] && seen++ == p) own = pad[i];
    if (own) {
        int x = SDL_GameControllerGetAxis(own, SDL_CONTROLLER_AXIS_LEFTX);
        int y = SDL_GameControllerGetAxis(own, SDL_CONTROLLER_AXIS_LEFTY);
#define BTN(b) SDL_GameControllerGetButton(own, SDL_CONTROLLER_BUTTON_##b)
        dx = (x > 12000 || BTN(DPAD_RIGHT)) - (x < -12000 || BTN(DPAD_LEFT));
        dy = (y > 12000 || BTN(DPAD_DOWN)) - (y < -12000 || BTN(DPAD_UP));
#undef BTN
        for (int a = 0; a < A_COUNT; a++) hit[a] |= pad_hit[p][a];
        hold |= SDL_GameControllerGetButton(own, SDL_CONTROLLER_BUTTON_A);
    }
    int layout = p - pads;
    if (pads >= n && p == 0) layout = 0;
    if (layout == 0 || layout == 1) {
        static const SDL_Scancode dir[2][4] = {
            { SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_W, SDL_SCANCODE_S },
            { SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN } };
        if (!dx) dx = k[dir[layout][1]] - k[dir[layout][0]];
        if (!dy) dy = k[dir[layout][3]] - k[dir[layout][2]];
        for (int a = 0; a < A_COUNT; a++) hit[a] |= key_hit[layout][a];
        hold |= k[KEYS[layout][A_PLACE]];
    }
    if (p == 0) hold |= (SDL_GetMouseState(NULL, NULL) & SDL_BUTTON_LMASK) != 0;
    if (p == 0)
        for (int a = 0; a < A_COUNT; a++) hit[a] |= mouse_hit[a];

    *out = (Act){ 0, 0, hit[A_PLACE], hit[A_CANCEL], hit[A_PREV], hit[A_NEXT], hit[A_DEMOLISH], hit[A_HOME], hold,
                  (int)hit[A_RIGHT] - (int)hit[A_LEFT] };
    if (!dx && !dy) { held[p] = wait[p] = 0; return; }
    held[p] += dt;
    wait[p] -= dt;
    if (wait[p] <= 0) {
        out->dx = dx;
        out->dy = dy;
        wait[p] = held[p] < 0.01f + dt ? 0.22f : held[p] > 1.2f ? 0.035f : 0.075f;
    }
}
