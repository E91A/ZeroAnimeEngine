#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "za_mcp.h"
#include "za_game.h"
#include "za_renderer.h"
#include "za_platform.h"

#include <stdio.h>
#include <stdlib.h>

#define ZA_MCP_MAX_CLIENTS 4
#define ZA_MCP_RECV_CAP    8192
#define ZA_MCP_RESP_CAP    16384

typedef struct za_mcp_client {
    SOCKET sock;
    char   recv_buf[ZA_MCP_RECV_CAP];
    size_t recv_len;
} za_mcp_client;

struct za_mcp {
    SOCKET        listen_sock;
    u16           port;
    bool          wsa_init;
    za_mcp_client clients[ZA_MCP_MAX_CLIENTS];
};

static const char *za_mood_name(za_mood m) {
    switch (m) {
        case ZA_MOOD_DAY:    return "day";
        case ZA_MOOD_GOLDEN: return "golden";
        case ZA_MOOD_DUSK:   return "dusk";
        default:             return "day";
    }
}

static const char *za_mode_name(za_app_mode m) {
    switch (m) {
        case ZA_MODE_TITLE:    return "title";
        case ZA_MODE_PLAY:     return "play";
        case ZA_MODE_DIALOGUE: return "dialogue";
        case ZA_MODE_PHOTO:    return "photo";
        case ZA_MODE_HELP:     return "help";
        default:               return "play";
    }
}

static void za_json_escape(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0) return;
    size_t w = 0;
    if (src) {
        for (size_t i = 0; src[i] != '\0' && w + 2 < cap; ++i) {
            unsigned char c = (unsigned char)src[i];
            if (c == '\\' || c == '"') {
                if (w + 3 >= cap) break;
                dst[w++] = '\\';
                dst[w++] = (char)c;
            } else if (c == '\n') {
                if (w + 3 >= cap) break;
                dst[w++] = '\\';
                dst[w++] = 'n';
            } else if (c == '\r') {
                if (w + 3 >= cap) break;
                dst[w++] = '\\';
                dst[w++] = 'r';
            } else if (c == '\t') {
                if (w + 3 >= cap) break;
                dst[w++] = '\\';
                dst[w++] = 't';
            } else if (c >= 0x20u) {
                dst[w++] = (char)c;
            }
        }
    }
    dst[w] = '\0';
}

static const char *za_json_skip_ws(const char *p) {
    while (p && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) ++p;
    return p;
}

static const char *za_json_find_val(const char *json, const char *key) {
    if (!json || !key) return NULL;
    size_t klen = strlen(key);
    const char *p = json;
    while ((p = strchr(p, '"')) != NULL) {
        ++p;
        if (strncmp(p, key, klen) == 0 && p[klen] == '"') {
            const char *q = za_json_skip_ws(p + klen + 1);
            if (*q == ':') return za_json_skip_ws(q + 1);
        }
        while (*p && *p != '"') {
            if (*p == '\\' && p[1]) ++p;
            ++p;
        }
        if (*p == '"') ++p;
    }
    return NULL;
}

static bool za_json_get_i32(const char *json, const char *key, i32 *out) {
    const char *v = za_json_find_val(json, key);
    if (!v) return false;
    char *end = NULL;
    long n = strtol(v, &end, 10);
    if (end == v) return false;
    *out = (i32)n;
    return true;
}

static bool za_json_get_f32(const char *json, const char *key, f32 *out) {
    const char *v = za_json_find_val(json, key);
    if (!v) return false;
    char *end = NULL;
    double d = strtod(v, &end);
    if (end == v) return false;
    *out = (f32)d;
    return true;
}

static bool za_json_get_bool(const char *json, const char *key, bool *out) {
    const char *v = za_json_find_val(json, key);
    if (!v) return false;
    if (strncmp(v, "true", 4) == 0) { *out = true; return true; }
    if (strncmp(v, "false", 5) == 0) { *out = false; return true; }
    return false;
}

