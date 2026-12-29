/*
 * src/widget_draw.c — Fixed-point 2D anti-aliased vector & gradient rasterizer
 * with zero libm or floating-point dependencies (ARM Cortex-M safe).
 */
#include "luminkit_widget_draw.h"

static const uint16_t k_sin_q14[91] = {
        0,   286,   572,   857,  1143,  1428,  1713,  1997,  2280,  2563,
     2845,  3126,  3406,  3686,  3964,  4240,  4516,  4790,  5063,  5334,
     5604,  5872,  6138,  6402,  6664,  6924,  7182,  7438,  7692,  7943,
     8192,  8438,  8682,  8923,  9162,  9397,  9630,  9860, 10087, 10311,
    10531, 10749, 10963, 11174, 11381, 11585, 11786, 11982, 12176, 12365,
    12551, 12733, 12911, 13085, 13255, 13421, 13583, 13741, 13894, 14044,
    14189, 14330, 14466, 14598, 14726, 14849, 14968, 15082, 15191, 15296,
    15396, 15491, 15582, 15668, 15749, 15826, 15897, 15964, 16026, 16083,
    16135, 16182, 16225, 16262, 16294, 16322, 16344, 16362, 16374, 16382,
    16384,
};

static int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static uint32_t isqrt32(uint32_t n)
{
    uint32_t root = 0u;
    uint32_t bit = UINT32_C(1) << 30;
    while (bit > n) {
        bit >>= 2;
    }
    while (bit != 0u) {
        if (n >= root + bit) {
            n -= root + bit;
            root = (root >> 1) + bit;
        } else {
            root >>= 1;
        }
        bit >>= 2;
    }
    return root;
}

/* Q8 integer square root: returns round(256 * sqrt(n_q16)) / 256 in Q8 from unscaled dx^2 + dy^2 <= 2^22 */
static int32_t dist_q8(int32_t dx, int32_t dy)
{
    int64_t sq = ((int64_t)dx * (int64_t)dx) + ((int64_t)dy * (int64_t)dy);
    uint64_t scaled = (uint64_t)sq << 16;
    if (scaled <= UINT32_MAX) {
        return (int32_t)isqrt32((uint32_t)scaled);
    }
    return (int32_t)(isqrt32((uint32_t)sq) << 8);
}

static int32_t norm_deg(int32_t deg)
{
    int32_t d = deg % 360;
    if (d < 0) d += 360;
    return d;
}

static int32_t sin_q14(int32_t deg)
{
    int32_t d = norm_deg(deg);
    if (d <= 90)  return (int32_t)k_sin_q14[d];
    if (d <= 180) return (int32_t)k_sin_q14[180 - d];
    if (d <= 270) return -(int32_t)k_sin_q14[d - 180];
    return -(int32_t)k_sin_q14[360 - d];
}

static int32_t cos_q14(int32_t deg)
{
    return sin_q14(deg + 90);
}

