#include "za_renderer_internal.h"
#include "za_gpu_scene.h"
#include "za_ui.h"
#include "za_renderer.h"
#include "za_game.h"
#include "za_platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <math.h>

/* Batches use the same fence-managed upload pages as per-frame constants. */
/* Leave room for the scene constants and poses in a 64 KiB page.
   Longer menus flush and continue with another batch. */
#define ZA_UI_MAX_QUADS  192u
#define ZA_UI_MAX_VERTS  (ZA_UI_MAX_QUADS * 4u)
#define ZA_UI_MAX_IND    (ZA_UI_MAX_QUADS * 6u)

#define ZA_FONT_FIRST    32
#define ZA_FONT_COUNT    95
#define ZA_FONT_COLS     16
#define ZA_FONT_ROWS     6
#define ZA_CELL_W        24
#define ZA_CELL_H        32
#define ZA_ATLAS_W       512
#define ZA_ATLAS_H       256
#define ZA_SDF_SPREAD    4.5f

#define ZA_UI_MODE_RECT   0.0f
#define ZA_UI_MODE_BORDER 1.0f
#define ZA_UI_MODE_SHADOW 2.0f
#define ZA_UI_MODE_GLYPH  3.0f
#define ZA_UI_MODE_SCRIM  4.0f

typedef struct za_ui_vert {
    f32 pos[2];
    f32 uv[2];
    f32 color[4];
    f32 rect[4];
    f32 params[4];
} za_ui_vert;

typedef struct za_ui_cb {
    f32 screen[2];
    f32 is_srgb;
    f32 time_sec;
} za_ui_cb;

_Static_assert(sizeof(za_ui_cb) == 16, "za_ui_cb size");

struct za_ui {
    za_gpu12 *gpu;
    ID3D12Resource *font;
    ID3D12Resource *indices;
    D3D12_INDEX_BUFFER_VIEW ib;
    D3D12_VERTEX_BUFFER_VIEW vb;
    f32 adv[ZA_FONT_COUNT];
    za_ui_vert *verts;
    u32 quad_count;
    f32 screen_w, screen_h;
};

typedef enum za_g_op {
    OP_LINE = 0,
    OP_ARC  = 1
} za_g_op;

typedef struct za_g_prim {
    u8 op;
    i8 a, b, c, d, e, f;
} za_g_prim;

typedef struct za_g_def {
    u8        ch;
    u8        adv;
    u8        count;
    za_g_prim prims[7];
} za_g_def;

#define L(x0,y0,x1,y1)      { OP_LINE, x0, y0, x1, y1, 0, 0 }
#define A(cx,cy,rx,ry,a0,a1) { OP_ARC, cx, cy, rx, ry, a0, a1 }

/* Coordinates use grid x=[0..20], y=[0..28] (cap=4, x=10, base=22, desc=27). Angles are deg/10. */
static const za_g_def g_glyphs[] = {
    { '!', 7,  2, { L(4,4,4,17), A(4,21,1,1,0,36) } },
    { '"', 9,  2, { L(3,4,3,9), L(7,4,7,9) } },
    { '#', 15, 4, { L(4,9,14,9), L(3,17,13,17), L(6,4,4,22), L(12,4,10,22) } },
    { '$', 15, 4, { A(9,9,4,3,9,33), A(9,17,4,3,-9,15), L(9,2,9,24), L(9,13,9,13) } },
    { '%', 17, 3, { L(14,4,4,22), A(5,7,2,3,0,36), A(13,19,2,3,0,36) } },
    { '&', 16, 4, { A(8,8,4,4,9,42), L(5,10,14,22), A(8,18,5,4,3,24), L(12,15,15,22) } },
    { '\'',6,  1, { L(3,4,3,9) } },
    { '(', 9,  1, { A(11,13,6,11,11,25) } },
    { ')', 9,  1, { A(0,13,6,11,-7,7) } },
    { '*', 12, 3, { L(6,6,6,14), L(2,8,10,12), L(10,8,2,12) } },
    { '+', 14, 2, { L(2,13,12,13), L(7,8,7,18) } },
    { ',', 7,  1, { L(4,20,2,25) } },
    { '-', 11, 1, { L(2,13,9,13) } },
    { '.', 7,  1, { A(3,21,1,1,0,36) } },
    { '/', 11, 1, { L(9,4,2,22) } },
    { '0', 15, 2, { A(8,13,6,9,0,36), L(5,19,11,7) } },
    { '1', 11, 2, { L(3,7,7,4), L(7,4,7,22) } },
    { '2', 14, 3, { A(8,9,5,5,18,39), L(12,11,3,22), L(3,22,13,22) } },
    { '3', 14, 2, { A(7,8,5,4,19,45), A(7,17,6,5,-9,17) } },
    { '4', 15, 3, { L(11,22,11,4), L(11,4,2,16), L(2,16,14,16) } },
    { '5', 14, 3, { L(12,4,4,4), L(4,4,3,12), A(7,16,6,6,-12,15) } },
    { '6', 15, 2, { A(8,16,6,6,0,36), A(9,13,6,9,18,32) } },
    { '7', 14, 2, { L(2,4,13,4), L(13,4,5,22) } },
    { '8', 15, 2, { A(8,8,5,4,0,36), A(8,17,6,5,0,36) } },
    { '9', 15, 2, { A(8,10,6,6,0,36), A(7,13,6,9,0,14) } },
    { ':', 7,  2, { A(3,11,1,1,0,36), A(3,21,1,1,0,36) } },
    { ';', 7,  2, { A(4,11,1,1,0,36), L(4,20,2,25) } },
    { '<', 14, 2, { L(12,7,3,13), L(3,13,12,19) } },
    { '=', 14, 2, { L(2,10,12,10), L(2,16,12,16) } },
    { '>', 14, 2, { L(3,7,12,13), L(12,13,3,19) } },
    { '?', 14, 3, { A(7,8,5,4,18,42), L(9,12,7,16), A(7,21,1,1,0,36) } },
    { '@', 19, 3, { A(10,13,8,9,4,36), A(10,13,4,4,0,36), L(14,9,14,17) } },
    { 'A', 16, 3, { L(2,22,9,4), L(9,4,16,22), L(5,16,13,16) } },
    { 'B', 15, 5, { L(3,4,3,22), L(3,4,9,4), A(9,8,5,4,-9,9), A(9,17,6,5,-9,9), L(3,22,9,22) } },
    { 'C', 16, 1, { A(10,13,7,9,4,32) } },
    { 'D', 16, 4, { L(3,4,3,22), L(3,4,8,4), L(3,22,8,22), A(8,13,7,9,-9,9) } },
    { 'E', 14, 4, { L(3,4,3,22), L(3,4,13,4), L(3,13,11,13), L(3,22,13,22) } },
    { 'F', 13, 3, { L(3,4,3,22), L(3,4,12,4), L(3,13,10,13) } },
    { 'G', 17, 3, { A(10,13,7,9,4,32), L(17,13,17,22), L(10,13,17,13) } },
    { 'H', 16, 3, { L(3,4,3,22), L(14,4,14,22), L(3,13,14,13) } },
    { 'I', 8,  1, { L(4,4,4,22) } },
    { 'J', 12, 2, { L(10,4,10,17), A(6,17,4,5,0,18) } },
    { 'K', 15, 3, { L(3,4,3,22), L(14,4,3,15), L(7,11,14,22) } },
    { 'L', 13, 2, { L(3,4,3,22), L(3,22,12,22) } },
    { 'M', 19, 4, { L(3,22,3,4), L(3,4,10,16), L(10,16,17,4), L(17,4,17,22) } },
    { 'N', 16, 3, { L(3,22,3,4), L(3,4,14,22), L(14,22,14,4) } },
    { 'O', 18, 1, { A(10,13,7,9,0,36) } },
    { 'P', 15, 4, { L(3,4,3,22), L(3,4,9,4), L(3,14,9,14), A(9,9,5,5,-9,9) } },
    { 'Q', 18, 2, { A(10,13,7,9,0,36), L(11,17,16,23) } },
    { 'R', 15, 5, { L(3,4,3,22), L(3,4,9,4), L(3,14,9,14), A(9,9,5,5,-9,9), L(9,14,14,22) } },
    { 'S', 15, 2, { A(8,8,5,4,9,33), A(8,17,6,5,-9,15) } },
    { 'T', 14, 2, { L(1,4,13,4), L(7,4,7,22) } },
    { 'U', 16, 3, { L(3,4,3,16), L(14,4,14,16), A(8,16,6,6,0,18) } },
    { 'V', 16, 2, { L(2,4,8,22), L(15,4,8,22) } },
    { 'W', 20, 4, { L(1,4,5,22), L(5,22,10,9), L(10,9,15,22), L(15,22,19,4) } },
    { 'X', 15, 2, { L(2,4,13,22), L(13,4,2,22) } },
    { 'Y', 15, 3, { L(2,4,8,14), L(14,4,8,14), L(8,14,8,22) } },
    { 'Z', 14, 3, { L(2,4,12,4), L(12,4,2,22), L(2,22,12,22) } },
    { '[', 9,  3, { L(4,3,4,24), L(4,3,8,3), L(4,24,8,24) } },
    { '\\',11, 1, { L(2,4,9,22) } },
    { ']', 9,  3, { L(6,3,6,24), L(2,3,6,3), L(2,24,6,24) } },
    { '^', 12, 2, { L(2,10,6,4), L(6,4,10,10) } },
    { '_', 13, 1, { L(1,23,12,23) } },
    { '`', 8,  1, { L(3,3,6,6) } },
    { 'a', 13, 2, { A(7,16,5,6,0,36), L(12,10,12,22) } },
    { 'b', 14, 2, { L(3,4,3,22), A(8,16,5,6,0,36) } },
    { 'c', 12, 1, { A(8,16,5,6,4,32) } },
    { 'd', 14, 2, { L(12,4,12,22), A(7,16,5,6,0,36) } },
    { 'e', 13, 2, { A(7,16,5,6,3,36), L(2,16,12,16) } },
    { 'f', 9,  3, { A(8,7,3,3,18,32), L(5,7,5,22), L(2,11,9,11) } },
    { 'g', 14, 3, { A(7,16,5,6,0,36), L(12,10,12,22), A(7,22,5,5,0,15) } },
    { 'h', 13, 3, { L(3,4,3,22), A(7,14,4,4,18,36), L(11,14,11,22) } },
    { 'i', 6,  2, { L(3,10,3,22), A(3,5,1,1,0,36) } },
    { 'j', 7,  3, { L(5,10,5,22), A(2,22,3,5,0,14), A(5,5,1,1,0,36) } },
    { 'k', 13, 3, { L(3,4,3,22), L(11,10,3,17), L(6,14,11,22) } },
    { 'l', 6,  1, { L(3,4,3,22) } },
    { 'm', 19, 5, { L(3,10,3,22), A(7,14,4,4,18,36), L(11,14,11,22), A(15,14,4,4,18,36), L(19,14,19,22) } },
    { 'n', 13, 3, { L(3,10,3,22), A(7,14,4,4,18,36), L(11,14,11,22) } },
    { 'o', 14, 1, { A(8,16,5,6,0,36) } },
    { 'p', 14, 2, { L(3,10,3,27), A(8,16,5,6,0,36) } },
    { 'q', 14, 2, { L(12,10,12,27), A(7,16,5,6,0,36) } },
    { 'r', 9,  2, { L(3,10,3,22), A(7,14,4,4,18,30) } },
    { 's', 12, 2, { A(7,13,4,3,9,33), A(7,19,4,3,-9,16) } },
    { 't', 9,  2, { L(5,5,5,22), L(2,10,8,10) } },
    { 'u', 13, 3, { L(3,10,3,18), A(7,18,4,4,0,18), L(11,10,11,22) } },
    { 'v', 13, 2, { L(2,10,7,22), L(12,10,7,22) } },
    { 'w', 17, 4, { L(1,10,4,22), L(4,22,8,13), L(8,13,12,22), L(12,22,16,10) } },
    { 'x', 13, 2, { L(2,10,11,22), L(11,10,2,22) } },
    { 'y', 13, 2, { L(2,10,7,22), L(12,10,4,27) } },
    { 'z', 12, 3, { L(2,10,10,10), L(10,10,2,22), L(2,22,10,22) } },
    { '{', 9,  3, { A(7,8,3,4,18,27), L(4,8,4,19), A(7,19,3,4,9,18) } },
    { '|', 7,  1, { L(3,3,3,24) } },
    { '}', 9,  3, { A(2,8,3,4,27,36), L(5,8,5,19), A(2,19,3,4,0,9) } },
    { '~', 14, 2, { A(5,14,3,2,18,36), A(11,14,3,2,0,18) } }
};

