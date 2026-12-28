#ifndef INPUT_H
#define INPUT_H
#include <SDL.h>
#include <stdbool.h>

#define MAX_PLAYERS 4

/* edge-triggered menu buttons, from any keyboard or controller */
typedef struct { bool up, down, left, right, ok, back, pause, any, quit; } Menu;
/* what one player wants to do this frame */
typedef struct { int dx, dy; bool place, cancel, prev, next, demolish, home, hold; int turn; } Act;
typedef struct { bool moved; int x, y; } Mouse;

void input_poll(Menu *m, Mouse *mouse);
void input_player(int player, int n_players, float dt, Act *out);
int input_pad_count(void);
void input_close(void);
#endif
