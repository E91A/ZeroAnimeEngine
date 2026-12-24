#ifndef ZA_UI_H
#define ZA_UI_H

#include "za_scene.h"

typedef struct za_game_snapshot za_game_snapshot;
typedef struct za_render_stats  za_render_stats;

za_result za_ui_create(za_ui **out, za_arena *arena, za_renderer *renderer);
void za_ui_destroy(za_ui *ui);
void za_ui_render(za_ui *ui, za_renderer *renderer, const za_scene *scene,
                  const za_game_snapshot *snap, const za_render_stats *stats,
                  f32 frame_ms, f32 fps, u64 working_set_kb, f32 time_sec);

#endif