#undef L
#undef A

static f32 za_dist_seg(f32 px, f32 py, f32 x0, f32 y0, f32 x1, f32 y1) {
    f32 dx = x1 - x0;
    f32 dy = y1 - y0;
    f32 l2 = dx * dx + dy * dy;
    f32 t = (l2 > 1e-6f) ? ((px - x0) * dx + (py - y0) * dy) / l2 : 0.0f;
    t = ZA_CLAMP(t, 0.0f, 1.0f);
    f32 qx = x0 + dx * t;
    f32 qy = y0 + dy * t;
    return sqrtf((px - qx) * (px - qx) + (py - qy) * (py - qy));
}

static f32 za_dist_arc(f32 px, f32 py, f32 cx, f32 cy, f32 rx, f32 ry, f32 a0_deg, f32 a1_deg) {
    f32 best = 1e9f;
    int steps = 28;
    f32 prev_x = cx + rx * cosf(a0_deg * ZA_DEG2RAD);
    f32 prev_y = cy + ry * sinf(a0_deg * ZA_DEG2RAD);
    for (int s = 1; s <= steps; ++s) {
        f32 t = (f32)s / (f32)steps;
        f32 ang = (a0_deg + (a1_deg - a0_deg) * t) * ZA_DEG2RAD;
        f32 nx = cx + rx * cosf(ang);
        f32 ny = cy + ry * sinf(ang);
        f32 d = za_dist_seg(px, py, prev_x, prev_y, nx, ny);
        if (d < best) best = d;
        prev_x = nx;
        prev_y = ny;
    }
    return best;
}

static void za_ui_build_font_atlas(za_ui *ui, u8 *atlas) {
    memset(atlas, 0, (size_t)ZA_ATLAS_W * (size_t)ZA_ATLAS_H);
    for (int i = 0; i < ZA_FONT_COUNT; ++i) ui->adv[i] = 10.0f;
    ui->adv[0] = 7.0f;

    const f32 sx = 0.85f;
    const f32 sy = 0.90f;
    const f32 ox = 3.0f;
    const f32 oy = 3.2f;
    const f32 stroke_r = 0.88f;

    for (u32 gi = 0; gi < ZA_ARRAY_LEN(g_glyphs); ++gi) {
        const za_g_def *g = &g_glyphs[gi];
        int idx = (int)g->ch - ZA_FONT_FIRST;
        if (idx < 0 || idx >= ZA_FONT_COUNT) continue;
        ui->adv[idx] = (f32)g->adv * 0.92f;
        int cell_x = (idx % ZA_FONT_COLS) * ZA_CELL_W;
        int cell_y = (idx / ZA_FONT_COLS) * ZA_CELL_H;

        for (int py = 0; py < ZA_CELL_H; ++py) {
            for (int px = 0; px < ZA_CELL_W; ++px) {
                f32 best = 1e9f;
                f32 fx = (f32)px + 0.5f;
                f32 fy = (f32)py + 0.5f;
                for (u8 pi = 0; pi < g->count; ++pi) {
                    const za_g_prim *pr = &g->prims[pi];
                    f32 d = 1e9f;
                    if (pr->op == OP_LINE) {
                        d = za_dist_seg(fx, fy,
                            ox + (f32)pr->a * sx, oy + (f32)pr->b * sy,
                            ox + (f32)pr->c * sx, oy + (f32)pr->d * sy);
                    } else {
                        d = za_dist_arc(fx, fy,
                            ox + (f32)pr->a * sx, oy + (f32)pr->b * sy,
                            (f32)pr->c * sx, (f32)pr->d * sy,
                            (f32)pr->e * 10.0f, (f32)pr->f * 10.0f);
                    }
                    if (d < best) best = d;
                }
                f32 sdf = stroke_r - best;
                f32 norm = ZA_CLAMP(0.5f + sdf / (ZA_SDF_SPREAD * 2.0f), 0.0f, 1.0f);
                atlas[(cell_y + py) * ZA_ATLAS_W + (cell_x + px)] = (u8)(norm * 255.0f + 0.5f);
            }
        }
    }
}

typedef struct za_rgba_f { f32 r, g, b, a; } za_rgba_f;

static za_rgba_f za_hex(u32 rgb, f32 a) {
    za_rgba_f c;
    c.r = (f32)((rgb >> 16u) & 0xFFu) / 255.0f;
    c.g = (f32)((rgb >> 8u) & 0xFFu) / 255.0f;
    c.b = (f32)(rgb & 0xFFu) / 255.0f;
    c.a = a;
    return c;
}

