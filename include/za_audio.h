#ifndef ZA_AUDIO_H
#define ZA_AUDIO_H

#include "za_types.h"
#include "za_arena.h"
#include "za_scene.h"

#define ZA_AUDIO_SR 48000u
#define ZA_AUDIO_CH 2u

typedef enum za_ui_sound {
    ZA_SFX_UI_MOVE    = 0,
    ZA_SFX_UI_CONFIRM = 1,
    ZA_SFX_UI_BACK    = 2,
    ZA_SFX_UI_MOOD    = 3,
    ZA_SFX_UI_TALK    = 4,
    ZA_SFX_UI_PHOTO   = 5,
    ZA_SFX_LIFT       = 6,
    ZA_SFX_SHOP       = 7
} za_ui_sound;

za_result za_audio_create(za_audio **out, za_arena *arena, bool disabled);
/* Offline capture advances the same mixer without opening an endpoint. */
za_result za_audio_create_offline(za_audio **out, za_arena *arena);
bool za_audio_render(za_audio *audio, i16 *stereo, u32 frames);
void za_audio_destroy(za_audio *audio);
/* Call after culling. A nonzero step speed signals a new footfall. */
void za_audio_update(za_audio *audio, const za_scene *scene, za_vec3 ear, f32 step_speed);
void za_audio_play_ui(za_audio *audio, u32 kind);

#endif
