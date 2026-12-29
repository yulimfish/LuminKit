/*
 * luminkit_widget_presets.h — Parameterized built-in system widget replicators
 * built on LuminKit ABI 1.4 (native gradients + 2D vector drawing + C DSL).
 *
 * Replicates all 25 built-in p67 (Band 10 Pro, 326px deck cards) widgets and
 * all 23 built-in q66 (Band 11, 212x520 full-screen one-widget-per-page)
 * widgets with creator parameter customization and automatic layout switching
 * via luminkit_widget_query_metrics().
 */
#ifndef LUMINKIT_WIDGET_PRESETS_H
#define LUMINKIT_WIDGET_PRESETS_H

#include "luminkit_widget_dsl.h"

#ifdef __cplusplus
extern "C" {
#endif

static inline int luminkit_preset_is_compact(uint16_t deck_w)
{
    return deck_w < 260u;
}

static inline void luminkit_preset_begin(struct luminkit_widget_canvas_v1 *c,
                                         struct luminkit_widget_node_v1 *nodes,
                                         struct luminkit_draw_cmd_v1 *draws,
                                         int32_t h,
                                         uint32_t bg0,
                                         uint32_t bg1,
                                         uint8_t grad_dir,
                                         uint8_t radius,
                                         uint32_t border_col,
                                         uint8_t pad_h,
                                         uint8_t pad_v,
                                         uint8_t gap)
{
    luminkit_canvas_init(c, nodes, LUMINKIT_WCOORD_AUTO, h);
    luminkit_canvas_set_draw_storage(c, draws);
    luminkit_canvas_set_style(c, bg0, 255u, radius);
    if (grad_dir != LUMINKIT_WGRAD_NONE) {
        luminkit_canvas_set_gradient(c, bg1, grad_dir, 0u, 255u);
    }
    if (border_col != 0u) {
        luminkit_canvas_set_border(c, border_col, 1u, 180u);
    }
    luminkit_canvas_set_padding(c, pad_v, pad_h, pad_v, pad_h);
    luminkit_canvas_set_layout(c, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_START,
                               gap, 0u, 0u);
}

static inline void luminkit_preset_begin_q66_page(struct luminkit_widget_canvas_v1 *c,
                                                  struct luminkit_widget_node_v1 *nodes,
                                                  struct luminkit_draw_cmd_v1 *draws,
                                                  uint32_t bg0,
                                                  uint32_t bg1,
                                                  uint8_t grad_dir,
                                                  uint8_t pad_top,
                                                  uint8_t gap)
{
    luminkit_canvas_init(c, nodes, 212, 520);
    c->flags |= LUMINKIT_WCANVAS_FLAG_FULL_PAGE;
    luminkit_canvas_set_draw_storage(c, draws);
    luminkit_canvas_set_style(c, bg0, 255u, 0u);
    if (grad_dir != LUMINKIT_WGRAD_NONE) {
        luminkit_canvas_set_gradient(c, bg1, grad_dir, 0u, 255u);
    }
    luminkit_canvas_set_padding(c, pad_top, 14u, 46u, 14u);
    luminkit_canvas_set_layout(c, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_CENTER,
                               gap, 0u, 0u);
}

static inline int32_t luminkit_preset_sin_q14(int32_t deg)
{
    static const uint16_t k_q[91] = {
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
    int32_t d = deg % 360;
    if (d < 0) d += 360;
    if (d <= 90)  return (int32_t)k_q[d];
    if (d <= 180) return (int32_t)k_q[180 - d];
    if (d <= 270) return -(int32_t)k_q[d - 180];
    return -(int32_t)k_q[360 - d];
}

/* ========================================================================== */
/* Suite 1: Health & Fitness (5 built-in widgets)                             */
/* ========================================================================== */

struct luminkit_preset_activities_params {
    const char *steps_text;
    const char *kcal_text;
    const char *stand_text;
    int16_t step_sweep_deg;  /* 0..360 */
    int16_t kcal_sweep_deg;  /* 0..360 */
    int16_t stand_sweep_deg; /* 0..360 */
};

static inline void luminkit_preset_activities(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_activities_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int16_t kdeg = (p && p->kcal_sweep_deg > 0) ? p->kcal_sweep_deg : 275;
    int16_t sdeg = (p && p->step_sweep_deg > 0) ? p->step_sweep_deg : 235;
    int16_t tdeg = (p && p->stand_sweep_deg > 0) ? p->stand_sweep_deg : 300;
    int32_t drw, col, idx;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x000B1118), UINT32_C(0x0004060A),
                                       LUMINKIT_WGRAD_VER, 48u, 14u);
        drw = luminkit_canvas_add_draw(c, -1, 1u, 176, 176);
        luminkit_draw_add_arc(c, drw, 88, 88, 76, 0, kdeg, 360, 14u,
                              UINT32_C(0x00FF2D55), UINT32_C(0x00FF6B3D),
                              UINT32_C(0x003D1622), 180u, LUMINKIT_DRAW_FLAG_ROUND_CAP);
        luminkit_draw_add_arc(c, drw, 88, 88, 56, 0, sdeg, 360, 14u,
                              UINT32_C(0x0028CD41), UINT32_C(0x006EF080),
                              UINT32_C(0x00143A1C), 180u, LUMINKIT_DRAW_FLAG_ROUND_CAP);
        luminkit_draw_add_arc(c, drw, 88, 88, 36, 0, tdeg, 360, 14u,
                              UINT32_C(0x000A84FF), UINT32_C(0x005AC8FA),
                              UINT32_C(0x00122A44), 180u, LUMINKIT_DRAW_FLAG_ROUND_CAP);

        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->kcal_text) ? p->kcal_text : "320千卡",
                                        UINT32_C(0x00FF5E6C), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 36);
        idx = luminkit_canvas_add_label(c, -1, 3u,
                                        (p && p->steps_text) ? p->steps_text : "6840步",
                                        UINT32_C(0x0058E874), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 36);
        idx = luminkit_canvas_add_label(c, -1, 4u,
                                        (p && p->stand_text) ? p->stand_text : "10小时",
                                        UINT32_C(0x005AC8FA), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 36);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 132,
                          UINT32_C(0x00131C26), UINT32_C(0x001E2B3A),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x002B4257),
                          14u, 14u, 6u);
    luminkit_canvas_set_layout(c, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER,
                               14u, 0u, 0u);

    drw = luminkit_canvas_add_draw(c, -1, 1u, 96, 96);
    luminkit_draw_add_arc(c, drw, 48, 48, 42, 0, kdeg, 360, 9u,
                          UINT32_C(0x00FF2D55), UINT32_C(0x00FF6B3D),
                          UINT32_C(0x003D1622), 180u, LUMINKIT_DRAW_FLAG_ROUND_CAP);
    luminkit_draw_add_arc(c, drw, 48, 48, 29, 0, sdeg, 360, 9u,
                          UINT32_C(0x0028CD41), UINT32_C(0x006EF080),
                          UINT32_C(0x00143A1C), 180u, LUMINKIT_DRAW_FLAG_ROUND_CAP);
    luminkit_draw_add_arc(c, drw, 48, 48, 16, 0, tdeg, 360, 9u,
                          UINT32_C(0x000A84FF), UINT32_C(0x005AC8FA),
                          UINT32_C(0x00122A44), 180u, LUMINKIT_DRAW_FLAG_ROUND_CAP);

    col = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 102, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, col, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_START, 2u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 2u,
                                    (p && p->kcal_text) ? p->kcal_text : "320千卡",
                                    UINT32_C(0x00FF5E6C), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 3u,
                                    (p && p->steps_text) ? p->steps_text : "6840步",
                                    UINT32_C(0x0058E874), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 4u,
                                    (p && p->stand_text) ? p->stand_text : "10小时",
                                    UINT32_C(0x005AC8FA), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
}

struct luminkit_preset_heartrate_params {
    const char *title;
    const char *bpm_text;
    const char *range_text;
    int16_t samples[8]; /* 0..1000 Y normalized (1000=bottom, 0=top) */
};

static inline void luminkit_preset_heartrate(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_heartrate_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int16_t xy[16];
    uint8_t i;
    int32_t hdr, drw, idx;
    static const int16_t k_def[8] = { 620, 480, 560, 290, 420, 220, 500, 340 };

    for (i = 0u; i < 8u; i++) {
        xy[i * 2u] = (int16_t)(((int32_t)i * 1000) / 7);
        xy[i * 2u + 1u] = (p && p->samples[0] > 0) ? p->samples[i] : k_def[i];
    }

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x003D0D17), UINT32_C(0x00180509),
                                       LUMINKIT_WGRAD_VER, 56u, 14u);
        idx = luminkit_canvas_add_label(c, -1, 1u,
                                        (p && p->title) ? p->title : "心率",
                                        UINT32_C(0x00FF6B8B), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 32);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->bpm_text) ? p->bpm_text : "76次/分",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 40);
        idx = luminkit_canvas_add_label(c, -1, 4u,
                                        (p && p->range_text) ? p->range_text : "最低58  最高112",
                                        UINT32_C(0x00E09AA8), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);
        drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 148);
        luminkit_draw_add_line(c, drw, 0, 128, 184, 128, 2u,
                               UINT32_C(0x0066202D), UINT32_C(0x0066202D), 5, 4, 0u);
        luminkit_draw_add_polyline(c, drw, xy, 8u, 4u,
                                   UINT32_C(0x00FF3B5C), UINT32_C(0x00FF8A65),
                                   UINT32_C(0x00FF2D55), 115u,
                                   LUMINKIT_DRAW_FLAG_NORM_1000 |
                                   LUMINKIT_DRAW_FLAG_AREA_FILL |
                                   LUMINKIT_DRAW_FLAG_DOTS);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 134,
                          UINT32_C(0x002B1117), UINT32_C(0x00150B0E),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x005C222D),
                          14u, 10u, 4u);

    hdr = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 32, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 4u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 1u,
                                    (p && p->title) ? p->title : "心率",
                                    UINT32_C(0x00FF8FA3), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_PCT(42), 28);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 2u,
                                    (p && p->bpm_text) ? p->bpm_text : "76次/分",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_RIGHT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);

    drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 48);
    luminkit_draw_add_polyline(c, drw, xy, 8u, 3u,
                               UINT32_C(0x00FF3B5C), UINT32_C(0x00FF8A65),
                               UINT32_C(0x00FF2D55), 110u,
                               LUMINKIT_DRAW_FLAG_NORM_1000 |
                               LUMINKIT_DRAW_FLAG_AREA_FILL |
                               LUMINKIT_DRAW_FLAG_DOTS);

    idx = luminkit_canvas_add_label(c, -1, 4u,
                                    (p && p->range_text) ? p->range_text : "最低58  最高112",
                                    UINT32_C(0x00D8A7B1), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 26);
}

