#include "za_renderer_internal.h"
#include "za_targets.h"
#include "za_gpu_scene.h"
#include "za_shaders.h"
#include "za_dxr.h"
#include "za_rt_meter.h"
#include "za_preload.h"

#define ZA_PETAL_COUNT   160u

typedef enum za_pass {
    ZA_PASS_SHADOW,
    ZA_PASS_PREPASS,
    ZA_PASS_COLOR,
    ZA_PASS_OUTLINE
} za_pass;

typedef struct za_cb_frame {
    za_mat4 view;
    za_mat4 proj;
    za_mat4 view_proj;
    za_mat4 inv_view_proj;
    za_mat4 shadow_vp;
    za_vec4 cam_pos;
    za_vec4 cam_params;
    za_vec4 sun_dir;
    za_vec4 viewport;
    za_vec4 sky_zenith;
    za_vec4 sky_mid;
    za_vec4 sky_horizon;
    za_vec4 sun_color;
    za_vec4 ambient_tint;
    za_vec4 shadow_tint;
    za_vec4 deep_tint;
    za_vec4 bounce_tint;
    za_vec4 fog_color;
    za_vec4 rt_params;
    za_vec4 char_feet[ZA_MAX_CONTACTS];
    u32     shadow_rows[32];
    za_vec4 sun_grid;
    u32     scene_flags, inside, gi_origin[2];
    u32     gi_limit[2], pad[2];
    u32     contact_tiles[16*16];
    u8      doors[ZA_MAX_ROOMS];
    za_vec4 frontage[ZA_MAX_ROOMS];
} za_cb_frame;

typedef struct za_cb_draw {
    za_mat4 model;
    za_vec4 tint;
    u32     flags[4];
    za_vec4 extra;
} za_cb_draw;

typedef struct za_cb_bones {
    za_mat4 bones[ZA_MAX_BONES];
} za_cb_bones;

typedef struct za_cb_char {
    za_vec4 hair_color;
    za_vec4 skin_color;
    za_vec4 cloth_color;
    za_vec4 trim_color;
    za_vec4 eye_color;
    za_vec4 shoe_color;
    za_vec4 face_params;
    za_vec4 eye_params;
    za_vec4 char_fwd;
    za_vec4 char_right;
    u32 hair_rgb, coat_rgb, indoor, padding;
} za_cb_char;

_Static_assert((sizeof(za_cb_frame) % 16) == 0, "za_cb_frame 16B align");
_Static_assert((sizeof(za_cb_draw)  % 16) == 0, "za_cb_draw 16B align");
_Static_assert((sizeof(za_cb_bones) % 16) == 0, "za_cb_bones 16B align");
_Static_assert((sizeof(za_cb_char)  % 16) == 0, "za_cb_char 16B align");

_Static_assert(sizeof(za_cb_draw) == ZA_DRAW_WORDS * sizeof(u32), "root constants match cbDraw");

typedef struct za_char_draw {
    u64 bones, params;
    bool visible, casts_shadow;
} za_char_draw;

struct za_renderer {
    za_gpu12 device;
    za_frame_targets frame;
    za_target *bound_output;
    u64 output_serial;
    za_gpu_scene gpu;
    za_ray_scene world;
    za_ray_targets rays;
    za_shader_set sh;
    za_rt_meter meter;
    za_char_draw characters[ZA_MAX_CHARS];
    za_render_stats stats;
    za_rt_backend backend;
    UINT ray_divisor, history_frames;
    bool rays_failed, allow_reuse;
#ifdef ZA_VALIDATE_GPU
    bool force_full_rays;
#endif
    za_mat4 last_inverse;
    za_vec3 last_eye;
    za_vec4 last_sun;
    za_mood last_mood;
    i32 width, height;
    f32 time_acc;
};

/* General 4x4 inverse for column-major matrix (inv_view_proj ray reconstruction). */
static za_mat4 za_mat4_inverse(za_mat4 src) {
    const f32 *m = src.m;
    f32 inv[16];
    inv[0]  =  m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
    inv[4]  = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
    inv[8]  =  m[4]*m[9]*m[15]  - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
    inv[12] = -m[4]*m[9]*m[14]  + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
    inv[1]  = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
    inv[5]  =  m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
    inv[9]  = -m[0]*m[9]*m[15]  + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
    inv[13] =  m[0]*m[9]*m[14]  - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
    inv[2]  =  m[1]*m[6]*m[15]  - m[1]*m[7]*m[14]  - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7]  - m[13]*m[3]*m[6];
    inv[6]  = -m[0]*m[6]*m[15]  + m[0]*m[7]*m[14]  + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7]  + m[12]*m[3]*m[6];
    inv[10] =  m[0]*m[5]*m[15]  - m[0]*m[7]*m[13]  - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7]  - m[12]*m[3]*m[5];
    inv[14] = -m[0]*m[5]*m[14]  + m[0]*m[6]*m[13]  + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6]  + m[12]*m[2]*m[5];
    inv[3]  = -m[1]*m[6]*m[11]  + m[1]*m[7]*m[10]  + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7]   + m[9]*m[3]*m[6];
    inv[7]  =  m[0]*m[6]*m[11]  - m[0]*m[7]*m[10]  - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7]   - m[8]*m[3]*m[6];
    inv[11] = -m[0]*m[5]*m[11]  + m[0]*m[7]*m[9]   + m[4]*m[1]*m[11] - m[4]*m[3]*m[9]  - m[8]*m[1]*m[7]   + m[8]*m[3]*m[5];
    inv[15] =  m[0]*m[5]*m[10]  - m[0]*m[6]*m[9]   - m[4]*m[1]*m[10] + m[4]*m[2]*m[9]  + m[8]*m[1]*m[6]   - m[8]*m[2]*m[5];

    f32 det = m[0]*inv[0] + m[1]*inv[4] + m[2]*inv[8] + m[3]*inv[12];
    if (fabsf(det) < 1e-8f) return za_mat4_id();
    f32 idet = 1.0f / det;
    za_mat4 out;
    for (int i = 0; i < 16; ++i) out.m[i] = inv[i] * idet;
    return out;
}

za_gpu12 *za_renderer_gpu(za_renderer *r) {
    return &r->device;
}

#ifdef ZA_VALIDATE_GPU
void za_renderer_force_full_rays(za_renderer *r, bool full) {
    r->force_full_rays = full;
}
#endif

static bool output_bound(const za_renderer *r) {
    return r->device.recording && r->bound_output && r->output_serial == r->device.submitted;
}

static za_target *backbuffer(za_renderer *r) {
    if (output_bound(r)) return r->bound_output;
    if (!za_gpu_finish_present(&r->device)) return NULL;
    IDXGISwapChain3 *swap = r->device.swap;
    return &r->frame.back[swap ? IDXGISwapChain3_GetCurrentBackBufferIndex(swap) : 0];
}

u32 za_renderer_reload_shaders(za_renderer *r) {
    if (!r || !za_gpu_idle(&r->device)) return 0;
    bool had_dxr = r->sh.dxr[0] != NULL;
    UINT count = za_shaders_load(&r->sh, &r->device, r->backend != ZA_RT_COMPUTE, NULL);
    if (count && !had_dxr && r->sh.dxr[0]) {
        za_ray_scene_release(&r->world);
        za_rays_release(&r->rays);
    }
    if (count) r->rays.primed = false;
    if (count) r->rays_failed = false;
    return count;
}

static za_result init_device(za_renderer *r, void *hwnd, i32 w, i32 h, const za_config *cfg) {
    r->width = ZA_MAX(16, w);
    r->height = ZA_MAX(16, h);
    r->backend = cfg->rt_backend;
    r->allow_reuse = !cfg->disable_ray_reuse;
    r->ray_divisor = cfg->rt_balanced ? 3u : 2u;
    if (!za_gpu_init(&r->device, (HWND)hwnd, r->width, r->height, cfg) ||
        !za_frame_create(&r->device, &r->frame, r->width, r->height)) {
        return ZA_ERR_GFX;
    }
    return ZA_OK;
}

