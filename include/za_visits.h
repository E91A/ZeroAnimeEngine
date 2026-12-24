#ifndef ZA_VISITS_H
#define ZA_VISITS_H

#include "za_game.h"

/* Identical controller input for the walkthrough recorder and the uncapped
   benchmark. Every visit uses the regular player, menus and camera. */
#define ZA_VISIT_TICKS 960u

static f32 za_visit_turn(u32 tick, f32 start, f32 end, f32 angle) {
    return angle*(za_smoothstep(start, end, (f32)tick+1) - za_smoothstep(start, end, (f32)tick));
}

static za_input za_observatory_input(u32 tick) {
    za_input keys = {0};
    keys.keys[ZA_KEY_W] = tick < 172 || (tick >= 464 && tick < 541);
    keys.keys_pressed[ZA_KEY_E] = tick == 196;
    keys.keys_pressed[ZA_KEY_V] = tick == 560;
    keys.mouse_right = true;
    keys.mouse_dx = (za_visit_turn(tick, 235, 403, 3.14159265f) + za_visit_turn(tick, 586, 702, .87f)
                  - za_visit_turn(tick, 706, 908, 1.77f))/ .0045f;
    keys.mouse_dy = (za_visit_turn(tick, 566, 646, .192f) - za_visit_turn(tick, 680, 885, .21f)) / .0038f;
    return keys;
}

static za_input za_bakery_input(u32 tick) {
    za_input keys = {0};
    keys.keys_pressed[ZA_KEY_ENTER] = tick == 77;
    keys.keys[ZA_KEY_W] = (tick>=88 && tick<204) || (tick>=268 && tick<326) ||
                          (tick>=772 && tick<932);
    keys.keys[ZA_KEY_D] = (tick>=206 && tick<264) || (tick>=724 && tick<760) || (tick>=837 && tick<853);
    keys.keys[ZA_KEY_SHIFT] = tick>=856;
    keys.keys_pressed[ZA_KEY_V] = tick==642 || tick==777;
    keys.keys_pressed[ZA_KEY_E] = tick==345 || tick==460 || tick==593;
    keys.mouse_right = true;
    keys.mouse_dx = za_visit_turn(tick,616,708,ZA_PI)/.0045f;
    return keys;
}

static za_input za_house_input(u32 t) {
    za_input keys = {0};
    if (t==14 || t==24 || t==36) {
        keys.digit_count = 1;
        keys.digits[0] = t==36 ? '8' : '0';
    }
    keys.keys_pressed[ZA_KEY_ENTER] = t==66;
    keys.keys_pressed[ZA_KEY_V] = t==132 || t==821;
    keys.keys[ZA_KEY_W] = (t>=79 && t<133) || (t>=210 && t<301) ||
                          (t>=426 && t<456) || (t>=611 && t<702) || (t>=728 && t<765) || (t>=805 && t<907);
    keys.keys[ZA_KEY_S] = t>=486 && t<516;
    keys.keys[ZA_KEY_D] = t>=150 && t<192;
    keys.mouse_right = true;
    keys.mouse_dx = -(za_visit_turn(t,318,409,.5f*ZA_PI) + za_visit_turn(t,530,600,.5f*ZA_PI) -
                       za_visit_turn(t,682,725,.5f*ZA_PI) + za_visit_turn(t,755,802,.5f*ZA_PI) -
                       za_visit_turn(t,859,950,.84f))/.0045f;
    keys.mouse_dy = (-za_visit_turn(t,158,243,.291f) + za_visit_turn(t,260,361,.353f)
                     + za_visit_turn(t,565,623,.226f) - za_visit_turn(t,669,739,.307f))/.0038f;
    return keys;
}

static za_input za_palace_input(u32 t) {
    za_input keys = {0};
    keys.keys[ZA_KEY_W] = (t>=12 && t<308) || (t>=665 && t<790);
    keys.keys[ZA_KEY_SHIFT] = t>=65 && t<233;
    keys.keys[ZA_KEY_D] = t>=302 && t<362;
    keys.keys[ZA_KEY_A] = t>=589 && t<648;
    keys.keys_pressed[ZA_KEY_E] = t==376 || t==462 || t==572;
    keys.keys_pressed[ZA_KEY_V] = t==676;
    keys.mouse_right = true;
    keys.mouse_dx = -za_visit_turn(t,797,945,ZA_PI)/.0045f;
    keys.mouse_dy = (-za_visit_turn(t,103,198,.211f) + za_visit_turn(t,228,297,.187f)
                     - za_visit_turn(t,649,765,.324f) + za_visit_turn(t,811,908,.378f))/.0038f;
    return keys;
}

/* A single walk from Starwater Bridge to the throne. All legs are real key
   holds. The camera, avatar, scene, audio and clock run across every door. */