static bool za_json_get_str(const char *json, const char *key, char *out, size_t cap) {
    if (!out || cap == 0) return false;
    const char *v = za_json_find_val(json, key);
    if (!v || *v != '"') return false;
    ++v;
    size_t w = 0;
    while (*v && *v != '"' && w + 1 < cap) {
        if (*v == '\\' && v[1]) {
            ++v;
            if (*v == 'n') out[w++] = '\n';
            else if (*v == 'r') out[w++] = '\r';
            else if (*v == 't') out[w++] = '\t';
            else out[w++] = *v;
            ++v;
        } else {
            out[w++] = *v++;
        }
    }
    out[w] = '\0';
    return true;
}

static bool za_json_get_vec3(const char *json, const char *key, za_vec3 *out) {
    const char *v = za_json_find_val(json, key);
    if (!v || *v != '[') return false;
    f32 vals[3] = { 0.0f, 0.0f, 0.0f };
    ++v;
    for (int i = 0; i < 3; ++i) {
        v = za_json_skip_ws(v);
        char *end = NULL;
        double d = strtod(v, &end);
        if (end == v) return false;
        vals[i] = (f32)d;
        v = za_json_skip_ws(end);
        if (i < 2) {
            if (*v != ',') return false;
            ++v;
        }
    }
    *out = za_v3(vals[0], vals[1], vals[2]);
    return true;
}

static void za_mcp_send_http(SOCKET sock, i32 status, const char *reason, const char *json_body) {
    char hdr[256];
    int blen = json_body ? (int)strlen(json_body) : 0;
    int hlen = snprintf(hdr, sizeof(hdr),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n\r\n",
        status, reason, blen);
    if (hlen > 0) send(sock, hdr, hlen, 0);
    if (blen > 0) {
        int sent = 0;
        while (sent < blen) {
            int n = send(sock, json_body + sent, blen - sent, 0);
            if (n <= 0) break;
            sent += n;
        }
    }
}

static u64 za_mcp_file_size(const char *path) {
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &data)) return 0u;
    return ((u64)data.nFileSizeHigh << 32u) | (u64)data.nFileSizeLow;
}