typedef struct za_ui_theme {
    za_rgba_f paper;
    za_rgba_f paper_strong;
    za_rgba_f ink;
    za_rgba_f ink_muted;
    za_rgba_f divider;
    za_rgba_f shadow;
    za_rgba_f accent;
    za_rgba_f accent2;
    za_rgba_f scrim;
    bool      dark;
} za_ui_theme;

static za_ui_theme za_ui_pick_theme(za_mood mood, bool title_mode) {
    za_ui_theme t;
    if (mood == ZA_MOOD_DUSK) {
        t.paper        = za_hex(0x2D2942u, 0.80f);
        t.paper_strong = za_hex(0x25213Au, 0.90f);
        t.ink          = za_hex(0xFAF4EEu, 1.00f);
        t.ink_muted    = za_hex(0xCBC2D6u, 0.92f);
        t.divider      = za_hex(0xFAF4EEu, 0.22f);
        t.shadow       = za_hex(0x141122u, 0.42f);
        t.accent       = za_hex(0xE68A7Bu, 1.00f);
        t.accent2      = za_hex(0xE6B56Au, 1.00f);
        t.scrim        = za_hex(0x1D1930u, 0.42f);
        t.dark         = true;
    } else if (mood == ZA_MOOD_GOLDEN) {
        t.paper        = za_hex(0xFCF5EAu, 0.86f);
        t.paper_strong = za_hex(0xFFF9F1u, 0.93f);
        t.ink          = za_hex(0x362C3Au, 1.00f);
        t.ink_muted    = za_hex(0x6D5A68u, 0.95f);
        t.divider      = za_hex(0xDEC8B6u, 0.95f);
        t.shadow       = za_hex(0x3A2835u, 0.20f);
        t.accent       = za_hex(0xE68A7Bu, 1.00f);
        t.accent2      = za_hex(0xE6B56Au, 1.00f);
        t.scrim        = za_hex(0x2D2942u, 0.36f);
        t.dark         = false;
    } else {
        t.paper        = za_hex(0xFAF6EFu, 0.88f);
        t.paper_strong = za_hex(0xFFFDF9u, 0.94f);
        t.ink          = za_hex(0x2E3247u, 1.00f);
        t.ink_muted    = za_hex(0x5E647Du, 0.95f);
        t.divider      = za_hex(0xDDD2C4u, 0.95f);
        t.shadow       = za_hex(0x2E3247u, 0.16f);
        t.accent       = za_hex(0xE68A7Bu, 1.00f);
        t.accent2      = za_hex(0x5A78A8u, 1.00f);
        t.scrim        = za_hex(0xFAF6EFu, title_mode ? 0.34f : 0.26f);
        t.dark         = false;
    }
    if (title_mode) {
        t.scrim = za_hex(0x1D182Eu, 0.42f);
    }
    return t;
}

static void za_ui_flush(za_ui *ui) {
    if (!ui->verts) return;
    ID3D12GraphicsCommandList *cmd = ui->gpu->cmd;
    ID3D12GraphicsCommandList_IASetVertexBuffers(cmd, 0, 1, &ui->vb);
    ID3D12GraphicsCommandList_DrawIndexedInstanced(cmd, ui->quad_count * 6u, 1, 0, 0, 0);
    ui->verts = NULL;
    ui->quad_count = 0;
}

static za_ui_vert *za_ui_next_quad(za_ui *ui) {
    if (ui->quad_count == ZA_UI_MAX_QUADS) za_ui_flush(ui);
    if (!ui->verts) {
        za_upload data;
        UINT bytes = ZA_UI_MAX_VERTS * sizeof(za_ui_vert);
        if (ui->gpu->failed) return NULL;
        if (!za_upload_alloc(ui->gpu, bytes, 16, &data)) {
            ui->gpu->failed = true;
            return NULL;
        }
        ui->verts = (za_ui_vert *)data.cpu;
        ui->vb = (D3D12_VERTEX_BUFFER_VIEW){ data.address, bytes, sizeof(za_ui_vert) };
    }
    return ui->verts + 4u * ui->quad_count++;
}

static void za_ui_push_quad(
    za_ui *ui,
    f32 x0, f32 y0, f32 x1, f32 y1,
    f32 u0, f32 v0, f32 u1, f32 v1,
    za_rgba_f col,
    f32 hw, f32 hh, f32 radius, f32 border_w,
    f32 mode, f32 param1
) {
    za_ui_vert *v = za_ui_next_quad(ui);
    if (!v) return;
    f32 c[4] = { col.r, col.g, col.b, col.a };
    f32 rc[4] = { hw, hh, radius, border_w };
    f32 pr[4] = { mode, param1, 0.0f, 0.0f };

    v[0].pos[0] = x0; v[0].pos[1] = y0; v[0].uv[0] = u0; v[0].uv[1] = v0;
    v[1].pos[0] = x1; v[1].pos[1] = y0; v[1].uv[0] = u1; v[1].uv[1] = v0;
    v[2].pos[0] = x1; v[2].pos[1] = y1; v[2].uv[0] = u1; v[2].uv[1] = v1;
    v[3].pos[0] = x0; v[3].pos[1] = y1; v[3].uv[0] = u0; v[3].uv[1] = v1;
    for (int k = 0; k < 4; ++k) {
        memcpy(v[k].color, c, sizeof(c));
        memcpy(v[k].rect, rc, sizeof(rc));
        memcpy(v[k].params, pr, sizeof(pr));
    }
}

static void za_ui_rect(za_ui *ui, f32 x, f32 y, f32 w, f32 h, f32 r, za_rgba_f col) {
    f32 hw = w * 0.5f;
    f32 hh = h * 0.5f;
    f32 rad = ZA_MIN(r, ZA_MIN(hw, hh));
    za_ui_push_quad(ui, x, y, x + w, y + h, -hw, -hh, hw, hh, col, hw, hh, rad, 0.0f, ZA_UI_MODE_RECT, 0.0f);
}

static void za_ui_border(za_ui *ui, f32 x, f32 y, f32 w, f32 h, f32 r, f32 bw, za_rgba_f col) {
    f32 hw = w * 0.5f;
    f32 hh = h * 0.5f;
    f32 rad = ZA_MIN(r, ZA_MIN(hw, hh));
    za_ui_push_quad(ui, x, y, x + w, y + h, -hw, -hh, hw, hh, col, hw, hh, rad, bw, ZA_UI_MODE_BORDER, 0.0f);
}

static void za_ui_shadow(za_ui *ui, f32 x, f32 y, f32 w, f32 h, f32 r, f32 feather, za_rgba_f col) {
    f32 hw = w * 0.5f;
    f32 hh = h * 0.5f;
    f32 rad = ZA_MIN(r, ZA_MIN(hw, hh));
    f32 ex = feather;
    za_ui_push_quad(ui, x - ex, y - ex, x + w + ex, y + h + ex,
                    -hw - ex, -hh - ex, hw + ex, hh + ex,
                    col, hw, hh, rad, 0.0f, ZA_UI_MODE_SHADOW, feather);
}

static void za_ui_card(za_ui *ui, f32 x, f32 y, f32 w, f32 h, f32 r, const za_ui_theme *t) {
    za_ui_shadow(ui, x, y + 4.0f, w, h, r, 14.0f, t->shadow);
    za_ui_rect(ui, x, y, w, h, r, t->paper);
    za_ui_border(ui, x, y, w, h, r, 1.0f, t->divider);
}

static f32 za_ui_text_width(const za_ui *ui, const char *s, f32 px_h, f32 tracking) {
    if (!s || !s[0]) return 0.0f;
    f32 scale = px_h / 20.0f;
    f32 w = 0.0f;
    size_t len = strlen(s);
    for (size_t i = 0; i < len; ++i) {
        int ch = (unsigned char)s[i];
        int idx = (ch >= ZA_FONT_FIRST && ch < ZA_FONT_FIRST + ZA_FONT_COUNT) ? (ch - ZA_FONT_FIRST) : 0;
        w += ui->adv[idx] * scale;
        if (i + 1 < len) w += tracking;
    }
    return w;
}

