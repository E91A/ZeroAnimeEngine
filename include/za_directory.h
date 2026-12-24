#ifndef ZA_DIRECTORY_H
#define ZA_DIRECTORY_H

#include "za_scene.h"
#include "za_platform.h"

/* Stable numbers start at 001. Zero indicates the absence of a waypoint. */
typedef struct za_directory {
    u32 selection, pin, visited_count;
    u32 entered, digits;
    bool visited[ZA_MAX_ROOMS];
    bool open;
    i32 repeat_dir;
    f32 repeat_sec;
    f32 bearing;
} za_directory;

typedef struct za_map_layout {
    f32 x, y, scale;
} za_map_layout;

typedef enum za_directory_event {
    ZA_DIRECTORY_IDLE, ZA_DIRECTORY_MOVE, ZA_DIRECTORY_CANCEL, ZA_DIRECTORY_PICK
} za_directory_event;

enum {
    ZA_MAP_WIDTH = 900, ZA_MAP_HEIGHT = 544,
    ZA_MAP_LEFT = 396, ZA_MAP_TOP = 34, ZA_MAP_SIDE = 470,
    ZA_LIST_LEFT = 31, ZA_LIST_TOP = 147, ZA_LIST_STEP = 37,
    ZA_LIST_WIDTH = 335, ZA_LIST_ROWS = 7
};

static inline za_map_layout za_map_layout_for(f32 w, f32 h) {
    f32 s = ZA_MIN(1.48f, ZA_MIN(w/(ZA_MAP_WIDTH+36.f), h/(ZA_MAP_HEIGHT+36.f)));
    return (za_map_layout){ (w-s*ZA_MAP_WIDTH)*.5f, (h-s*ZA_MAP_HEIGHT)*.5f, s };
}

/* North is -Z. World origin falls just above the canal. */
static inline f32 za_map_u(f32 x) { return ZA_MAP_LEFT+(x+200.f)*ZA_MAP_SIDE/400.f; }
static inline f32 za_map_v(f32 z) { return ZA_MAP_TOP+(z+192.f)*ZA_MAP_SIDE/400.f; }

static inline bool za_valid_door_number(const za_directory *d, u32 count) {
    return !d->digits || (d->entered && d->entered <= count);
}

const char *za_district_name(u32 district);
u32 za_directory_row(const za_directory *d, const za_scene *s, i32 row);
void za_directory_open(za_directory *d, const za_scene *s, bool title);
za_directory_event za_directory_update(za_directory *d, const za_scene *s,
                                        const za_input *in, f32 dt);
void za_directory_track(za_directory *d, const za_scene *s, const za_camera_state *cam);

#endif