static void za_mcp_handle_request(
    SOCKET sock,
    const char *method,
    const char *path,
    const char *body,
    za_scene *scene,
    za_game *game,
    const za_camera_state *cam,
    za_renderer *renderer,
    const za_game_snapshot *snap,
    const za_mcp_frame_info *info
) {
    char resp[ZA_MCP_RESP_CAP];
    const char *q = strchr(path, '?');
    size_t plen = q ? (size_t)(q - path) : strlen(path);

    if (strcmp(method, "GET") == 0 && plen == 6 && strncmp(path, "/state", 6) == 0) {
        za_vec3 ppos = za_v3(0.0f, 0.0f, 0.0f);
        f32 pyaw = 0.0f;
        f32 pspeed = 0.0f;
        if (scene && scene->player_idx < scene->char_count) {
            const za_char_runtime *pl = &scene->chars[scene->player_idx];
            ppos = pl->pos;
            pyaw = pl->yaw;
            pspeed = pl->speed;
        }
        char spk[128], dlg[320];
        za_json_escape(spk, sizeof(spk), snap && snap->speaker ? snap->speaker : "");
        za_json_escape(dlg, sizeof(dlg), snap && snap->dialogue_line ? snap->dialogue_line : "");

        za_vec3 eye = cam ? cam->eye : za_v3(0.0f, 0.0f, 0.0f);
        za_vec3 aim = cam ? cam->aim : za_v3(0.0f, 0.0f, -1.0f);
        f32 fov = cam ? cam->fov_deg : 45.0f;
        za_mood mood = snap ? snap->mood : (scene ? scene->mood : ZA_MOOD_DAY);
        za_app_mode mode = snap ? snap->mode : ZA_MODE_PLAY;

        int off = snprintf(resp, sizeof(resp),
            "{\"ok\":true,\"fps\":%.2f,\"frame_ms\":%.3f,\"draw_calls\":%u,\"tris\":%u,\"arena_kb\":%llu,"
            "\"working_set_kb\":%llu,\"rt_active\":%s,\"rt_backend\":\"%s\",\"rt_enabled\":%s,\"bvh_nodes\":%u,\"bvh_tris\":%u,"
            "\"mood\":\"%s\",\"mode\":\"%s\","
            "\"player\":{\"pos\":[%.3f,%.3f,%.3f],\"yaw\":%.4f,\"speed\":%.3f},"
            "\"camera\":{\"eye\":[%.3f,%.3f,%.3f],\"aim\":[%.3f,%.3f,%.3f],\"fov\":%.2f,\"free_cam\":%s},"
            "\"dialogue\":{\"active\":%s,\"speaker\":\"%s\",\"line\":\"%s\",\"near_npc\":%u,\"talking_npc\":%u},"
            "\"npcs\":[",
            info ? info->fps : 0.0f,
            info ? info->frame_ms : 0.0f,
            info ? info->draw_calls : 0u,
            info ? info->triangles : 0u,
            (unsigned long long)(info ? info->arena_kb : 0u),
            (unsigned long long)(info ? info->working_set_kb : 0u),
            (info && info->rt_active) ? "true" : "false",
            !info || !info->rt_active ? "off" : info->dxr_active ? "dxr" : "compute",
            (scene && scene->rt_enabled) ? "true" : "false",
            scene ? scene->bvh.node_count : 0u,
            scene ? scene->bvh.tri_count : 0u,
            za_mood_name(mood),
            za_mode_name(mode),
            ppos.x, ppos.y, ppos.z, pyaw, pspeed,
            eye.x, eye.y, eye.z, aim.x, aim.y, aim.z, fov,
            (snap && snap->free_cam) ? "true" : "false",
            (mode == ZA_MODE_DIALOGUE) ? "true" : "false",
            spk, dlg,
            snap ? snap->near_npc_idx : ZA_INVALID_INDEX,
            snap ? snap->talking_npc_idx : ZA_INVALID_INDEX);

        if (scene && off > 0 && (size_t)off < sizeof(resp) - 32u) {
            bool first = true;
            for (u32 i = 0; i < scene->char_count; ++i) {
                const za_char_runtime *c = &scene->chars[i];
                char cname[96], cdlg[320];
                za_json_escape(cname, sizeof(cname), c->name);
                za_json_escape(cdlg, sizeof(cdlg), c->dialogue);
                int n = snprintf(resp + off, sizeof(resp) - (size_t)off - 4u,
                    "%s{\"index\":%u,\"name\":\"%s\",\"player\":%s,\"pos\":[%.3f,%.3f,%.3f],"
                    "\"yaw\":%.4f,\"speed\":%.3f,\"anim\":%u,\"dialogue\":\"%s\"}",
                    first ? "" : ",",
                    i, cname,
                    (i == scene->player_idx) ? "true" : "false",
                    c->pos.x, c->pos.y, c->pos.z,
                    c->yaw, c->speed, c->active_anim_idx, cdlg);
                if (n < 0 || (size_t)(off + n) >= sizeof(resp) - 8u) break;
                off += n;
                first = false;
            }
        }
        if (off > 0 && (size_t)off < sizeof(resp) - 3u) {
            resp[off++] = ']';
            resp[off++] = '}';
            resp[off] = '\0';
        }
        za_mcp_send_http(sock, 200, "OK", resp);
        return;
    }

    if (strcmp(method, "POST") == 0 && plen == 5 && strncmp(path, "/mood", 5) == 0) {
        char m[32] = { 0 };
        if (!za_json_get_str(body, "mood", m, sizeof(m))) {
            za_mcp_send_http(sock, 400, "Bad Request", "{\"ok\":false,\"error\":\"missing_mood\"}");
            return;
        }
        za_mood out_mood = scene ? scene->mood : ZA_MOOD_DAY;
        za_app_mode out_mode = snap ? snap->mode : ZA_MODE_PLAY;
        if (strcmp(m, "day") == 0) {
            out_mood = ZA_MOOD_DAY;
            if (game && scene) za_game_set_mood(game, scene, ZA_MOOD_DAY);
            else if (scene) scene->mood = ZA_MOOD_DAY;
        } else if (strcmp(m, "golden") == 0) {
            out_mood = ZA_MOOD_GOLDEN;
            if (game && scene) za_game_set_mood(game, scene, ZA_MOOD_GOLDEN);
            else if (scene) scene->mood = ZA_MOOD_GOLDEN;
        } else if (strcmp(m, "dusk") == 0) {
            out_mood = ZA_MOOD_DUSK;
            if (game && scene) za_game_set_mood(game, scene, ZA_MOOD_DUSK);
            else if (scene) scene->mood = ZA_MOOD_DUSK;
        } else if (strcmp(m, "menu") == 0 || strcmp(m, "title") == 0) {
            out_mode = ZA_MODE_TITLE;
            if (game) za_game_set_mode(game, ZA_MODE_TITLE);
        } else if (strcmp(m, "play") == 0) {
            out_mode = ZA_MODE_PLAY;
            if (game) za_game_set_mode(game, ZA_MODE_PLAY);
        } else {
            za_mcp_send_http(sock, 400, "Bad Request", "{\"ok\":false,\"error\":\"invalid_mood\"}");
            return;
        }
        snprintf(resp, sizeof(resp), "{\"ok\":true,\"mood\":\"%s\",\"mode\":\"%s\"}",
                 za_mood_name(out_mood), za_mode_name(out_mode));
        za_mcp_send_http(sock, 200, "OK", resp);
        return;
    }

    if (strcmp(method, "POST") == 0 && plen == 9 && strncmp(path, "/teleport", 9) == 0) {
        f32 x = 0.0f, y = 0.0f, z = 0.0f;
        if (!za_json_get_f32(body, "x", &x) ||
            !za_json_get_f32(body, "y", &y) ||
            !za_json_get_f32(body, "z", &z)) {
            za_mcp_send_http(sock, 400, "Bad Request", "{\"ok\":false,\"error\":\"missing_coords\"}");
            return;
        }
        f32 yaw = (scene && scene->player_idx < scene->char_count)
            ? scene->chars[scene->player_idx].yaw : 0.0f;
        (void)za_json_get_f32(body, "yaw", &yaw);
        if (game && scene) za_game_teleport(game, scene, za_v3(x, y, z), yaw);
        snprintf(resp, sizeof(resp), "{\"ok\":true,\"pos\":[%.3f,%.3f,%.3f],\"yaw\":%.4f}", x, y, z, yaw);
        za_mcp_send_http(sock, 200, "OK", resp);
        return;
    }

    if (strcmp(method, "POST") == 0 && plen == 7 && strncmp(path, "/camera", 7) == 0) {
        bool clear = false;
        (void)za_json_get_bool(body, "clear", &clear);
        if (clear) {
            za_vec3 eye = cam ? cam->eye : za_v3(0.0f, 0.0f, 0.0f);
            za_vec3 aim = cam ? cam->aim : za_v3(0.0f, 0.0f, -1.0f);
            f32 fov = cam ? cam->fov_deg : 45.0f;
            if (game) za_game_set_camera_override(game, false, eye, aim, fov);
            snprintf(resp, sizeof(resp), "{\"ok\":true,\"override\":false}");
            za_mcp_send_http(sock, 200, "OK", resp);
            return;
        }
        za_vec3 eye = cam ? cam->eye : za_v3(0.0f, 2.0f, 6.0f);
        za_vec3 aim = cam ? cam->aim : za_v3(0.0f, 1.2f, 0.0f);
        f32 fov = cam ? cam->fov_deg : 45.0f;
        bool has_eye = za_json_get_vec3(body, "eye", &eye);
        bool has_aim = za_json_get_vec3(body, "aim", &aim);
        (void)za_json_get_f32(body, "fov", &fov);
        if (!has_eye && !has_aim) {
            za_mcp_send_http(sock, 400, "Bad Request", "{\"ok\":false,\"error\":\"missing_eye_or_aim\"}");
            return;
        }
        fov = ZA_CLAMP(fov, 15.0f, 110.0f);
        if (game) za_game_set_camera_override(game, true, eye, aim, fov);
        snprintf(resp, sizeof(resp),
            "{\"ok\":true,\"override\":true,\"eye\":[%.3f,%.3f,%.3f],\"aim\":[%.3f,%.3f,%.3f],\"fov\":%.2f}",
            eye.x, eye.y, eye.z, aim.x, aim.y, aim.z, fov);
        za_mcp_send_http(sock, 200, "OK", resp);
        return;
    }

    if (strcmp(method, "POST") == 0 && plen == 6 && strncmp(path, "/input", 6) == 0) {
        f32 fwd = 0.0f, right = 0.0f, yaw_delta = 0.0f, dur = 0.25f;
        bool run = false, interact = false;
        (void)za_json_get_f32(body, "forward", &fwd);
        (void)za_json_get_f32(body, "right", &right);
        (void)za_json_get_bool(body, "run", &run);
        (void)za_json_get_bool(body, "interact", &interact);
        (void)za_json_get_f32(body, "yaw_delta", &yaw_delta);
        (void)za_json_get_f32(body, "duration", &dur);
        dur = ZA_CLAMP(dur, 0.01f, 10.0f);
        if (game) za_game_inject_input(game, fwd, right, run, interact, yaw_delta, dur);
        snprintf(resp, sizeof(resp), "{\"ok\":true,\"duration\":%.3f}", dur);
        za_mcp_send_http(sock, 200, "OK", resp);
        return;
    }

    if (strcmp(method, "POST") == 0 && plen == 7 && strncmp(path, "/reload", 7) == 0) {
        u32 reloaded = renderer ? za_renderer_reload_shaders(renderer) : 0u;
        snprintf(resp, sizeof(resp), "{\"ok\":%s,\"reloaded\":%u}", reloaded ? "true" : "false", reloaded);
        za_mcp_send_http(sock, 200, "OK", resp);
        return;
    }

    if (strcmp(method, "POST") == 0 && plen == 3 && strncmp(path, "/rt", 3) == 0) {
        if (!scene) {
            za_mcp_send_http(sock, 500, "Internal Server Error", "{\"ok\":false,\"error\":\"no_scene\"}");
            return;
        }
        bool enabled = scene->rt_enabled;
        bool toggle = false;
        (void)za_json_get_bool(body, "toggle", &toggle);
        if (toggle) {
            enabled = !scene->rt_enabled;
        } else if (!za_json_get_bool(body, "enabled", &enabled)) {
            enabled = !scene->rt_enabled;
        }
        scene->rt_enabled = enabled;
        snprintf(resp, sizeof(resp), "{\"ok\":true,\"rt_enabled\":%s}", enabled ? "true" : "false");
        za_mcp_send_http(sock, 200, "OK", resp);
        return;
    }

    if (strcmp(method, "POST") == 0 && plen == 5 && strncmp(path, "/pose", 5) == 0) {
        if (!scene || scene->char_count == 0u) {
            za_mcp_send_http(sock, 500, "Internal Server Error", "{\"ok\":false,\"error\":\"no_chars\"}");
            return;
        }
        bool clear = false;
        (void)za_json_get_bool(body, "clear", &clear);
        char cname[64] = { 0 };
        bool has_name = za_json_get_str(body, "char", cname, sizeof(cname));
        i32 req_idx = -1;
        bool has_idx = za_json_get_i32(body, "char_idx", &req_idx);

        u32 ci = ZA_INVALID_INDEX;
        if (has_idx && req_idx >= 0 && (u32)req_idx < scene->char_count) {
            ci = (u32)req_idx;
        } else if (has_name && cname[0] != '\0') {
            for (u32 i = 0; i < scene->char_count; ++i) {
                if (_stricmp(scene->chars[i].name, cname) == 0) { ci = i; break; }
            }
        }

        if (clear) {
            if (ci < scene->char_count) {
                scene->chars[ci].role_flags &= ~ZA_CHAR_POSE_LOCK;
            } else {
                for (u32 i = 0; i < scene->char_count; ++i) {
                    scene->chars[i].role_flags &= ~ZA_CHAR_POSE_LOCK;
                }
            }
            snprintf(resp, sizeof(resp), "{\"ok\":true,\"cleared\":true,\"char_idx\":%u}", ci);
            za_mcp_send_http(sock, 200, "OK", resp);
            return;
        }

        if (ci == ZA_INVALID_INDEX) {
            if (has_idx || has_name) {
                za_mcp_send_http(sock, 400, "Bad Request", "{\"ok\":false,\"error\":\"char_not_found\"}");
                return;
            }
            ci = scene->player_idx < scene->char_count ? scene->player_idx : 0u;
        }

        za_char_runtime *ch = &scene->chars[ci];
        u32 anim_idx = ch->active_anim_idx;
        i32 req_anim = -1;
        char clip[32] = { 0 };
        if (za_json_get_i32(body, "anim_idx", &req_anim) && req_anim >= 0 && (u32)req_anim < scene->anim_count) {
            anim_idx = (u32)req_anim;
        } else if (za_json_get_str(body, "clip", clip, sizeof(clip))) {
            if (_stricmp(clip, "idle") == 0) anim_idx = ch->idle_anim_idx;
            else if (_stricmp(clip, "walk") == 0) anim_idx = ch->walk_anim_idx;
            else if (_stricmp(clip, "run") == 0) anim_idx = ch->run_anim_idx;
            else if (_stricmp(clip, "wave") == 0) anim_idx = ch->wave_anim_idx;
            else if (_stricmp(clip, "talk") == 0) anim_idx = ch->talk_anim_idx;
            else {
                za_mcp_send_http(sock, 400, "Bad Request", "{\"ok\":false,\"error\":\"invalid_clip\"}");
                return;
            }
        }
        if (anim_idx >= scene->anim_count) {
            za_mcp_send_http(sock, 400, "Bad Request", "{\"ok\":false,\"error\":\"anim_out_of_range\"}");
            return;
        }
        f32 t = 0.0f;
        (void)za_json_get_f32(body, "time", &t);
        if (t < 0.0f) t = 0.0f;
        f32 yaw = ch->yaw;
        if (za_json_get_f32(body, "yaw", &yaw)) ch->yaw = yaw;

        ch->active_anim_idx = anim_idx;
        ch->anim_time = t;
        ch->role_flags |= ZA_CHAR_POSE_LOCK;

        char esc_name[96];
        za_json_escape(esc_name, sizeof(esc_name), ch->name);
        snprintf(resp, sizeof(resp),
            "{\"ok\":true,\"char_idx\":%u,\"name\":\"%s\",\"anim_idx\":%u,\"time\":%.3f,\"locked\":true}",
            ci, esc_name, anim_idx, t);
        za_mcp_send_http(sock, 200, "OK", resp);
        return;
    }

    if (strcmp(method, "POST") == 0 && plen == 5 && strncmp(path, "/shot", 5) == 0) {
        char shot_path[512] = { 0 };
        if (!za_json_get_str(body, "path", shot_path, sizeof(shot_path)) || shot_path[0] == '\0') {
            za_mcp_send_http(sock, 400, "Bad Request", "{\"ok\":false,\"error\":\"missing_path\"}");
            return;
        }
        if (!renderer) {
            za_mcp_send_http(sock, 500, "Internal Server Error", "{\"ok\":false,\"error\":\"no_renderer\"}");
            return;
        }
        i32 w = 0, h = 0;
        za_renderer_size(renderer, &w, &h);
        if (w <= 0 || h <= 0) {
            za_mcp_send_http(sock, 500, "Internal Server Error", "{\"ok\":false,\"error\":\"invalid_size\"}");
            return;
        }
        za_result wr = za_renderer_save_png(renderer, shot_path);
        if (wr == ZA_ERR_GFX) {
            za_mcp_send_http(sock, 500, "Internal Server Error", "{\"ok\":false,\"error\":\"readback_failed\"}");
            return;
        }
        if (wr != ZA_OK) {
            za_mcp_send_http(sock, 500, "Internal Server Error", "{\"ok\":false,\"error\":\"png_write_failed\"}");
            return;
        }
        u64 fbytes = za_mcp_file_size(shot_path);
        char esc_path[768];
        za_json_escape(esc_path, sizeof(esc_path), shot_path);
        snprintf(resp, sizeof(resp),
            "{\"ok\":true,\"path\":\"%s\",\"width\":%d,\"height\":%d,\"bytes\":%llu}",
            esc_path, w, h, (unsigned long long)fbytes);
        za_mcp_send_http(sock, 200, "OK", resp);
        return;
    }

    za_mcp_send_http(sock, 404, "Not Found", "{\"ok\":false,\"error\":\"not_found\"}");
}