struct luminkit_preset_sleep_params {
    const char *duration_text;
    const char *stage_text;
    int16_t bars[8]; /* packed lo | (hi << 8) for BAR_RANGE */
};

static inline void luminkit_preset_sleep(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_sleep_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t hdr, box, drw, idx;
    int32_t inner_w = (int32_t)deck_w - 28;
    static const int16_t k_def[8] = {
        (int16_t)(130 | (180 << 8)), (int16_t)(195 | (250 << 8)),
        (int16_t)(75 | (120 << 8)),  (int16_t)(195 | (250 << 8)),
        (int16_t)(130 | (180 << 8)), (int16_t)(20 | (60 << 8)),
        (int16_t)(75 | (120 << 8)),  (int16_t)(130 | (180 << 8)),
    };
    const int16_t *vals = (p && p->bars[0] != 0) ? p->bars : k_def;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x001B1840), UINT32_C(0x000D0D20),
                                       LUMINKIT_WGRAD_VER, 56u, 14u);
        idx = luminkit_canvas_add_label(c, -1, 1u, "长睡眠",
                                        UINT32_C(0x009B8FFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 32);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->duration_text) ? p->duration_text : "7h42m",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 40);
        idx = luminkit_canvas_add_label(c, -1, 4u,
                                        (p && p->stage_text) ? p->stage_text : "深睡2h10 · REM1h35",
                                        UINT32_C(0x00B8BCE8), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);

        box = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 136,
                                      UINT32_C(0x00242152), 255u, 22u);
        luminkit_node_set_box_layout(c, box, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_CENTER, 0u, 0u, 0u);
        ((struct luminkit_widget_node_v1 *)&c->nodes[box])->pad_top = 12u;
        ((struct luminkit_widget_node_v1 *)&c->nodes[box])->pad_bottom = 12u;
        ((struct luminkit_widget_node_v1 *)&c->nodes[box])->pad_left = 10u;
        ((struct luminkit_widget_node_v1 *)&c->nodes[box])->pad_right = 10u;
        drw = luminkit_canvas_add_draw(c, (int8_t)box, 3u, LUMINKIT_WCOORD_AUTO, 112);
        luminkit_draw_add_bars(c, drw, 0, 4, 164, 104, vals, 8u, 5u, 6u,
                               UINT32_C(0x005E5CE6), UINT32_C(0x0032ADE6),
                               LUMINKIT_DRAW_FLAG_BAR_RANGE | LUMINKIT_DRAW_FLAG_STAGE_PALETTE);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 134,
                          UINT32_C(0x001D173A), UINT32_C(0x000F1326),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x003D337A),
                          14u, 10u, 4u);

    hdr = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 32, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 4u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 1u, "睡眠",
                                    UINT32_C(0x009B8FFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_PCT(36), 28);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 2u,
                                    (p && p->duration_text) ? p->duration_text : "7h42m",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_RIGHT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);

    drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 42);
    luminkit_draw_add_bars(c, drw, 0, 2, (int16_t)inner_w, 38, vals, 8u, 4u, 4u,
                           UINT32_C(0x005E5CE6), UINT32_C(0x0032ADE6),
                           LUMINKIT_DRAW_FLAG_BAR_RANGE | LUMINKIT_DRAW_FLAG_STAGE_PALETTE);

    idx = luminkit_canvas_add_label(c, -1, 4u,
                                    (p && p->stage_text) ? p->stage_text : "深睡2h10  REM1h35",
                                    UINT32_C(0x00B8BCE8), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 26);
}

struct luminkit_preset_spo2_params {
    const char *pct_text;
    const char *sub_text;
    int16_t bars[8]; /* 0..1000 */
};

static inline void luminkit_preset_spo2(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_spo2_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t hdr, drw, idx;
    int32_t inner_w = (int32_t)deck_w - 28;
    static const int16_t k_def[8] = { 820, 880, 910, 790, 860, 940, 890, 920 };
    const int16_t *vals = (p && p->bars[0] > 0) ? p->bars : k_def;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x002B1124), UINT32_C(0x00130C19),
                                       LUMINKIT_WGRAD_VER, 56u, 14u);
        idx = luminkit_canvas_add_label(c, -1, 1u, "血氧",
                                        UINT32_C(0x00FF7AA2), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 32);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->pct_text) ? p->pct_text : "98%",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 40);
        idx = luminkit_canvas_add_label(c, -1, 4u,
                                        (p && p->sub_text) ? p->sub_text : "最低94% · 正常",
                                        UINT32_C(0x00D8B4C6), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);

        drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 136);
        luminkit_draw_add_line(c, drw, 0, 98, 184, 98, 2u,
                               UINT32_C(0x007A4E68), UINT32_C(0x007A4E68), 6, 4, 0u);
        luminkit_draw_add_bars(c, drw, 0, 8, 184, 120, vals, 8u, 7u, 6u,
                               UINT32_C(0x00FF3B5C), UINT32_C(0x008A2444), 0u);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 128,
                          UINT32_C(0x00261421), UINT32_C(0x00131824),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x006E2944),
                          14u, 10u, 4u);

    hdr = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 30, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 4u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 1u, "血氧",
                                    UINT32_C(0x00FF7AA2), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_PCT(44), 28);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 2u,
                                    (p && p->pct_text) ? p->pct_text : "98%",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_RIGHT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);

    drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 40);
    luminkit_draw_add_line(c, drw, 0, 26, (int16_t)inner_w, 26, 2u,
                           UINT32_C(0x005C6B7F), UINT32_C(0x005C6B7F), 6, 4, 0u);
    luminkit_draw_add_bars(c, drw, 0, 4, (int16_t)inner_w, 34, vals, 8u, 5u, 4u,
                           UINT32_C(0x00FF3B5C), UINT32_C(0x008A2444), 0u);

    idx = luminkit_canvas_add_label(c, -1, 4u,
                                    (p && p->sub_text) ? p->sub_text : "最低94%  正常",
                                    UINT32_C(0x00D8B4C6), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 26);
}

struct luminkit_preset_stress_params {
    const char *score_text;
    const char *state_text;
    int16_t bars[8]; /* 0..1000 */
};

static inline void luminkit_preset_stress(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_stress_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t hdr, drw, idx;
    int32_t inner_w = (int32_t)deck_w - 28;
    static const int16_t k_def[8] = { 320, 450, 620, 540, 380, 290, 410, 360 };
    const int16_t *vals = (p && p->bars[0] > 0) ? p->bars : k_def;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x000D2E2C), UINT32_C(0x00091418),
                                       LUMINKIT_WGRAD_VER, 56u, 14u);
        idx = luminkit_canvas_add_label(c, -1, 1u, "压力",
                                        UINT32_C(0x0052E0C4), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 32);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->score_text) ? p->score_text : "38 轻松",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 40);
        idx = luminkit_canvas_add_label(c, -1, 4u,
                                        (p && p->state_text) ? p->state_text : "状态平稳",
                                        UINT32_C(0x009FD8CF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);

        drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 136);
        luminkit_draw_add_bars(c, drw, 0, 8, 184, 120, vals, 8u, 7u, 6u,
                               UINT32_C(0x0040E0D0), UINT32_C(0x00187B72), 0u);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 128,
                          UINT32_C(0x000E2B2A), UINT32_C(0x00121921),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x001F6B64),
                          14u, 10u, 4u);

    hdr = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 30, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 4u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 1u, "压力",
                                    UINT32_C(0x0052E0C4), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_PCT(42), 28);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 2u,
                                    (p && p->score_text) ? p->score_text : "38 轻松",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_RIGHT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);

    drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 40);
    luminkit_draw_add_bars(c, drw, 0, 2, (int16_t)inner_w, 36, vals, 8u, 5u, 4u,
                           UINT32_C(0x0040E0D0), UINT32_C(0x00187B72), 0u);

    idx = luminkit_canvas_add_label(c, -1, 4u,
                                    (p && p->state_text) ? p->state_text : "状态平稳",
                                    UINT32_C(0x009FD8CF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 26);
}

/* ========================================================================== */
/* Suite 2: Weather, Breath & Advanced Sports (5 built-in widgets)            */
/* ========================================================================== */

