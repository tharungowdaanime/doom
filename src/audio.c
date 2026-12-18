#include "audio.h"
#include <SDL3/SDL.h>
#include <math.h>
#include <stdint.h>

#define SAMPLE_RATE 22050
#define MAX_SAMPLES 6000

static SDL_AudioStream *g_stream = NULL;

bool audio_init(void) {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        return false;
    }

    SDL_AudioSpec spec;
    spec.format = SDL_AUDIO_S16;
    spec.channels = 1;
    spec.freq = SAMPLE_RATE;

    g_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
    if (!g_stream) {
        return false;
    }

    SDL_ResumeAudioStreamDevice(g_stream);
    return true;
}

void audio_play(SfxType type) {
    if (!g_stream) {
        return;
    }

    int16_t buf[MAX_SAMPLES];
    int count = 2200;
    uint32_t seed = 1234567u;

    if (type == SFX_SHOOT) count = 3200;
    else if (type == SFX_DOOR) count = 4200;
    else if (type == SFX_PICKUP) count = 2600;
    else if (type == SFX_HIT) count = 1800;

    for (int i = 0; i < count; i++) {
        float t = (float)i / (float)SAMPLE_RATE;
        float env = 1.0f - ((float)i / (float)count);
        float sample = 0.0f;

        if (type == SFX_SHOOT) {
            seed = seed * 1664525u + 1013904223u;
            float noise = ((float)((seed >> 16) & 0xFFFFu) / 32768.0f) - 1.0f;
            float thump = sinf(6.2831853f * (140.0f - 95.0f * (1.0f - env)) * t);
            sample = (noise * 0.65f + thump * 0.55f) * env * env;
        } else if (type == SFX_HIT) {
            float freq = 240.0f - 120.0f * (1.0f - env);
            sample = sinf(6.2831853f * freq * t) * env;
        } else if (type == SFX_PICKUP) {
            float freq = (i < count / 2) ? 520.0f : 780.0f;
            sample = sinf(6.2831853f * freq * t) * env * 0.7f;
        } else if (type == SFX_DOOR) {
            float freq = 95.0f + 35.0f * sinf(6.2831853f * 12.0f * t);
            sample = sinf(6.2831853f * freq * t) * env * 0.6f;
        }

        if (sample > 1.0f) sample = 1.0f;
        if (sample < -1.0f) sample = -1.0f;
        buf[i] = (int16_t)(sample * 14000.0f);
    }

    SDL_PutAudioStreamData(g_stream, buf, count * (int)sizeof(int16_t));
}

void audio_shutdown(void) {
    if (g_stream) {
        SDL_DestroyAudioStream(g_stream);
        g_stream = NULL;
    }
}