static void za_ui_text(
    za_ui *ui,
    f32 x, f32 y,
    const char *s,
    f32 px_h,
    f32 tracking,
    f32 weight_edge,
    za_rgba_f col
) {
    if (!s || !s[0]) return;
    f32 scale = px_h / 20.0f;
    f32 gw = (f32)ZA_CELL_W * scale * 0.90f;
    f32 gh = (f32)ZA_CELL_H * scale * 0.90f;
    f32 cur_x = x;
    f32 top_y = y - 2.6f * scale;
    for (const char *p = s; *p; ++p) {
        int ch = (unsigned char)*p;
        if (ch < ZA_FONT_FIRST || ch >= ZA_FONT_FIRST + ZA_FONT_COUNT) ch = ' ';
        int idx = ch - ZA_FONT_FIRST;
        if (idx > 0) {
            int cx = (idx % ZA_FONT_COLS) * ZA_CELL_W;
            int cy = (idx / ZA_FONT_COLS) * ZA_CELL_H;
            f32 u0 = (f32)cx / (f32)ZA_ATLAS_W;
            f32 v0 = (f32)cy / (f32)ZA_ATLAS_H;
            f32 u1 = (f32)(cx + ZA_CELL_W) / (f32)ZA_ATLAS_W;
            f32 v1 = (f32)(cy + ZA_CELL_H) / (f32)ZA_ATLAS_H;
            za_ui_push_quad(ui, cur_x - 2.4f * scale, top_y, cur_x - 2.4f * scale + gw, top_y + gh,
                            u0, v0, u1, v1, col, 0.0f, 0.0f, 0.0f, 0.0f, ZA_UI_MODE_GLYPH, weight_edge);
        }
        cur_x += ui->adv[idx] * scale + tracking;
    }
}

static void za_ui_diamond(za_ui *ui, f32 cx, f32 cy, f32 half, za_rgba_f col) {
    za_ui_vert *v = za_ui_next_quad(ui);
    if (!v) return;
    f32 c[4] = { col.r, col.g, col.b, col.a };
    f32 rc[4] = { half, half, 0.5f, 0.0f };
    f32 pr[4] = { ZA_UI_MODE_RECT, 0.0f, 0.0f, 0.0f };
    v[0].pos[0] = cx;        v[0].pos[1] = cy - half; v[0].uv[0] = -half; v[0].uv[1] = -half;
    v[1].pos[0] = cx + half; v[1].pos[1] = cy;        v[1].uv[0] =  half; v[1].uv[1] = -half;
    v[2].pos[0] = cx;        v[2].pos[1] = cy + half; v[2].uv[0] =  half; v[2].uv[1] =  half;
    v[3].pos[0] = cx - half; v[3].pos[1] = cy;        v[3].uv[0] = -half; v[3].uv[1] =  half;
    for (int k = 0; k < 4; ++k) {
        memcpy(v[k].color, c, sizeof(c));
        memcpy(v[k].rect, rc, sizeof(rc));
        memcpy(v[k].params, pr, sizeof(pr));
    }
}

static void za_ui_text_wrapped(
    za_ui *ui,
    f32 x, f32 y, f32 max_w, f32 line_h,
    const char *text, f32 px_h, f32 weight_edge, za_rgba_f col, i32 max_lines
) {
    if (!text || !text[0]) return;
    char line[256];
    const char *p = text;
    i32 line_idx = 0;
    while (*p && line_idx < max_lines) {
        while (*p == ' ') ++p;
        if (!*p) break;
        size_t len = 0;
        size_t last_sp = 0;
        bool wrapped = false;
        while (p[len] && p[len] != '\n' && len < sizeof(line) - 1u) {
            line[len] = p[len];
            line[len + 1u] = '\0';
            if (p[len] == ' ') last_sp = len;
            if (za_ui_text_width(ui, line, px_h, 0.25f) > max_w && len > 0u) {
                if (last_sp > 0u) {
                    line[last_sp] = '\0';
                    p += last_sp + 1u;
                } else {
                    line[len] = '\0';
                    p += len;
                }
                wrapped = true;
                break;
            }
            ++len;
        }
        if (!wrapped) {
            line[len] = '\0';
            if (p[len] == '\n') p += len + 1u;
            else p += len;
        }
        za_ui_text(ui, x, y + (f32)line_idx * line_h, line, px_h, 0.25f, weight_edge, col);
        ++line_idx;
    }
}

static const char *za_mood_label(za_mood mood) {
    switch (mood) {
        case ZA_MOOD_DAY:    return "SUMMER DAY";
        case ZA_MOOD_GOLDEN: return "GOLDEN HOUR";
        case ZA_MOOD_DUSK:   return "DUSK";
        default:             return "SUMMER DAY";
    }
}

static za_rgba_f za_mood_dot_color(za_mood mood) {
    switch (mood) {
        case ZA_MOOD_DAY:    return za_hex(0x5A78A8u, 1.0f);
        case ZA_MOOD_GOLDEN: return za_hex(0xE6B56Au, 1.0f);
        case ZA_MOOD_DUSK:   return za_hex(0xE68A7Bu, 1.0f);
        default:             return za_hex(0x5A78A8u, 1.0f);
    }
}

static za_rgba_f za_speaker_badge_color(const char *name) {
    if (!name) return za_hex(0x77A699u, 1.0f);
    if (_stricmp(name, "renji") == 0) return za_hex(0x5A78A8u, 1.0f);
    if (_stricmp(name, "haru") == 0)  return za_hex(0xE68A7Bu, 1.0f);
    if (_stricmp(name, "nao") == 0)   return za_hex(0xB87A92u, 1.0f);
    if (_stricmp(name, "hana") == 0)  return za_hex(0xD8A258u, 1.0f);
    return za_hex(0x77A699u, 1.0f);
}

static const char *za_area_name(const za_scene *scene) {
    if (!scene || scene->player_idx >= scene->char_count) return "Nagisa Academy";
    za_vec3 p = scene->chars[scene->player_idx].pos;
    if (za_is_asterfall(scene)) {
        if (scene->player_room) return scene->player_room->name;
        if (fabsf(p.x) > 48.f && p.z <= 10.f) return p.x < 0.f ? "West Meadow" : "Linden Hills";
        if (p.z > 103.f || (fabsf(p.x) > 54.f && p.z > 26.f)) return "Meridian Heights";
        if (p.z > 62.0f) return "Meridian Station";
        if (p.z > 26.0f) return "Glass Quay";
        if (p.z > 10.0f) return "Starwater Canal";
        if (p.z < -35.0f) return "Crown Terrace";
        if (fabsf(p.x) > 22.0f) return p.x < 0.0f ? "Orchard Lane" : "Bell Lane";
        if (p.z < -15.0f) return "Astral Steps";
        return "Aster Market";
    }
    if (p.z >= 4.0f)   return "Nagisa Academy";
    if (p.z >= -14.0f) return "Shiozaka Lane";
    return "Umikaze Promenade";
}

/* Map and input use the same reference rectangle. Small roofs remain
   selectable by clicking the closest footprint, even at 720p. */
static void map_label(za_ui *ui, za_map_layout l, f32 x, f32 y, const char *s,
                      f32 height, f32 tracking, za_rgba_f color) {
    za_ui_text(ui,l.x+l.scale*x,l.y+l.scale*y,s,l.scale*height,l.scale*tracking,.47f,color);
}

static void map_box(za_ui *ui, za_map_layout l, f32 x, f32 y, f32 w, f32 h, f32 r, za_rgba_f color) {
    za_ui_rect(ui,l.x+x*l.scale,l.y+y*l.scale,w*l.scale,h*l.scale,r*l.scale,color);
}

static void map_land(za_ui *ui, za_map_layout l, f32 left, f32 top, f32 right, f32 bottom,
                     za_rgba_f color) {
    map_box(ui,l,za_map_u(left),za_map_v(top),za_map_u(right)-za_map_u(left),
            za_map_v(bottom)-za_map_v(top),.8f,color);
}