struct luminkit_preset_weather_params {
    const char *city;
    const char *temp_text;
    const char *cond_text;
    int16_t curve[6]; /* 0..1000 Y normalized */
};

static inline void luminkit_preset_weather(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_weather_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t hdr, drw, idx;
    int16_t xy[12];
    uint8_t i;
    int32_t inner_w = (int32_t)deck_w - 28;
    static const int16_t k_def[6] = { 700, 480, 260, 320, 560, 740 };

    if (cmp) {
        for (i = 0u; i < 6u; i++) {
            xy[i * 2u] = (int16_t)(((int32_t)i * 1000) / 5);
            xy[i * 2u + 1u] = (p && p->curve[0] > 0) ? p->curve[i] : k_def[i];
        }
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x001F5AB8), UINT32_C(0x00163B7A),
                                       LUMINKIT_WGRAD_VER, 36u, 10u);
        drw = luminkit_canvas_add_draw(c, -1, 5u, 88, 88);
        luminkit_draw_add_radial_glow(c, drw, 44, 44, 40,
                                      UINT32_C(0x00FFE066), 245u,
                                      UINT32_C(0x00FF922B), 0u, 0u);
        idx = luminkit_canvas_add_label(c, -1, 1u,
                                        (p && p->city) ? p->city : "北京",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 36);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->temp_text) ? p->temp_text : "24°",
                                        UINT32_C(0x00FFE066), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 38);
        idx = luminkit_canvas_add_label(c, -1, 4u,
                                        (p && p->cond_text) ? p->cond_text : "晴 16°~26°",
                                        UINT32_C(0x00E0F2FF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
        drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 118);
        luminkit_draw_add_polyline(c, drw, xy, 6u, 3u,
                                   UINT32_C(0x00FFFFFF), UINT32_C(0x00FFE066),
                                   UINT32_C(0x00FFFFFF), 72u,
                                   LUMINKIT_DRAW_FLAG_NORM_1000 |
                                   LUMINKIT_DRAW_FLAG_AREA_FILL |
                                   LUMINKIT_DRAW_FLAG_DOTS);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 134,
                          UINT32_C(0x001C6DD0), UINT32_C(0x000D356B),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x0062AEFF),
                          14u, 10u, 4u);

    hdr = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 32, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 4u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 1u,
                                    (p && p->city) ? p->city : "北京",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_PCT(52), 28);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 2u,
                                    (p && p->temp_text) ? p->temp_text : "24°",
                                    UINT32_C(0x00FFE066), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_RIGHT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);

    drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 42);
    luminkit_draw_add_radial_glow(c, drw, (int16_t)(inner_w - 22), 18, 22,
                                  UINT32_C(0x00FFD43B), 240u,
                                  UINT32_C(0x00FF922B), 0u, 0u);
    for (i = 0u; i < 6u; i++) {
        xy[i * 2u] = (int16_t)(((int32_t)i * 750) / 5);
        xy[i * 2u + 1u] = (p && p->curve[0] > 0) ? p->curve[i] : k_def[i];
    }
    luminkit_draw_add_polyline(c, drw, xy, 6u, 3u,
                               UINT32_C(0x00FFFFFF), UINT32_C(0x00FFE066),
                               UINT32_C(0x00FFFFFF), 64u,
                               LUMINKIT_DRAW_FLAG_NORM_1000 |
                               LUMINKIT_DRAW_FLAG_AREA_FILL |
                               LUMINKIT_DRAW_FLAG_DOTS);

    idx = luminkit_canvas_add_label(c, -1, 4u,
                                    (p && p->cond_text) ? p->cond_text : "晴 16°~26°",
                                    UINT32_C(0x00E0F2FF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 26);
}

struct luminkit_preset_breath_params {
    const char *mode_text;
    const char *dur_text;
    uint16_t action_start;
};

static inline void luminkit_preset_breath(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_breath_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t drw, col, idx;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x000A232D), UINT32_C(0x00050F15),
                                       LUMINKIT_WGRAD_VER, 48u, 14u);
        idx = luminkit_canvas_add_label(c, -1, 1u, "呼吸训练",
                                        UINT32_C(0x0066F2D5), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->mode_text) ? p->mode_text : "4-7-8呼吸",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 36);

        drw = luminkit_canvas_add_draw(c, -1, 4u, 168, 168);
        luminkit_draw_add_radial_glow(c, drw, 84, 84, 78,
                                      UINT32_C(0x0038D9A9), 220u, UINT32_C(0x000CA678), 0u, 0u);
        luminkit_draw_add_arc(c, drw, 84, 84, 62, 0, 295, 360, 10u,
                              UINT32_C(0x0066F2D5), UINT32_C(0x0022B8CF),
                              UINT32_C(0x00184C5A), 170u, LUMINKIT_DRAW_FLAG_ROUND_CAP);

        (void)luminkit_canvas_add_button(c, -1, 3u,
                                         (p && p->dur_text) ? p->dur_text : "开始1分钟",
                                         164, 44,
                                         UINT32_C(0x0012B886), UINT32_C(0x00FFFFFF),
                                         LUMINKIT_WFONT_SMALL, 22u,
                                         p ? p->action_start : 101u);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 124,
                          UINT32_C(0x000D2B36), UINT32_C(0x00091821),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x00246E82),
                          14u, 12u, 8u);
    luminkit_canvas_set_layout(c, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 10u, 0u, 0u);

    drw = luminkit_canvas_add_draw(c, -1, 1u, 76, 76);
    luminkit_draw_add_radial_glow(c, drw, 38, 38, 36,
                                  UINT32_C(0x0038D9A9), 210u, UINT32_C(0x000CA678), 0u, 0u);
    luminkit_draw_add_arc(c, drw, 38, 38, 30, 0, 290, 360, 5u,
                          UINT32_C(0x0066F2D5), UINT32_C(0x0022B8CF),
                          UINT32_C(0x00184C5A), 160u, LUMINKIT_DRAW_FLAG_ROUND_CAP);

    col = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 88, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, col, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_START, 4u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 2u,
                                    (p && p->mode_text) ? p->mode_text : "4-7-8呼吸",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
    (void)luminkit_canvas_add_button(c, (int8_t)col, 3u,
                                     (p && p->dur_text) ? p->dur_text : "开始1分钟",
                                     LUMINKIT_WCOORD_AUTO, 36,
                                     UINT32_C(0x0012B886), UINT32_C(0x00FFFFFF),
                                     LUMINKIT_WFONT_SMALL, 18u,
                                     p ? p->action_start : 101u);
}

struct luminkit_preset_sport_params {
    const char *items[4];
    uint16_t actions[4];
};

static inline void luminkit_preset_sport(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_sport_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t grid, idx;
    static const char *const k_def[4] = { "户外跑", "健走", "骑行", "泳池" };
    static const uint32_t k_bg0[4] = {
        UINT32_C(0x00E8590C), UINT32_C(0x002B8A3E),
        UINT32_C(0x001971C2), UINT32_C(0x000C8599),
    };
    static const uint32_t k_bg1[4] = {
        UINT32_C(0x00C92A2A), UINT32_C(0x001864AB),
        UINT32_C(0x00364FC7), UINT32_C(0x00087F5B),
    };
    uint32_t i;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x00181C24), UINT32_C(0x000B0E14),
                                       LUMINKIT_WGRAD_VER, 48u, 14u);
        idx = luminkit_canvas_add_label(c, -1, 1u, "快捷运动",
                                        UINT32_C(0x00FFA94D), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 36);
        for (i = 0u; i < 4u; i++) {
            int32_t b = luminkit_canvas_add_button(
                c, -1, (uint16_t)(2u + i),
                (p && p->items[i]) ? p->items[i] : k_def[i],
                180, 62, k_bg0[i], UINT32_C(0x00FFFFFF),
                LUMINKIT_WFONT_MEDIUM, 24u, (p && p->actions[i]) ? p->actions[i] : (uint16_t)(110u + i));
            luminkit_node_set_gradient(c, b, k_bg1[i], LUMINKIT_WGRAD_HOR, 0u, 255u);
        }
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 134,
                          UINT32_C(0x001C1F26), UINT32_C(0x0014171C),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x00383E4A),
                          14u, 10u, 6u);

    idx = luminkit_canvas_add_label(c, -1, 1u, "快捷运动",
                                    UINT32_C(0x00FFA94D), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 26);

    grid = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 76, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, grid, LUMINKIT_WLAYOUT_GRID, LUMINKIT_WCROSS_CENTER, 6u, 6u, 2u);
    for (i = 0u; i < 4u; i++) {
        int32_t b = luminkit_canvas_add_button(
            c, (int8_t)grid, (uint16_t)(2u + i),
            (p && p->items[i]) ? p->items[i] : k_def[i],
            LUMINKIT_WCOORD_AUTO, 34, k_bg0[i], UINT32_C(0x00FFFFFF),
            LUMINKIT_WFONT_SMALL, 16u, (p && p->actions[i]) ? p->actions[i] : (uint16_t)(110u + i));
        luminkit_node_set_gradient(c, b, k_bg1[i], LUMINKIT_WGRAD_HOR, 0u, 255u);
    }
}

struct luminkit_preset_sport_record_params {
    const char *sport_name;
    const char *dist_text;
    const char *pace_text;
};