za_result za_renderer_create(za_renderer **out, za_arena *arena, void *hwnd, i32 w, i32 h, const za_config *cfg) {
    if (!out || !arena || !cfg) return ZA_ERR_INVALID;
    *out = NULL;
    za_renderer *r = ZA_PUSH_STRUCT(arena, za_renderer);
    if (!r) return ZA_ERR_MEMORY;
    za_result result = init_device(r, hwnd, w, h, cfg);
    if (result == ZA_OK && !za_renderer_reload_shaders(r)) result = ZA_ERR_GFX;
    if (result != ZA_OK) {
        za_renderer_destroy(r);
        return result;
    }
    *out = r;
    return ZA_OK;
}

void za_renderer_destroy(za_renderer *r) {
    if (!r) return;
    za_gpu_idle(&r->device);
    za_rt_meter_destroy(&r->meter);
    za_ray_scene_release(&r->world);
    za_gpu_scene_release(&r->gpu);
    za_shaders_release(&r->sh);
    za_rays_release(&r->rays);
    za_frame_release(&r->frame);
    za_gpu_shutdown(&r->device);
}

za_result za_renderer_resize(za_renderer *r, i32 w, i32 h) {
    if (!r || w <= 0 || h <= 0) return ZA_ERR_INVALID;
    w = ZA_MAX(w, 16);
    h = ZA_MAX(h, 16);
    if (w == r->width && h == r->height && r->frame.back[0].tex) return ZA_OK;
    za_gpu12 *g = &r->device;
    if (!za_gpu_idle(g)) return ZA_ERR_GFX;
    za_rays_release(&r->rays);
    za_frame_release(&r->frame);
    r->bound_output = NULL;
    if (g->swap && !ZA_DX(IDXGISwapChain3_ResizeBuffers(g->swap, ZA_BUFFERS, w, h, ZA_LDR, g->swap_flags))) return ZA_ERR_GFX;
    if (!za_frame_create(g, &r->frame, w, h)) return ZA_ERR_GFX;
    r->width = w;
    r->height = h;
    r->rays_failed = false;
    return ZA_OK;
}

static za_result upload_scene(za_renderer *r, za_scene *scene, za_vertex_pack *packs,
                              ID3D12PipelineState *linear, ID3D12PipelineState *srgb) {
    if (!r || !scene || (scene->mesh_count && !scene->meshes) ||
        (scene->tex_count && !scene->textures) || scene->char_count > ZA_MAX_CHARS) return ZA_ERR_INVALID;
    if (!za_gpu_idle(&r->device)) return ZA_ERR_GFX;
    za_ray_scene_release(&r->world);
    za_rays_release(&r->rays);
    za_gpu_scene_release(&r->gpu);
    r->rays_failed = false;
    za_result res = za_gpu_scene_load(&r->gpu, &r->device, scene, linear, srgb, packs);
    if (res != ZA_OK) return res;
    za_log("[gfx] uploaded scene: %u tex, %u meshes, %u rigs\n",
           r->gpu.tex_count, r->gpu.mesh_count, r->gpu.rig_count);
    return ZA_OK;
}

static bool za_prepare_rays(za_renderer *r, const za_scene *scene, const za_sun_data *prepared) {
    za_gpu12 *g = &r->device;
    if (!scene->rt_enabled || !scene->bvh.tri_count || !r->sh.rays_ready || g->warp) {
        if (r->world.triangles || r->rays.raw[0].tex) {
            if (!za_gpu_idle(g)) return false;
            za_ray_scene_release(&r->world);
            za_rays_release(&r->rays);
        }
        r->rays_failed = false;
        return false;
    }
    if (r->rays_failed) return false;
    if ((!r->world.triangles && !za_ray_scene_build(g, &r->world, scene, r->sh.dxr[0] != NULL, prepared)) ||
        (!r->rays.raw[0].tex && !za_rays_create(g, &r->rays, &r->frame, r->ray_divisor,
                                                   r->allow_reuse && !r->world.tlas))) {
        za_log("[gfx] ray setup failed, using shadow maps\n");
        za_ray_scene_release(&r->world);
        r->rays_failed = true;
        return false;
    }
    return true;
}

za_result za_renderer_upload_scene(za_renderer *r, za_scene *scene) {
    if (!r || !scene || (scene->mesh_count && !scene->meshes)) return ZA_ERR_INVALID;
    za_vertex_pack *packs = za_pack_scenery(scene);
    za_result result = upload_scene(r, scene, packs, r->sh.graphics[PIPE_MIP], r->sh.graphics[PIPE_MIP_SRGB]);
    za_free_packs(packs, scene->mesh_count);
    return result;
}

typedef struct za_initial_scene {
    za_renderer *renderer;
    za_preload *job;
    u64 transfer_ticks;
    za_result result;
} za_initial_scene;

static void upload_initial(void *context, ID3D12PipelineState *linear, ID3D12PipelineState *srgb) {
    za_initial_scene *s = context;
    u64 start = za_time_now();
    s->result = upload_scene(s->renderer, s->job->scene, s->job->packs, linear, srgb);
    s->transfer_ticks = za_time_now() - start;
}

za_result za_renderer_start(za_renderer **out, za_arena *arena, za_arena *upload, za_scene *scene,
                            void *hwnd, i32 w, i32 h, const za_config *cfg, za_boot_times *times) {
    if (!out || !arena || !upload || !scene || !cfg || !times || arena == upload) return ZA_ERR_INVALID;
    *out = NULL;
    za_renderer *r = ZA_PUSH_STRUCT(arena, za_renderer);
    if (!r) return ZA_ERR_MEMORY;

    /* Allocate the renderer before handing both arenas to the worker. Join
       even after a device failure so no jobs outlive the caller's memory. */
    za_preload job = { .arena = arena, .upload = upload, .scene = scene, .cfg = cfg };
    za_preload_start(&job);
    za_result result = init_device(r, hwnd, w, h, cfg);
    times->device = za_time_now();
    za_result loaded = za_preload_join(&job);
    times->scene = za_time_now();
    if (result == ZA_OK) result = loaded;
    if (result == ZA_OK) {
        za_initial_scene first = { r, &job, 0, ZA_ERR_GFX };
        za_mip_job upload_job = { upload_initial, &first };
        u32 stages = za_shaders_load(&r->sh, &r->device, r->backend != ZA_RT_COMPUTE, &upload_job);
        result = stages ? first.result : ZA_ERR_GFX;
        times->transfer_ticks = first.transfer_ticks;
    }
    times->uploaded = za_time_now();
    if (result == ZA_OK) {
        if (scene->rt_enabled) za_prepare_rays(r, scene, &job.sunlight);
        *out = r;
    } else {
        za_renderer_destroy(r);
    }
    za_preload_release(&job);
    return result;
}

static UINT za_get_srv(const za_renderer *r, u32 index, bool *cutout) {
    const za_gpu_tex *tex = index < r->gpu.tex_count ? &r->gpu.textures[index] : NULL;
    *cutout = tex && (tex->flags & ZA_TEX_CUTOUT) != 0;
    return tex ? VIEW_MATERIALS + index : VIEW_WHITE;
}