static void draw_city_map(za_ui *ui, za_map_layout l, const za_scene *s, const za_directory *d,
                          bool title, f32 time_sec) {
    static const u32 colors[] = {
        0xF5A576, 0xEDBC80, 0xFFD284, 0x82CDD4, 0xC39391,
        0xDB9098, 0x7898CA, 0x9E9ACE, 0x859BC9
    };
    za_rgba_f navy = za_hex(0x192338,1);
    za_rgba_f road = za_hex(0x39435B,1);
    za_rgba_f gold = za_hex(0xFFCE69,1);
    za_rgba_f mint = za_hex(0x7DEDCC,1);
    za_rgba_f white = za_hex(0xFFF9E9,1);
    map_box(ui,l,ZA_MAP_LEFT,ZA_MAP_TOP,ZA_MAP_SIDE,ZA_MAP_SIDE,13,navy);
    map_land(ui,l,-173,-183,173,199,za_hex(0x273148,1));
    map_land(ui,l,-61,-183,61,-110,navy);
    for (f32 i = -150.f; i<=150.f; i+=50.f) {
        map_land(ui,l,i,-182,i+.72f,198,za_hex(0xCBDFFF,.053f));
        map_land(ui,l,-173,i,173,i+.72f,za_hex(0xCBDFFF,.053f));
    }
    map_land(ui,l,-5,-60,5,89,road);
    map_land(ui,l,-173,7,173,29,road);
    map_land(ui,l,-173,-21,173,-16,road);
    map_land(ui,l,-173,63,173,69,road);
    map_land(ui,l,-173,10,173,26,za_hex(0x317AA3,1));
    for (int i = -1; i<=1; ++i) {
        f32 edge = i ? 3.8f : 5.84f;
        map_land(ui,l,34*i-edge,8,34*i+edge,28,za_hex(0xD5C9B6,1));
    }
    map_label(ui,l,623,80,"N",13,1.3f,white);
    za_ui_diamond(ui,l.x+628*l.scale,l.y+63*l.scale,5*l.scale,gold);
    map_label(ui,l,476,276,"STARWATER",9,2,white);
    const za_scene_room *chosen = s->asset.rooms+d->selection-1;
    for (u32 i=0; i<s->asset.header->room_count; ++i) {
        const za_scene_room *r = s->asset.rooms+i;
        za_rgba_f roof = za_hex(colors[r->district % ZA_ARRAY_LEN(colors)],
                                r->district == chosen->district ? 1.f : .62f);
        if (d->visited[i]) roof = mint;
        if (r==chosen) roof = gold;
        map_land(ui,l,r->min[0],r->min[2],r->max[0],r->max[2],roof);
    }
    if (!title) {
        za_vec3 p = s->chars[s->player_idx].pos;
        f32 u = za_map_u(p.x), v = za_map_v(p.z);
        map_box(ui,l,u-6,v-6,12,12,6,navy);
        map_box(ui,l,u-4,v-4,8,8,4,white);
    }
    for (int j=0; j<2; ++j) {
        if (!j && (!d->pin || d->pin==d->selection)) continue;
        const za_scene_room *r = j ? chosen : s->asset.rooms+d->pin-1;
        f32 u = l.x+l.scale*za_map_u(r->door[0]), v = l.y+l.scale*za_map_v(r->door[2]);
        za_rgba_f c = j ? gold : white;
        f32 r0 = l.scale*(11.f+1.6f*sinf(time_sec*4.f));
        if (j) za_ui_border(ui,u-r0,v-r0,2*r0,2*r0,r0,1.7f*l.scale,white);
        za_ui_diamond(ui,u,v,8.5f*l.scale,navy);
        za_ui_diamond(ui,u,v,5.6f*l.scale,c);
        za_ui_diamond(ui,u,v,2.4f*l.scale,navy);
    }
    map_label(ui,l,397,514,"Click a roof",12,.25f,navy);
    map_label(ui,l,557,514,"Door",12,.25f,navy);
    map_label(ui,l,667,514,"Visited",12,.25f,navy);
    map_box(ui,l,539,515,10,10,3,za_hex(0xD99533,1));
    map_box(ui,l,649,515,10,10,3,za_hex(0x339F89,1));
    if (!title) {
        map_box(ui,l,768,515,10,10,5,navy);
        map_box(ui,l,770,517,6,6,3,white);
        map_label(ui,l,786,514,"You",12,.25f,navy);
    }
}

static void za_ui_draw_directory(za_ui *ui, const za_scene *s, const za_directory *d,
                                 bool title, f32 time_sec) {
    za_map_layout l = za_map_layout_for(ui->screen_w,ui->screen_h);
    za_rgba_f paper = za_hex(0xFFF9EE,1), ink = za_hex(0x202C45,1);
    za_rgba_f soft = za_hex(0x65738A,1), rust = za_hex(0xAB5034,1);
    u32 count = s->asset.header->room_count;
    const za_scene_room *chosen = s->asset.rooms+d->selection-1;
    char line[128];
    za_ui_rect(ui,0,0,ui->screen_w,ui->screen_h,0,za_hex(0x151A2D,.53f));
    za_ui_shadow(ui,l.x,l.y,ZA_MAP_WIDTH*l.scale,ZA_MAP_HEIGHT*l.scale,
                 19*l.scale,19*l.scale,za_hex(0x0B101D,.45f));
    map_box(ui,l,0,0,ZA_MAP_WIDTH,ZA_MAP_HEIGHT,19,paper);
    map_box(ui,l,35,29,25,3,1.5f,rust);
    map_label(ui,l,73,24,"ASTERFALL  /  MAP",12,1.54f,rust);
    bool valid = za_valid_door_number(d,count);
    map_box(ui,l,265,14,100,31,9,d->digits ? ink : za_hex(0xF5EBDD,1));
    if (d->digits) {
        snprintf(line,sizeof(line),"No.  %0*u",(int)d->digits,d->entered);
        map_label(ui,l,277,22,line,13,.44f,valid ? paper : za_hex(0xFFD284,1));
    } else {
        map_label(ui,l,276,22,"Type number",12,.14f,rust);
    }
    map_label(ui,l,34,52,title ? "Choose an entrance" : "Find a building",25,.28f,ink);
    map_box(ui,l,ZA_LIST_LEFT,99,ZA_LIST_WIDTH,40,9,za_hex(0xF5EBDD,1));
    map_label(ui,l,43,107,"<",20,.4f,rust);
    map_label(ui,l,337,107,">",20,.4f,rust);
    const char *place = za_district_name(chosen->district);
    map_label(ui,l,199-za_ui_text_width(ui,place,17,.36f)*.5f,108,place,17,.36f,ink);

    for (i32 k = 0; k < ZA_LIST_ROWS; ++k) {
        u32 i = za_directory_row(d,s,k);
        if (i==ZA_INVALID_INDEX) break;
        const za_scene_room *r = s->asset.rooms+i;
        f32 y = (f32)(ZA_LIST_TOP+ZA_LIST_STEP*k);
        bool active = i+1==d->selection;
        if (active) map_box(ui,l,ZA_LIST_LEFT,y,ZA_LIST_WIDTH,35,8,ink);
        snprintf(line,sizeof(line),"%03u",i+1);
        map_label(ui,l,43,y+11,line,12,.54f,active ? za_hex(0xFFD284,1) : soft);
        f32 size = ZA_MIN(14.8f, 14.8f*253.f/za_ui_text_width(ui,r->name,14.8f,.14f));
        map_label(ui,l,86,y+10,r->name,size,.14f,active ? paper : ink);
        if (d->visited[i]) map_box(ui,l,344,y+13,9,9,3,za_hex(0x45B29C,1));
        if (d->pin==i+1) za_ui_diamond(ui,l.x+l.scale*327,l.y+l.scale*(y+17),5*l.scale,rust);
    }
    const char *access = chosen->flags & ZA_ROOM_MEZZANINE ? "Stairs to loft" : "Street level";
    if (chosen->flags & ZA_ROOM_LIFT) {
        snprintf(line,sizeof(line),"Lift to %u floors",chosen->instance_count-1);
        access = line;
    }
    u16 host = s->hosts[d->selection-1];
    if (host) {
        char info[96];
        snprintf(info,sizeof(info),"%s   /   %s",access,s->chars[host-1].name);
        f32 size = ZA_MIN(13.f,13.f*201.f/za_ui_text_width(ui,info,13,.1f));
        map_label(ui,l,34,418,info,size,.1f,rust);
    } else {
        map_label(ui,l,34,418,access,13,.1f,rust);
    }
    snprintf(line,sizeof(line),"%u / %u visited",d->visited_count,count);
    map_label(ui,l,363-za_ui_text_width(ui,line,12,.21f),418,line,12,.21f,soft);
    map_box(ui,l,ZA_LIST_LEFT,452,ZA_LIST_WIDTH,42,10,valid ? za_hex(0xA74537,1) : soft);
    snprintf(line,sizeof(line),"Enter 001 to %03u",count);
    const char *action = !valid ? line : title ? "Start at this door" :
                         d->pin==d->selection ? "Clear marker" : "Mark this door";
    map_label(ui,l,46,464,action,15,.36f,paper);
    if (valid) map_label(ui,l,300,466,"ENTER",12,.89f,paper);
    map_label(ui,l,33,510,"Esc  Back     Up/Down  Door     Left/Right  Area",11.6f,.06f,soft);
    draw_city_map(ui,l,s,d,title,time_sec);
}

static void za_ui_draw_waypoint(za_ui *ui, const za_scene *s, const za_directory *d,
                                const za_ui_theme *t, bool free_cam) {
    const za_scene_room *r = s->asset.rooms + d->pin - 1;
    za_vec3 p = s->chars[s->player_idx].pos;
    f32 x = r->door[0]-p.x, z = r->door[2]-p.z;
    char line[92];
    snprintf(line,sizeof(line),"%s    %.0f m",r->name,sqrtf(x*x+z*z));
    f32 y = free_cam ? 98.f : 64.f;
    f32 width = za_ui_text_width(ui,line,13,.22f)+60.f;
    za_ui_card(ui,22,y,width,32,16,t);
    za_ui_text(ui,62,y+9,line,13,.22f,.46f,t->ink);
    f32 u = 41.f, v = y+16.f;
    za_ui_border(ui,u-11,v-11,22,22,11,1.3f,t->ink_muted);
    za_ui_diamond(ui,u,v,3,t->ink);
    za_ui_diamond(ui,u+10*sinf(d->bearing),v-10*cosf(d->bearing),5,t->accent);
}

