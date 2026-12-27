/* A tiny synthesizer. All music and sound effects of Fox Hollow are composed
 * here and generated at run time: no samples, no sound fonts, no third-party
 * material. Instruments: a soft pad, a low bass and a music box, in an echo. */
#include <SDL.h>
#include <math.h>
#include <string.h>
#include "audio.h"

#define RATE 44100
#define VOICES 40
#define ECHO (RATE * 45 / 100)
#define TAU 6.2831853f

typedef enum { W_PAD, W_BASS, W_BELL, W_SINE, W_NOISE } Wave;
typedef struct {
    Wave wave;
    float freq, slide, phase, phase2, vol, attack, hold, release, t, pan;
    int music;
} Voice;

static SDL_AudioDeviceID dev;
static Voice voice[VOICES];
static float echo_l[ECHO], echo_r[ECHO], music_vol = 0.7f, sfx_vol = 0.8f;
static int echo_pos, track, step, step_left;
static unsigned noise = 1;

static float note(int midi) { return 440.0f * powf(2.0f, (midi - 69) / 12.0f); }

static void play(Wave w, float freq, float slide, float vol, float attack,
                 float hold, float release, float delay, float pan, int music)
{
    Voice *v = &voice[0];
    for (int i = 0; i < VOICES; i++) {
        if (voice[i].vol == 0) { v = &voice[i]; break; }
        if (voice[i].t > v->t) v = &voice[i];
    }
    *v = (Voice){ w, freq, slide, 0, 0, vol, attack, hold, release, -delay, pan, music };
}

/* ── music: our own little composition ───────────────────────
 * Four bars of eight steps. Chords are semitones above the root:
 * i - VI - iv - V (minor). The melody is sparse on purpose. */
static const int CHORD[4][3] = { { 0, 3, 7 }, { -4, 0, 3 }, { -7, -4, 0 }, { -5, -1, 2 } };
static const int MELODY[3][32] = {   /* 99 = rest */
    { 12,99,99,15,99,99,19,99,  15,99,99,99,12,99,99,99,  17,99,99,20,99,99,24,99,  23,99,99,99,19,99,99,99 },
    { 19,99,15,99,99,99,14,99,  12,99,99,99,99,99,15,99,  20,99,17,99,99,99,12,99,  14,99,99,11,99,99,99,99 },
    { 24,99,99,99,19,99,99,22,  99,99,20,99,99,99,15,99,  99,99,17,99,99,99,20,99,  19,99,99,99,99,99,23,99 },
};

static void music_step(void)
{
    static const int root[] = { 57, 57, 55, 52, 59, 50, 54, 56, 53 };  /* per theme */
    static const float len[] = { 0.42f, 0.36f, 0.39f, 0.44f, 0.34f, 0.46f, 0.37f, 0.40f, 0.33f };
    int r = root[track % 9], s = step % 32, bar = s / 8;
    int phrase = (step / 32 + track) % 4;               /* every 4th: rest */
    float beat = len[track % 9];
    if (s % 8 == 0) {
        for (int i = 0; i < 3; i++)
            play(W_PAD, note(r + CHORD[bar][i]), 0, 0.045f, 1.2f, beat * 6, 2.0f, 0,
                 (i - 1) * 0.5f, 1);
        play(W_BASS, note(r + CHORD[bar][0] - 24), 0, 0.11f, 0.3f, beat * 5, 1.5f, 0, 0, 1);
    }
    if (phrase < 3 && MELODY[phrase][s] != 99)
        play(W_BELL, note(r + MELODY[phrase][s]), 0, 0.075f, 0.005f, 0, 1.8f, 0,
             (s % 16 < 8) ? -0.35f : 0.35f, 1);
    step++;
    step_left = (int)(beat * RATE);
}

static void mix(void *unused, Uint8 *stream, int bytes)
{
    (void)unused;
    float *out = (float *)stream;
    int frames = bytes / (int)(2 * sizeof(float));
    for (int f = 0; f < frames; f++) {
        if (--step_left <= 0) music_step();
        float l = 0, r = 0, send_l = 0, send_r = 0;
        for (int i = 0; i < VOICES; i++) {
            Voice *v = &voice[i];
            if (v->vol == 0) continue;
            v->t += 1.0f / RATE;
            if (v->t < 0) continue;
            float env;
            if (v->t < v->attack) env = v->t / v->attack;
            else if (v->t < v->attack + v->hold) env = 1;
            else {
                env = 1 - (v->t - v->attack - v->hold) / v->release;
                if (env <= 0) { v->vol = 0; continue; }
                env *= env;
            }
            float freq = v->freq + v->slide * v->t;
            v->phase += freq / RATE;
            v->phase -= floorf(v->phase);
            v->phase2 += freq * 1.004f / RATE;
            v->phase2 -= floorf(v->phase2);
            float a = sinf(v->phase * TAU), s;
            switch (v->wave) {
            case W_PAD:  s = 0.6f * (a + sinf(v->phase2 * TAU)) + 0.12f * sinf(v->phase * 2 * TAU); break;
            case W_BASS: s = a + 0.2f * sinf(v->phase * 2 * TAU); break;
            case W_BELL: s = a + 0.35f * sinf(v->phase * 3 * TAU) * env + 0.15f * sinf(v->phase2 * 4 * TAU) * env; break;
            case W_NOISE:
                noise = noise * 1103515245u + 12345u;
                s = ((noise >> 16) & 0x7fff) / 16384.0f - 1.0f;
                break;
            default:     s = a; break;
            }
            s *= env * v->vol * (v->music ? music_vol : sfx_vol);
            float sl = s * (1 - v->pan * 0.6f), sr = s * (1 + v->pan * 0.6f);
            l += sl; r += sr;
            if (v->wave == W_BELL || v->wave == W_PAD) { send_l += sl; send_r += sr; }
        }
        float el = echo_l[echo_pos], er = echo_r[echo_pos];
        echo_l[echo_pos] = send_l * 0.45f + er * 0.42f;    /* ping-pong */
        echo_r[echo_pos] = send_r * 0.45f + el * 0.42f;
        echo_pos = (echo_pos + 1) % ECHO;
        out[f * 2] = SDL_clamp(l + el, -1.0f, 1.0f);
        out[f * 2 + 1] = SDL_clamp(r + er, -1.0f, 1.0f);
    }
}

