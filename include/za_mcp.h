#ifndef ZA_MCP_H
#define ZA_MCP_H

#include "za_scene.h"

typedef struct za_game_snapshot za_game_snapshot;

typedef struct za_mcp_frame_info {
    f32 fps;
    f32 frame_ms;
    u32 draw_calls;
    u32 triangles;
    u64 arena_kb;
    u64 working_set_kb;
    bool rt_active;
    bool dxr_active;
} za_mcp_frame_info;

za_result za_mcp_create(za_mcp **out, za_arena *arena, u16 port);
void za_mcp_destroy(za_mcp *mcp);
void za_mcp_poll(za_mcp *mcp, za_scene *scene, za_game *game,
                 const za_camera_state *cam, za_renderer *renderer,
                 const za_game_snapshot *snap, const za_mcp_frame_info *info);

#endif