static void za_ui_draw_title(za_ui *ui, const za_game_snapshot *snap, const za_ui_theme *t, bool city) {
    f32 w = ui->screen_w;
    f32 h = ui->screen_h;
    za_ui_push_quad(ui, 0.0f, 0.0f, w * (city ? .68f : .56f), h, 0.0f, 0.0f, 1.0f, 1.0f,
                    city ? za_hex(0x12182Fu,.82f) : t->scrim,
                    0.0f, 0.0f, 0.0f, 0.0f, ZA_UI_MODE_SCRIM, city ? .84f : 1.15f);

    za_rgba_f fg = za_hex(0xFFFDF8u, 1.00f);
    za_rgba_f fg_soft = za_hex(0xF3ECE4u, 0.94f);
    za_rgba_f sh = za_hex(0x151124u, 0.58f);
    za_rgba_f sh_soft = za_hex(0x151124u, 0.44f);

    f32 x = 72.0f;
    bool rooms = snap && snap->directory;
    f32 top = rooms ? ZA_MAX(18.f,ZA_MIN(.174f*h,h-511.f)) : h*.21f;
    za_ui_rect(ui, x, top, 28.0f, 2.5f, 1.25f, za_hex(0xE68A7Bu, 1.0f));
    za_ui_text(ui, x + 41.0f, top - 4.8f, city ? "ZERO ANIME    /    CITY OF GATES" : "NAGISA COAST  |  SUMMER", 13.0f, 1.5f, 0.46f, sh_soft);
    za_ui_text(ui, x + 40.0f, top - 6.0f, city ? "ZERO ANIME    /    CITY OF GATES" : "NAGISA COAST  |  SUMMER", 13.0f, 1.5f, 0.46f, fg_soft);

    za_ui_text(ui, x + 2.0f, top + 28.5f, city ? "ASTERFALL" : "ZERO ANIME", 54.0f, 3.0f, 0.45f, sh);
    za_ui_text(ui, x, top + 26.0f, city ? "ASTERFALL" : "ZERO ANIME", 54.0f, 3.0f, 0.45f, fg);
    za_ui_rect(ui, x, top + 92.0f, 268.0f, 1.0f, 0.0f, za_hex(0xFAF6EFu, 0.42f));
    za_ui_text(ui, x + 1.0f, top + 107.2f, city ? "The old crown and the glass shore" : "Horimiya Coastal Engine", 16.0f, 1.0f, 0.47f, sh_soft);
    za_ui_text(ui, x, top + 106.0f, city ? "The old crown and the glass shore" : "Horimiya Coastal Engine", 16.0f, 1.0f, 0.47f, fg_soft);

    static const char *nums[6] = { "01", "02", "03", "04", "05", "06" };
    const char *labels[6] = {
        city ? "Explore Asterfall" : "Explore Town",
        city ? "Market at Sunset" : "Golden Hour Vista",
        city ? "Glass Quay at Dusk" : "Dusk Street",
        rooms ? "Building directory   [M]" : "Controls",
        rooms ? "Controls" : "Quit",
        "Quit"
    };
    u32 active = snap ? snap->menu_index : 0u;
    u32 count = rooms ? 6u : 5u;
    f32 my = top + 162.0f;
    for (u32 i = 0; i < count; ++i) {
        f32 ry = my + (f32)i * 48.0f;
        bool sel = (i == active);
        if (sel) {
            za_ui_shadow(ui, x - 14.0f, ry - 4.0f, 324.0f, 40.0f, 10.0f, 10.0f, za_hex(0x141122u, 0.28f));
            za_ui_rect(ui, x - 14.0f, ry - 4.0f, 324.0f, 40.0f, 10.0f, t->paper);
            za_ui_border(ui, x - 14.0f, ry - 4.0f, 324.0f, 40.0f, 10.0f, 1.0f, t->divider);
            za_ui_rect(ui, x - 14.0f, ry + 5.0f, 3.5f, 22.0f, 1.75f, t->accent);
            za_ui_text(ui, x + 2.0f, ry + 7.0f, nums[i], 15.0f, 1.0f, 0.44f, t->accent);
            za_ui_text(ui, x + 40.0f, ry + 6.0f, labels[i], 18.0f, 0.6f, 0.45f, t->ink);
        } else {
            za_ui_text(ui, x + 3.0f, ry + 8.5f, nums[i], 15.0f, 1.0f, 0.44f, sh);
            za_ui_text(ui, x + 2.0f, ry + 7.0f, nums[i], 15.0f, 1.0f, 0.44f, za_hex(0xF6D28Eu, 0.98f));
            za_ui_text(ui, x + 41.2f, ry + 7.5f, labels[i], 18.0f, 0.6f, 0.46f, sh);
            za_ui_text(ui, x + 40.0f, ry + 6.0f, labels[i], 18.0f, 0.6f, 0.46f, fg);
        }
        if (!sel && i+1 < count) {
            za_ui_rect(ui, x, ry + 39.0f, 276.0f, 1.0f, 0.0f, za_hex(0xFAF6EFu, 0.24f));
        }
    }

    za_ui_text(ui, x + 1.0f, h - 40.8f, "UP/DOWN Select    ENTER Confirm    1/2/3 Mood", 13.0f, 0.4f, 0.47f, sh_soft);
    za_ui_text(ui, x, h - 42.0f, "UP/DOWN Select    ENTER Confirm    1/2/3 Mood", 13.0f, 0.4f, 0.47f, fg_soft);
}