static void za_fill_mood(za_cb_frame *cb, za_mood mood) {
    if (mood == ZA_MOOD_GOLDEN) {
        cb->sky_zenith   = za_v4(0.111f, 0.151f, 0.399f, 0.0f);
        cb->sky_mid      = za_v4(0.687f, 0.280f, 0.374f, 1.0f);
        cb->sky_horizon  = za_v4(1.000f, 0.494f, 0.259f, 1.0f / (f32)ZA_SHADOW_SIZE);
        cb->sun_color    = za_v4(1.000f, 0.891f, 0.666f, 12.0f);
        cb->ambient_tint = za_v4(0.470f, 0.293f, 0.488f, 0.0021f);
        cb->shadow_tint  = za_v4(0.157f, 0.111f, 0.267f, 0.78f);
        cb->deep_tint    = za_v4(0.049f, 0.036f, 0.125f, 1.06f);
        cb->bounce_tint  = za_v4(1.000f, 0.482f, 0.235f, 0.28f);
        cb->fog_color    = za_v4(0.840f, 0.480f, 0.400f, 0.11f);
    } else if (mood == ZA_MOOD_DUSK) {
        cb->sky_zenith   = za_v4(0.033f, 0.036f, 0.148f, 1.0f);
        cb->sky_mid      = za_v4(0.157f, 0.087f, 0.239f, 0.0f);
        cb->sky_horizon  = za_v4(0.701f, 0.235f, 0.227f, 1.0f / (f32)ZA_SHADOW_SIZE);
        cb->sun_color    = za_v4(1.000f, 0.354f, 0.157f, 12.0f);
        cb->ambient_tint = za_v4(0.198f, 0.160f, 0.349f, 0.0022f);
        cb->shadow_tint  = za_v4(0.072f, 0.056f, 0.164f, 0.78f);
        cb->deep_tint    = za_v4(0.020f, 0.017f, 0.062f, 1.05f);
        cb->bounce_tint  = za_v4(1.000f, 0.465f, 0.198f, 0.30f);
        cb->fog_color    = za_v4(0.380f, 0.220f, 0.320f, 0.12f);
    } else {
        cb->sky_zenith   = za_v4(0.066f, 0.276f, 0.752f, 0.0f);
        cb->sky_mid      = za_v4(0.208f, 0.494f, 0.891f, 0.0f);
        cb->sky_horizon  = za_v4(0.828f, 0.908f, 0.966f, 1.0f / (f32)ZA_SHADOW_SIZE);
        cb->sun_color    = za_v4(1.000f, 0.916f, 0.762f, 14.0f);
        cb->ambient_tint = za_v4(0.592f, 0.701f, 0.916f, 0.0029f);
        cb->shadow_tint  = za_v4(0.365f, 0.440f, 0.680f, 0.72f);
        cb->deep_tint    = za_v4(0.170f, 0.232f, 0.460f, 1.08f);
        cb->bounce_tint  = za_v4(0.910f, 0.752f, 0.580f, 0.24f);
        cb->fog_color    = za_v4(0.828f, 0.908f, 0.966f, 0.08f);
    }
}

/* A longer, higher-contrast view across the canal. Keep the coastal
   palette and camera behavior unchanged in existing scenes. */
static void za_city_light(za_cb_frame *cb, za_mood mood) {
    cb->sun_color.w = 18.0f;
    cb->ambient_tint.w = 0.0031f;
    if (mood == ZA_MOOD_DAY) {
        cb->sky_zenith  = za_v4(0.022f, 0.133f, 0.562f, 0);
        cb->sky_mid     = za_v4(0.041f, 0.375f, 0.917f, 0);
        cb->ambient_tint = za_v4(0.365f, 0.509f, 0.885f, 0.00135f);
        cb->shadow_tint = za_v4(0.292f, 0.326f, 0.580f, 0.78f);
        cb->fog_color   = za_v4(0.487f, 0.694f, 0.975f, 0.065f);
        cb->sun_color   = za_v4(1.38f, 1.24f, 1.02f, 24.0f);
    } else if (mood == ZA_MOOD_GOLDEN) {
        cb->sun_color = za_v4(1.72f, 0.91f, 0.475f, 12.0f);
        cb->sky_mid = za_v4(0.73f, 0.298f, 0.321f, 1);
        cb->shadow_tint = za_v4(0.199f, 0.124f, 0.305f, 0.78f);
        cb->fog_color = za_v4(0.837f, 0.38f, 0.24f, 0.095f);
    } else {
        cb->sky_zenith = za_v4(0.011f, 0.022f, 0.109f, 1);
        cb->sky_mid = za_v4(0.064f, 0.135f, 0.394f, 0);
        cb->sky_horizon = za_v4(0.75f, 0.292f, 0.387f, 1.0f / (f32)ZA_SHADOW_SIZE);
        cb->sun_color = za_v4(0.332f, 0.337f, 0.638f, 10.0f);
        cb->ambient_tint = za_v4(0.105f, 0.197f, 0.406f, 0.0037f);
        cb->shadow_tint = za_v4(0.064f, 0.082f, 0.245f, 0.79f);
        cb->fog_color = za_v4(0.165f, 0.232f, 0.503f, 0.105f);
        cb->bounce_tint.w = 0.46f;
        cb->deep_tint.w = 0.73f;
    }
}

static za_mat4 za_compute_shadow_vp(za_vec3 focus, za_vec3 sun_dir, f32 half_ext) {
    za_vec3 l = za_v3_norm(sun_dir);
    if (za_v3_len_sq(l) < 0.01f) l = za_v3_norm(za_v3(0.45f, 0.78f, 0.35f));
    za_vec3 up = fabsf(l.y) > 0.95f ? za_v3(0.0f, 0.0f, -1.0f) : za_v3(0.0f, 1.0f, 0.0f);
    f32 texel_world = (half_ext * 2.0f) / (f32)ZA_SHADOW_SIZE;
    za_mat4 view_base = za_mat4_look_at_rh(za_v3_scale(l, 70.0f), za_v3(0.0f, 0.0f, 0.0f), up);
    za_vec3 f_ls = za_mat4_mul_point(view_base, focus);
    f_ls.x = floorf(f_ls.x / texel_world) * texel_world;
    f_ls.y = floorf(f_ls.y / texel_world) * texel_world;
    za_mat4 ortho = za_mat4_ortho_rh_zo(f_ls.x - half_ext, f_ls.x + half_ext,
                                        f_ls.y - half_ext, f_ls.y + half_ext,
                                        2.0f, 160.0f);
    return za_mat4_mul(ortho, view_base);
}

static void za_upload_char_cb(za_renderer *r, za_char_draw *draw,
                              const za_char_runtime *ch, const za_gpu_rig *gr, bool indoor) {
    draw->bones = za_constants(&r->device, ch->bone_mats, gr->palette_size * sizeof(ch->bone_mats[0]));

    za_cb_char cc = { 0 };
    cc.hair_rgb = ch->hair_rgb;
    cc.coat_rgb = ch->coat_rgb;
    cc.indoor = indoor;
    cc.hair_color  = gr->hair_color;
    cc.skin_color  = gr->skin_color;
    cc.cloth_color = gr->cloth_color;
    cc.trim_color  = gr->trim_color;
    cc.eye_color   = gr->eye_color;
    cc.shoe_color  = gr->shoe_color;
    cc.face_params = za_v4(ch->blink, ch->smile, ch->mouth_open, ch->blush);
    cc.eye_params  = za_v4(ch->eye_yaw, ch->eye_pitch, (f32)gr->eye_variant, (f32)gr->hair_style);
    cc.char_fwd    = za_v4(-sinf(ch->yaw), 0.0f, -cosf(ch->yaw), gr->height);
    cc.char_right  = za_v4(cosf(ch->yaw), 0.0f, -sinf(ch->yaw), gr->head_y);
    draw->params = za_constants(&r->device, &cc, sizeof(cc));
}

/* When RT owns static shadows, most of the raster shadow map is empty.
   Project each possible caster into a 32x32 mask with a PCF border. */
static void za_mark_shadow_tiles(za_cb_frame *cb, za_aabb bounds) {
    za_aabb clip = za_aabb_transform(bounds, cb->shadow_vp);
    const f32 border = 3.0f / ZA_SHADOW_SIZE;
    u32 x0 = (u32)za_clampf((0.5f + 0.5f * clip.min.x - border) * 32, 0, 31);
    u32 x1 = (u32)za_clampf((0.5f + 0.5f * clip.max.x + border) * 32, 0, 31);
    u32 y0 = (u32)za_clampf((0.5f - 0.5f * clip.max.y - border) * 32, 0, 31);
    u32 y1 = (u32)za_clampf((0.5f - 0.5f * clip.min.y + border) * 32, 0, 31);
    u32 mask = (UINT32_MAX << x0) & (UINT32_MAX >> (31u - x1));
    for (u32 y = y0; y <= y1; ++y) cb->shadow_rows[y] |= mask;
}

/* Enclosed floors use baked surfaces and the live character shadow map.
   Only visible actors read ray-traced indirect light in this case. Keep
   absolute pixel coordinates so the guide, IGN and texture LOD stay exact. */
typedef struct za_ray_window {
    u32 left, top, right, bottom;
    bool confined;
} za_ray_window;

