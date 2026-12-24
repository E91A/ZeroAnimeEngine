#include "za_directory.h"
#include <math.h>

const char *za_district_name(u32 district) {
    static const char *names[] = {
        "Aster Market", "Astral Steps", "Crown Terrace", "Glass Quay", "West Meadow",
        "Linden Hills", "Meridian West", "Meridian East", "Meridian South"
    };
    return district < ZA_ARRAY_LEN(names) ? names[district] : "Asterfall";
}

static u32 wrap_row(u32 n, i32 i) {
    i32 r = i % (i32)n;
    return (u32)(r < 0 ? r + (i32)n : r);
}

u32 za_directory_row(const za_directory *d, const za_scene *s, i32 row) {
    u32 index = d->selection - 1;
    const za_scene_room *rooms = s->asset.rooms;
    u32 start = index, end = index+1;
    /* Slide the window within the selected district. Its first and last
       entrances sit at the ends of the list, without neighboring districts. */
    while (start && index-start < ZA_LIST_ROWS/2 &&
           rooms[start-1].district == rooms[index].district) --start;
    while (end < s->asset.header->room_count && end-start < ZA_LIST_ROWS &&
           rooms[end].district == rooms[index].district) ++end;
    while (start && end-start < ZA_LIST_ROWS &&
           rooms[start-1].district == rooms[index].district) --start;
    return start+(u32)row < end ? start+(u32)row : ZA_INVALID_INDEX;
}

static u32 closest(const za_scene *s, f32 x, f32 z, bool footprint) {
    u32 index = 0;
    f32 best = 1e20f;
    for (u32 i = 0; i < s->asset.header->room_count; ++i) {
        const za_scene_room *r = s->asset.rooms+i;
        f32 dx = x - (footprint ? za_clampf(x, r->min[0], r->max[0]) : r->door[0]);
        f32 dz = z - (footprint ? za_clampf(z, r->min[2], r->max[2]) : r->door[2]);
        f32 dd = dx*dx + dz*dz;
        if (dd < best) {
            best = dd;
            index = i;
        }
    }
    return index+1;
}

void za_directory_open(za_directory *d, const za_scene *s, bool title) {
    if (!s->asset.rooms || !s->asset.header->room_count || !s->char_count) return;
    if (!title) {
        za_vec3 p = s->chars[s->player_idx].pos;
        d->selection = d->pin ? d->pin : closest(s, p.x, p.z, true);
    }
    if (!d->selection || d->selection > s->asset.header->room_count) d->selection = 1;
    d->entered = d->digits = 0;
    d->repeat_dir = 0;
    d->open = true;
}

static u32 district_step(const za_scene *s, u32 i, int direction) {
    const za_scene_room *r = s->asset.rooms;
    u32 n = s->asset.header->room_count;
    u32 next = i;
    for (u32 step = 0; step < n; ++step) {
        next = wrap_row(n, (i32)next+direction);
        if (r[next].district != r[i].district) break;
    }
    while (next && r[next-1].district == r[next].district) --next;
    return next;
}

static bool hit(f32 x, f32 y, f32 left, f32 top, f32 w, f32 h) {
    return x >= left && x < left+w && y >= top && y < top+h;
}

