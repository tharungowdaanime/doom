#ifndef AUDIO_H
#define AUDIO_H

#include <stdbool.h>

typedef enum {
    SFX_SHOOT = 0,
    SFX_HIT,
    SFX_PICKUP,
    SFX_DOOR
} SfxType;

bool audio_init(void);
void audio_play(SfxType type);
void audio_shutdown(void);

#endif                  
                