static inline void luminkit_preset_sport_record(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_sport_record_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t hdr, drw, idx;
    static const int16_t k_route[14] = {
        80, 780,  220, 320,  420, 220,  560, 520,  720, 300,  860, 180,  930, 420,
    };

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x00102A1D), UINT32_C(0x0008140E),
                                       LUMINKIT_WGRAD_VER, 52u, 14u);
        idx = luminkit_canvas_add_label(c, -1, 1u,
                                        (p && p->sport_name) ? p->sport_name : "户外跑",
                                        UINT32_C(0x0069DB7C), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->dist_text) ? p->dist_text : "5.2km",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 38);
        drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 148);
        luminkit_draw_add_polyline(c, drw, k_route, 7u, 4u,
                                   UINT32_C(0x0040C057), UINT32_C(0x00A9E34B),
                                   UINT32_C(0x002B8A3E), 80u,
                                   LUMINKIT_DRAW_FLAG_NORM_1000 |
                                   LUMINKIT_DRAW_FLAG_AREA_FILL |
                                   LUMINKIT_DRAW_FLAG_DOTS);
        idx = luminkit_canvas_add_label(c, -1, 4u,
                                        (p && p->pace_text) ? p->pace_text : "配速 5'18\"  27分钟",
                                        UINT32_C(0x00A9D6B5), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 134,
                          UINT32_C(0x0011291D), UINT32_C(0x000D1712),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x00266E49),
                          14u, 10u, 4u);

    hdr = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 30, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 4u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 1u,
                                    (p && p->sport_name) ? p->sport_name : "户外跑",
                                    UINT32_C(0x0069DB7C), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_PCT(48), 28);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 2u,
                                    (p && p->dist_text) ? p->dist_text : "5.2km",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_RIGHT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);

    drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 44);
    luminkit_draw_add_polyline(c, drw, k_route, 7u, 3u,
                               UINT32_C(0x0040C057), UINT32_C(0x00A9E34B),
                               UINT32_C(0x002B8A3E), 70u,
                               LUMINKIT_DRAW_FLAG_NORM_1000 |
                               LUMINKIT_DRAW_FLAG_AREA_FILL |
                               LUMINKIT_DRAW_FLAG_DOTS);

    idx = luminkit_canvas_add_label(c, -1, 4u,
                                    (p && p->pace_text) ? p->pace_text : "配速 5'18\"  27分钟",
                                    UINT32_C(0x00A9D6B5), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 26);
}

struct luminkit_preset_sport_course_params {
    const char *course_name;
    const char *meta_text;
    int32_t progress_pct;
    uint16_t action_start;
};

static inline void luminkit_preset_sport_course(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_sport_course_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t hdr, bar, idx;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x00361F0E), UINT32_C(0x00160E07),
                                       LUMINKIT_WGRAD_VER, 64u, 18u);
        idx = luminkit_canvas_add_label(c, -1, 5u, "跑步课程",
                                        UINT32_C(0x00FFB86C), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);
        idx = luminkit_canvas_add_label(c, -1, 1u,
                                        (p && p->course_name) ? p->course_name : "燃脂跑",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 38);
        idx = luminkit_canvas_add_label(c, -1, 4u,
                                        (p && p->meta_text) ? p->meta_text : "第3节/共5节 · 20分",
                                        UINT32_C(0x00E6C8A8), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);

        bar = luminkit_canvas_add_bar(c, -1, 3u, 180, 18,
                                      0, 100, p ? p->progress_pct : 65,
                                      UINT32_C(0x00472E1B), UINT32_C(0x00FF922B), 9u);
        luminkit_node_set_gradient(c, bar, UINT32_C(0x00FFD43B), LUMINKIT_WGRAD_HOR, 0u, 255u);

        (void)luminkit_canvas_add_button(c, -1, 2u, "开始训练",
                                         164, 44,
                                         UINT32_C(0x00F76707), UINT32_C(0x00FFFFFF),
                                         LUMINKIT_WFONT_SMALL, 22u,
                                         p ? p->action_start : 120u);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 122,
                          UINT32_C(0x002E1B0E), UINT32_C(0x001A110B),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x008A4F22),
                          14u, 10u, 6u);

    hdr = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 32, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 4u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 1u,
                                    (p && p->course_name) ? p->course_name : "燃脂跑",
                                    UINT32_C(0x00FFA94D), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_PCT(56), 28);
    (void)luminkit_canvas_add_button(c, (int8_t)hdr, 2u, "练",
                                     LUMINKIT_WCOORD_AUTO, 30,
                                     UINT32_C(0x00F76707), UINT32_C(0x00FFFFFF),
                                     LUMINKIT_WFONT_SMALL, 15u,
                                     p ? p->action_start : 120u);

    bar = luminkit_canvas_add_bar(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 14,
                                  0, 100, p ? p->progress_pct : 65,
                                  UINT32_C(0x003D2818), UINT32_C(0x00FF922B), 7u);
    luminkit_node_set_gradient(c, bar, UINT32_C(0x00FFD43B), LUMINKIT_WGRAD_HOR, 0u, 255u);

    idx = luminkit_canvas_add_label(c, -1, 4u,
                                    (p && p->meta_text) ? p->meta_text : "第3节/共5节 · 20分",
                                    UINT32_C(0x00E6C8A8), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 26);
}

/* ========================================================================== */
/* Suite 3: Time, Schedule & Tools (5 built-in widgets)                       */
/* ========================================================================== */

struct luminkit_preset_calendar_params {
    const char *date_badge;
    const char *event_title;
    const char *time_text;
};

static inline void luminkit_preset_calendar(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_calendar_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t hdr, bdg, drw, box, idx;
    int32_t inner_w = (int32_t)deck_w - 28;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x0023262F), UINT32_C(0x00111318),
                                       LUMINKIT_WGRAD_VER, 60u, 16u);
        bdg = luminkit_canvas_add_label(c, -1, 1u,
                                        (p && p->date_badge) ? p->date_badge : "29",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, bdg, 68, 42);
        ((struct luminkit_widget_node_v1 *)&c->nodes[bdg])->bg_color = UINT32_C(0x00FA5252);
        ((struct luminkit_widget_node_v1 *)&c->nodes[bdg])->bg_opa = 255u;
        ((struct luminkit_widget_node_v1 *)&c->nodes[bdg])->radius = 16u;

        idx = luminkit_canvas_add_label(c, -1, 2u, "今日日程",
                                        UINT32_C(0x00FF8787), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);

        drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 8);
        luminkit_draw_add_line(c, drw, 0, 4, 184, 4, 2u,
                               UINT32_C(0x00FA5252), UINT32_C(0x00484C59), 0, 0, 0u);

        box = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 128,
                                      UINT32_C(0x002D313C), 255u, 22u);
        luminkit_node_set_box_layout(c, box, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_CENTER, 8u, 0u, 0u);
        ((struct luminkit_widget_node_v1 *)&c->nodes[box])->pad_top = 24u;
        ((struct luminkit_widget_node_v1 *)&c->nodes[box])->pad_left = 10u;
        ((struct luminkit_widget_node_v1 *)&c->nodes[box])->pad_right = 10u;
        idx = luminkit_canvas_add_label(c, (int8_t)box, 4u,
                                        (p && p->event_title) ? p->event_title : "14:00 项目评审",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 32);
        idx = luminkit_canvas_add_label(c, (int8_t)box, 5u,
                                        (p && p->time_text) ? p->time_text : "会议室 A301",
                                        UINT32_C(0x00A8B3C5), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 118,
                          UINT32_C(0x0023252C), UINT32_C(0x0017181D),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x00484C59),
                          14u, 10u, 6u);

    hdr = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 32, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 8u, 0u, 0u);
    bdg = luminkit_canvas_add_label(c, (int8_t)hdr, 1u,
                                    (p && p->date_badge) ? p->date_badge : "29",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
    luminkit_node_set_size(c, bdg, 42, 28);
    ((struct luminkit_widget_node_v1 *)&c->nodes[bdg])->bg_color = UINT32_C(0x00FA5252);
    ((struct luminkit_widget_node_v1 *)&c->nodes[bdg])->bg_opa = 255u;
    ((struct luminkit_widget_node_v1 *)&c->nodes[bdg])->radius = 10u;

    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 2u, "日程",
                                    UINT32_C(0x00FF8787), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);

    drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 6);
    luminkit_draw_add_line(c, drw, 0, 3, (int16_t)inner_w, 3, 2u,
                           UINT32_C(0x00FA5252), UINT32_C(0x00484C59), 0, 0, 0u);

    idx = luminkit_canvas_add_label(c, -1, 4u,
                                    (p && p->event_title) ? p->event_title : "14:00 项目评审",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
}

struct luminkit_preset_alarm_params {
    const char *time_text;
    const char *repeat_text;
    uint8_t enabled;
    uint16_t action_toggle;
};

static inline void luminkit_preset_alarm(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_alarm_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t col, idx;
    uint8_t on = p ? p->enabled : 1u;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x00322414), UINT32_C(0x00140F08),
                                       LUMINKIT_WGRAD_VER, 84u, 18u);
        idx = luminkit_canvas_add_label(c, -1, 4u, "闹钟",
                                        UINT32_C(0x00F5C16C), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);
        idx = luminkit_canvas_add_label(c, -1, 1u,
                                        (p && p->time_text) ? p->time_text : "07:30",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 44);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->repeat_text) ? p->repeat_text : "工作日",
                                        UINT32_C(0x00E6BE78), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 32);
        (void)luminkit_canvas_add_button(c, -1, 3u, on ? "开启" : "关闭",
                                         156, 46,
                                         on ? UINT32_C(0x00F08C00) : UINT32_C(0x00444444),
                                         UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 23u,
                                         p ? p->action_toggle : 130u);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 112,
                          UINT32_C(0x002B2012), UINT32_C(0x001A150E),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x007A5722),
                          14u, 10u, 8u);
    luminkit_canvas_set_layout(c, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 8u, 0u, 0u);

    col = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_PCT(58), 70, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, col, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_START, 2u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 1u,
                                    (p && p->time_text) ? p->time_text : "07:30",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 32);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 2u,
                                    (p && p->repeat_text) ? p->repeat_text : "工作日",
                                    UINT32_C(0x00F5C16C), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 26);

    (void)luminkit_canvas_add_button(c, -1, 3u, on ? "开启" : "关闭",
                                     LUMINKIT_WCOORD_AUTO, 38,
                                     on ? UINT32_C(0x00F08C00) : UINT32_C(0x00444444),
                                     UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 19u,
                                     p ? p->action_toggle : 130u);
}