static za_vec4 projected_rect(const za_cb_frame *cb, za_aabb b, u32 w, u32 h) {
    f32 x0 = (f32)w, y0 = (f32)h, x1 = 0, y1 = 0;
    for (u32 i=0; i<8; ++i) {
        za_vec4 p = za_v4((i&1) ? b.max.x : b.min.x, (i&2) ? b.max.y : b.min.y,
                          (i&4) ? b.max.z : b.min.z, 1.f);
        za_vec4 q = za_mat4_mul_v4(cb->view_proj,p);
        if (!(q.w > cb->cam_params.x)) {
            /* The projected bounds can wrap as they cross the near plane. */
            return za_v4(0, 0, (f32)w, (f32)h);
        }
        f32 x = (f32)w*(.5f+.5f*q.x/q.w), y = (f32)h*(.5f-.5f*q.y/q.w);
        x0 = ZA_MIN(x0,x);
        y0 = ZA_MIN(y0,y);
        x1 = ZA_MAX(x1,x);
        y1 = ZA_MAX(y1,y);
    }
    return za_v4(x0, y0, x1, y1);
}

static void include_actor(za_ray_window *area, const za_cb_frame *cb, za_aabb b) {
    u32 w = (u32)cb->rt_params.y / 2, h = (u32)cb->rt_params.z / 2;
    za_vec4 rect = projected_rect(cb, b, w, h);
    f32 x0 = rect.x, y0 = rect.y, x1 = rect.z, y1 = rect.w;
    /* One bilinear texel plus two denoiser taps and one rounding guard.
       Whole 16x16 tiles keep the compute tracer's lane permutation intact. */
    u32 left = (u32)ZA_MAX(0.f,x0-4.f) & ~15u;
    u32 top = (u32)ZA_MAX(0.f,y0-4.f) & ~15u;
    u32 right = ZA_ALIGN_UP((u32)ceilf(ZA_MIN((f32)w,x1))+4u,16u);
    u32 bottom = ZA_ALIGN_UP((u32)ceilf(ZA_MIN((f32)h,y1))+4u,16u);
    area->left = ZA_MIN(area->left,left);
    area->top = ZA_MIN(area->top,top);
    area->right = ZA_MAX(area->right,ZA_MIN(right,w));
    area->bottom = ZA_MAX(area->bottom,ZA_MIN(bottom,h));
}

/* Each cell in screen space holds one bit per possible ground contact.
   Project all eight corners conservatively. A footprint crossing the
   near plane covers every tile so it cannot disappear at the camera. */
static void mark_contact(za_cb_frame *cb, za_aabb box, u32 index) {
    _Static_assert(ZA_MAX_CONTACTS <= 32, "one contact mask per cell");
    za_vec4 rect = projected_rect(cb, box, 16, 16);
    f32 x0 = rect.x, y0 = rect.y, x1 = rect.z, y1 = rect.w;
    UINT left = (UINT)za_clampf(x0-.05f, 0, 15), right = (UINT)za_clampf(x1+.05f, 0, 15);
    UINT top = (UINT)za_clampf(y0-.05f, 0, 15), bottom = (UINT)za_clampf(y1+.05f, 0, 15);
    for (UINT y = top; y <= bottom; ++y)
        for (UINT x = left; x <= right; ++x)
            cb->contact_tiles[y*16+x] |= 1u << index;
}

static void za_prepare_characters(za_renderer *r, const za_scene *scene,
                                  const za_camera_state *cam, za_cb_frame *cb, za_ray_window *area) {
    za_frustum light = za_frustum_from_vp(cb->shadow_vp);
    memset(cb->shadow_rows, 0, sizeof(cb->shadow_rows));
    memset(cb->char_feet, 0, sizeof(cb->char_feet));
    memset(cb->contact_tiles, 0, sizeof(cb->contact_tiles));
    u32 contacts = 0;
    for (u32 actor = 0; actor < scene->active_count; ++actor) {
        u32 i = scene->active_chars[actor];
        za_char_draw *draw = &r->characters[i];
        const za_char_runtime *ch = &scene->chars[i];
        draw->visible = draw->casts_shadow = false;
        if (ch->rig_idx >= r->gpu.rig_count) continue;
        if (!za_scene_needs_pose(scene, i)) continue;
        const za_gpu_rig *rig = &r->gpu.rigs[ch->rig_idx];
        if (!rig->mesh.vertices.SizeInBytes) continue;
        za_aabb bounds = za_gpu_rig_bounds(rig, ch);
        draw->visible = !(cam->hide_player && i == scene->player_idx) &&
                        za_frustum_test_aabb(&cam->frustum, bounds);
        draw->casts_shadow = za_frustum_test_aabb(&light, bounds);
        if (draw->casts_shadow && r->stats.rt_active) za_mark_shadow_tiles(cb, bounds);
        if (draw->visible || draw->casts_shadow) {
            bool indoor = (ch->role_flags & ZA_CHAR_HOST) || (i == scene->player_idx && scene->player_room);
            if (area->confined && draw->visible) {
                if (indoor) include_actor(area,cb,bounds);
                else area->confined = false;
            }
            za_upload_char_cb(r, draw, ch, rig, indoor);
        }

        /* The shadow can reach the edge of the picture before the actor does.
           Bound the actual influence of za_contact_disc_ao, independently of
           the mesh. Keep off-screen pedestrians out of the per-pixel loop. */
        const za_vec3 extent = { .42f, .30f, .42f };
        za_aabb footprint = { za_v3_sub(ch->pos, extent), za_v3_add(ch->pos, extent) };
        if (contacts < ZA_MAX_CONTACTS && za_frustum_test_aabb(&cam->frustum, footprint)) {
            mark_contact(cb, footprint, contacts);
            cb->char_feet[contacts++] = za_v4(ch->pos.x, ch->pos.y, ch->pos.z, extent.x);
        }
    }
    cb->rt_params.w = (f32)contacts;
    r->stats.ground_contacts = contacts;
}

static bool za_aabb_within_xz(za_aabb b, za_vec3 center, f32 radius) {
    f32 cx = ZA_CLAMP(center.x, b.min.x, b.max.x);
    f32 cz = ZA_CLAMP(center.z, b.min.z, b.max.z);
    f32 dx = cx - center.x;
    f32 dz = cz - center.z;
    return (dx * dx + dz * dz) <= (radius * radius);
}


typedef struct draw_state {
    const za_gpu_mesh *mesh;
    za_pipeline pipeline;
    UINT srv;
    const za_mat4 *model;
} draw_state;

static void draw_part(za_renderer *r, draw_state *last, const za_gpu_mesh *mesh, za_pipeline pipe,
                      UINT srv, const za_mat4 *model, const za_cb_draw *data, UINT offset, UINT count, UINT instances) {
    ID3D12GraphicsCommandList *cmd = r->device.cmd;
    if (mesh != last->mesh) {
        ID3D12GraphicsCommandList_IASetVertexBuffers(cmd, 0, 1, &mesh->vertices);
        ID3D12GraphicsCommandList_IASetIndexBuffer(cmd, &mesh->indices);
        if (mesh->attributes)
            ID3D12GraphicsCommandList_SetGraphicsRootShaderResourceView(cmd, ROOT_ATTRIBUTES, mesh->attributes);
        last->mesh = mesh;
    }
    if (pipe != last->pipeline) {
        ID3D12GraphicsCommandList_SetPipelineState(cmd, r->sh.graphics[pipe]);
        last->pipeline = pipe;
    }
    if (srv != last->srv) {
        za_bind_srv(&r->device, ROOT_TEXTURE, srv);
        last->srv = srv;
    }
    /* A mesh's consecutive parts share the same world matrix. */
    if (model == last->model) {
        ID3D12GraphicsCommandList_SetGraphicsRoot32BitConstants(cmd, ROOT_DRAW, ZA_DRAW_WORDS - 16, &data->tint, 16);
    } else {
        ID3D12GraphicsCommandList_SetGraphicsRoot32BitConstants(cmd, ROOT_DRAW, ZA_DRAW_WORDS, data, 0);
        last->model = model;
    }
    ID3D12GraphicsCommandList_DrawIndexedInstanced(cmd, count, instances, offset, 0, 0);
    ++r->stats.draw_calls;
    r->stats.triangles += (count / 3) * instances;
}