#define ZA_COURT_START 3120u
static za_input za_bridge_input(u32 t) {
    if (t >= ZA_COURT_START) return za_palace_input(t - ZA_COURT_START);
    static const struct { u16 begin, end, key; } holds[] = {
        /* Cross the bridge, turn into the market and leave the bakery. */
        {24,382,ZA_KEY_W}, {48,320,ZA_KEY_SHIFT}, {435,654,ZA_KEY_W}, {786,1005,ZA_KEY_W},
        /* Climb Astral Steps, pass the lamp and enter the house. */
        {1064,1341,ZA_KEY_W}, {1064,1341,ZA_KEY_SHIFT}, {1414,1565,ZA_KEY_W},
        {1414,1565,ZA_KEY_SHIFT}, {1529,1547,ZA_KEY_A}, {1634,1727,ZA_KEY_W},
        /* Up to the loft and back. */
        {1744,1798,ZA_KEY_D}, {1819,1946,ZA_KEY_W}, {2071,2106,ZA_KEY_W}, {2131,2166,ZA_KEY_S},
        {2256,2383,ZA_KEY_W}, {2409,2458,ZA_KEY_W}, {2486,2582,ZA_KEY_W},
        /* Follow the west side of the fountain to the palace entrance. */
        {2642,2752,ZA_KEY_W}, {2642,2752,ZA_KEY_SHIFT}, {2668,2687,ZA_KEY_A},
        {2818,3043,ZA_KEY_W}, {2818,3043,ZA_KEY_SHIFT}, {3067,3108,ZA_KEY_D}, {3067,3108,ZA_KEY_SHIFT},
    };
    static const struct { u16 begin, end; f32 left_deg, pitch; } looks[] = {
        {366,443,90,.166f}, {652,698,-38,.05f}, {704,792,-142,-.05f}, {988,1065,90,-.166f},
        {1346,1418,90,.166f}, {1558,1633,90,0}, {1752,1852,0,-.291f}, {1869,2006,0,.353f},
        {1963,2054,90,0}, {2175,2245,90,0}, {2210,2268,0,.226f}, {2350,2420,0,-.307f},
        {2363,2406,-90,0}, {2445,2483,90,0}, {2578,2650,-90,-.095f}, {2745,2824,90,-.122f},
        {3000,3114,0,.236f},
    };
    za_input keys = {0};
    for (u32 i=0; i<ZA_ARRAY_LEN(holds); ++i) {
        if (t < holds[i].begin) break;
        if (t < holds[i].end) keys.keys[holds[i].key] = true;
    }
    keys.keys_pressed[ZA_KEY_V] = t==610 || t==889 || t==1726 || t==2502;
    keys.mouse_right = true;
    for (u32 i=0; i<ZA_ARRAY_LEN(looks); ++i) {
        if (t < looks[i].begin) break;
        if (t >= looks[i].end) continue;
        f32 a = (f32)looks[i].begin, b = (f32)looks[i].end;
        keys.mouse_dx -= za_visit_turn(t,a,b,looks[i].left_deg*ZA_PI/180.f)/.0045f;
        keys.mouse_dy += za_visit_turn(t,a,b,looks[i].pitch)/.0038f;
    }
    return keys;
}

typedef struct za_visit {
    const char *name;
    za_mood mood;
    bool directory;
    za_input (*input)(u32);
    u32 ticks;
} za_visit;

enum { ZA_BAKERY, ZA_HOUSE, ZA_PALACE, ZA_OBSERVATORY, ZA_BRIDGE_WALK };
static const za_visit za_visits[] = {
    {"bakery",      ZA_MOOD_DAY,    true,  za_bakery_input,      ZA_VISIT_TICKS},
    {"house",       ZA_MOOD_GOLDEN, true,  za_house_input,       ZA_VISIT_TICKS},
    {"palace",      ZA_MOOD_DAY,    false, za_palace_input,      ZA_VISIT_TICKS},
    {"observatory", ZA_MOOD_GOLDEN, false, za_observatory_input, ZA_VISIT_TICKS},
    {"bridge",      ZA_MOOD_DAY,    false, za_bridge_input,      ZA_COURT_START + ZA_VISIT_TICKS}
};

/* Fail if a change to navigation or interaction stopped a run from
   reaching its landmarks. No position overrides are used along the way. */
static inline bool za_visit_on_course(const za_visit *path, u32 tick,
                                      const za_scene *s, za_app_mode mode) {
    if (!s->asset.rooms || !s->char_count) return false;
    f32 y = s->chars[s->player_idx].pos.y;
    if (path == za_visits+ZA_BRIDGE_WALK) {
        if (s->asset.header->room_count < 35) return false;
        const za_scene_room *rooms = s->asset.rooms;
        if (tick==687) return s->player_room == rooms;
        if (tick==1260 || tick==2870) return !s->player_room;
        if (tick==2080) return s->player_room == rooms+18 && y>7.f;
        if (tick<ZA_COURT_START) return true;
        tick -= ZA_COURT_START;
        if (tick==840 && s->player_room != rooms+34) return false;
        path = za_visits+ZA_PALACE;
    }
    if (path->directory && tick == path->ticks-1)
        return mode==ZA_MODE_PLAY && !s->player_room;
    if (path == za_visits+ZA_BAKERY && tick==370) return mode==ZA_MODE_DIALOGUE;
    if (path == za_visits+ZA_HOUSE && tick==453) return y>3.f && s->player_room;
    if (path == za_visits+ZA_PALACE) {
        if (tick==420) return mode==ZA_MODE_DIALOGUE;
        if (tick==840) return y>5.f && mode==ZA_MODE_PLAY;
    }
    if (path == za_visits+ZA_OBSERVATORY) {
        if (tick==196) return s->lift.moving;
        if (tick==560) return !s->lift.moving && !s->lift.room && y>37.f;
    }
    return true;
}

#endif