static i32 za_mcp_parse_content_length(const char *hdr, size_t hdr_len) {
    const char *p = hdr;
    const char *end = hdr + hdr_len;
    while (p < end) {
        const char *nl = (const char *)memchr(p, '\n', (size_t)(end - p));
        size_t line_len = nl ? (size_t)(nl - p) : (size_t)(end - p);
        if (line_len >= 15 && _strnicmp(p, "Content-Length:", 15) == 0) {
            const char *v = p + 15;
            while (v < p + line_len && (*v == ' ' || *v == '\t')) ++v;
            int len = atoi(v);
            return len > 0 ? len : 0;
        }
        if (!nl) break;
        p = nl + 1;
    }
    return 0;
}

static void za_mcp_close_client(za_mcp_client *c) {
    if (c->sock != INVALID_SOCKET) {
        closesocket(c->sock);
        c->sock = INVALID_SOCKET;
    }
    c->recv_len = 0;
}

za_result za_mcp_create(za_mcp **out, za_arena *arena, u16 port) {
    if (!out) return ZA_ERR_INVALID;
    *out = NULL;
    if (port == 0u) return ZA_OK;
    if (!arena) return ZA_ERR_INVALID;

    za_mcp *mcp = ZA_PUSH_STRUCT(arena, za_mcp);
    if (!mcp) return ZA_ERR_MEMORY;
    mcp->listen_sock = INVALID_SOCKET;
    mcp->port = port;
    for (int i = 0; i < ZA_MCP_MAX_CLIENTS; ++i) mcp->clients[i].sock = INVALID_SOCKET;

    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return ZA_ERR_NET;
    mcp->wsa_init = true;

    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) { za_mcp_destroy(mcp); return ZA_ERR_NET; }

    int reuse = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&reuse, (int)sizeof(reuse));

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);

    if (bind(s, (struct sockaddr *)&addr, (int)sizeof(addr)) == SOCKET_ERROR ||
        listen(s, 8) == SOCKET_ERROR) {
        closesocket(s);
        za_mcp_destroy(mcp);
        return ZA_ERR_NET;
    }

    u_long nonblock = 1u;
    ioctlsocket(s, FIONBIO, &nonblock);
    mcp->listen_sock = s;
    *out = mcp;
    za_log("[mcp] listening on http://127.0.0.1:%u\n", (unsigned)port);
    return ZA_OK;
}