static za_pipeline static_pipeline(za_pass pass, bool water, bool foliage, bool cutout) {
    if (pass == ZA_PASS_SHADOW) return cutout ? PIPE_SHADOW_CUT : PIPE_SHADOW;
    if (pass == ZA_PASS_OUTLINE) return PIPE_OUTLINE;
    if (pass == ZA_PASS_PREPASS) return foliage ? PIPE_PRE_LEAVES : cutout ? PIPE_PRE_CUT : PIPE_PRE;
    if (water) return cutout || foliage ? PIPE_WATER_CUT : PIPE_WATER;
    return foliage ? PIPE_LEAVES : cutout ? PIPE_ENV_CUT : PIPE_ENV;
}

/* Match the only material differences consumed by ps_prepass. Water
   displaces vertices and cutouts require their original texture. */
static u32 depth_class(za_pass pass, u32 flags, u32 mat) {
    if (mat == ZA_MAT_WATER) return mat;
    if (pass == ZA_PASS_SHADOW || (flags & ZA_INST_INTERIOR)) return 0;
    return mat == ZA_MAT_EMISSIVE || mat == ZA_MAT_GLASS ? mat : 0;
}

static void za_draw_static_pass(za_renderer *r, const za_scene *scene, const za_camera_state *cam, za_pass pass_kind) {
    draw_state last = { NULL, PIPE_COUNT, ZA_INVALID_INDEX, NULL };
    static const za_mat4 identity = { { 1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1 } };
    u32 active_light = ZA_INVALID_INDEX, frontage = 0;
    for (u32 vi = 0; vi < scene->visible_inst_count; ++vi) {
        u32 idx = scene->visible_inst[vi];
        u32 mi = scene->inst_mesh_idx[idx];
        if (mi >= r->gpu.mesh_count) continue;
        const za_gpu_mesh *gm = &r->gpu.meshes[mi];
        if (!gm->vertices.SizeInBytes) continue;

        u32 iflags = scene->inst_flags[idx];
        if (pass_kind == ZA_PASS_SHADOW) {
            if ((iflags & ZA_INST_CAST_SHADOW) == 0u || (iflags & ZA_INST_WATER) != 0u) continue;
            if (!za_aabb_within_xz(scene->inst_bounds[idx], cam->aim, 38.0f)) continue;
        }
        if (pass_kind == ZA_PASS_OUTLINE) {
            if ((iflags & ZA_INST_NO_OUTLINE) != 0u) continue;
            if (!za_aabb_within_xz(scene->inst_bounds[idx], cam->eye, 58.0f)) continue;
        }

        if (pass_kind == ZA_PASS_COLOR) {
            /* t5 is free until bloom. Consecutive rooms share a single atlas. */
            u32 light = iflags & ZA_INST_INTERIOR ? r->gpu.room_light_idx : r->gpu.street_light_idx;
            UINT view = light < r->gpu.tex_count ? VIEW_MATERIALS + light : VIEW_WHITE;
            if (view != active_light) {
                za_bind_srv(&r->device, ROOT_BLOOM, view);
                active_light = view;
            }
        }
        bool world_space = !(iflags & ~(ZA_INST_SCENERY | ZA_INST_CAST_SHADOW | ZA_INST_NO_OUTLINE)) &&
                           !memcmp(&scene->inst_models[idx], &identity, sizeof(identity));
        u32 instances = 1;
        if (iflags & ZA_INST_FRONTAGE) {
            /* The builder groups identical porch kits. Culling preserves that
               order, so no frame-time sorting or secondary instance buffer. */
            while (vi + 1 < scene->visible_inst_count) {
                u32 next = scene->visible_inst[vi+1];
                if (scene->inst_mesh_idx[next] != mi || scene->inst_flags[next] != iflags ||
                    scene->inst_tex_idx[next] != scene->inst_tex_idx[idx] ||
                    scene->inst_tint[next] != scene->inst_tint[idx]) break;
                ++instances;
                ++vi;
            }
        }
        za_vec4 inst_tint = r->gpu.tints[idx];
        for (u32 s = 0; s < gm->submesh_count; ++s) {
            const za_gpu_submesh *sm = &gm->submeshes[s];
            if (sm->index_count == 0) continue;
            bool is_water = (iflags & ZA_INST_WATER) != 0u || sm->mat_type == ZA_MAT_WATER;
            bool is_foliage = (sm->mat_type == ZA_MAT_FOLIAGE) || (iflags & ZA_INST_SWAY) != 0u;
            if (pass_kind == ZA_PASS_SHADOW && is_water) continue;
            if (pass_kind == ZA_PASS_OUTLINE) {
                if (is_water || sm->mat_type == ZA_MAT_FOLIAGE || sm->mat_type == ZA_MAT_GLASS ||
                    sm->mat_type == ZA_MAT_EMISSIVE || sm->mat_type == ZA_MAT_TERRAIN ||
                    sm->mat_type == ZA_MAT_ROAD || sm->mat_type == ZA_MAT_SIGN) {
                    continue;
                }
            }

            u32 tex_id = scene->inst_tex_idx[idx] != ZA_INVALID_INDEX ? scene->inst_tex_idx[idx] : sm->tex_idx;
            bool cutout = false;
            UINT srv = za_get_srv(r, tex_id, &cutout);
            if (!is_foliage && srv != VIEW_WHITE && r->gpu.textures[tex_id].solid_white) srv = VIEW_WHITE;
            u32 count = sm->index_count;
            if (!cutout && !is_water && !is_foliage &&
                (pass_kind == ZA_PASS_PREPASS || pass_kind == ZA_PASS_SHADOW)) {
                srv = VIEW_WHITE;
                u32 key = depth_class(pass_kind, iflags, sm->mat_type);
                while (s + 1 < gm->submesh_count) {
                    const za_gpu_submesh *next = &gm->submeshes[s + 1];
                    if (next->index_offset != sm->index_offset + count || next->mat_type == ZA_MAT_FOLIAGE ||
                        key != depth_class(pass_kind, iflags, next->mat_type)) break;
                    u32 tex = scene->inst_tex_idx[idx] != ZA_INVALID_INDEX ? scene->inst_tex_idx[idx] : next->tex_idx;
                    if (tex < r->gpu.tex_count && (r->gpu.textures[tex].flags & ZA_TEX_CUTOUT)) break;
                    count += next->index_count;
                    ++s;
                }
            }
            bool has_tex = (srv != VIEW_WHITE);

            za_cb_draw dc;
            dc.model = scene->inst_models[idx];
            dc.tint = za_v4(inst_tint.x * sm->tint.x, inst_tint.y * sm->tint.y, inst_tint.z * sm->tint.z, inst_tint.w * sm->tint.w);
            dc.flags[0] = is_water ? ZA_MAT_WATER : sm->mat_type;
            dc.flags[1] = iflags;
            dc.flags[2] = has_tex ? 1u : 0u;
            dc.flags[3] = (cutout || (sm->mat_type == ZA_MAT_FOLIAGE && has_tex)) ? 1u : 0u;
            dc.extra = za_v4((f32)pass_kind, 1.0f, 0.0f, 0.0f);
            if ((iflags & ZA_INST_LIFT) && scene->lift.moving &&
                idx+1 == scene->lift.room->first_instance+scene->lift.room->instance_count)
                dc.extra.z = scene->lift.closed;
            if (iflags & ZA_INST_FRONTAGE) dc.extra.w = (f32)frontage;
            za_pipeline pipe = static_pipeline(pass_kind, is_water, is_foliage, dc.flags[3] != 0);
            if (gm->attributes) {
                /* Static room meshes have no door, wind or outline parameters.
                   Reuse these words for byte offsets, exact within a mesh. */
                dc.extra = za_v4((f32)gm->offsets[0],(f32)gm->offsets[1],0.f,(f32)gm->offsets[2]);
                if (world_space && !cutout)
                    pipe = pass_kind==ZA_PASS_PREPASS ? PIPE_PRE_PACKED_WORLD : PIPE_PACKED_WORLD;
                else if (pass_kind == ZA_PASS_PREPASS) pipe = cutout ? PIPE_PRE_ROOM_CUT : PIPE_PRE_ROOM;
                else pipe = cutout ? PIPE_ROOM_CUT : PIPE_ROOM;
            } else if (world_space && !is_water) {
                if (pipe == PIPE_PRE) pipe = PIPE_PRE_WORLD;
                if (pipe == PIPE_ENV) pipe = PIPE_WORLD;
            }
            const za_mat4 *model = world_space ? &identity : &scene->inst_models[idx];
            draw_part(r, &last, gm, pipe, srv, model, &dc, sm->index_offset, count, instances);
        }
        if (iflags & ZA_INST_FRONTAGE) frontage += instances;
    }
}

