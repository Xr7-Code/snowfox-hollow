#ifndef AUDIO_H
#define AUDIO_H

typedef enum { SFX_MOVE, SFX_SELECT, SFX_JUMP, SFX_AIRJUMP, SFX_LAND, SFX_DASH,
               SFX_CRYSTAL, SFX_STAR, SFX_GATE, SFX_DESCEND,
               SFX_BOUNCE, SFX_HURT, SFX_SHADE } Sfx;

void audio_init(void);
void audio_quit(void);
void audio_volume(int music, int sound);    /* 0..10 */
void audio_track(int track);                /* 0 = menu, 1.. = floor themes */
void audio_sfx(Sfx s, int step);            /* step raises the pitch */
#endif