/* Clockwise angle in degrees from 12 o'clock (dx=0, dy=-r => 0, dx=+r, dy=0 => 90). */
static int32_t atan2_clock_deg(int32_t dx, int32_t dy)
{
    int32_t ax = (dx < 0) ? -dx : dx;
    int32_t ay = (dy < 0) ? -dy : dy;
    int32_t lo;
    int32_t hi;
    int32_t target;
    int32_t base_deg;

    if (ax == 0 && ay == 0) return 0;

    /* Binary search on tan(a) = sin(a)/cos(a) in [0..90] using ax, ay */
    lo = 0;
    hi = 90;
    while (lo < hi) {
        int32_t mid = (lo + hi) / 2;
        int64_t lhs = (int64_t)ax * (int64_t)k_sin_q14[90 - mid];
        int64_t rhs = (int64_t)ay * (int64_t)k_sin_q14[mid];
        if (lhs <= rhs) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    base_deg = lo;
    (void)target;

    if (dx >= 0 && dy < 0) return base_deg;
    if (dx >= 0 && dy >= 0) return 180 - base_deg;
    if (dx < 0 && dy >= 0) return 180 + base_deg;
    return (base_deg == 0) ? 0 : (360 - base_deg);
}

static uint32_t lerp_rgb(uint32_t c0, uint32_t c1, int32_t t_q8)
{
    int32_t t = clamp_i32(t_q8, 0, 256);
    int32_t r0 = (int32_t)((c0 >> 16) & 0xFFu);
    int32_t g0 = (int32_t)((c0 >> 8) & 0xFFu);
    int32_t b0 = (int32_t)(c0 & 0xFFu);
    int32_t r1 = (int32_t)((c1 >> 16) & 0xFFu);
    int32_t g1 = (int32_t)((c1 >> 8) & 0xFFu);
    int32_t b1 = (int32_t)(c1 & 0xFFu);
    uint32_t r = (uint32_t)(r0 + (((r1 - r0) * t) >> 8));
    uint32_t g = (uint32_t)(g0 + (((g1 - g0) * t) >> 8));
    uint32_t b = (uint32_t)(b0 + (((b1 - b0) * t) >> 8));
    return (r << 16) | (g << 8) | b;
}

static void blend_px(uint32_t *dst, uint32_t rgb, uint8_t sa)
{
    uint32_t d;
    uint32_t da;
    uint32_t sr;
    uint32_t sg;
    uint32_t sb;
    uint32_t inv_sa;
    uint32_t out_a;
    uint32_t dr;
    uint32_t dg;
    uint32_t db;
    uint32_t num_r;
    uint32_t num_g;
    uint32_t num_b;
    uint32_t denom;

    if (sa == 0u) return;
    d = *dst;
    da = (d >> 24) & 0xFFu;
    sr = (rgb >> 16) & 0xFFu;
    sg = (rgb >> 8) & 0xFFu;
    sb = rgb & 0xFFu;

    if (sa == 255u || da == 0u) {
        *dst = ((uint32_t)sa << 24) | (sr << 16) | (sg << 8) | sb;
        return;
    }

    inv_sa = 255u - (uint32_t)sa;
    dr = (d >> 16) & 0xFFu;
    dg = (d >> 8) & 0xFFu;
    db = d & 0xFFu;

    if (da == 255u) {
        uint32_t r = (sr * sa + dr * inv_sa + 127u) / 255u;
        uint32_t g = (sg * sa + dg * inv_sa + 127u) / 255u;
        uint32_t b = (sb * sa + db * inv_sa + 127u) / 255u;
        *dst = UINT32_C(0xFF000000) | (r << 16) | (g << 8) | b;
        return;
    }

    out_a = (uint32_t)sa + (da * inv_sa + 127u) / 255u;
    if (out_a == 0u) {
        *dst = 0u;
        return;
    }
    denom = out_a * 255u;
    num_r = sr * (uint32_t)sa * 255u + dr * da * inv_sa;
    num_g = sg * (uint32_t)sa * 255u + dg * da * inv_sa;
    num_b = sb * (uint32_t)sa * 255u + db * da * inv_sa;
    *dst = (out_a << 24) |
           (((num_r + denom / 2u) / denom) << 16) |
           (((num_g + denom / 2u) / denom) << 8) |
           ((num_b + denom / 2u) / denom);
}

static uint8_t aa_cov_q8(int32_t signed_dist_q8)
{
    /* Coverage: <= -128 -> 255, >= +128 -> 0 */
    int32_t cov;
    if (signed_dist_q8 <= -128) return 255u;
    if (signed_dist_q8 >= 128)  return 0u;
    cov = 128 - signed_dist_q8;
    if (cov >= 255) return 255u;
    if (cov <= 0)   return 0u;
    return (uint8_t)cov;
}

static void draw_aa_disc(uint32_t *pixels, int32_t w, int32_t h, int32_t stride,
                         int32_t cx, int32_t cy, int32_t rad_q8,
                         uint32_t rgb, uint8_t base_opa)
{
    int32_t r_px = (rad_q8 >> 8) + 2;
    int32_t x0 = clamp_i32(cx - r_px, 0, w - 1);
    int32_t y0 = clamp_i32(cy - r_px, 0, h - 1);
    int32_t x1 = clamp_i32(cx + r_px, 0, w - 1);
    int32_t y1 = clamp_i32(cy + r_px, 0, h - 1);
    int32_t y;
    for (y = y0; y <= y1; y++) {
        int32_t x;
        for (x = x0; x <= x1; x++) {
            int32_t d_q8 = dist_q8(x - cx, y - cy);
            uint8_t cov = aa_cov_q8(d_q8 - rad_q8);
            if (cov > 0u) {
                uint8_t sa = (uint8_t)(((uint32_t)cov * (uint32_t)base_opa + 127u) / 255u);
                blend_px(&pixels[y * stride + x], rgb, sa);
            }
        }
    }
}

static void draw_grad_rect_cmd(uint32_t *pixels, int32_t w, int32_t h, int32_t stride,
                               const struct luminkit_draw_cmd_v1 *cmd)
{
    int32_t rx = cmd->pts[0];
    int32_t ry = cmd->pts[1];
    int32_t rw = cmd->pts[2] > 0 ? cmd->pts[2] : w;
    int32_t rh = cmd->pts[3] > 0 ? cmd->pts[3] : h;
    int32_t rad = cmd->radius;
    int32_t max_r = (rw < rh ? rw : rh) / 2;
    int32_t x0 = clamp_i32(rx, 0, w);
    int32_t y0 = clamp_i32(ry, 0, h);
    int32_t x1 = clamp_i32(rx + rw, 0, w);
    int32_t y1 = clamp_i32(ry + rh, 0, h);
    uint8_t o0 = cmd->opa0 == 0u ? 255u : cmd->opa0;
    uint8_t o1 = cmd->opa1 == 0u ? o0 : cmd->opa1;
    int32_t y;

    if (rad > max_r) rad = max_r;
    if (rad < 0) rad = 0;

    for (y = y0; y < y1; y++) {
        int32_t ly = y - ry;
        int32_t x;
        for (x = x0; x < x1; x++) {
            int32_t lx = x - rx;
            int32_t t_q8 = 0;
            uint8_t cov = 255u;
            uint8_t oa;

            if (rad > 0) {
                int32_t dx_in = 0;
                int32_t dy_in = 0;
                if (lx < rad)            dx_in = rad - lx;
                else if (lx >= rw - rad) dx_in = lx - (rw - 1 - rad);
                if (ly < rad)            dy_in = rad - ly;
                else if (ly >= rh - rad) dy_in = ly - (rh - 1 - rad);
                if (dx_in > 0 && dy_in > 0) {
                    cov = aa_cov_q8(dist_q8(dx_in, dy_in) - (rad << 8));
                }
            }
            if (cov == 0u) continue;

            if (cmd->param == LUMINKIT_WGRAD_HOR) {
                t_q8 = (rw > 1) ? ((lx * 256) / (rw - 1)) : 0;
            } else if (cmd->param == LUMINKIT_WGRAD_DIAG_TL_BR) {
                int32_t denom = (rw + rh - 2);
                t_q8 = (denom > 0) ? (((lx + ly) * 256) / denom) : 0;
            } else if (cmd->param == LUMINKIT_WGRAD_DIAG_BL_TR) {
                int32_t denom = (rw + rh - 2);
                t_q8 = (denom > 0) ? (((lx + (rh - 1 - ly)) * 256) / denom) : 0;
            } else if (cmd->param == LUMINKIT_WGRAD_VER) {
                t_q8 = (rh > 1) ? ((ly * 256) / (rh - 1)) : 0;
            }
            t_q8 = clamp_i32(t_q8, 0, 256);
            oa = (uint8_t)(o0 + (((int32_t)o1 - (int32_t)o0) * t_q8) / 256);
            oa = (uint8_t)(((uint32_t)oa * (uint32_t)cov + 127u) / 255u);
            blend_px(&pixels[y * stride + x], lerp_rgb(cmd->color0, cmd->color1, t_q8), oa);
        }
    }
}

static void draw_radial_glow_cmd(uint32_t *pixels, int32_t w, int32_t h, int32_t stride,
                                 const struct luminkit_draw_cmd_v1 *cmd)
{
    int32_t cx = cmd->pts[0];
    int32_t cy = cmd->pts[1];
    int32_t r = cmd->pts[2];
    int32_t x0, y0, x1, y1, y;
    uint8_t o0 = cmd->opa0;
    uint8_t o1 = cmd->opa1;

    if (r <= 0) return;
    x0 = clamp_i32(cx - r - 1, 0, w - 1);
    y0 = clamp_i32(cy - r - 1, 0, h - 1);
    x1 = clamp_i32(cx + r + 1, 0, w - 1);
    y1 = clamp_i32(cy + r + 1, 0, h - 1);

    for (y = y0; y <= y1; y++) {
        int32_t x;
        for (x = x0; x <= x1; x++) {
            int32_t d_q8 = dist_q8(x - cx, y - cy);
            int32_t r_q8 = r << 8;
            int32_t t_q8;
            uint8_t oa;
            if (d_q8 >= r_q8) continue;
            t_q8 = (d_q8 * 256) / r_q8;
            oa = (uint8_t)(o0 + (((int32_t)o1 - (int32_t)o0) * t_q8) / 256);
            blend_px(&pixels[y * stride + x], lerp_rgb(cmd->color0, cmd->color1, t_q8), oa);
        }
    }
}

static void draw_segment(uint32_t *pixels, int32_t w, int32_t h, int32_t stride,
                         int32_t ax, int32_t ay, int32_t bx, int32_t by,
                         int32_t sw, uint32_t c0, uint32_t c1, uint8_t opa,
                         int32_t dash_len, int32_t dash_gap)
{
    int32_t half_q8 = (sw <= 1) ? 160 : (sw * 128);
    int32_t pad = (sw / 2) + 2;
    int32_t minx = clamp_i32((ax < bx ? ax : bx) - pad, 0, w - 1);
    int32_t miny = clamp_i32((ay < by ? ay : by) - pad, 0, h - 1);
    int32_t maxx = clamp_i32((ax > bx ? ax : bx) + pad, 0, w - 1);
    int32_t maxy = clamp_i32((ay > by ? ay : by) + pad, 0, h - 1);
    int32_t vx = bx - ax;
    int32_t vy = by - ay;
    uint32_t len2 = (uint32_t)(vx * vx + vy * vy);
    uint32_t total_len = (len2 > 0u) ? isqrt32(len2) : 0u;
    int32_t y;

    if (len2 == 0u) {
        draw_aa_disc(pixels, w, h, stride, ax, ay, half_q8, c0, opa);
        return;
    }

    for (y = miny; y <= maxy; y++) {
        int32_t x;
        for (x = minx; x <= maxx; x++) {
            int32_t wx = x - ax;
            int32_t wy = y - ay;
            int32_t dot = wx * vx + wy * vy;
            int32_t t_q8;
            int32_t d_q8;
            uint8_t cov;

            if (dot <= 0) {
                t_q8 = 0;
                d_q8 = dist_q8(x - ax, y - ay);
            } else if ((uint32_t)dot >= len2) {
                t_q8 = 256;
                d_q8 = dist_q8(x - bx, y - by);
            } else {
                int32_t cross = wx * vy - wy * vx;
                uint32_t abs_c = (cross < 0) ? (uint32_t)(-cross) : (uint32_t)cross;
                t_q8 = (int32_t)(((uint32_t)dot << 8) / len2);
                d_q8 = (total_len > 0u) ? (int32_t)((abs_c << 8) / total_len) : 0;
            }

            if (dash_len > 0 && dash_gap > 0 && total_len > 0u) {
                int32_t pos = (t_q8 * (int32_t)total_len) >> 8;
                int32_t period = dash_len + dash_gap;
                if ((pos % period) >= dash_len) continue;
            }

            cov = aa_cov_q8(d_q8 - half_q8);
            if (cov > 0u) {
                uint8_t sa = (uint8_t)(((uint32_t)cov * (uint32_t)opa + 127u) / 255u);
                blend_px(&pixels[y * stride + x], lerp_rgb(c0, c1, t_q8), sa);
            }
        }
    }
}

static void draw_polyline_cmd(uint32_t *pixels, int32_t w, int32_t h, int32_t stride,
                              const struct luminkit_draw_cmd_v1 *cmd)
{
    int32_t px[8];
    int32_t py[8];
    uint8_t n = cmd->count;
    uint8_t i;
    int32_t sw = (cmd->stroke_width > 0u) ? (int32_t)cmd->stroke_width : 2;
    uint8_t opa = cmd->opa0 == 0u ? 255u : cmd->opa0;

    if (n < 2u || n > 8u) return;

    for (i = 0u; i < n; i++) {
        int32_t rawx = cmd->pts[i * 2u];
        int32_t rawy = cmd->pts[i * 2u + 1u];
        if ((cmd->flags & LUMINKIT_DRAW_FLAG_NORM_1000) != 0u) {
            int32_t pad = (sw / 2) + 2;
            int32_t uw = (w > 2 * pad + 1) ? (w - 1 - 2 * pad) : (w - 1);
            int32_t uh = (h > 2 * pad + 1) ? (h - 1 - 2 * pad) : (h - 1);
            int32_t bx0 = (w > 2 * pad + 1) ? pad : 0;
            int32_t by0 = (h > 2 * pad + 1) ? pad : 0;
            px[i] = bx0 + (clamp_i32(rawx, 0, 1000) * uw) / 1000;
            py[i] = by0 + (clamp_i32(rawy, 0, 1000) * uh) / 1000;
        } else {
            px[i] = rawx;
            py[i] = rawy;
        }
    }

    if ((cmd->flags & LUMINKIT_DRAW_FLAG_AREA_FILL) != 0u) {
        uint8_t aopa = cmd->opa1 > 0u ? cmd->opa1 : 110u;
        for (i = 0u; i + 1u < n; i++) {
            int32_t x0 = px[i], y0 = py[i];
            int32_t x1 = px[i + 1u], y1 = py[i + 1u];
            int32_t sx0 = clamp_i32(x0 < x1 ? x0 : x1, 0, w - 1);
            int32_t sx1 = clamp_i32(x0 > x1 ? x0 : x1, 0, w - 1);
            int32_t x;
            if (x1 == x0) continue;
            for (x = sx0; x <= sx1; x++) {
                int32_t cy = y0 + ((x - x0) * (y1 - y0)) / (x1 - x0);
                int32_t top = clamp_i32(cy, 0, h - 1);
                int32_t span = (h - 1) - top;
                int32_t y;
                for (y = top; y < h; y++) {
                    uint8_t fa = (span > 0)
                        ? (uint8_t)(((h - 1 - y) * (int32_t)aopa) / span)
                        : aopa;
                    blend_px(&pixels[y * stride + x], cmd->color2, fa);
                }
            }
        }
    }

    for (i = 0u; i + 1u < n; i++) {
        uint32_t sc0 = lerp_rgb(cmd->color0, cmd->color1, ((int32_t)i * 256) / (int32_t)(n - 1u));
        uint32_t sc1 = lerp_rgb(cmd->color0, cmd->color1, ((int32_t)(i + 1u) * 256) / (int32_t)(n - 1u));
        draw_segment(pixels, w, h, stride, px[i], py[i], px[i + 1u], py[i + 1u],
                     sw, sc0, sc1, opa, 0, 0);
    }

    if ((cmd->flags & LUMINKIT_DRAW_FLAG_DOTS) != 0u) {
        int32_t dr = (sw + 1) * 128;
        for (i = 0u; i < n; i++) {
            uint32_t dc = lerp_rgb(cmd->color0, cmd->color1, ((int32_t)i * 256) / (int32_t)(n - 1u));
            draw_aa_disc(pixels, w, h, stride, px[i], py[i], dr, dc, opa);
        }
    }
}

static void draw_arc_cmd(uint32_t *pixels, int32_t w, int32_t h, int32_t stride,
                         const struct luminkit_draw_cmd_v1 *cmd)
{
    int32_t cx = cmd->pts[0];
    int32_t cy = cmd->pts[1];
    int32_t r = cmd->pts[2];
    int32_t start_d = norm_deg(cmd->pts[3]);
    int32_t sweep_d = clamp_i32(cmd->pts[4], 0, 360);
    int32_t track_d = cmd->pts[5] <= 0 ? 360 : clamp_i32(cmd->pts[5], 1, 360);
    int32_t sw = cmd->stroke_width > 0u ? (int32_t)cmd->stroke_width : 6;
    int32_t half_q8 = sw * 128;
    int32_t r_q8 = r << 8;
    int32_t outer = r + sw / 2 + 2;
    int32_t x0 = clamp_i32(cx - outer, 0, w - 1);
    int32_t y0 = clamp_i32(cy - outer, 0, h - 1);
    int32_t x1 = clamp_i32(cx + outer, 0, w - 1);
    int32_t y1 = clamp_i32(cy + outer, 0, h - 1);
    uint8_t fg_opa = cmd->opa0 == 0u ? 255u : cmd->opa0;
    uint8_t trk_opa = cmd->param;
    int32_t y;

    if (r <= 0) return;

    /* 1. Background track arc if track_opa > 0 */
    if (trk_opa > 0u) {
        for (y = y0; y <= y1; y++) {
            int32_t x;
            for (x = x0; x <= x1; x++) {
                int32_t d_q8 = dist_q8(x - cx, y - cy);
                int32_t ring_dist = d_q8 - r_q8;
                uint8_t cov;
                if (ring_dist < 0) ring_dist = -ring_dist;
                cov = aa_cov_q8(ring_dist - half_q8);
                if (cov == 0u) continue;
                if (track_d < 360) {
                    int32_t rel = norm_deg(atan2_clock_deg(x - cx, y - cy) - start_d);
                    if (rel > track_d) continue;
                }
                {
                    uint8_t sa = (uint8_t)(((uint32_t)cov * (uint32_t)trk_opa + 127u) / 255u);
                    blend_px(&pixels[y * stride + x], cmd->color2, sa);
                }
            }
        }
    }

    if (sweep_d <= 0) return;

    /* 2. Active gradient arc */
    for (y = y0; y <= y1; y++) {
        int32_t x;
        for (x = x0; x <= x1; x++) {
            int32_t d_q8 = dist_q8(x - cx, y - cy);
            int32_t ring_dist = d_q8 - r_q8;
            uint8_t cov;
            int32_t rel;
            int32_t t_q8;
            if (ring_dist < 0) ring_dist = -ring_dist;
            cov = aa_cov_q8(ring_dist - half_q8);
            if (cov == 0u) continue;
            if (sweep_d < 360) {
                rel = norm_deg(atan2_clock_deg(x - cx, y - cy) - start_d);
                if (rel > sweep_d) continue;
            } else {
                rel = norm_deg(atan2_clock_deg(x - cx, y - cy) - start_d);
            }
            t_q8 = (sweep_d > 0) ? ((rel * 256) / sweep_d) : 0;
            {
                uint8_t sa = (uint8_t)(((uint32_t)cov * (uint32_t)fg_opa + 127u) / 255u);
                blend_px(&pixels[y * stride + x], lerp_rgb(cmd->color0, cmd->color1, t_q8), sa);
            }
        }
    }

    /* 3. Round caps at start and end angles when sweep < 360 */
    if (sweep_d < 360 && ((cmd->flags & LUMINKIT_DRAW_FLAG_ROUND_CAP) != 0u || sw >= 4)) {
        int32_t sx = cx + ((r * sin_q14(start_d)) >> 14);
        int32_t sy = cy - ((r * cos_q14(start_d)) >> 14);
        int32_t ex = cx + ((r * sin_q14(start_d + sweep_d)) >> 14);
        int32_t ey = cy - ((r * cos_q14(start_d + sweep_d)) >> 14);
        draw_aa_disc(pixels, w, h, stride, sx, sy, half_q8, cmd->color0, fg_opa);
        draw_aa_disc(pixels, w, h, stride, ex, ey, half_q8, cmd->color1, fg_opa);
    }
}

static uint32_t sleep_stage_color(uint8_t lo)
{
    if (lo < 64u)  return UINT32_C(0x00FF9F0A); /* Awake / Sober */
    if (lo < 128u) return UINT32_C(0x0030D158); /* REM */
    if (lo < 192u) return UINT32_C(0x0032ADE6); /* Light sleep */
    return UINT32_C(0x005E5CE6);                /* Deep sleep */
}

static void draw_bars_cmd(uint32_t *pixels, int32_t w, int32_t h, int32_t stride,
                          const struct luminkit_draw_cmd_v1 *cmd)
{
    int32_t bx = cmd->pts[0];
    int32_t by = cmd->pts[1];
    int32_t bw = cmd->pts[2] > 0 ? cmd->pts[2] : w;
    int32_t bh = cmd->pts[3] > 0 ? cmd->pts[3] : h;
    uint8_t cnt = cmd->count;
    int32_t gap = cmd->param;
    int32_t bar_w;
    uint8_t i;
    uint8_t opa = cmd->opa0 == 0u ? 255u : cmd->opa0;

    if (cnt == 0u || cnt > 8u) return;
    bar_w = (bw - gap * ((int32_t)cnt - 1)) / (int32_t)cnt;
    if (bar_w < 2) bar_w = 2;

    for (i = 0u; i < cnt; i++) {
        int32_t x = bx + (int32_t)i * (bar_w + gap);
        int32_t y_top;
        int32_t y_bot;
        int32_t item_h;
        uint32_t c0 = cmd->color0;
        uint32_t c1 = cmd->color1;
        struct luminkit_draw_cmd_v1 rcmd;

        if ((cmd->flags & LUMINKIT_DRAW_FLAG_BAR_RANGE) != 0u) {
            uint8_t lo = (uint8_t)(cmd->pts[4u + i] & 0xFF);
            uint8_t hi = (uint8_t)((cmd->pts[4u + i] >> 8) & 0xFF);
            if (hi <= lo) hi = (uint8_t)(lo < 235u ? lo + 20u : 255u);
            y_top = by + ((int32_t)lo * bh) / 255;
            y_bot = by + ((int32_t)hi * bh) / 255;
            item_h = y_bot - y_top;
            if ((cmd->flags & LUMINKIT_DRAW_FLAG_STAGE_PALETTE) != 0u) {
                c0 = sleep_stage_color(lo);
                c1 = c0;
            }
        } else {
            int32_t val = clamp_i32(cmd->pts[4u + i], 20, 1000);
            item_h = (bh * val) / 1000;
            if (item_h < 4) item_h = 4;
            y_top = by + bh - item_h;
            if ((cmd->flags & LUMINKIT_DRAW_FLAG_STAGE_PALETTE) != 0u) {
                static const uint32_t k_pal[4] = {
                    UINT32_C(0x00FF9F0A), UINT32_C(0x0030D158),
                    UINT32_C(0x0032ADE6), UINT32_C(0x005E5CE6),
                };
                c0 = k_pal[i & 3u];
                c1 = c0;
            }
        }

        rcmd.op = LUMINKIT_DRAW_GRAD_RECT;
        rcmd.flags = 0u;
        rcmd.radius = cmd->radius;
        rcmd.param = LUMINKIT_WGRAD_VER;
        rcmd.opa0 = opa;
        rcmd.opa1 = opa;
        rcmd.color0 = c0;
        rcmd.color1 = c1;
        rcmd.pts[0] = (int16_t)x;
        rcmd.pts[1] = (int16_t)y_top;
        rcmd.pts[2] = (int16_t)bar_w;
        rcmd.pts[3] = (int16_t)item_h;
        draw_grad_rect_cmd(pixels, w, h, stride, &rcmd);
    }
}

static void draw_circle_cmd(uint32_t *pixels, int32_t w, int32_t h, int32_t stride,
                            const struct luminkit_draw_cmd_v1 *cmd)
{
    int32_t cx = cmd->pts[0];
    int32_t cy = cmd->pts[1];
    int32_t r = cmd->pts[2];
    uint8_t opa = cmd->opa0 == 0u ? 255u : cmd->opa0;

    if (r <= 0) return;
    if (cmd->stroke_width == 0u) {
        draw_aa_disc(pixels, w, h, stride, cx, cy, r << 8, cmd->color0, opa);
    } else {
        int32_t sw = (int32_t)cmd->stroke_width;
        int32_t half_q8 = sw * 128;
        int32_t r_q8 = r << 8;
        int32_t outer = r + sw / 2 + 2;
        int32_t x0 = clamp_i32(cx - outer, 0, w - 1);
        int32_t y0 = clamp_i32(cy - outer, 0, h - 1);
        int32_t x1 = clamp_i32(cx + outer, 0, w - 1);
        int32_t y1 = clamp_i32(cy + outer, 0, h - 1);
        int32_t y;
        for (y = y0; y <= y1; y++) {
            int32_t x;
            for (x = x0; x <= x1; x++) {
                int32_t d_q8 = dist_q8(x - cx, y - cy) - r_q8;
                uint8_t cov;
                if (d_q8 < 0) d_q8 = -d_q8;
                cov = aa_cov_q8(d_q8 - half_q8);
                if (cov > 0u) {
                    uint8_t sa = (uint8_t)(((uint32_t)cov * (uint32_t)opa + 127u) / 255u);
                    blend_px(&pixels[y * stride + x], cmd->color0, sa);
                }
            }
        }
    }
}

void luminkit_widget_draw_render(uint32_t *pixels,
                                 int32_t w,
                                 int32_t h,
                                 int32_t stride_px,
                                 const struct luminkit_draw_cmd_v1 *cmds,
                                 uint32_t cmd_count)
{
    int32_t y;
    uint32_t i;

    if (pixels == 0 || w <= 0 || h <= 0 || stride_px < w) return;

    for (y = 0; y < h; y++) {
        int32_t x;
        uint32_t *row = pixels + y * stride_px;
        for (x = 0; x < w; x++) {
            row[x] = 0u;
        }
    }
    if (cmds == 0 || cmd_count == 0u) return;

    for (i = 0u; i < cmd_count; i++) {
        const struct luminkit_draw_cmd_v1 *cmd = &cmds[i];
        switch (cmd->op) {
        case LUMINKIT_DRAW_GRAD_RECT:
            draw_grad_rect_cmd(pixels, w, h, stride_px, cmd);
            break;
        case LUMINKIT_DRAW_RADIAL_GLOW:
            draw_radial_glow_cmd(pixels, w, h, stride_px, cmd);
            break;
        case LUMINKIT_DRAW_LINE:
            draw_segment(pixels, w, h, stride_px,
                         cmd->pts[0], cmd->pts[1], cmd->pts[2], cmd->pts[3],
                         cmd->stroke_width > 0u ? (int32_t)cmd->stroke_width : 2,
                         cmd->color0, cmd->color1,
                         cmd->opa0 == 0u ? 255u : cmd->opa0,
                         cmd->pts[4], cmd->pts[5]);
            break;
        case LUMINKIT_DRAW_POLYLINE:
            draw_polyline_cmd(pixels, w, h, stride_px, cmd);
            break;
        case LUMINKIT_DRAW_ARC:
            draw_arc_cmd(pixels, w, h, stride_px, cmd);
            break;
        case LUMINKIT_DRAW_BARS:
            draw_bars_cmd(pixels, w, h, stride_px, cmd);
            break;
        case LUMINKIT_DRAW_CIRCLE:
            draw_circle_cmd(pixels, w, h, stride_px, cmd);
            break;
        default:
            break;
        }
    }
}