static void za_ui_draw_hud(
    za_ui *ui,
    const za_scene *scene,
    const za_game_snapshot *snap,
    const za_render_stats *stats,
    f32 frame_ms,
    f32 fps,
    u64 working_set_kb,
    const za_ui_theme *t
) {
    f32 w = ui->screen_w;
    f32 h = ui->screen_h;
    za_mood mood = snap ? snap->mood : (scene ? scene->mood : ZA_MOOD_DAY);

    const char *area = za_area_name(scene);
    char level_name[72];
    if (scene && scene->player_room && (scene->player_room->flags & ZA_ROOM_LIFT)) {
        u32 floor = za_room_level_at(scene, scene->player_room, scene->chars[scene->player_idx].pos.y);
        if (floor && !scene->lift.moving)
            area = za_room_level_name(scene, scene->player_room, floor);
        snprintf(level_name, sizeof(level_name), "%s   /   %02u", area, floor+1);
        area = level_name;
    }
    const char *mlabel = za_mood_label(mood);
    f32 aw = za_ui_text_width(ui, area, 15.0f, 0.4f);
    f32 mw = za_ui_text_width(ui, mlabel, 12.0f, 1.0f);
    f32 bw = aw + mw + 62.0f;
    za_ui_card(ui, 22.0f, 20.0f, bw, 36.0f, 18.0f, t);
    za_ui_rect(ui, 36.0f, 33.0f, 10.0f, 10.0f, 5.0f, za_mood_dot_color(mood));
    za_ui_text(ui, 54.0f, 30.0f, area, 15.0f, 0.4f, 0.46f, t->ink);
    za_ui_rect(ui, 54.0f + aw + 12.0f, 29.0f, 1.0f, 18.0f, 0.0f, t->divider);
    za_ui_text(ui, 54.0f + aw + 24.0f, 31.5f, mlabel, 12.0f, 1.0f, 0.46f, t->ink_muted);

    if (snap && snap->free_cam) {
        za_ui_card(ui, 22.0f, 64.0f, 160.0f, 26.0f, 13.0f, t);
        za_ui_text(ui, 36.0f, 70.0f, "FREE CAMERA  [TAB]", 11.5f, 0.7f, 0.46f, t->accent);
    }

    if (snap && snap->directory && snap->directory->pin && snap->mode == ZA_MODE_PLAY)
        za_ui_draw_waypoint(ui,scene,snap->directory,t,snap->free_cam);

    if (!snap || snap->show_perf) {
        char pbuf[192];
        f32 mem_mb = (f32)working_set_kb / 1024.0f;
        u32 draws = stats ? stats->draw_calls : 0u;
        u32 tris = stats ? stats->triangles : 0u;
        bool rt_on = stats && stats->rt_active;
        snprintf(pbuf, sizeof(pbuf), "%.0f FPS  |  %.1f ms  |  RT %s  |  %u draws  |  %.1fk tris  |  %.1f MiB RAM",
                 fps, frame_ms, rt_on ? (stats->dxr_active ? "DXR" : "CS") : "OFF", draws, (f32)tris * 0.001f, mem_mb);
        f32 pw = za_ui_text_width(ui, pbuf, 12.5f, 0.3f) + 42.0f;
        f32 px = w - pw - 22.0f;
        za_ui_card(ui, px, 20.0f, pw, 32.0f, 16.0f, t);
        za_rgba_f rt_dot = rt_on ? za_hex(0x77A699u, 1.0f) : t->ink_muted;
        za_ui_rect(ui, px + 13.0f, 32.0f, 8.0f, 8.0f, 4.0f, rt_dot);
        za_ui_text(ui, px + 27.0f, 29.5f, pbuf, 12.5f, 0.3f, 0.47f, t->ink);
    }

    if (snap && snap->mode == ZA_MODE_PLAY) {
        const char *hints = scene && scene->asset.rooms ?
            "WASD Move   Shift Run   V Camera   E Talk   M Map   1-3 Mood   F1 Help   F2 Photo   F3 Stats   F4 RT" :
            "WASD Move   Shift Run   E Talk   1-3 Mood   F1 Help   F2 Photo   F3 Stats   F4 RT";
        f32 hw = za_ui_text_width(ui, hints, 12.0f, 0.35f) + 28.0f;
        za_ui_card(ui, w - hw - 22.0f, h - 50.0f, hw, 30.0f, 15.0f, t);
        za_ui_text(ui, w - hw - 8.0f, h - 41.0f, hints, 12.0f, 0.35f, 0.48f, t->ink_muted);

        if (scene && scene->lift.room && !snap->free_cam) {
            const za_lift *lift = &scene->lift;
            char label[104];
            const char *to = za_room_level_name(scene, lift->room, lift->target);
            if (lift->moving)
                snprintf(label, sizeof(label), "LIFT   %02u   to   %02u    /    %s", lift->start+1, lift->target+1, to);
            else if (lift->room->instance_count == 3)
                snprintf(label, sizeof(label), "E   Ride to %02u    /    %s", lift->target+1, to);
            else
                snprintf(label, sizeof(label), "E   Ride to %02u   %s      R   Next     F   Previous", lift->target+1, to);
            f32 tw = za_ui_text_width(ui, label, 15.f, .35f);
            f32 px = (w-tw)*.5f;
            za_ui_card(ui, px-20, h-104, tw+40, 40, 20, t);
            za_ui_text(ui, px, h-92, label, 15.f, .35f, .46f, t->ink);
            if (lift->moving) {
                f32 base = za_room_level_y(scene, lift->room, lift->start);
                f32 end = za_room_level_y(scene, lift->room, lift->target);
                f32 fraction = za_clampf((lift->y-base)/(end-base), 0.f, 1.f);
                za_ui_rect(ui, px, h-72, tw, 3, 1.5f, t->divider);
                if (fraction*tw > 3.f) za_ui_rect(ui, px, h-72, tw*fraction, 3, 1.5f, t->accent2);
            }
        } else if (scene && snap->near_npc_idx != ZA_INVALID_INDEX && snap->near_npc_idx < scene->char_count) {
            const char *nname = scene->chars[snap->near_npc_idx].name;
            char talk_lbl[96];
            snprintf(talk_lbl, sizeof(talk_lbl), "Talk to %s", nname);
            f32 tw = za_ui_text_width(ui, talk_lbl, 15.0f, 0.35f);
            f32 pw = tw + 68.0f;
            f32 px = (w - pw) * 0.5f;
            f32 py = h - 104.0f;
            za_ui_card(ui, px, py, pw, 40.0f, 20.0f, t);
            za_ui_rect(ui, px + 10.0f, py + 8.0f, 26.0f, 24.0f, 8.0f, t->accent);
            za_ui_text(ui, px + 18.0f, py + 12.0f, "E", 14.0f, 0.0f, 0.43f, za_hex(0xFFFDF9u, 1.0f));
            za_ui_text(ui, px + 46.0f, py + 12.0f, talk_lbl, 15.0f, 0.35f, 0.46f, t->ink);
        } else if (scene && !snap->free_cam && !scene->player_room && scene->near_door) {
            char name[64];
            u32 door = 1u+(u32)(scene->near_door-scene->asset.rooms);
            snprintf(name,sizeof(name),"%03u   %s",door,scene->near_door->name);
            f32 tw = za_ui_text_width(ui, name, 15.0f, .35f);
            f32 pw = tw + 120.0f, px = (w-pw)*.5f, py = h-102.f;
            za_ui_card(ui, px, py, pw, 38.0f, 19.0f, t);
            za_ui_text(ui, px+17.f, py+11.f, name, 15.f, .35f, .46f, t->ink);
            za_ui_rect(ui, px+tw+33.f, py+10.f, 1.f, 18.f, 0, t->divider);
            za_ui_text(ui, px+tw+47.f, py+13.f, "Walk in", 13.f, .42f, .46f, t->ink_muted);
        }
    }
}

static void za_ui_draw_dialogue(za_ui *ui, const za_game_snapshot *snap, f32 time_sec, const za_ui_theme *t) {
    if (!snap) return;
    f32 w = ui->screen_w;
    f32 h = ui->screen_h;
    f32 cw = ZA_MIN(780.0f, w - 64.0f);
    f32 ch = 136.0f;
    f32 cx = (w - cw) * 0.5f;
    f32 cy = h - ch - 28.0f;

    za_ui_card(ui, cx, cy, cw, ch, 18.0f, t);
    za_rgba_f badge_col = za_speaker_badge_color(snap->speaker);
    za_ui_rect(ui, cx + 22.0f, cy, cw - 44.0f, 2.5f, 1.25f, badge_col);

    const char *spk = snap->speaker && snap->speaker[0] ? snap->speaker : "Student";
    f32 sw = za_ui_text_width(ui, spk, 15.0f, 0.8f) + 32.0f;
    za_ui_shadow(ui, cx + 22.0f, cy - 16.0f, sw, 32.0f, 16.0f, 8.0f, t->shadow);
    za_ui_rect(ui, cx + 22.0f, cy - 18.0f, sw, 32.0f, 16.0f, badge_col);
    za_ui_text(ui, cx + 38.0f, cy - 10.0f, spk, 15.0f, 0.8f, 0.44f, za_hex(0xFFFDF9u, 1.0f));

    const char *line = snap->dialogue_line && snap->dialogue_line[0]
        ? snap->dialogue_line
        : "The sea breeze feels gentle today.";
    za_ui_text_wrapped(ui, cx + 32.0f, cy + 36.0f, cw - 68.0f, 27.0f, line, 18.0f, 0.47f, t->ink, 3);

    f32 bob = sinf(time_sec * 4.5f) * 3.0f;
    za_ui_diamond(ui, cx + cw - 34.0f, cy + ch - 26.0f + bob, 6.5f, t->accent);
    za_ui_text(ui, cx + cw - 134.0f, cy + ch - 33.0f, "E / SPACE", 11.5f, 0.6f, 0.48f, t->ink_muted);
}

static void za_ui_draw_help(za_ui *ui, const za_ui_theme *t, bool rooms) {
    f32 w = ui->screen_w;
    f32 h = ui->screen_h;
    f32 cw = ZA_MIN(620.0f, w - 48.0f);
    const int rows = rooms ? 13 : 10;
    f32 ch = ZA_MIN(rooms ? 520.f : 428.f, h-20.f);
    f32 gap = (ch - 98.f) / (f32)rows;
    f32 cx = (w - cw) * 0.5f;
    f32 cy = (h - ch) * 0.5f;

    za_ui_rect(ui, 0.0f, 0.0f, w, h, 0.0f, za_hex(0x1F1B30u, 0.28f));
    za_ui_card(ui, cx, cy, cw, ch, 20.0f, t);
    za_ui_rect(ui, cx + 28.0f, cy, 72.0f, 3.0f, 1.5f, t->accent);

    za_ui_text(ui, cx + 30.0f, cy + 24.0f, "CONTROLS", 22.0f, 1.6f, 0.45f, t->ink);
    za_ui_text(ui, cx + cw - 120.0f, cy + 30.0f, "[F1 / ESC] Close", 12.0f, 0.3f, 0.48f, t->ink_muted);
    za_ui_rect(ui, cx + 28.0f, cy + 58.0f, cw - 56.0f, 1.0f, 0.0f, t->divider);

    static const char *keys[] = {
        "WASD / ZQSD / Arrows",
        "Shift",
        "Mouse Drag / Move",
        "C / V",
        "E / Space",
        "1 / 2 / 3",
        "F2",
        "F3 / F4",
        "F5",
        "Tab / Esc",
        "Doors",
        "Lift    R / F / E",
        "M"
    };
    static const char *desc[] = {
        "Move around town",
        "Run",
        "Orbit camera",
        "Recenter / first-person view",
        "Talk / jump or continue dialogue",
        "Summer Day / Golden Hour / Dusk",
        "Photo Mode / Enter saves a PNG",
        "Stats pill / toggle GPU ray tracing",
        "Hot-reload HLSL shaders",
        "Free camera / menu",
        "Walk up to any entrance to open it",
        "Next floor / previous floor / ride",
        "Building directory and marker"
    };
    for (int i = 0; i < rows; ++i) {
        f32 ry = cy + 78.0f + (f32)i * gap;
        za_ui_text(ui, cx + 32.0f, ry, keys[i], 14.0f, 0.3f, 0.45f, t->accent2);
        za_ui_text(ui, cx + 260.0f, ry, desc[i], 14.0f, 0.3f, 0.48f, t->ink);
        if (i+1 < rows && gap > 22.f) {
            za_ui_rect(ui, cx + 30.0f, ry + gap - 9.f, cw - 60.0f, 1.0f, 0.0f, t->divider);
        }
    }
}