za_directory_event za_directory_update(za_directory *d, const za_scene *s,
                                        const za_input *in, f32 dt) {
    u32 count = s->asset.header->room_count;
    if (!count || in->keys_pressed[ZA_KEY_ESC] || in->keys_pressed[ZA_KEY_M])
        return ZA_DIRECTORY_CANCEL;
    u32 old = d->selection;
    for (u32 j=0; j<in->digit_count; ++j) {
        char c = in->digits[j];
        if (c == '\b' && d->digits) {
            --d->digits;
            d->entered /= 10;
        } else if (c >= '0' && c <= '9') {
            if (d->digits == (count>999 ? 4u : 3u)) d->entered = d->digits = 0;
            d->entered = d->entered*10u+(u32)(c-'0');
            ++d->digits;
        }
        if (d->entered && d->entered<=count) d->selection = d->entered;
    }
    if (in->keys_pressed[ZA_KEY_ENTER] || in->keys_pressed[ZA_KEY_SPACE] || in->keys_pressed[ZA_KEY_E])
        return za_valid_door_number(d,count) ? ZA_DIRECTORY_PICK : ZA_DIRECTORY_IDLE;

    const bool *pressed = in->keys_pressed, *held = in->keys;
    int side = (pressed[ZA_KEY_RIGHT] || pressed[ZA_KEY_D]) -
               (pressed[ZA_KEY_LEFT] || pressed[ZA_KEY_A] || pressed[ZA_KEY_Q]);
    int direction = (held[ZA_KEY_DOWN] || held[ZA_KEY_S]) -
                    (held[ZA_KEY_UP] || held[ZA_KEY_W] || held[ZA_KEY_Z]);
    int step = (pressed[ZA_KEY_DOWN] || pressed[ZA_KEY_S]) -
               (pressed[ZA_KEY_UP] || pressed[ZA_KEY_W] || pressed[ZA_KEY_Z]);
    if (step || direction != d->repeat_dir) {
        d->repeat_sec = .36f;
        d->repeat_dir = direction;
    } else if (direction && (d->repeat_sec -= dt) <= 0.f) {
        d->repeat_sec = .085f;
        step = direction;
    }
    if (in->wheel_delta) step = in->wheel_delta > 0.f ? -1 : 1;
    if (step)
        d->selection = 1+wrap_row(count, (i32)old-1+step*(held[ZA_KEY_SHIFT] ? 10 : 1));
    if (in->mouse_left_pressed && in->viewport_w > 0 && in->viewport_h > 0) {
        za_map_layout l = za_map_layout_for((f32)in->viewport_w, (f32)in->viewport_h);
        f32 u = (in->mouse_x-l.x)/l.scale, v = (in->mouse_y-l.y)/l.scale;
        if (hit(u,v,ZA_MAP_LEFT,ZA_MAP_TOP,ZA_MAP_SIDE,ZA_MAP_SIDE)) {
            f32 x = (u-ZA_MAP_LEFT)*400.f/ZA_MAP_SIDE-200.f;
            f32 z = (v-ZA_MAP_TOP)*400.f/ZA_MAP_SIDE-192.f;
            d->selection = closest(s,x,z,true);
        } else if (hit(u,v,ZA_LIST_LEFT,ZA_LIST_TOP,ZA_LIST_WIDTH,ZA_LIST_STEP*ZA_LIST_ROWS)) {
            u32 row = za_directory_row(d,s,(i32)((v-ZA_LIST_TOP)/ZA_LIST_STEP));
            if (row!=ZA_INVALID_INDEX) d->selection = 1+row;
        } else if (hit(u,v,ZA_LIST_LEFT,452,ZA_LIST_WIDTH,42)) {
            return za_valid_door_number(d,count) ? ZA_DIRECTORY_PICK : ZA_DIRECTORY_IDLE;
        } else if (hit(u,v,ZA_LIST_LEFT,99,ZA_LIST_WIDTH,40)) {
            side = (u < ZA_LIST_LEFT+ZA_LIST_WIDTH*.5f) ? -1 : 1;
        } else if (hit(u,v,26,496,121,38)) {
            return ZA_DIRECTORY_CANCEL;
        }
    }
    if (step || side || in->mouse_left_pressed) d->entered = d->digits = 0;
    if (side) d->selection = 1+district_step(s, old-1, side);
    return d->selection == old ? ZA_DIRECTORY_IDLE : ZA_DIRECTORY_MOVE;
}

void za_directory_track(za_directory *d, const za_scene *s, const za_camera_state *cam) {
    if (s->player_room) {
        u32 i = (u32)(s->player_room - s->asset.rooms);
        if (!d->visited[i]) {
            d->visited[i] = true;
            d->visited_count++;
        }
        if (d->pin == i+1) d->pin = 0;
    }
    if (!d->pin) return;
    const za_scene_room *r = s->asset.rooms+d->pin-1;
    za_vec3 p = s->chars[s->player_idx].pos;
    za_vec3 f = za_v3_sub(cam->aim, cam->eye);
    f32 x = r->door[0]-p.x, z = r->door[2]-p.z;
    d->bearing = atan2f(f.x*z - f.z*x, f.x*x + f.z*z);
}