void za_mcp_destroy(za_mcp *mcp) {
    if (!mcp) return;
    for (int i = 0; i < ZA_MCP_MAX_CLIENTS; ++i) za_mcp_close_client(&mcp->clients[i]);
    if (mcp->listen_sock != INVALID_SOCKET) {
        closesocket(mcp->listen_sock);
        mcp->listen_sock = INVALID_SOCKET;
    }
    if (mcp->wsa_init) {
        WSACleanup();
        mcp->wsa_init = false;
    }
}

void za_mcp_poll(
    za_mcp *mcp,
    za_scene *scene,
    za_game *game,
    const za_camera_state *cam,
    za_renderer *renderer,
    const za_game_snapshot *snap,
    const za_mcp_frame_info *info
) {
    if (!mcp || mcp->listen_sock == INVALID_SOCKET) return;

    for (int tries = 0; tries < ZA_MCP_MAX_CLIENTS; ++tries) {
        SOCKET cli = accept(mcp->listen_sock, NULL, NULL);
        if (cli == INVALID_SOCKET) break;
        int slot = -1;
        for (int i = 0; i < ZA_MCP_MAX_CLIENTS; ++i) {
            if (mcp->clients[i].sock == INVALID_SOCKET) { slot = i; break; }
        }
        if (slot < 0) {
            za_mcp_send_http(cli, 503, "Service Unavailable", "{\"ok\":false,\"error\":\"busy\"}");
            closesocket(cli);
            break;
        }
        u_long nonblock = 1u;
        ioctlsocket(cli, FIONBIO, &nonblock);
        mcp->clients[slot].sock = cli;
        mcp->clients[slot].recv_len = 0;
    }

    for (int i = 0; i < ZA_MCP_MAX_CLIENTS; ++i) {
        za_mcp_client *c = &mcp->clients[i];
        if (c->sock == INVALID_SOCKET) continue;

        if (c->recv_len >= ZA_MCP_RECV_CAP - 1u) {
            za_mcp_send_http(c->sock, 413, "Payload Too Large", "{\"ok\":false,\"error\":\"too_large\"}");
            za_mcp_close_client(c);
            continue;
        }

        int n = recv(c->sock, c->recv_buf + c->recv_len, (int)(ZA_MCP_RECV_CAP - 1u - c->recv_len), 0);
        if (n > 0) {
            c->recv_len += (size_t)n;
            c->recv_buf[c->recv_len] = '\0';
        } else if (n == 0) {
            za_mcp_close_client(c);
            continue;
        } else {
            int err = WSAGetLastError();
            if (err != WSAEWOULDBLOCK) {
                za_mcp_close_client(c);
                continue;
            }
        }

        const char *hdr_end = strstr(c->recv_buf, "\r\n\r\n");
        if (!hdr_end) continue;
        size_t hdr_len = (size_t)(hdr_end - c->recv_buf);
        size_t body_off = hdr_len + 4u;
        i32 content_len = za_mcp_parse_content_length(c->recv_buf, hdr_len);
        if (c->recv_len < body_off + (size_t)content_len) continue;

        char method[16] = { 0 };
        char req_path[256] = { 0 };
        const char *sp1 = strchr(c->recv_buf, ' ');
        if (!sp1 || (size_t)(sp1 - c->recv_buf) >= sizeof(method) || sp1 > hdr_end) {
            za_mcp_send_http(c->sock, 400, "Bad Request", "{\"ok\":false,\"error\":\"bad_request\"}");
            za_mcp_close_client(c);
            continue;
        }
        size_t mlen = (size_t)(sp1 - c->recv_buf);
        memcpy(method, c->recv_buf, mlen);
        method[mlen] = '\0';

        const char *pstart = sp1 + 1;
        const char *sp2 = strchr(pstart, ' ');
        if (!sp2 || sp2 > hdr_end) {
            za_mcp_send_http(c->sock, 400, "Bad Request", "{\"ok\":false,\"error\":\"bad_request\"}");
            za_mcp_close_client(c);
            continue;
        }
        size_t plen = (size_t)(sp2 - pstart);
        if (plen >= sizeof(req_path)) plen = sizeof(req_path) - 1u;
        memcpy(req_path, pstart, plen);
        req_path[plen] = '\0';

        za_mcp_handle_request(c->sock, method, req_path, c->recv_buf + body_off,
                              scene, game, cam, renderer, snap, info);
        za_mcp_close_client(c);
    }
}