/* Part IDs are vertex attributes. Contiguous ranges can share a draw when
   all resources consumed by this pass agree. Never reorder transparent edges. */
static bool za_can_merge_parts(const za_renderer *r, za_pass pass, const za_gpu_submesh *first,
                               const za_gpu_submesh *next, u32 count, bool cutout) {
    if (first->index_offset + count != next->index_offset ||
        first->required_outfit != next->required_outfit) return false;
    if (pass == ZA_PASS_OUTLINE) return true;
    if (pass == ZA_PASS_SHADOW && !cutout) {
        return next->tex_idx >= r->gpu.tex_count ||
               !(r->gpu.textures[next->tex_idx].flags & ZA_TEX_CUTOUT);
    }
    if (first->tex_idx != next->tex_idx) return false;
    return pass != ZA_PASS_COLOR || memcmp(&first->tint, &next->tint, sizeof(za_vec4)) == 0;
}

static void za_draw_chars_pass(za_renderer *r, const za_scene *scene, const za_camera_state *cam, za_pass pass) {
    draw_state last = { NULL, PIPE_COUNT, ZA_INVALID_INDEX, NULL };
    ID3D12GraphicsCommandList *cmd = r->device.cmd;
    bool shadow = pass == ZA_PASS_SHADOW, outline = pass == ZA_PASS_OUTLINE;
    for (u32 actor = 0; actor < scene->active_count; ++actor) {
        u32 i = scene->active_chars[actor];
        const za_char_draw *draw = &r->characters[i];
        if (shadow ? !draw->casts_shadow : !draw->visible) continue;
        const za_char_runtime *ch = &scene->chars[i];
        if (outline && za_v3_len_sq(za_v3_sub(ch->pos, cam->eye)) > 42.0f * 42.0f) continue;
        const za_gpu_mesh *mesh = &r->gpu.rigs[ch->rig_idx].mesh;
        ID3D12GraphicsCommandList_SetGraphicsRootConstantBufferView(cmd, ROOT_BONES, draw->bones);
        ID3D12GraphicsCommandList_SetGraphicsRootConstantBufferView(cmd, ROOT_CHARACTER, draw->params);
        for (u32 s = 0; s < mesh->submesh_count;) {
            const za_gpu_submesh *sm = &mesh->submeshes[s++];
            u32 count = sm->index_count;
            if (!count || (sm->required_outfit & ch->role_flags) != sm->required_outfit) continue;
            bool cutout;
            UINT srv = za_get_srv(r, sm->tex_idx, &cutout);
            while (s < mesh->submesh_count && za_can_merge_parts(r, pass, sm, &mesh->submeshes[s], count, cutout)) {
                count += mesh->submeshes[s++].index_count;
            }
            za_cb_draw dc = { 0 };
            dc.model = ch->world;
            dc.tint = sm->tint;
            dc.flags[0] = sm->mat_type;
            dc.flags[2] = srv != VIEW_WHITE;
            dc.flags[3] = cutout;
            dc.extra = za_v4((f32)pass, 1.0f, 0.0f, 0.0f);
            za_pipeline pipe;
            if (outline) pipe = PIPE_CHAR_OUTLINE;
            else if (shadow) pipe = cutout ? PIPE_CHAR_SHADOW_CUT : PIPE_CHAR_SHADOW;
            else if (pass == ZA_PASS_PREPASS) pipe = cutout ? PIPE_PRE_CHAR_CUT : PIPE_PRE_CHAR;
            else pipe = cutout ? PIPE_CHAR_CUT : PIPE_CHAR;
            draw_part(r, &last, mesh, pipe, srv, &ch->world, &dc, sm->index_offset, count, 1);
        }
    }
}

static void bind_target(za_gpu12 *g, za_target *color, za_target *depth) {
    za_target *size = color ? color : depth;
    ID3D12GraphicsCommandList_OMSetRenderTargets(g->cmd, color ? 1 : 0, color ? &color->view : NULL,
                                                 FALSE, depth ? &depth->view : NULL);
    D3D12_VIEWPORT vp = { 0, 0, (f32)size->w, (f32)size->h, 0, 1 };
    D3D12_RECT rect = { 0, 0, (LONG)size->w, (LONG)size->h };
    ID3D12GraphicsCommandList_RSSetViewports(g->cmd, 1, &vp);
    ID3D12GraphicsCommandList_RSSetScissorRects(g->cmd, 1, &rect);
}

static void bind_scene_target(za_gpu12 *g, za_target *color, za_target *depth) {
    const za_target_use uses[] = {
        { depth, D3D12_RESOURCE_STATE_DEPTH_WRITE },
        { color, D3D12_RESOURCE_STATE_RENDER_TARGET }
    };
    za_use_targets(g, uses, color ? 2 : 1);
    bind_target(g, color, depth);
}

/* The composite and HUD use the same viewport and output. A readback or
   any other submission advances the serial and requires a fresh binding. */
static bool bind_output(za_renderer *r, bool composite) {
    za_gpu12 *g = &r->device;
    if (output_bound(r)) return true;
    za_frame_targets *frame = &r->frame;
    za_target *out = backbuffer(r);
    if (!out) return false;
    const za_target_use uses[] = {
        { out, D3D12_RESOURCE_STATE_RENDER_TARGET },
        { &frame->depth, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE },
        { &frame->normal, ZA_SRV_STATE },
        { &frame->bloom[0], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE }
    };
    za_use_targets(g, uses, composite ? ZA_ARRAY_LEN(uses) : 1);
    bind_target(g, out, NULL);
    r->bound_output = out;
    r->output_serial = g->submitted;
    return true;
}

static void stamp(za_renderer *r, za_stamp point) {
    if (r->meter.sampling) za_rt_meter_mark(&r->device, &r->meter, point);
}

static void dispatch_pair(za_renderer *r, za_target *out, ID3D12PipelineState *const *pipelines,
                          za_stamp first, const za_ray_window *area) {
    za_gpu12 *g = &r->device;
    for (UINT i = 0; i < 2; ++i) {
        if (!area->confined || (i && area->right && area->bottom)) {
            UINT w = area->confined ? area->right - area->left : out[i].w;
            UINT h = area->confined ? area->bottom - area->top : out[i].h;
            ID3D12GraphicsCommandList_SetPipelineState(g->cmd, pipelines[i]);
            ID3D12GraphicsCommandList_Dispatch(g->cmd, (w+7)/8, (h+7)/8, 1);
        }
        stamp(r, (za_stamp)(first + i));
    }
}

