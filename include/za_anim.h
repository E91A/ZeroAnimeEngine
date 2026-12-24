#ifndef ZA_ANIM_H
#define ZA_ANIM_H

#include "za_scene.h"

void za_anim_init_scene(za_scene *scene);
void za_anim_update_scene(za_scene *scene, f32 dt, u32 talking_char_idx);
void za_anim_force_pose(za_scene *scene, u32 char_idx, u32 anim_idx, f32 time_sec);

#endif