struct luminkit_preset_stopwatch_params {
    const char *elapsed_text;
    int16_t sweep_deg;
    uint16_t action_toggle;
    uint16_t action_lap;
};

static inline void luminkit_preset_stopwatch(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_stopwatch_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int16_t deg = (p && p->sweep_deg > 0) ? p->sweep_deg : 210;
    int32_t drw, col, idx;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x00132536), UINT32_C(0x00091119),
                                       LUMINKIT_WGRAD_VER, 48u, 14u);
        idx = luminkit_canvas_add_label(c, -1, 4u, "秒表",
                                        UINT32_C(0x0066D9E8), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);

        drw = luminkit_canvas_add_draw(c, -1, 1u, 160, 160);
        luminkit_draw_add_arc(c, drw, 80, 80, 66, 0, deg, 360, 12u,
                              UINT32_C(0x00339AF0), UINT32_C(0x0066D9E8),
                              UINT32_C(0x00253A4D), 180u, LUMINKIT_DRAW_FLAG_ROUND_CAP);

        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->elapsed_text) ? p->elapsed_text : "00:12.4",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 38);

        (void)luminkit_canvas_add_button(c, -1, 3u, "秒表开始",
                                         160, 44,
                                         UINT32_C(0x001C7ED6), UINT32_C(0x00FFFFFF),
                                         LUMINKIT_WFONT_SMALL, 22u,
                                         p ? p->action_toggle : 140u);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 112,
                          UINT32_C(0x0013222E), UINT32_C(0x000D141C),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x002B5478),
                          14u, 10u, 8u);
    luminkit_canvas_set_layout(c, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 8u, 0u, 0u);

    drw = luminkit_canvas_add_draw(c, -1, 1u, 52, 52);
    luminkit_draw_add_arc(c, drw, 26, 26, 20, 0, deg, 360, 5u,
                          UINT32_C(0x00339AF0), UINT32_C(0x0066D9E8),
                          UINT32_C(0x00253A4D), 180u, LUMINKIT_DRAW_FLAG_ROUND_CAP);

    col = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 76, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, col, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_START, 6u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 2u,
                                    (p && p->elapsed_text) ? p->elapsed_text : "00:12.4",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
    (void)luminkit_canvas_add_button(c, (int8_t)col, 3u, "秒表开始",
                                     LUMINKIT_WCOORD_AUTO, 34,
                                     UINT32_C(0x001C7ED6), UINT32_C(0x00FFFFFF),
                                     LUMINKIT_WFONT_SMALL, 17u,
                                     p ? p->action_toggle : 140u);
}

struct luminkit_preset_timer_params {
    const char *remain_text;
    int16_t sweep_deg;
    uint16_t actions[3];
};

static inline void luminkit_preset_timer(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_timer_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int16_t deg = (p && p->sweep_deg > 0) ? p->sweep_deg : 250;
    int32_t hdr, drw, btns, idx;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x002B1B0E), UINT32_C(0x00140D07),
                                       LUMINKIT_WGRAD_VER, 48u, 14u);
        idx = luminkit_canvas_add_label(c, -1, 6u, "倒计时",
                                        UINT32_C(0x00FFB86C), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);

        drw = luminkit_canvas_add_draw(c, -1, 1u, 148, 148);
        luminkit_draw_add_arc(c, drw, 74, 74, 60, 0, deg, 360, 11u,
                              UINT32_C(0x00FF922B), UINT32_C(0x00FFD43B),
                              UINT32_C(0x00452E1A), 180u, LUMINKIT_DRAW_FLAG_ROUND_CAP);

        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->remain_text) ? p->remain_text : "05:00",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 36);

        btns = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 44, 0u, 0u, 0u);
        luminkit_node_set_box_layout(c, btns, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 6u, 0u, 0u);
        (void)luminkit_canvas_add_button(c, (int8_t)btns, 3u, "1分", LUMINKIT_WCOORD_AUTO, 40,
                                         UINT32_C(0x00D9480F), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 20u,
                                         (p && p->actions[0]) ? p->actions[0] : 150u);
        (void)luminkit_canvas_add_button(c, (int8_t)btns, 4u, "5分", LUMINKIT_WCOORD_AUTO, 40,
                                         UINT32_C(0x00F76707), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 20u,
                                         (p && p->actions[1]) ? p->actions[1] : 151u);
        (void)luminkit_canvas_add_button(c, (int8_t)btns, 5u, "10分", LUMINKIT_WCOORD_AUTO, 40,
                                         UINT32_C(0x00495057), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 20u,
                                         (p && p->actions[2]) ? p->actions[2] : 152u);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 120,
                          UINT32_C(0x00261910), UINT32_C(0x0016100C),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x00754925),
                          14u, 10u, 8u);

    hdr = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 44, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 8u, 0u, 0u);
    drw = luminkit_canvas_add_draw(c, (int8_t)hdr, 1u, 42, 42);
    luminkit_draw_add_arc(c, drw, 21, 21, 16, 0, deg, 360, 4u,
                          UINT32_C(0x00FF922B), UINT32_C(0x00FFD43B),
                          UINT32_C(0x00452E1A), 180u, LUMINKIT_DRAW_FLAG_ROUND_CAP);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 2u,
                                    (p && p->remain_text) ? p->remain_text : "05:00",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 32);

    btns = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 38, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, btns, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 6u, 0u, 0u);
    (void)luminkit_canvas_add_button(c, (int8_t)btns, 3u, "1分", LUMINKIT_WCOORD_AUTO, 34,
                                     UINT32_C(0x00D9480F), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 16u,
                                     (p && p->actions[0]) ? p->actions[0] : 150u);
    (void)luminkit_canvas_add_button(c, (int8_t)btns, 4u, "5分", LUMINKIT_WCOORD_AUTO, 34,
                                     UINT32_C(0x00F76707), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 16u,
                                     (p && p->actions[1]) ? p->actions[1] : 151u);
    (void)luminkit_canvas_add_button(c, (int8_t)btns, 5u, "10分", LUMINKIT_WCOORD_AUTO, 34,
                                     UINT32_C(0x00495057), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 16u,
                                     (p && p->actions[2]) ? p->actions[2] : 152u);
}

struct luminkit_preset_worldclock_params {
    const char *city;
    const char *time_text;
    const char *offset_text;
    uint8_t hour;
    uint8_t minute;
};