static void ray_outputs(za_gpu12 *g, za_target *targets, UINT base) {
    za_ray_state(g, targets, D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
    ID3D12GraphicsCommandList_SetComputeRootDescriptorTable(g->cmd, ROOT_OUTPUTS, za_view(g, base));
}

/* Compute rays are deterministic for the static world. Reuse requires a
   bit-identical view and lighting, then an exact per-pixel guide check. */
static UINT ray_reuse_mode(za_renderer *r, const za_cb_frame *cb, za_mood mood, bool full) {
    if (!r->rays.history_elements) return 0;
    za_vec3 eye = za_v3(cb->cam_pos.x, cb->cam_pos.y, cb->cam_pos.z);
    /* A cropped frame never primes or consumes full-frame history. */
    bool stable = full && mood == r->last_mood &&
                  !memcmp(&cb->inv_view_proj, &r->last_inverse, sizeof(za_mat4)) &&
                  !memcmp(&eye, &r->last_eye, sizeof(eye)) &&
                  !memcmp(&cb->sun_dir, &r->last_sun, sizeof(za_vec4));
    bool ready = za_history_ready(&r->device, &r->rays, stable);
    r->stats.ray_history_bytes = r->rays.history ? r->rays.history_elements * 12u : 0;
    UINT mode = ready ? (r->rays.primed ? 2u : 1u) : 0u;
    r->stats.checking_ray_history = mode == 2;
    if (r->device.profiling && mode == 2) ++r->history_frames;
    r->rays.primed = ready;
    r->last_inverse = cb->inv_view_proj;
    r->last_eye = eye;
    r->last_sun = cb->sun_dir;
    r->last_mood = mood;
    return mode;
}

static void za_trace_pass(za_renderer *r, u64 frame_address, UINT reuse, const za_ray_window *area) {
    za_gpu12 *g = &r->device;
    ID3D12GraphicsCommandList *cmd = g->cmd;
    const za_target_use guides[] = {
        { &r->frame.depth, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE },
        { &r->frame.normal, ZA_SRV_STATE }
    };
    za_use_targets(g, guides, ZA_ARRAY_LEN(guides));
    ID3D12GraphicsCommandList_SetComputeRootConstantBufferView(cmd, ROOT_FRAME, frame_address);
    if (r->stats.dxr_active) {
        ID3D12GraphicsCommandList_SetComputeRoot32BitConstant(cmd, ROOT_GEOMETRY, r->world.opaque_count, 0);
    } else {
        ID3D12GraphicsCommandList_SetComputeRoot32BitConstant(cmd, ROOT_GEOMETRY, reuse, 0);
        ID3D12GraphicsCommandList_SetComputeRootDescriptorTable(cmd, ROOT_HISTORY,
                                                            za_view(g, reuse ? VIEW_HISTORY : VIEW_NULL_HISTORY));
    }
    ID3D12GraphicsCommandList_SetComputeRootDescriptorTable(cmd, ROOT_GUIDES, za_view(g, VIEW_NORMAL));
    ID3D12GraphicsCommandList_SetComputeRootDescriptorTable(cmd, ROOT_WORLD, za_view(g, VIEW_WORLD));
    if (r->rays.shared) za_alias_targets(g, r->rays.raw, 3);
    ray_outputs(g, r->rays.raw, VIEW_RAW_UAV);
    stamp(r, GPU_TRACE_SETUP);
    dispatch_pair(r, r->rays.raw, r->stats.dxr_active ? r->sh.dxr : &r->sh.compute[ZA_CS_RT_SHADOW], GPU_SHADOW_RAYS, area);
    /* Each transition orders its preceding UAV writes before the next reader. */
    za_ray_state(g, r->rays.raw, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    ID3D12GraphicsCommandList_SetComputeRootDescriptorTable(cmd, ROOT_RAYS, za_view(g, VIEW_RAW));
    ray_outputs(g, r->rays.filtered, VIEW_FILTERED_UAV);
    dispatch_pair(r, r->rays.filtered, &r->sh.compute[ZA_CS_DENOISE_SHADOW], GPU_SHADOW_FILTER, area);
    za_ray_state(g, r->rays.filtered, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
}


static void fullscreen(za_renderer *r, za_pipeline pipe) {
    ID3D12GraphicsCommandList *cmd = r->device.cmd;
    ID3D12GraphicsCommandList_SetPipelineState(cmd, r->sh.graphics[pipe]);
    ID3D12GraphicsCommandList_DrawInstanced(cmd, 3, 1, 0, 0);
    ++r->stats.draw_calls;
    ++r->stats.triangles;
}

static void post_pass(za_renderer *r, za_target *dst, za_target *src, f32 radius, za_pipeline pipe) {
    za_gpu12 *g = &r->device;
    za_vec4 extra = za_v4(0, radius, 1.0f / src->w, 1.0f / src->h);
    ID3D12GraphicsCommandList_SetGraphicsRoot32BitConstants(g->cmd, ROOT_DRAW, 4, &extra, ZA_DRAW_WORDS - 4);
    const za_target_use uses[] = {
        { src, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE },
        { dst, D3D12_RESOURCE_STATE_RENDER_TARGET }
    };
    za_use_targets(g, uses, ZA_ARRAY_LEN(uses));
    bind_target(g, dst, NULL);
    za_bind_srv(g, pipe == PIPE_BLOOM ? ROOT_HDR : ROOT_BLOOM, src->srv);
    fullscreen(r, pipe);
}

static void za_composite(za_renderer *r) {
    za_gpu12 *g = &r->device;
    za_frame_targets *frame = &r->frame;
    za_target *bloom = frame->bloom;
    za_activate_scratch(g, frame, true);
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(g->cmd, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    post_pass(r, &bloom[0], &frame->hdr, 1.0f, PIPE_BLOOM);
    post_pass(r, &bloom[1], &bloom[0], 1.25f, PIPE_DOWN);
    post_pass(r, &bloom[2], &bloom[1], 1.75f, PIPE_DOWN);
    post_pass(r, &bloom[1], &bloom[2], 1.5f, PIPE_UP);
    post_pass(r, &bloom[0], &bloom[1], 1.5f, PIPE_UP);
    stamp(r, GPU_BLOOM);

    if (!bind_output(r, true)) return;
    /* Extraction leaves t4 bound to the scene throughout the bloom chain. */
    za_bind_srv(g, ROOT_GUIDES, VIEW_NORMAL);
    za_bind_srv(g, ROOT_BLOOM, VIEW_BLOOM);
    fullscreen(r, PIPE_COMPOSITE);
    stamp(r, GPU_COMPOSITE);
}

void za_renderer_render(za_renderer *r, const za_scene *scene, const za_camera_state *cam, f32 dt) {
    if (!r || !scene || !cam) return;
    r->time_acc += dt;
    memset(&r->stats, 0, sizeof(r->stats));
    r->stats.visible_instances = scene->visible_inst_count;

    za_gpu12 *g = &r->device;
    ID3D12GraphicsCommandList *cmd = g->cmd;
    bool rt_active = za_prepare_rays(r, scene, NULL);
    if (!za_gpu_begin(g)) return;
    r->bound_output = NULL;
    r->stats.rt_active = rt_active;
    r->stats.dxr_active = rt_active && r->world.tlas != NULL;

    za_vec3 sun_dir = za_scene_sun_dir(scene, scene->mood);
    za_mat4 shadow_vp = za_compute_shadow_vp(cam->aim, sun_dir, rt_active ? 20.0f : 30.0f);

    za_cb_frame cb;
    cb.view = cam->view;
    cb.proj = cam->proj;
    cb.view_proj = cam->view_proj;
    cb.inv_view_proj = za_mat4_inverse(cam->view_proj);
    cb.shadow_vp = shadow_vp;
    cb.cam_pos = za_v4(cam->eye.x, cam->eye.y, cam->eye.z, r->time_acc);
    cb.cam_params = za_v4(cam->near_z, cam->far_z, (f32)scene->mood, (f32)r->width / (f32)ZA_MAX(r->height, 1));
    cb.sun_dir = za_v4(sun_dir.x, sun_dir.y, sun_dir.z, scene->water_level);
    cb.viewport = za_v4((f32)r->width, (f32)r->height, 1.0f / (f32)ZA_MAX(r->width, 1), 1.0f / (f32)ZA_MAX(r->height, 1));
    za_fill_mood(&cb, scene->mood);
    cb.scene_flags = scene->asset.header ? scene->asset.header->flags : 0;
    cb.inside = scene->eye_room != NULL;
    memcpy(cb.doors, scene->door_open, sizeof(cb.doors));
    if (za_is_asterfall(scene)) za_city_light(&cb, scene->mood);
    cb.sun_grid = (za_vec4){ 0 };
    if (rt_active && r->world.sun_cells && (u32)scene->mood < ZA_MOOD_COUNT) {
        const za_sun_grid *grid = r->world.sun + scene->mood;
        if (!memcmp(&sun_dir, &grid->direction, sizeof(sun_dir))) cb.sun_grid = grid->params;
    }
    cb.rt_params = za_v4(rt_active ? 1.0f : 0.0f, (f32)r->rays.filtered[0].w,
                         (f32)r->rays.filtered[0].h, 0.0f);
    za_ray_window area = {UINT32_MAX, UINT32_MAX, 0, 0, rt_active && scene->indoor_only};
#ifdef ZA_VALIDATE_GPU
    if (r->force_full_rays) area.confined = false;
#endif
    za_prepare_characters(r, scene, cam, &cb, &area);
    cb.gi_origin[0] = area.confined && area.right ? area.left : 0;
    cb.gi_origin[1] = area.confined && area.bottom ? area.top : 0;
    cb.gi_limit[0] = area.confined ? area.right : r->rays.raw[1].w;
    cb.gi_limit[1] = area.confined ? area.bottom : r->rays.raw[1].h;
    cb.pad[0] = cb.pad[1] = 0;

    u32 used = 0;
    for (u32 v = 0; v < scene->visible_inst_count; ++v) {
        u32 i = scene->visible_inst[v];
        if (scene->inst_flags[i] & ZA_INST_FRONTAGE) {
            const f32 *m = scene->inst_models[i].m;
            cb.frontage[used++] = za_v4(m[12], m[13], m[14], m[0]);
        }
    }
    u64 address = za_constants(g, &cb, offsetof(za_cb_frame, frontage) + used * sizeof(za_vec4));
    if (g->failed) return;
    ID3D12GraphicsCommandList_SetGraphicsRootConstantBufferView(cmd, ROOT_FRAME, address);
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(cmd, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    za_rt_meter_begin(&r->meter);
    stamp(r, GPU_START);
    za_activate_scratch(g, &r->frame, false);
    bind_scene_target(g, NULL, &r->frame.shadow);
    ID3D12GraphicsCommandList_ClearDepthStencilView(cmd, r->frame.shadow.view, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, NULL);
    if (!rt_active) za_draw_static_pass(r, scene, cam, ZA_PASS_SHADOW);
    za_draw_chars_pass(r, scene, cam, ZA_PASS_SHADOW);
    stamp(r, GPU_SHADOW_MAP);

    const f32 clear_nrm[4] = { 0.5f, 0.5f, 1.0f, 0.0f };
    bind_scene_target(g, &r->frame.normal, &r->frame.depth);
    ID3D12GraphicsCommandList_ClearRenderTargetView(cmd, r->frame.normal.view, clear_nrm, 0, NULL);
    ID3D12GraphicsCommandList_ClearDepthStencilView(cmd, r->frame.depth.view, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, NULL);
    za_draw_static_pass(r, scene, cam, ZA_PASS_PREPASS);
    za_draw_chars_pass(r, scene, cam, ZA_PASS_PREPASS);
    stamp(r, GPU_PREPASS);
    if (rt_active) {
        ID3D12GraphicsCommandList_OMSetRenderTargets(cmd, 0, NULL, FALSE, NULL);
        za_trace_pass(r, address, ray_reuse_mode(r, &cb, scene->mood, !area.confined), &area);
    } else if (r->meter.full) {
        stamp(r, GPU_INDIRECT_FILTER);
    }

    const f32 clear_hdr[4] = { 0, 0, 0, 1 };
    if (r->frame.lighting) za_alias_targets(g, &r->frame.hdr, 1);
    bind_scene_target(g, &r->frame.hdr, &r->frame.depth);
    ID3D12GraphicsCommandList_ClearRenderTargetView(cmd, r->frame.hdr.view, clear_hdr, 0, NULL);
    if (za_is_asterfall(scene)) {
        u32 sky = r->gpu.cloud_idx;
        za_bind_srv(g, ROOT_TEXTURE, sky < r->gpu.tex_count ? VIEW_MATERIALS + sky : VIEW_WHITE);
    }
    fullscreen(r, PIPE_SKY);
    stamp(r, GPU_SKY);
    za_target_state(g, &r->frame.shadow, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    za_bind_srv(g, ROOT_SHADOW, VIEW_SHADOW);
    za_bind_srv(g, ROOT_RAYS, rt_active ? VIEW_FILTERED : VIEW_NULL);
    za_draw_static_pass(r, scene, cam, ZA_PASS_COLOR);
    stamp(r, GPU_WORLD);
    za_draw_chars_pass(r, scene, cam, ZA_PASS_COLOR);
    stamp(r, GPU_CHARACTERS);
    za_draw_static_pass(r, scene, cam, ZA_PASS_OUTLINE);
    za_draw_chars_pass(r, scene, cam, ZA_PASS_OUTLINE);
    stamp(r, GPU_OUTLINES);

    ID3D12GraphicsCommandList_IASetPrimitiveTopology(cmd, D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    if (!scene->eye_room) {
        ID3D12GraphicsCommandList_SetPipelineState(cmd, r->sh.graphics[PIPE_PETALS]);
        ID3D12GraphicsCommandList_DrawInstanced(cmd, 4, ZA_PETAL_COUNT, 0, 0);
        ++r->stats.draw_calls;
        r->stats.triangles += ZA_PETAL_COUNT * 2u;
    }
    stamp(r, GPU_PETALS);
    za_composite(r);
    /* Queue operations precede the entire recorded list. Wait until the
       backbuffer lookup has joined the preceding flip, so a tile change
       never serializes CPU recording against that Present. */
    if (!g->failed && !za_shadow_map(g, &r->frame.pages, r->frame.shadow.tex, r->frame.scratch,
                                     rt_active ? cb.shadow_rows : NULL)) g->failed = true;
}

bool za_renderer_begin_ui(za_renderer *r, const void *cb, size_t bytes) {
    za_gpu12 *g = &r->device;
    if (!za_gpu_begin(g)) return false;
    u64 address = za_constants(g, cb, bytes);
    if (!address) return false;
    if (!bind_output(r, false)) return false;
    ID3D12GraphicsCommandList_SetGraphicsRootConstantBufferView(g->cmd, ROOT_FRAME, address);
    ID3D12GraphicsCommandList_IASetPrimitiveTopology(g->cmd, D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D12GraphicsCommandList_SetPipelineState(g->cmd, r->sh.graphics[PIPE_UI]);
    za_bind_srv(g, ROOT_TEXTURE, VIEW_FONT);
    return true;
}

bool za_renderer_present(za_renderer *r, bool vsync) {
    if (!r) return false;
    za_gpu12 *g = &r->device;
    if (g->swap) {
        if (!za_gpu_begin(g)) return false;
        za_target *out = backbuffer(r);
        if (!out) return false;
        za_target_state(g, out, D3D12_RESOURCE_STATE_PRESENT);
    }
    if (g->recording) stamp(r, GPU_UI);
    return za_gpu_submit(g, true, vsync);
}

bool za_renderer_begin_timing(za_renderer *r, u32 frames, bool profile) {
    za_gpu_start_timing(&r->device, profile);
    return za_rt_meter_create(&r->device, &r->meter, frames, profile);
}

void za_renderer_report_timing(za_renderer *r) {
    za_rt_meter_report(&r->meter, r->stats.rt_active, r->stats.dxr_active);
    if (r->meter.full) {
        za_gpu_report(&r->device, r->meter.frame);
        const za_shadow_pages *pages = &r->frame.pages;
        za_log("[shadow] tiles=%u peak=%u updates=%u overflow=%d\n",
               pages->capacity, pages->peak, pages->updates, pages->overflow != NULL);
        za_log("[profile] history_checks=%u frames=%u history_kib=%u\n",
               r->history_frames, r->meter.frame, r->stats.ray_history_bytes / 1024u);
    }
}

void za_renderer_wait_display(za_renderer *r) {
    if (r) za_gpu_wait_display(&r->device);
}

bool za_renderer_wait_idle(za_renderer *r) {
    return r && za_gpu_idle(&r->device);
}

void za_renderer_get_stats(const za_renderer *r, za_render_stats *out) {
    if (!r || !out) return;
    *out = r->stats;
}

za_result za_renderer_readback_rgba8(za_renderer *r, u8 *dst, i32 *out_w, i32 *out_h) {
    if (!r) return ZA_ERR_INVALID;
    if (out_w) *out_w = r->width;
    if (out_h) *out_h = r->height;
    if (!dst) return ZA_OK;
    return za_target_read(&r->device, backbuffer(r), dst, NULL);
}

za_result za_renderer_save_png(za_renderer *r, const char *path) {
    if (!r || !path) return ZA_ERR_INVALID;
    return za_target_read(&r->device, backbuffer(r), NULL, path);
}

void za_renderer_size(const za_renderer *r, i32 *out_w, i32 *out_h) {
    if (out_w) *out_w = r ? r->width : 0;
    if (out_h) *out_h = r ? r->height : 0;
}