void audio_init(void)
{
    SDL_AudioSpec want = { 0 }, have;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) return;          /* play on in silence */
    want.freq = RATE;
    want.format = AUDIO_F32SYS;
    want.channels = 2;
    want.samples = 1024;
    want.callback = mix;
    dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (dev) SDL_PauseAudioDevice(dev, 0);
}

void audio_quit(void) { if (dev) SDL_CloseAudioDevice(dev); }

void audio_volume(int music, int sound)
{
    SDL_LockAudioDevice(dev);
    music_vol = music / 10.0f;
    sfx_vol = sound / 10.0f;
    SDL_UnlockAudioDevice(dev);
}

void audio_track(int t)
{
    SDL_LockAudioDevice(dev);
    if (t != track) { track = t; step = 0; step_left = RATE / 2; }
    SDL_UnlockAudioDevice(dev);
}

void audio_sfx(Sfx s, int n)
{
    static const int scale[] = { 0, 3, 5, 7, 10, 12, 15, 17, 19, 22, 24 };
    SDL_LockAudioDevice(dev);
    float up = note(76 + scale[n % 11]);
    switch (s) {
    case SFX_MOVE:    play(W_SINE, 520, 0, 0.10f, 0.005f, 0.01f, 0.07f, 0, 0, 0); break;
    case SFX_SELECT:  play(W_BELL, note(76), 0, 0.14f, 0.005f, 0, 0.4f, 0, 0, 0);
                      play(W_BELL, note(83), 0, 0.14f, 0.005f, 0, 0.5f, 0.08f, 0, 0); break;
    case SFX_JUMP:    play(W_SINE, 300, 1800, 0.09f, 0.005f, 0.02f, 0.11f, 0, 0, 0); break;
    case SFX_AIRJUMP: play(W_SINE, 440, 2600, 0.09f, 0.005f, 0.02f, 0.11f, 0, 0, 0); break;
    case SFX_LAND:    play(W_NOISE, 0, 0, 0.035f, 0.002f, 0, 0.07f, 0, 0, 0); break;
    case SFX_DASH:    play(W_NOISE, 0, 0, 0.07f, 0.03f, 0.02f, 0.18f, 0, 0, 0); break;
    case SFX_CRYSTAL: play(W_BELL, up, 0, 0.16f, 0.003f, 0, 0.7f, 0, 0, 0);
                      play(W_BELL, up * 1.5f, 0, 0.09f, 0.003f, 0, 0.8f, 0.07f, 0.3f, 0); break;
    case SFX_STAR:    for (int i = 0; i < 6; i++)
                          play(W_BELL, note(72 + scale[i + 2]), 0, 0.14f, 0.003f, 0, 1.0f, i * 0.08f, 0, 0);
                      break;
    case SFX_GATE:    for (int i = 0; i < 4; i++)
                          play(W_PAD, note(64 + scale[i * 2]), 0, 0.09f, 0.2f, 0.3f, 1.2f, i * 0.18f, 0, 0);
                      break;
    case SFX_DESCEND: play(W_SINE, 700, -420, 0.13f, 0.05f, 0.4f, 0.8f, 0, 0, 0);
                      play(W_NOISE, 0, 0, 0.03f, 0.4f, 0.1f, 0.8f, 0, 0, 0); break;
    case SFX_BOUNCE:  play(W_SINE, 180, 2200, 0.16f, 0.005f, 0.04f, 0.22f, 0, 0, 0); break;
    case SFX_HURT:    play(W_SINE, 330, -900, 0.16f, 0.005f, 0.05f, 0.25f, 0, 0, 0); break;
    case SFX_SHADE:   play(W_NOISE, 0, 0, 0.05f, 0.01f, 0.05f, 0.3f, 0, 0, 0);
                      play(W_BELL, note(64), 0, 0.10f, 0.01f, 0, 0.6f, 0, 0, 0); break;
    }
    SDL_UnlockAudioDevice(dev);
}