static inline void luminkit_preset_worldclock(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_worldclock_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t dsize = cmp ? 168 : 74;
    int16_t cx = (int16_t)(dsize / 2);
    int16_t cy = (int16_t)(dsize / 2);
    int16_t rad = (int16_t)(dsize / 2 - 6);
    int32_t h = p ? (int32_t)(p->hour % 12u) : 10;
    int32_t m = p ? (int32_t)(p->minute % 60u) : 10;
    int32_t h_deg = h * 30 + m / 2;
    int32_t m_deg = m * 6;
    int16_t hx = (int16_t)(cx + ((rad * 55 / 100) * luminkit_preset_sin_q14(h_deg) >> 14));
    int16_t hy = (int16_t)(cy - ((rad * 55 / 100) * luminkit_preset_sin_q14(h_deg + 90) >> 14));
    int16_t mx = (int16_t)(cx + ((rad * 80 / 100) * luminkit_preset_sin_q14(m_deg) >> 14));
    int16_t my = (int16_t)(cy - ((rad * 80 / 100) * luminkit_preset_sin_q14(m_deg + 90) >> 14));
    int32_t drw, col, idx;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x001A2233), UINT32_C(0x000C101A),
                                       LUMINKIT_WGRAD_VER, 48u, 14u);
        idx = luminkit_canvas_add_label(c, -1, 4u, "世界时钟",
                                        UINT32_C(0x008FA3BF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->city) ? p->city : "东京 +1h",
                                        UINT32_C(0x00FFD43B), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 36);

        drw = luminkit_canvas_add_draw(c, -1, 1u, dsize, dsize);
        luminkit_draw_add_circle(c, drw, cx, cy, rad, 0u, UINT32_C(0x00243247), 255u, 0u);
        luminkit_draw_add_circle(c, drw, cx, cy, rad, 3u, UINT32_C(0x006C84A6), 255u, 0u);
        luminkit_draw_add_line(c, drw, cx, (int16_t)(cy - rad + 4), cx, (int16_t)(cy - rad + 14),
                               3u, UINT32_C(0x00ADB5BD), UINT32_C(0x00ADB5BD), 0, 0, 0u);
        luminkit_draw_add_line(c, drw, cx, (int16_t)(cy + rad - 14), cx, (int16_t)(cy + rad - 4),
                               3u, UINT32_C(0x00ADB5BD), UINT32_C(0x00ADB5BD), 0, 0, 0u);
        luminkit_draw_add_line(c, drw, (int16_t)(cx - rad + 4), cy, (int16_t)(cx - rad + 14), cy,
                               3u, UINT32_C(0x00ADB5BD), UINT32_C(0x00ADB5BD), 0, 0, 0u);
        luminkit_draw_add_line(c, drw, (int16_t)(cx + rad - 14), cy, (int16_t)(cx + rad - 4), cy,
                               3u, UINT32_C(0x00ADB5BD), UINT32_C(0x00ADB5BD), 0, 0, 0u);
        luminkit_draw_add_line(c, drw, cx, cy, hx, hy, 5u,
                               UINT32_C(0x00FFFFFF), UINT32_C(0x00FFFFFF), 0, 0, 0u);
        luminkit_draw_add_line(c, drw, cx, cy, mx, my, 3u,
                               UINT32_C(0x00FF922B), UINT32_C(0x00FFD43B), 0, 0, 0u);
        luminkit_draw_add_circle(c, drw, cx, cy, 5, 0u, UINT32_C(0x00FFD43B), 255u, 0u);

        idx = luminkit_canvas_add_label(c, -1, 3u,
                                        (p && p->time_text) ? p->time_text : "10:10",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 36);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 110,
                          UINT32_C(0x0018202C), UINT32_C(0x000F141C),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x003D4F69),
                          14u, 10u, 8u);
    luminkit_canvas_set_layout(c, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 10u, 0u, 0u);

    drw = luminkit_canvas_add_draw(c, -1, 1u, dsize, dsize);
    luminkit_draw_add_circle(c, drw, cx, cy, rad, 0u, UINT32_C(0x00243247), 255u, 0u);
    luminkit_draw_add_circle(c, drw, cx, cy, rad, 2u, UINT32_C(0x006C84A6), 255u, 0u);
    luminkit_draw_add_line(c, drw, cx, (int16_t)(cy - rad + 2), cx, (int16_t)(cy - rad + 7),
                           2u, UINT32_C(0x00ADB5BD), UINT32_C(0x00ADB5BD), 0, 0, 0u);
    luminkit_draw_add_line(c, drw, cx, cy, hx, hy, 3u,
                           UINT32_C(0x00FFFFFF), UINT32_C(0x00FFFFFF), 0, 0, 0u);
    luminkit_draw_add_line(c, drw, cx, cy, mx, my, 2u,
                           UINT32_C(0x00FF922B), UINT32_C(0x00FFD43B), 0, 0, 0u);

    col = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 76, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, col, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_START, 2u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 2u,
                                    (p && p->city) ? p->city : "东京 +1h",
                                    UINT32_C(0x00FFD43B), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 3u,
                                    (p && p->time_text) ? p->time_text : "10:10",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 32);
}

/* ========================================================================== */
/* Suite 4: Media, Lifestyle & Navigation (5 built-in widgets)                */
/* ========================================================================== */

struct luminkit_preset_music_params {
    const char *song;
    const char *artist;
    int32_t progress_pct;
    uint16_t action_prev;
    uint16_t action_play;
    uint16_t action_next;
};

static inline void luminkit_preset_music(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_music_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t hdr, drw, bar, btns, idx;

    if (cmp) {
        static const int16_t k_eq[6] = { 420, 820, 640, 960, 740, 480 };
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x00321B5E), UINT32_C(0x00130B24),
                                       LUMINKIT_WGRAD_VER, 48u, 14u);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->artist) ? p->artist : "音乐",
                                        UINT32_C(0x00D0BFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
        idx = luminkit_canvas_add_label(c, -1, 1u,
                                        (p && p->song) ? p->song : "夜曲",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 36);

        drw = luminkit_canvas_add_draw(c, -1, 7u, 160, 108);
        luminkit_draw_add_radial_glow(c, drw, 80, 54, 54,
                                      UINT32_C(0x009775FA), 180u, UINT32_C(0x005F3DC4), 0u, 0u);
        luminkit_draw_add_bars(c, drw, 28, 22, 104, 64, k_eq, 6u, 5u, 4u,
                               UINT32_C(0x00F783AC), UINT32_C(0x009775FA), 0u);

        bar = luminkit_canvas_add_bar(c, -1, 3u, 180, 12,
                                      0, 100, p ? p->progress_pct : 45,
                                      UINT32_C(0x003B2A63), UINT32_C(0x00B197FC), 6u);
        luminkit_node_set_gradient(c, bar, UINT32_C(0x00F783AC), LUMINKIT_WGRAD_HOR, 0u, 255u);

        btns = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 48, 0u, 0u, 0u);
        luminkit_node_set_box_layout(c, btns, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 6u, 0u, 0u);
        (void)luminkit_canvas_add_button(c, (int8_t)btns, 4u, "<", LUMINKIT_WCOORD_AUTO, 42,
                                         UINT32_C(0x004C3575), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 21u,
                                         p ? p->action_prev : 160u);
        (void)luminkit_canvas_add_button(c, (int8_t)btns, 5u, "播放", LUMINKIT_WCOORD_PCT(46), 42,
                                         UINT32_C(0x007950F2), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 21u,
                                         p ? p->action_play : 161u);
        (void)luminkit_canvas_add_button(c, (int8_t)btns, 6u, ">", LUMINKIT_WCOORD_AUTO, 42,
                                         UINT32_C(0x004C3575), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 21u,
                                         p ? p->action_next : 162u);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 132,
                          UINT32_C(0x002B194D), UINT32_C(0x00130E24),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x006741D9),
                          14u, 10u, 6u);

    hdr = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 30, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 4u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 1u,
                                    (p && p->song) ? p->song : "夜曲",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_PCT(58), 28);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 2u,
                                    (p && p->artist) ? p->artist : "音乐",
                                    UINT32_C(0x00D0BFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_RIGHT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);

    bar = luminkit_canvas_add_bar(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 10,
                                  0, 100, p ? p->progress_pct : 45,
                                  UINT32_C(0x003B2A63), UINT32_C(0x00B197FC), 5u);
    luminkit_node_set_gradient(c, bar, UINT32_C(0x00F783AC), LUMINKIT_WGRAD_HOR, 0u, 255u);

    btns = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 38, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, btns, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 6u, 0u, 0u);
    (void)luminkit_canvas_add_button(c, (int8_t)btns, 4u, "<", LUMINKIT_WCOORD_AUTO, 34,
                                     UINT32_C(0x004C3575), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 17u,
                                     p ? p->action_prev : 160u);
    (void)luminkit_canvas_add_button(c, (int8_t)btns, 5u, "播放", LUMINKIT_WCOORD_PCT(44), 34,
                                     UINT32_C(0x007950F2), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 17u,
                                     p ? p->action_play : 161u);
    (void)luminkit_canvas_add_button(c, (int8_t)btns, 6u, ">", LUMINKIT_WCOORD_AUTO, 34,
                                     UINT32_C(0x004C3575), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 17u,
                                     p ? p->action_next : 162u);
}

struct luminkit_preset_compass_params {
    const char *heading_text;
    const char *alt_text;
};

static inline void luminkit_preset_compass(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_compass_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t hdr, drw, idx;
    int32_t inner_w = (int32_t)deck_w - 28;
    int16_t mid = (int16_t)(inner_w / 2);
    int16_t t;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x001A202C), UINT32_C(0x000D1118),
                                       LUMINKIT_WGRAD_VER, 56u, 16u);
        idx = luminkit_canvas_add_label(c, -1, 5u, "指南针",
                                        UINT32_C(0x008FA3BF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);
        idx = luminkit_canvas_add_label(c, -1, 1u,
                                        (p && p->heading_text) ? p->heading_text : "北 018°",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 38);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->alt_text) ? p->alt_text : "海拔 48m",
                                        UINT32_C(0x00A5D8FF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);

        drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 92);
        luminkit_draw_add_line(c, drw, 0, 56, 184, 56, 2u,
                               UINT32_C(0x00495057), UINT32_C(0x00495057), 0, 0, 0u);
        for (t = 12; t < 176; t = (int16_t)(t + 20)) {
            luminkit_draw_add_line(c, drw, t, 38, t, 56, 2u,
                                   UINT32_C(0x00ADB5BD), UINT32_C(0x00ADB5BD), 0, 0, 0u);
        }
        luminkit_draw_add_line(c, drw, 92, 10, 92, 82, 4u,
                               UINT32_C(0x00FF3B30), UINT32_C(0x00FF922B), 0, 0, 0u);

        idx = luminkit_canvas_add_label(c, -1, 4u, "W     N     E",
                                        UINT32_C(0x00ADB5BD), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 122,
                          UINT32_C(0x001A1F29), UINT32_C(0x0010141B),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x00414D63),
                          14u, 10u, 6u);

    hdr = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 30, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 4u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 1u,
                                    (p && p->heading_text) ? p->heading_text : "北 018°",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_PCT(54), 28);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 2u,
                                    (p && p->alt_text) ? p->alt_text : "48m",
                                    UINT32_C(0x00A5D8FF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_RIGHT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);

    drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 34);
    luminkit_draw_add_line(c, drw, 0, 22, (int16_t)inner_w, 22, 2u,
                           UINT32_C(0x00495057), UINT32_C(0x00495057), 0, 0, 0u);
    for (t = 12; t < (int16_t)(inner_w - 8); t = (int16_t)(t + 30)) {
        luminkit_draw_add_line(c, drw, t, 14, t, 22, 2u,
                               UINT32_C(0x00ADB5BD), UINT32_C(0x00ADB5BD), 0, 0, 0u);
    }
    luminkit_draw_add_line(c, drw, mid, 2, mid, 30, 3u,
                           UINT32_C(0x00FF3B30), UINT32_C(0x00FF922B), 0, 0, 0u);

    idx = luminkit_canvas_add_label(c, -1, 4u, "W    N    E",
                                    UINT32_C(0x00868E96), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 24);
}