static void za_ui_draw_photo(za_ui *ui, const za_game_snapshot *snap, const za_ui_theme *t) {
    f32 w = ui->screen_w;
    f32 h = ui->screen_h;
    za_rgba_f line = za_hex(0xFAF6EFu, 0.72f);
    za_rgba_f guide = za_hex(0xFAF6EFu, 0.22f);
    f32 m = 32.0f;
    f32 arm = 34.0f;

    za_ui_rect(ui, m, m, arm, 1.5f, 0.0f, line);
    za_ui_rect(ui, m, m, 1.5f, arm, 0.0f, line);
    za_ui_rect(ui, w - m - arm, m, arm, 1.5f, 0.0f, line);
    za_ui_rect(ui, w - m - 1.5f, m, 1.5f, arm, 0.0f, line);
    za_ui_rect(ui, m, h - m - 1.5f, arm, 1.5f, 0.0f, line);
    za_ui_rect(ui, m, h - m - arm, 1.5f, arm, 0.0f, line);
    za_ui_rect(ui, w - m - arm, h - m - 1.5f, arm, 1.5f, 0.0f, line);
    za_ui_rect(ui, w - m - 1.5f, h - m - arm, 1.5f, arm, 0.0f, line);

    za_ui_rect(ui, w * 0.333f, m + 16.0f, 1.0f, h - (m + 16.0f) * 2.0f, 0.0f, guide);
    za_ui_rect(ui, w * 0.667f, m + 16.0f, 1.0f, h - (m + 16.0f) * 2.0f, 0.0f, guide);
    za_ui_rect(ui, m + 16.0f, h * 0.333f, w - (m + 16.0f) * 2.0f, 1.0f, 0.0f, guide);
    za_ui_rect(ui, m + 16.0f, h * 0.667f, w - (m + 16.0f) * 2.0f, 1.0f, 0.0f, guide);

    za_mood mood = snap ? snap->mood : ZA_MOOD_DAY;
    char buf[196];
    const char *label = snap && snap->photo_view ? snap->photo_view :
                        snap && snap->free_cam ? "Free camera" : "Photo Mode";
    if (snap && snap->photo_message)
        snprintf(buf, sizeof(buf), "%s", snap->photo_message);
    else if (w >= 920.0f)
        snprintf(buf, sizeof(buf), "%.31s   /   %s    [Left/Right] View    [1-3] Mood    [C] Orbit    [Enter] Save PNG    [Esc] Exit",
                 label, za_mood_label(mood));
    else if (w >= 540.0f)
        snprintf(buf, sizeof(buf), "%.31s   [Left/Right] View   [1-3] Mood   [Enter] Save   [Esc] Exit", label);
    else
        snprintf(buf, sizeof(buf), "[Left/Right] View   [Enter] Save");
    f32 pw = za_ui_text_width(ui, buf, 12.0f, 0.5f) + 28.0f;
    za_ui_card(ui, m, h - m - 42.0f, pw, 30.0f, 15.0f, t);
    za_ui_text(ui, m + 14.0f, h - m - 33.0f, buf, 12.0f, 0.5f, 0.47f, t->ink);
}

za_result za_ui_create(za_ui **out, za_arena *arena, za_renderer *renderer) {
    if (!out || !arena || !renderer) return ZA_ERR_INVALID;
    *out = NULL;
    za_ui *ui = ZA_PUSH_STRUCT(arena, za_ui);
    if (!ui) return ZA_ERR_MEMORY;
    ui->gpu = za_renderer_gpu(renderer);
    u16 indices[ZA_UI_MAX_IND];
    for (u32 q = 0; q < ZA_UI_MAX_QUADS; ++q) {
        u16 base = (u16)(q * 4u);
        indices[q * 6u + 0u] = base + 0u;
        indices[q * 6u + 1u] = base + 1u;
        indices[q * 6u + 2u] = base + 2u;
        indices[q * 6u + 3u] = base + 0u;
        indices[q * 6u + 4u] = base + 2u;
        indices[q * 6u + 5u] = base + 3u;
    }
    u8 *atlas = malloc(ZA_ATLAS_W * ZA_ATLAS_H);
    if (!atlas) return ZA_ERR_MEMORY;
    za_ui_build_font_atlas(ui, atlas);
    bool ok = za_gpu_begin(ui->gpu) &&
        za_static_buffer(ui->gpu, &ui->indices, indices, sizeof(indices)) &&
        za_font_atlas(ui->gpu, &ui->font, atlas, ZA_ATLAS_W, ZA_ATLAS_H);
    free(atlas);
    if (!za_finish_upload(ui->gpu) || !ok) {
        za_ui_destroy(ui);
        return ZA_ERR_GFX;
    }
    ui->ib = (D3D12_INDEX_BUFFER_VIEW){ ZA_ADDRESS(ui->indices), sizeof(indices), DXGI_FORMAT_R16_UINT };
    *out = ui;
    return ZA_OK;
}

void za_ui_destroy(za_ui *ui) {
    if (!ui) return;
    za_gpu_idle(ui->gpu);
    ZA_RELEASE(ui->indices);
    ZA_RELEASE(ui->font);
}

void za_ui_render(
    za_ui *ui,
    za_renderer *renderer,
    const za_scene *scene,
    const za_game_snapshot *snap,
    const za_render_stats *stats,
    f32 frame_ms,
    f32 fps,
    u64 working_set_kb,
    f32 time_sec
) {
    if (!ui || !renderer) return;
    i32 rw, rh;
    za_renderer_size(renderer, &rw, &rh);
    ui->screen_w = (f32)rw;
    ui->screen_h = (f32)rh;
    za_ui_cb cb = { { (f32)rw, (f32)rh }, 0, time_sec };
    if (!za_renderer_begin_ui(renderer, &cb, sizeof(cb))) return;
    ID3D12GraphicsCommandList_IASetIndexBuffer(ui->gpu->cmd, &ui->ib);

    za_app_mode mode = snap ? snap->mode : ZA_MODE_PLAY;
    za_mood mood = snap ? snap->mood : (scene ? scene->mood : ZA_MOOD_DAY);
    za_ui_theme theme = za_ui_pick_theme(mood, mode == ZA_MODE_TITLE);

    if (snap && snap->directory && snap->directory->open) {
        za_ui_draw_directory(ui,scene,snap->directory,mode==ZA_MODE_TITLE,time_sec);
        za_ui_flush(ui);
        return;
    }
    switch (mode) {
        case ZA_MODE_TITLE:
            za_ui_draw_title(ui, snap, &theme, za_is_asterfall(scene));
            break;
        case ZA_MODE_PLAY:
            za_ui_draw_hud(ui, scene, snap, stats, frame_ms, fps, working_set_kb, &theme);
            break;
        case ZA_MODE_DIALOGUE:
            za_ui_draw_hud(ui, scene, snap, stats, frame_ms, fps, working_set_kb, &theme);
            za_ui_draw_dialogue(ui, snap, time_sec, &theme);
            break;
        case ZA_MODE_HELP:
            za_ui_draw_hud(ui, scene, snap, stats, frame_ms, fps, working_set_kb, &theme);
            za_ui_draw_help(ui, &theme, scene && scene->asset.rooms);
            break;
        case ZA_MODE_PHOTO:
            za_ui_draw_photo(ui, snap, &theme);
            break;
    }

    za_ui_flush(ui);
}
