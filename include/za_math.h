#ifndef ZA_MATH_H
#define ZA_MATH_H

#include "za_types.h"
#include <math.h>

#define ZA_PI 3.14159265358979323846f
#define ZA_TAU 6.28318530717958647692f
#define ZA_DEG2RAD (ZA_PI / 180.0f)
#define ZA_RAD2DEG (180.0f / ZA_PI)

typedef struct za_vec2 { f32 x, y; } za_vec2;
typedef struct za_vec3 { f32 x, y, z; } za_vec3;
typedef struct za_vec4 { f32 x, y, z, w; } za_vec4;
typedef struct za_quat { f32 x, y, z, w; } za_quat;

/* Column-major: m[col * 4 + row], column vectors (M * v), matches HLSL cbuffer. */
typedef struct za_mat4 { f32 m[16]; } za_mat4;

typedef struct za_aabb {
    za_vec3 min;
    za_vec3 max;
} za_aabb;

typedef struct za_frustum {
    za_vec4 planes[6];
} za_frustum;

ZA_INLINE f32 za_lerp(f32 a, f32 b, f32 t) { return a + (b - a) * t; }
ZA_INLINE f32 za_clampf(f32 x, f32 lo, f32 hi) { return x < lo ? lo : (x > hi ? hi : x); }
ZA_INLINE f32 za_smoothstep(f32 e0, f32 e1, f32 x) {
    f32 t = za_clampf((x - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}
ZA_INLINE f32 za_damp(f32 cur, f32 target, f32 lambda, f32 dt) {
    return za_lerp(cur, target, 1.0f - expf(-lambda * dt));
}
ZA_INLINE f32 za_wrap_angle(f32 a) {
    while (a > ZA_PI) a -= ZA_TAU;
    while (a < -ZA_PI) a += ZA_TAU;
    return a;
}
ZA_INLINE f32 za_lerp_angle(f32 a, f32 b, f32 t) {
    return a + za_wrap_angle(b - a) * t;
}

ZA_INLINE za_vec2 za_v2(f32 x, f32 y) { za_vec2 r = { x, y }; return r; }
ZA_INLINE za_vec3 za_v3(f32 x, f32 y, f32 z) { za_vec3 r = { x, y, z }; return r; }
ZA_INLINE za_vec4 za_v4(f32 x, f32 y, f32 z, f32 w) { za_vec4 r = { x, y, z, w }; return r; }

ZA_INLINE za_vec3 za_v3_add(za_vec3 a, za_vec3 b) { return za_v3(a.x + b.x, a.y + b.y, a.z + b.z); }
ZA_INLINE za_vec3 za_v3_sub(za_vec3 a, za_vec3 b) { return za_v3(a.x - b.x, a.y - b.y, a.z - b.z); }
ZA_INLINE za_vec3 za_v3_scale(za_vec3 a, f32 s) { return za_v3(a.x * s, a.y * s, a.z * s); }
ZA_INLINE za_vec3 za_v3_mul(za_vec3 a, za_vec3 b) { return za_v3(a.x * b.x, a.y * b.y, a.z * b.z); }
ZA_INLINE za_vec3 za_v3_lerp(za_vec3 a, za_vec3 b, f32 t) {
    return za_v3(za_lerp(a.x, b.x, t), za_lerp(a.y, b.y, t), za_lerp(a.z, b.z, t));
}
ZA_INLINE f32 za_v3_dot(za_vec3 a, za_vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
ZA_INLINE za_vec3 za_v3_cross(za_vec3 a, za_vec3 b) {
    return za_v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
ZA_INLINE f32 za_v3_len_sq(za_vec3 a) { return za_v3_dot(a, a); }
ZA_INLINE f32 za_v3_len(za_vec3 a) { return sqrtf(za_v3_len_sq(a)); }
ZA_INLINE za_vec3 za_v3_norm(za_vec3 a) {
    f32 l = za_v3_len(a);
    return l > 1e-6f ? za_v3_scale(a, 1.0f / l) : za_v3(0.0f, 0.0f, 0.0f);
}
ZA_INLINE za_vec3 za_v3_min(za_vec3 a, za_vec3 b) { return za_v3(ZA_MIN(a.x, b.x), ZA_MIN(a.y, b.y), ZA_MIN(a.z, b.z)); }
ZA_INLINE za_vec3 za_v3_max(za_vec3 a, za_vec3 b) { return za_v3(ZA_MAX(a.x, b.x), ZA_MAX(a.y, b.y), ZA_MAX(a.z, b.z)); }

ZA_INLINE za_quat za_quat_id(void) { za_quat q = { 0.0f, 0.0f, 0.0f, 1.0f }; return q; }
ZA_INLINE za_quat za_quat_norm(za_quat q) {
    f32 l = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (l > 1e-6f) {
        f32 inv = 1.0f / l;
        q.x *= inv; q.y *= inv; q.z *= inv; q.w *= inv;
        return q;
    }
    return za_quat_id();
}
ZA_INLINE za_quat za_quat_mul(za_quat a, za_quat b) {
    za_quat r;
    r.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
    r.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
    r.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
    r.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
    return r;
}
ZA_INLINE za_quat za_quat_axis_angle(za_vec3 axis, f32 rad) {
    f32 h = rad * 0.5f;
    f32 s = sinf(h);
    za_vec3 n = za_v3_norm(axis);
    za_quat r = { n.x * s, n.y * s, n.z * s, cosf(h) };
    return r;
}
ZA_INLINE za_quat za_quat_slerp(za_quat a, za_quat b, f32 t) {
    f32 d = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (d < 0.0f) {
        d = -d;
        b.x = -b.x; b.y = -b.y; b.z = -b.z; b.w = -b.w;
    }
    if (d > 0.9995f) {
        za_quat r = {
            za_lerp(a.x, b.x, t),
            za_lerp(a.y, b.y, t),
            za_lerp(a.z, b.z, t),
            za_lerp(a.w, b.w, t)
        };
        return za_quat_norm(r);
    }
    f32 theta = acosf(za_clampf(d, -1.0f, 1.0f));
    f32 sin_t = sinf(theta);
    f32 wa = sinf((1.0f - t) * theta) / sin_t;
    f32 wb = sinf(t * theta) / sin_t;
    za_quat r = {
        a.x * wa + b.x * wb,
        a.y * wa + b.y * wb,
        a.z * wa + b.z * wb,
        a.w * wa + b.w * wb
    };
    return za_quat_norm(r);
}
ZA_INLINE za_vec3 za_quat_rotate(za_quat q, za_vec3 v) {
    za_vec3 u = za_v3(q.x, q.y, q.z);
    za_vec3 t = za_v3_scale(za_v3_cross(u, v), 2.0f);
    return za_v3_add(v, za_v3_add(za_v3_scale(t, q.w), za_v3_cross(u, t)));
}

ZA_INLINE za_mat4 za_mat4_id(void) {
    za_mat4 r = { {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    } };
    return r;
}
ZA_INLINE za_mat4 za_mat4_mul(za_mat4 a, za_mat4 b) {
    za_mat4 r;
    for (int c = 0; c < 4; ++c) {
        for (int row = 0; row < 4; ++row) {
            r.m[c * 4 + row] =
                a.m[0 * 4 + row] * b.m[c * 4 + 0] +
                a.m[1 * 4 + row] * b.m[c * 4 + 1] +
                a.m[2 * 4 + row] * b.m[c * 4 + 2] +
                a.m[3 * 4 + row] * b.m[c * 4 + 3];
        }
    }
    return r;
}
ZA_INLINE za_vec4 za_mat4_mul_v4(za_mat4 m, za_vec4 v) {
    za_vec4 r;
    r.x = m.m[0] * v.x + m.m[4] * v.y + m.m[8]  * v.z + m.m[12] * v.w;
    r.y = m.m[1] * v.x + m.m[5] * v.y + m.m[9]  * v.z + m.m[13] * v.w;
    r.z = m.m[2] * v.x + m.m[6] * v.y + m.m[10] * v.z + m.m[14] * v.w;
    r.w = m.m[3] * v.x + m.m[7] * v.y + m.m[11] * v.z + m.m[15] * v.w;
    return r;
}
ZA_INLINE za_vec3 za_mat4_mul_point(za_mat4 m, za_vec3 p) {
    za_vec4 r = za_mat4_mul_v4(m, za_v4(p.x, p.y, p.z, 1.0f));
    return za_v3(r.x, r.y, r.z);
}
ZA_INLINE za_mat4 za_mat4_from_trs(za_vec3 pos, za_quat rot, za_vec3 sc) {
    f32 xx = rot.x * rot.x, yy = rot.y * rot.y, zz = rot.z * rot.z;
    f32 xy = rot.x * rot.y, xz = rot.x * rot.z, yz = rot.y * rot.z;
    f32 wx = rot.w * rot.x, wy = rot.w * rot.y, wz = rot.w * rot.z;
    za_mat4 r;
    r.m[0]  = (1.0f - 2.0f * (yy + zz)) * sc.x;
    r.m[1]  = (2.0f * (xy + wz)) * sc.x;
    r.m[2]  = (2.0f * (xz - wy)) * sc.x;
    r.m[3]  = 0.0f;
    r.m[4]  = (2.0f * (xy - wz)) * sc.y;
    r.m[5]  = (1.0f - 2.0f * (xx + zz)) * sc.y;
    r.m[6]  = (2.0f * (yz + wx)) * sc.y;
    r.m[7]  = 0.0f;
    r.m[8]  = (2.0f * (xz + wy)) * sc.z;
    r.m[9]  = (2.0f * (yz - wx)) * sc.z;
    r.m[10] = (1.0f - 2.0f * (xx + yy)) * sc.z;
    r.m[11] = 0.0f;
    r.m[12] = pos.x;
    r.m[13] = pos.y;
    r.m[14] = pos.z;
    r.m[15] = 1.0f;
    return r;
}
ZA_INLINE za_mat4 za_mat4_translate(za_vec3 t) {
    za_mat4 r = za_mat4_id();
    r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z;
    return r;
}
ZA_INLINE za_mat4 za_mat4_rotate_y(f32 rad) {
    f32 c = cosf(rad), s = sinf(rad);
    za_mat4 r = za_mat4_id();
    r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c;
    return r;
}
ZA_INLINE za_mat4 za_mat4_look_at_rh(za_vec3 eye, za_vec3 target, za_vec3 up) {
    za_vec3 f = za_v3_norm(za_v3_sub(target, eye));
    za_vec3 s = za_v3_norm(za_v3_cross(f, up));
    za_vec3 u = za_v3_cross(s, f);
    za_mat4 r = za_mat4_id();
    r.m[0]  = s.x;  r.m[4]  = s.y;  r.m[8]  = s.z;  r.m[12] = -za_v3_dot(s, eye);
    r.m[1]  = u.x;  r.m[5]  = u.y;  r.m[9]  = u.z;  r.m[13] = -za_v3_dot(u, eye);
    r.m[2]  = -f.x; r.m[6]  = -f.y; r.m[10] = -f.z; r.m[14] = za_v3_dot(f, eye);
    return r;
}
ZA_INLINE za_mat4 za_mat4_perspective_rh_zo(f32 fov_rad, f32 aspect, f32 zn, f32 zf) {
    f32 f = 1.0f / tanf(fov_rad * 0.5f);
    za_mat4 r = { { 0 } };
    r.m[0]  = f / aspect;
    r.m[5]  = f;
    r.m[10] = zf / (zn - zf);
    r.m[11] = -1.0f;
    r.m[14] = (zf * zn) / (zn - zf);
    return r;
}
ZA_INLINE za_mat4 za_mat4_ortho_rh_zo(f32 l, f32 rgt, f32 b, f32 t, f32 zn, f32 zf) {
    za_mat4 r = { { 0 } };
    r.m[0]  = 2.0f / (rgt - l);
    r.m[5]  = 2.0f / (t - b);
    r.m[10] = 1.0f / (zn - zf);
    r.m[12] = -(rgt + l) / (rgt - l);
    r.m[13] = -(t + b) / (t - b);
    r.m[14] = zn / (zn - zf);
    r.m[15] = 1.0f;
    return r;
}
ZA_INLINE za_mat4 za_mat4_transpose(za_mat4 a) {
    za_mat4 r;
    for (int c = 0; c < 4; ++c) {
        for (int row = 0; row < 4; ++row) {
            r.m[c * 4 + row] = a.m[row * 4 + c];
        }
    }
    return r;
}

ZA_INLINE za_aabb za_aabb_transform(za_aabb box, za_mat4 m) {
    za_vec3 c = za_v3_scale(za_v3_add(box.min, box.max), 0.5f);
    za_vec3 e = za_v3_scale(za_v3_sub(box.max, box.min), 0.5f);
    za_vec3 nc = za_mat4_mul_point(m, c);
    za_vec3 ne = za_v3(
        fabsf(m.m[0]) * e.x + fabsf(m.m[4]) * e.y + fabsf(m.m[8])  * e.z,
        fabsf(m.m[1]) * e.x + fabsf(m.m[5]) * e.y + fabsf(m.m[9])  * e.z,
        fabsf(m.m[2]) * e.x + fabsf(m.m[6]) * e.y + fabsf(m.m[10]) * e.z
    );
    za_aabb out = { za_v3_sub(nc, ne), za_v3_add(nc, ne) };
    return out;
}

/* Extract Gribb-Hartmann planes for RH_ZO clip space (z in [0, w]). */
ZA_INLINE za_frustum za_frustum_from_vp(za_mat4 vp) {
    za_vec4 r0 = za_v4(vp.m[0], vp.m[4], vp.m[8],  vp.m[12]);
    za_vec4 r1 = za_v4(vp.m[1], vp.m[5], vp.m[9],  vp.m[13]);
    za_vec4 r2 = za_v4(vp.m[2], vp.m[6], vp.m[10], vp.m[14]);
    za_vec4 r3 = za_v4(vp.m[3], vp.m[7], vp.m[11], vp.m[15]);
    za_frustum f;
    f.planes[0] = za_v4(r3.x + r0.x, r3.y + r0.y, r3.z + r0.z, r3.w + r0.w);
    f.planes[1] = za_v4(r3.x - r0.x, r3.y - r0.y, r3.z - r0.z, r3.w - r0.w);
    f.planes[2] = za_v4(r3.x + r1.x, r3.y + r1.y, r3.z + r1.z, r3.w + r1.w);
    f.planes[3] = za_v4(r3.x - r1.x, r3.y - r1.y, r3.z - r1.z, r3.w - r1.w);
    f.planes[4] = r2;
    f.planes[5] = za_v4(r3.x - r2.x, r3.y - r2.y, r3.z - r2.z, r3.w - r2.w);
    for (int i = 0; i < 6; ++i) {
        f32 l = sqrtf(f.planes[i].x * f.planes[i].x + f.planes[i].y * f.planes[i].y + f.planes[i].z * f.planes[i].z);
        if (l > 1e-6f) {
            f32 inv = 1.0f / l;
            f.planes[i].x *= inv; f.planes[i].y *= inv; f.planes[i].z *= inv; f.planes[i].w *= inv;
        }
    }
    return f;
}

ZA_INLINE bool za_frustum_test_aabb(const za_frustum *f, za_aabb box) {
    for (int i = 0; i < 6; ++i) {
        za_vec4 p = f->planes[i];
        f32 px = p.x >= 0.0f ? box.max.x : box.min.x;
        f32 py = p.y >= 0.0f ? box.max.y : box.min.y;
        f32 pz = p.z >= 0.0f ? box.max.z : box.min.z;
        if (p.x * px + p.y * py + p.z * pz + p.w < 0.0f) return false;
    }
    return true;
}

#endif
