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
    ZA_SFX_SHOP       = 7,
    ZA_SFX_OPEN, ZA_SFX_CLOSE, ZA_SFX_JUMP, ZA_SFX_LAND,
    ZA_SFX_COUNT
} za_ui_sound;

za_result za_audio_create(za_audio **out, za_arena *arena, bool disabled);
/* Offline capture advances the same mixer without opening an endpoint. */
za_result za_audio_create_offline(za_audio **out, za_arena *arena);
bool za_audio_offline_speaking(const za_audio *audio);
bool za_audio_render(za_audio *audio, i16 *stereo, u32 frames);
void za_audio_destroy(za_audio *audio);
void za_audio_set_levels(za_audio *audio, za_audio_levels levels);
#ifdef ZA_VALIDATE_GPU
f32 za_audio_offline_gain(const za_audio *audio, const char *layer);
#endif
/* Call after culling. A nonzero step speed signals a new footfall. */
void za_audio_update(za_audio *audio, const za_scene *scene, za_vec3 ear, f32 step_speed);
void za_audio_listen(za_audio *audio, const za_scene *scene, const za_camera_state *camera, f32 step_speed);
bool za_audio_dialogue(za_audio *audio, u32 id, const char *name, const char *line);
f32 za_audio_mouth(za_audio *audio);
void za_audio_play_ui(za_audio *audio, u32 kind);

#endif