struct luminkit_preset_womenhealth_params {
    const char *phase_text;
    const char *day_text;
    int16_t bars[7];
};

static inline void luminkit_preset_womenhealth(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_womenhealth_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t hdr, drw, idx;
    int32_t inner_w = (int32_t)deck_w - 28;
    static const int16_t k_def[7] = { 900, 900, 620, 620, 420, 750, 420 };
    const int16_t *vals = (p && p->bars[0] > 0) ? p->bars : k_def;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x003D1633), UINT32_C(0x001A0A16),
                                       LUMINKIT_WGRAD_VER, 56u, 14u);
        idx = luminkit_canvas_add_label(c, -1, 5u, "女性健康",
                                        UINT32_C(0x00FF8AD8), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);
        idx = luminkit_canvas_add_label(c, -1, 1u,
                                        (p && p->phase_text) ? p->phase_text : "易孕期",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 38);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->day_text) ? p->day_text : "第12天",
                                        UINT32_C(0x00FFC9EB), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);

        drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 108);
        luminkit_draw_add_bars(c, drw, 0, 8, 184, 92, vals, 7u, 8u, 7u,
                               UINT32_C(0x00F06595), UINT32_C(0x00845EF7), 0u);

        idx = luminkit_canvas_add_label(c, -1, 4u, "经期周期 · 健康",
                                        UINT32_C(0x00E5B3D4), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 122,
                          UINT32_C(0x0033142B), UINT32_C(0x001B0B17),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x008C326D),
                          14u, 10u, 6u);

    hdr = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 30, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 4u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 1u,
                                    (p && p->phase_text) ? p->phase_text : "易孕期",
                                    UINT32_C(0x00FF8AD8), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_PCT(52), 28);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 2u,
                                    (p && p->day_text) ? p->day_text : "第12天",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_RIGHT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);

    drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 30);
    luminkit_draw_add_bars(c, drw, 0, 2, (int16_t)inner_w, 26, vals, 7u, 6u, 5u,
                           UINT32_C(0x00F06595), UINT32_C(0x00845EF7), 0u);

    idx = luminkit_canvas_add_label(c, -1, 4u, "经期周期 · 健康",
                                    UINT32_C(0x00E5B3D4), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 26);
}

struct luminkit_preset_per_calendar_params {
    const char *lunar_text;
    const char *solar_text;
    const char *almanac_text;
};

static inline void luminkit_preset_per_calendar(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_per_calendar_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t hdr, drw, box, idx;
    int32_t inner_w = (int32_t)deck_w - 28;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x00451616), UINT32_C(0x001D0B0B),
                                       LUMINKIT_WGRAD_VER, 68u, 18u);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->solar_text) ? p->solar_text : "万年历",
                                        UINT32_C(0x00FFACA6), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);
        idx = luminkit_canvas_add_label(c, -1, 1u,
                                        (p && p->lunar_text) ? p->lunar_text : "冬月廿九",
                                        UINT32_C(0x00FFE066), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 40);

        drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 8);
        luminkit_draw_add_line(c, drw, 0, 4, 184, 4, 2u,
                               UINT32_C(0x00FCC419), UINT32_C(0x00C92A2A), 0, 0, 0u);

        box = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 118,
                                      UINT32_C(0x00541F1F), 255u, 22u);
        luminkit_node_set_box_layout(c, box, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_CENTER, 8u, 0u, 0u);
        ((struct luminkit_widget_node_v1 *)&c->nodes[box])->pad_top = 38u;
        idx = luminkit_canvas_add_label(c, (int8_t)box, 4u,
                                        (p && p->almanac_text) ? p->almanac_text : "宜 出行 会友",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 32);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 118,
                          UINT32_C(0x003B1414), UINT32_C(0x001E0D0D),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x009C4030),
                          14u, 10u, 6u);

    hdr = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 30, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 4u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 1u,
                                    (p && p->lunar_text) ? p->lunar_text : "冬月廿九",
                                    UINT32_C(0x00FFE066), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_PCT(58), 28);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 2u,
                                    (p && p->solar_text) ? p->solar_text : "万年历",
                                    UINT32_C(0x00FFACA6), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_RIGHT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);

    drw = luminkit_canvas_add_draw(c, -1, 3u, LUMINKIT_WCOORD_AUTO, 8);
    luminkit_draw_add_line(c, drw, 0, 4, (int16_t)inner_w, 4, 2u,
                           UINT32_C(0x00FCC419), UINT32_C(0x00C92A2A), 0, 0, 0u);

    idx = luminkit_canvas_add_label(c, -1, 4u,
                                    (p && p->almanac_text) ? p->almanac_text : "宜 出行 会友",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
}

struct luminkit_preset_aivs_params {
    const char *prompt_text;
    uint16_t action_ask;
};

static inline void luminkit_preset_aivs(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_aivs_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t drw, col, idx;
    static const int16_t k_wave[6] = { 380, 760, 960, 620, 840, 420 };

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x00162044), UINT32_C(0x00090D1F),
                                       LUMINKIT_WGRAD_VER, 60u, 18u);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->prompt_text) ? p->prompt_text : "小爱同学",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 38);

        drw = luminkit_canvas_add_draw(c, -1, 1u, 168, 168);
        luminkit_draw_add_radial_glow(c, drw, 84, 84, 78,
                                      UINT32_C(0x004DABF7), 230u, UINT32_C(0x007048E8), 0u, 0u);
        luminkit_draw_add_bars(c, drw, 42, 48, 84, 72, k_wave, 6u, 5u, 4u,
                               UINT32_C(0x00A5F3FC), UINT32_C(0x004DABF7), 0u);

        (void)luminkit_canvas_add_button(c, -1, 3u, "唤醒",
                                         156, 46,
                                         UINT32_C(0x004263EB), UINT32_C(0x00FFFFFF),
                                         LUMINKIT_WFONT_SMALL, 23u,
                                         p ? p->action_ask : 170u);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 106,
                          UINT32_C(0x00151D3B), UINT32_C(0x000B0F21),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x003B5BDB),
                          14u, 10u, 8u);
    luminkit_canvas_set_layout(c, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 8u, 0u, 0u);

    drw = luminkit_canvas_add_draw(c, -1, 1u, 60, 60);
    luminkit_draw_add_radial_glow(c, drw, 30, 30, 28,
                                  UINT32_C(0x004DABF7), 220u, UINT32_C(0x007048E8), 0u, 0u);
    luminkit_draw_add_bars(c, drw, 12, 16, 36, 28, k_wave, 6u, 2u, 2u,
                           UINT32_C(0x00A5F3FC), UINT32_C(0x004DABF7), 0u);

    col = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 68, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, col, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_START, 4u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 2u,
                                    (p && p->prompt_text) ? p->prompt_text : "小爱同学",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
    (void)luminkit_canvas_add_button(c, (int8_t)col, 3u, "唤醒",
                                     LUMINKIT_WCOORD_AUTO, 32,
                                     UINT32_C(0x004263EB), UINT32_C(0x00FFFFFF),
                                     LUMINKIT_WFONT_SMALL, 16u,
                                     p ? p->action_ask : 170u);
}

/* ========================================================================== */
/* Suite 5: Pay, NFC Card & p67-Exclusive (5 on p67 / 3 on q66)               */
/* ========================================================================== */

struct luminkit_preset_pay_params {
    const char *title;
    const char *hint;
    uint16_t action_open;
};

static inline void luminkit_preset_pay_card(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    uint32_t bg0,
    uint32_t bg1,
    uint32_t border_col,
    uint32_t btn_col,
    const char *def_title,
    const struct luminkit_preset_pay_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t col, drw, idx;
    static const int16_t k_code[8] = { 920, 480, 920, 720, 380, 920, 560, 920 };

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       bg0, bg1, LUMINKIT_WGRAD_VER, 68u, 22u);
        idx = luminkit_canvas_add_label(c, -1, 1u,
                                        (p && p->title) ? p->title : def_title,
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 38);

        drw = luminkit_canvas_add_draw(c, -1, 3u, 180, 116);
        luminkit_draw_add_grad_rect(c, drw, 0, 0, 180, 116, 18u, LUMINKIT_WGRAD_NONE,
                                    UINT32_C(0x00FFFFFF), 250u, UINT32_C(0x00FFFFFF), 250u);
        luminkit_draw_add_bars(c, drw, 18, 18, 144, 80, k_code, 8u, 5u, 4u,
                               UINT32_C(0x00141414), UINT32_C(0x00141414), 0u);

        (void)luminkit_canvas_add_button(c, -1, 2u,
                                         (p && p->hint) ? p->hint : "点击付款码",
                                         168, 44, btn_col, UINT32_C(0x00FFFFFF),
                                         LUMINKIT_WFONT_SMALL, 22u,
                                         p ? p->action_open : 190u);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 104,
                          bg0, bg1, LUMINKIT_WGRAD_VER, 26u, border_col,
                          14u, 10u, 8u);
    luminkit_canvas_set_layout(c, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 8u, 0u, 0u);

    col = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 64, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, col, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_START, 2u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 1u,
                                    (p && p->title) ? p->title : def_title,
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 2u,
                                    (p && p->hint) ? p->hint : "点击付款码",
                                    UINT32_C(0x00E6F7FF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 26);

    drw = luminkit_canvas_add_draw(c, -1, 3u, 58, 52);
    luminkit_draw_add_grad_rect(c, drw, 0, 0, 58, 52, 10u, LUMINKIT_WGRAD_NONE,
                                UINT32_C(0x00FFFFFF), 245u, UINT32_C(0x00FFFFFF), 245u);
    luminkit_draw_add_bars(c, drw, 8, 8, 42, 36, k_code, 8u, 2u, 1u,
                           UINT32_C(0x00141414), UINT32_C(0x00141414), 0u);
    if (p && p->action_open != 0u) {
        luminkit_node_set_actions(c, drw, p->action_open, 0u);
    }
}

static inline void luminkit_preset_alipay(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_pay_params *p)
{
    luminkit_preset_pay_card(c, nodes, draws, deck_w,
                             UINT32_C(0x001677FF), UINT32_C(0x000948B3),
                             UINT32_C(0x0069B1FF), UINT32_C(0x000B55CC), "支付宝", p);
}

static inline void luminkit_preset_wxpay(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_pay_params *p)
{
    luminkit_preset_pay_card(c, nodes, draws, deck_w,
                             UINT32_C(0x0007C160), UINT32_C(0x0004783A),
                             UINT32_C(0x0052E38F), UINT32_C(0x00069E4E), "微信支付", p);
}

struct luminkit_preset_nfccard_params {
    const char *card_name;
    const char *balance_text;
};

static inline void luminkit_preset_nfccard(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_nfccard_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t drw, col, idx;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x002B2418), UINT32_C(0x0011141B),
                                       LUMINKIT_WGRAD_VER, 64u, 18u);
        idx = luminkit_canvas_add_label(c, -1, 4u, "卡包",
                                        UINT32_C(0x00F2D18A), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);

        drw = luminkit_canvas_add_draw(c, -1, 1u, 180, 120);
        luminkit_draw_add_grad_rect(c, drw, 0, 0, 180, 120, 18u, LUMINKIT_WGRAD_DIAG_TL_BR,
                                    UINT32_C(0x00D4A853), 255u, UINT32_C(0x007A571A), 255u);
        luminkit_draw_add_arc(c, drw, 126, 60, 20, 45, 90, 90, 4u,
                              UINT32_C(0x00FFFFFF), UINT32_C(0x00FFFFFF), 0u, 0u, 0u);
        luminkit_draw_add_arc(c, drw, 126, 60, 32, 45, 90, 90, 4u,
                              UINT32_C(0x00FFFFFF), UINT32_C(0x00FFFFFF), 0u, 0u, 0u);

        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->card_name) ? p->card_name : "京津冀卡",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 36);
        idx = luminkit_canvas_add_label(c, -1, 3u,
                                        (p && p->balance_text) ? p->balance_text : "余额 36.5元",
                                        UINT32_C(0x00F2D18A), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 104,
                          UINT32_C(0x002B2418), UINT32_C(0x0014171F),
                          LUMINKIT_WGRAD_HOR, 26u, UINT32_C(0x00D4A853),
                          14u, 10u, 8u);
    luminkit_canvas_set_layout(c, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 8u, 0u, 0u);

    drw = luminkit_canvas_add_draw(c, -1, 1u, 54, 42);
    luminkit_draw_add_grad_rect(c, drw, 0, 0, 54, 42, 8u, LUMINKIT_WGRAD_DIAG_TL_BR,
                                UINT32_C(0x00D4A853), 255u, UINT32_C(0x008A6522), 255u);
    luminkit_draw_add_arc(c, drw, 34, 21, 10, 45, 90, 90, 2u,
                          UINT32_C(0x00FFFFFF), UINT32_C(0x00FFFFFF), 0u, 0u, 0u);
    luminkit_draw_add_arc(c, drw, 34, 21, 16, 45, 90, 90, 2u,
                          UINT32_C(0x00FFFFFF), UINT32_C(0x00FFFFFF), 0u, 0u, 0u);

    col = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 62, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, col, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_START, 2u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 2u,
                                    (p && p->card_name) ? p->card_name : "京津冀卡",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 3u,
                                    (p && p->balance_text) ? p->balance_text : "余额 36.5元",
                                    UINT32_C(0x00F2D18A), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 26);
}

struct luminkit_preset_battery_params {
    const char *pct_text;
    const char *remain_text;
    int16_t sweep_deg;
};

static inline void luminkit_preset_battery(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_battery_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int16_t deg = (p && p->sweep_deg > 0) ? p->sweep_deg : 295;
    int32_t drw, col, idx;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x000F291E), UINT32_C(0x0009140E),
                                       LUMINKIT_WGRAD_VER, 56u, 16u);
        drw = luminkit_canvas_add_draw(c, -1, 1u, 160, 160);
        luminkit_draw_add_arc(c, drw, 80, 80, 66, 0, deg, 360, 14u,
                              UINT32_C(0x0020C997), UINT32_C(0x0069DB7C),
                              UINT32_C(0x001B4332), 180u, LUMINKIT_DRAW_FLAG_ROUND_CAP);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->pct_text) ? p->pct_text : "电量 82%",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 38);
        idx = luminkit_canvas_add_label(c, -1, 3u,
                                        (p && p->remain_text) ? p->remain_text : "预计续航 11天",
                                        UINT32_C(0x008CE99A), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 30);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 104,
                          UINT32_C(0x000F291E), UINT32_C(0x000B1712),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x002B8A5B),
                          14u, 10u, 10u);
    luminkit_canvas_set_layout(c, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 10u, 0u, 0u);

    drw = luminkit_canvas_add_draw(c, -1, 1u, 56, 56);
    luminkit_draw_add_arc(c, drw, 28, 28, 22, 0, deg, 360, 6u,
                          UINT32_C(0x0020C997), UINT32_C(0x0069DB7C),
                          UINT32_C(0x001B4332), 180u, LUMINKIT_DRAW_FLAG_ROUND_CAP);

    col = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 62, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, col, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_START, 2u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 2u,
                                    (p && p->pct_text) ? p->pct_text : "电量 82%",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);
    idx = luminkit_canvas_add_label(c, (int8_t)col, 3u,
                                    (p && p->remain_text) ? p->remain_text : "预计续航 11天",
                                    UINT32_C(0x008CE99A), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 26);
}

struct luminkit_preset_mijia_params {
    const char *title;
    const char *status_text;
    uint16_t action_home;
    uint16_t action_away;
};

static inline void luminkit_preset_mijia(
    struct luminkit_widget_canvas_v1 *c,
    struct luminkit_widget_node_v1 *nodes,
    struct luminkit_draw_cmd_v1 *draws,
    uint16_t deck_w,
    const struct luminkit_preset_mijia_params *p)
{
    int cmp = luminkit_preset_is_compact(deck_w);
    int32_t hdr, btns, idx;

    if (cmp) {
        luminkit_preset_begin_q66_page(c, nodes, draws,
                                       UINT32_C(0x000E2A2B), UINT32_C(0x00091318),
                                       LUMINKIT_WGRAD_VER, 84u, 18u);
        idx = luminkit_canvas_add_label(c, -1, 1u,
                                        (p && p->title) ? p->title : "米家",
                                        UINT32_C(0x0066D9E8), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 36);
        idx = luminkit_canvas_add_label(c, -1, 2u,
                                        (p && p->status_text) ? p->status_text : "3台在线",
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 32);
        (void)luminkit_canvas_add_button(c, -1, 3u, "回家", 164, 52,
                                         UINT32_C(0x000CA678), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 26u,
                                         p ? p->action_home : 180u);
        (void)luminkit_canvas_add_button(c, -1, 4u, "离家", 164, 52,
                                         UINT32_C(0x00364FC7), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 26u,
                                         p ? p->action_away : 181u);
        return;
    }

    luminkit_preset_begin(c, nodes, draws, 108,
                          UINT32_C(0x000E2A2B), UINT32_C(0x000D1B21),
                          LUMINKIT_WGRAD_VER, 26u, UINT32_C(0x00228B8D),
                          14u, 10u, 8u);

    hdr = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 30, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 4u, 0u, 0u);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 1u,
                                    (p && p->title) ? p->title : "米家",
                                    UINT32_C(0x0066D9E8), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_PCT(42), 28);
    idx = luminkit_canvas_add_label(c, (int8_t)hdr, 2u,
                                    (p && p->status_text) ? p->status_text : "3台在线",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_RIGHT);
    luminkit_node_set_size(c, idx, LUMINKIT_WCOORD_AUTO, 28);

    btns = luminkit_canvas_add_box(c, -1, 0u, LUMINKIT_WCOORD_AUTO, 38, 0u, 0u, 0u);
    luminkit_node_set_box_layout(c, btns, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 8u, 0u, 0u);
    (void)luminkit_canvas_add_button(c, (int8_t)btns, 3u, "回家", LUMINKIT_WCOORD_PCT(48), 36,
                                     UINT32_C(0x000CA678), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 18u,
                                     p ? p->action_home : 180u);
    (void)luminkit_canvas_add_button(c, (int8_t)btns, 4u, "离家", LUMINKIT_WCOORD_AUTO, 36,
                                     UINT32_C(0x00364FC7), UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, 18u,
                                     p ? p->action_away : 181u);
}

#ifdef __cplusplus
}
#endif

#endif /* LUMINKIT_WIDGET_PRESETS_H */
