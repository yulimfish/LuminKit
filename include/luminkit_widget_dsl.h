/*
 * luminkit_widget_dsl.h — Header-only ergonomic C DSL for building and patching
 * free-form LuminKit widget canvases (ABI 1.3).
 *
 * Creators can build nested containers (COLUMN / ROW / GRID / ABSOLUTE),
 * place BOX / LABEL / IMAGE / BAR / BUTTON primitives, assign per-node click
 * and long-press actions, and issue targeted luminkit_widget_patch_nodes()
 * updates without manual struct zeroing or boilerplate.
 */
#ifndef LUMINKIT_WIDGET_DSL_H
#define LUMINKIT_WIDGET_DSL_H

#include "luminkit_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

static inline void luminkit_dsl_zero(void *dst, size_t n)
{
    uint8_t *p = (uint8_t *)dst;
    size_t i;
    for (i = 0u; i < n; i++) {
        p[i] = 0u;
    }
}

static inline void luminkit_dsl_copy_text(char *dst, size_t cap, const char *src)
{
    size_t i = 0u;
    if (dst == 0 || cap == 0u) return;
    if (src != 0) {
        while (i + 1u < cap && src[i] != '\0') {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
}

/* -------------------------------------------------------------------------- */
/* Canvas Builders                                                            */
/* -------------------------------------------------------------------------- */

static inline void luminkit_canvas_init(struct luminkit_widget_canvas_v1 *c,
                                        struct luminkit_widget_node_v1 *storage,
                                        int32_t width,
                                        int32_t height)
{
    if (c == 0) return;
    luminkit_dsl_zero(c, sizeof(*c));
    c->magic = LUMINKIT_MAGIC_WIDGET_CANVAS;
    c->struct_size = (uint32_t)sizeof(*c);
    c->width = width;
    c->height = height;
    c->bg_color = UINT32_C(0x00222222);
    c->bg_opa = 255u;
    c->radius = 28u;
    c->nodes = storage;
}

static inline void luminkit_canvas_set_style(struct luminkit_widget_canvas_v1 *c,
                                             uint32_t bg_color,
                                             uint8_t bg_opa,
                                             uint8_t radius)
{
    if (c == 0) return;
    c->bg_color = bg_color;
    c->bg_opa = bg_opa;
    c->radius = radius;
}

static inline void luminkit_canvas_set_border(struct luminkit_widget_canvas_v1 *c,
                                              uint32_t border_color,
                                              uint8_t border_width,
                                              uint8_t border_opa)
{
    if (c == 0) return;
    c->border_color = border_color;
    c->border_width = border_width;
    c->border_opa = border_opa;
}

static inline void luminkit_canvas_set_gradient(struct luminkit_widget_canvas_v1 *c,
                                                uint32_t grad_color,
                                                uint8_t grad_dir,
                                                uint8_t main_stop,
                                                uint8_t grad_stop)
{
    if (c == 0) return;
    c->bg_grad_color = grad_color;
    c->bg_grad_dir = grad_dir;
    c->bg_main_stop = main_stop;
    c->bg_grad_stop = grad_stop;
}

static inline void luminkit_canvas_set_draw_storage(struct luminkit_widget_canvas_v1 *c,
                                                    struct luminkit_draw_cmd_v1 *draw_cmds)
{
    if (c == 0) return;
    c->draw_cmds = draw_cmds;
    c->draw_cmd_count = 0u;
}

static inline void luminkit_canvas_set_layout(struct luminkit_widget_canvas_v1 *c,
                                              uint8_t layout_mode,
                                              uint8_t cross_align,
                                              uint8_t gap,
                                              uint8_t row_gap,
                                              uint8_t grid_cols)
{
    if (c == 0) return;
    c->layout_mode = layout_mode;
    c->cross_align = cross_align;
    c->gap = gap;
    c->row_gap = row_gap;
    c->grid_cols = grid_cols;
}

static inline void luminkit_canvas_set_padding(struct luminkit_widget_canvas_v1 *c,
                                               uint8_t top,
                                               uint8_t right,
                                               uint8_t bottom,
                                               uint8_t left)
{
    if (c == 0) return;
    c->pad_top = top;
    c->pad_right = right;
    c->pad_bottom = bottom;
    c->pad_left = left;
}

static inline int32_t luminkit_canvas_alloc_node(struct luminkit_widget_canvas_v1 *c,
                                                 uint8_t type,
                                                 int8_t parent_index,
                                                 uint16_t node_id,
                                                 struct luminkit_widget_node_v1 **out_node)
{
    uint32_t idx;
    struct luminkit_widget_node_v1 *n;
    if (c == 0 || c->nodes == 0 || c->node_count >= LUMINKIT_WIDGET_MAX_NODES) {
        return -1;
    }
    idx = c->node_count++;
    n = (struct luminkit_widget_node_v1 *)&c->nodes[idx];
    luminkit_dsl_zero(n, sizeof(*n));
    n->node_id = node_id;
    n->type = type;
    n->parent_index = parent_index;
    n->align = LUMINKIT_WALIGN_TOP_LEFT;
    n->w = LUMINKIT_WCOORD_AUTO;
    n->h = LUMINKIT_WCOORD_AUTO;
    n->opa = 255u;
    if (out_node != 0) *out_node = n;
    return (int32_t)idx;
}

static inline int32_t luminkit_canvas_add_box(struct luminkit_widget_canvas_v1 *c,
                                            int8_t parent_index,
                                            uint16_t node_id,
                                            int32_t w,
                                            int32_t h,
                                            uint32_t bg_color,
                                            uint8_t bg_opa,
                                            uint8_t radius)
{
    struct luminkit_widget_node_v1 *n = 0;
    int32_t idx = luminkit_canvas_alloc_node(c, LUMINKIT_WNODE_BOX, parent_index, node_id, &n);
    if (idx < 0) return -1;
    n->w = w;
    n->h = h;
    n->bg_color = bg_color;
    n->bg_opa = bg_opa;
    n->radius = radius;
    return idx;
}

static inline int32_t luminkit_canvas_add_label(struct luminkit_widget_canvas_v1 *c,
                                              int8_t parent_index,
                                              uint16_t node_id,
                                              const char *text,
                                              uint32_t fg_color,
                                              uint8_t font_size,
                                              uint8_t text_align)
{
    struct luminkit_widget_node_v1 *n = 0;
    int32_t idx = luminkit_canvas_alloc_node(c, LUMINKIT_WNODE_LABEL, parent_index, node_id, &n);
    if (idx < 0) return -1;
    n->fg_color = fg_color;
    n->fg_opa = 255u;
    n->font_size = font_size;
    n->text_align = text_align;
    luminkit_dsl_copy_text(n->text, sizeof(n->text), text);
    return idx;
}

static inline int32_t luminkit_canvas_add_image(struct luminkit_widget_canvas_v1 *c,
                                              int8_t parent_index,
                                              uint16_t node_id,
                                              const char *img_path,
                                              int32_t w,
                                              int32_t h)
{
    struct luminkit_widget_node_v1 *n = 0;
    int32_t idx = luminkit_canvas_alloc_node(c, LUMINKIT_WNODE_IMAGE, parent_index, node_id, &n);
    if (idx < 0) return -1;
    n->w = w;
    n->h = h;
    n->scale_x = 256u;
    n->scale_y = 256u;
    luminkit_dsl_copy_text(n->text, sizeof(n->text), img_path);
    return idx;
}

static inline int32_t luminkit_canvas_add_bar(struct luminkit_widget_canvas_v1 *c,
                                            int8_t parent_index,
                                            uint16_t node_id,
                                            int32_t w,
                                            int32_t h,
                                            int32_t min_val,
                                            int32_t max_val,
                                            int32_t cur_val,
                                            uint32_t track_color,
                                            uint32_t fill_color,
                                            uint8_t radius)
{
    struct luminkit_widget_node_v1 *n = 0;
    int32_t idx = luminkit_canvas_alloc_node(c, LUMINKIT_WNODE_BAR, parent_index, node_id, &n);
    if (idx < 0) return -1;
    n->w = w;
    n->h = h;
    n->value_min = min_val;
    n->value_max = max_val;
    n->value_cur = cur_val;
    n->bg_color = track_color;
    n->bg_opa = 255u;
    n->fg_color = fill_color;
    n->fg_opa = 255u;
    n->radius = radius;
    return idx;
}

static inline int32_t luminkit_canvas_add_button(struct luminkit_widget_canvas_v1 *c,
                                               int8_t parent_index,
                                               uint16_t node_id,
                                               const char *label_text,
                                               int32_t w,
                                               int32_t h,
                                               uint32_t bg_color,
                                               uint32_t fg_color,
                                               uint8_t font_size,
                                               uint8_t radius,
                                               uint16_t click_action)
{
    struct luminkit_widget_node_v1 *n = 0;
    int32_t idx = luminkit_canvas_alloc_node(c, LUMINKIT_WNODE_BUTTON, parent_index, node_id, &n);
    if (idx < 0) return -1;
    n->w = w;
    n->h = h;
    n->bg_color = bg_color;
    n->bg_opa = 255u;
    n->fg_color = fg_color;
    n->fg_opa = 255u;
    n->font_size = font_size;
    n->text_align = LUMINKIT_WTALIGN_CENTER;
    n->radius = radius;
    n->flags = LUMINKIT_WNODE_FLAG_CLICKABLE;
    n->click_action = click_action;
    luminkit_dsl_copy_text(n->text, sizeof(n->text), label_text);
    return idx;
}

/* -------------------------------------------------------------------------- */
/* Node Fine-Tuning Helpers                                                   */
/* -------------------------------------------------------------------------- */

static inline void luminkit_node_set_pos(struct luminkit_widget_canvas_v1 *c,
                                         int32_t node_idx,
                                         uint8_t align,
                                         int32_t x,
                                         int32_t y)
{
    struct luminkit_widget_node_v1 *n;
    if (c == 0 || c->nodes == 0 || node_idx < 0 || (uint32_t)node_idx >= c->node_count) return;
    n = (struct luminkit_widget_node_v1 *)&c->nodes[node_idx];
    n->align = align;
    n->x = x;
    n->y = y;
}

static inline void luminkit_node_set_size(struct luminkit_widget_canvas_v1 *c,
                                          int32_t node_idx,
                                          int32_t w,
                                          int32_t h)
{
    struct luminkit_widget_node_v1 *n;
    if (c == 0 || c->nodes == 0 || node_idx < 0 || (uint32_t)node_idx >= c->node_count) return;
    n = (struct luminkit_widget_node_v1 *)&c->nodes[node_idx];
    n->w = w;
    n->h = h;
}

static inline void luminkit_node_set_box_layout(struct luminkit_widget_canvas_v1 *c,
                                                int32_t node_idx,
                                                uint8_t layout_mode,
                                                uint8_t cross_align,
                                                uint8_t gap,
                                                uint8_t row_gap,
                                                uint8_t grid_cols)
{
    struct luminkit_widget_node_v1 *n;
    if (c == 0 || c->nodes == 0 || node_idx < 0 || (uint32_t)node_idx >= c->node_count) return;
    n = (struct luminkit_widget_node_v1 *)&c->nodes[node_idx];
    n->layout_mode = layout_mode;
    n->cross_align = cross_align;
    n->gap = gap;
    n->row_gap = row_gap;
    n->grid_cols = grid_cols;
}

static inline void luminkit_node_set_padding(struct luminkit_widget_canvas_v1 *c,
                                             int32_t node_idx,
                                             uint8_t top,
                                             uint8_t right,
                                             uint8_t bottom,
                                             uint8_t left)
{
    struct luminkit_widget_node_v1 *n;
    if (c == 0 || c->nodes == 0 || node_idx < 0 || (uint32_t)node_idx >= c->node_count) return;
    n = (struct luminkit_widget_node_v1 *)&c->nodes[node_idx];
    n->pad_top = top;
    n->pad_right = right;
    n->pad_bottom = bottom;
    n->pad_left = left;
}

static inline void luminkit_node_set_border(struct luminkit_widget_canvas_v1 *c,
                                            int32_t node_idx,
                                            uint32_t border_color,
                                            uint8_t border_width,
                                            uint8_t border_opa)
{
    struct luminkit_widget_node_v1 *n;
    if (c == 0 || c->nodes == 0 || node_idx < 0 || (uint32_t)node_idx >= c->node_count) return;
    n = (struct luminkit_widget_node_v1 *)&c->nodes[node_idx];
    n->border_color = border_color;
    n->border_width = border_width;
    n->border_opa = border_opa;
}

static inline void luminkit_node_set_actions(struct luminkit_widget_canvas_v1 *c,
                                             int32_t node_idx,
                                             uint16_t click_action,
                                             uint16_t long_press_action)
{
    struct luminkit_widget_node_v1 *n;
    if (c == 0 || c->nodes == 0 || node_idx < 0 || (uint32_t)node_idx >= c->node_count) return;
    n = (struct luminkit_widget_node_v1 *)&c->nodes[node_idx];
    n->flags |= LUMINKIT_WNODE_FLAG_CLICKABLE;
    n->click_action = click_action;
    n->long_press_action = long_press_action;
}

static inline void luminkit_node_set_gradient(struct luminkit_widget_canvas_v1 *c,
                                              int32_t node_idx,
                                              uint32_t grad_color,
                                              uint8_t grad_dir,
                                              uint8_t main_stop,
                                              uint8_t grad_stop)
{
    struct luminkit_widget_node_v1 *n;
    if (c == 0 || c->nodes == 0 || node_idx < 0 || (uint32_t)node_idx >= c->node_count) return;
    n = (struct luminkit_widget_node_v1 *)&c->nodes[node_idx];
    n->bg_grad_color = grad_color;
    n->bg_grad_dir = grad_dir;
    n->bg_main_stop = main_stop;
    n->bg_grad_stop = grad_stop;
}

static inline int32_t luminkit_canvas_add_draw(struct luminkit_widget_canvas_v1 *c,
                                             int8_t parent_index,
                                             uint16_t node_id,
                                             int32_t w,
                                             int32_t h)
{
    struct luminkit_widget_node_v1 *n = 0;
    int32_t idx;
    if (c == 0 || c->draw_cmds == 0) return -1;
    idx = luminkit_canvas_alloc_node(c, LUMINKIT_WNODE_DRAW, parent_index, node_id, &n);
    if (idx < 0) return -1;
    n->w = w;
    n->h = h;
    n->draw_start = (uint16_t)c->draw_cmd_count;
    n->draw_count = 0u;
    return idx;
}

static inline struct luminkit_draw_cmd_v1 *luminkit_draw_alloc_cmd(
    struct luminkit_widget_canvas_v1 *c,
    int32_t draw_node_idx,
    uint8_t op)
{
    struct luminkit_widget_node_v1 *n;
    struct luminkit_draw_cmd_v1 *cmd;
    if (c == 0 || c->nodes == 0 || c->draw_cmds == 0 ||
        draw_node_idx < 0 || (uint32_t)draw_node_idx >= c->node_count ||
        c->draw_cmd_count >= LUMINKIT_WIDGET_MAX_DRAW_CMDS) {
        return 0;
    }
    n = (struct luminkit_widget_node_v1 *)&c->nodes[draw_node_idx];
    if (n->type != LUMINKIT_WNODE_DRAW ||
        (uint32_t)n->draw_start + (uint32_t)n->draw_count != c->draw_cmd_count) {
        return 0;
    }
    cmd = (struct luminkit_draw_cmd_v1 *)&c->draw_cmds[c->draw_cmd_count++];
    luminkit_dsl_zero(cmd, sizeof(*cmd));
    cmd->op = op;
    n->draw_count++;
    return cmd;
}

static inline int32_t luminkit_draw_add_grad_rect(struct luminkit_widget_canvas_v1 *c,
                                                  int32_t draw_node_idx,
                                                  int16_t x, int16_t y,
                                                  int16_t w, int16_t h,
                                                  uint8_t radius,
                                                  uint8_t grad_dir,
                                                  uint32_t color0, uint8_t opa0,
                                                  uint32_t color1, uint8_t opa1)
{
    struct luminkit_draw_cmd_v1 *cmd =
        luminkit_draw_alloc_cmd(c, draw_node_idx, LUMINKIT_DRAW_GRAD_RECT);
    if (cmd == 0) return -1;
    cmd->pts[0] = x; cmd->pts[1] = y; cmd->pts[2] = w; cmd->pts[3] = h;
    cmd->radius = radius;
    cmd->param = grad_dir;
    cmd->color0 = color0; cmd->opa0 = opa0;
    cmd->color1 = color1; cmd->opa1 = opa1;
    return 0;
}

static inline int32_t luminkit_draw_add_radial_glow(struct luminkit_widget_canvas_v1 *c,
                                                    int32_t draw_node_idx,
                                                    int16_t cx, int16_t cy, int16_t r,
                                                    uint32_t color0, uint8_t opa0,
                                                    uint32_t color1, uint8_t opa1,
                                                    uint8_t flags)
{
    struct luminkit_draw_cmd_v1 *cmd =
        luminkit_draw_alloc_cmd(c, draw_node_idx, LUMINKIT_DRAW_RADIAL_GLOW);
    if (cmd == 0) return -1;
    cmd->flags = flags;
    cmd->pts[0] = cx; cmd->pts[1] = cy; cmd->pts[2] = r;
    cmd->color0 = color0; cmd->opa0 = opa0;
    cmd->color1 = color1; cmd->opa1 = opa1;
    return 0;
}

static inline int32_t luminkit_draw_add_line(struct luminkit_widget_canvas_v1 *c,
                                             int32_t draw_node_idx,
                                             int16_t x0, int16_t y0,
                                             int16_t x1, int16_t y1,
                                             uint8_t stroke_width,
                                             uint32_t color0, uint32_t color1,
                                             int16_t dash_len, int16_t dash_gap,
                                             uint8_t flags)
{
    struct luminkit_draw_cmd_v1 *cmd =
        luminkit_draw_alloc_cmd(c, draw_node_idx, LUMINKIT_DRAW_LINE);
    if (cmd == 0) return -1;
    cmd->flags = flags | LUMINKIT_DRAW_FLAG_ROUND_CAP;
    cmd->stroke_width = stroke_width;
    cmd->opa0 = 255u; cmd->opa1 = 255u;
    cmd->color0 = color0; cmd->color1 = color1;
    cmd->pts[0] = x0; cmd->pts[1] = y0;
    cmd->pts[2] = x1; cmd->pts[3] = y1;
    cmd->pts[4] = dash_len; cmd->pts[5] = dash_gap;
    return 0;
}

static inline int32_t luminkit_draw_add_polyline(struct luminkit_widget_canvas_v1 *c,
                                                 int32_t draw_node_idx,
                                                 const int16_t *xy_pairs,
                                                 uint8_t point_count,
                                                 uint8_t stroke_width,
                                                 uint32_t color0, uint32_t color1,
                                                 uint32_t area_color, uint8_t area_opa,
                                                 uint8_t flags)
{
    struct luminkit_draw_cmd_v1 *cmd;
    uint8_t i;
    if (xy_pairs == 0 || point_count < 2u || point_count > 8u) return -1;
    cmd = luminkit_draw_alloc_cmd(c, draw_node_idx, LUMINKIT_DRAW_POLYLINE);
    if (cmd == 0) return -1;
    cmd->flags = flags;
    cmd->stroke_width = stroke_width;
    cmd->opa0 = 255u;
    cmd->opa1 = area_opa;
    cmd->count = point_count;
    cmd->color0 = color0;
    cmd->color1 = color1;
    cmd->color2 = area_color;
    for (i = 0u; i < (uint8_t)(point_count * 2u); i++) {
        cmd->pts[i] = xy_pairs[i];
    }
    return 0;
}

static inline int32_t luminkit_draw_add_arc(struct luminkit_widget_canvas_v1 *c,
                                            int32_t draw_node_idx,
                                            int16_t cx, int16_t cy, int16_t radius,
                                            int16_t start_deg, int16_t sweep_deg,
                                            int16_t track_sweep_deg,
                                            uint8_t stroke_width,
                                            uint32_t color0, uint32_t color1,
                                            uint32_t track_color, uint8_t track_opa,
                                            uint8_t flags)
{
    struct luminkit_draw_cmd_v1 *cmd =
        luminkit_draw_alloc_cmd(c, draw_node_idx, LUMINKIT_DRAW_ARC);
    if (cmd == 0) return -1;
    cmd->flags = flags;
    cmd->stroke_width = stroke_width;
    cmd->opa0 = 255u; cmd->opa1 = 255u;
    cmd->param = track_opa;
    cmd->color0 = color0; cmd->color1 = color1; cmd->color2 = track_color;
    cmd->pts[0] = cx; cmd->pts[1] = cy; cmd->pts[2] = radius;
    cmd->pts[3] = start_deg; cmd->pts[4] = sweep_deg; cmd->pts[5] = track_sweep_deg;
    return 0;
}

static inline int32_t luminkit_draw_add_bars(struct luminkit_widget_canvas_v1 *c,
                                             int32_t draw_node_idx,
                                             int16_t x, int16_t y, int16_t w, int16_t h,
                                             const int16_t *vals, uint8_t bar_count,
                                             uint8_t gap_px, uint8_t radius,
                                             uint32_t color0, uint32_t color1,
                                             uint8_t flags)
{
    struct luminkit_draw_cmd_v1 *cmd;
    uint8_t i;
    if (vals == 0 || bar_count == 0u || bar_count > 8u) return -1;
    cmd = luminkit_draw_alloc_cmd(c, draw_node_idx, LUMINKIT_DRAW_BARS);
    if (cmd == 0) return -1;
    cmd->flags = flags;
    cmd->radius = radius;
    cmd->opa0 = 255u; cmd->opa1 = 255u;
    cmd->count = bar_count;
    cmd->param = gap_px;
    cmd->color0 = color0; cmd->color1 = color1;
    cmd->pts[0] = x; cmd->pts[1] = y; cmd->pts[2] = w; cmd->pts[3] = h;
    for (i = 0u; i < bar_count; i++) {
        cmd->pts[4u + i] = vals[i];
    }
    return 0;
}

static inline int32_t luminkit_draw_add_circle(struct luminkit_widget_canvas_v1 *c,
                                               int32_t draw_node_idx,
                                               int16_t cx, int16_t cy, int16_t r,
                                               uint8_t stroke_width,
                                               uint32_t color0, uint8_t opa0,
                                               uint8_t flags)
{
    struct luminkit_draw_cmd_v1 *cmd =
        luminkit_draw_alloc_cmd(c, draw_node_idx, LUMINKIT_DRAW_CIRCLE);
    if (cmd == 0) return -1;
    cmd->flags = flags;
    cmd->stroke_width = stroke_width;
    cmd->opa0 = opa0;
    cmd->color0 = color0;
    cmd->pts[0] = cx; cmd->pts[1] = cy; cmd->pts[2] = r;
    return 0;
}

/* -------------------------------------------------------------------------- */
/* Targeted Patch Builders                                                    */
/* -------------------------------------------------------------------------- */

static inline void luminkit_patch_init(struct luminkit_widget_patch_v1 *p,
                                       struct luminkit_widget_node_patch_v1 *storage)
{
    if (p == 0) return;
    luminkit_dsl_zero(p, sizeof(*p));
    p->magic = LUMINKIT_MAGIC_WIDGET_PATCH;
    p->struct_size = (uint32_t)sizeof(*p);
    p->patches = storage;
}

static inline struct luminkit_widget_node_patch_v1 *luminkit_patch_alloc(
    struct luminkit_widget_patch_v1 *p,
    uint16_t node_id)
{
    struct luminkit_widget_node_patch_v1 *item;
    if (p == 0 || p->patches == 0 || p->patch_count >= LUMINKIT_WIDGET_MAX_NODES || node_id == 0u) {
        return 0;
    }
    item = (struct luminkit_widget_node_patch_v1 *)&p->patches[p->patch_count++];
    luminkit_dsl_zero(item, sizeof(*item));
    item->node_id = node_id;
    return item;
}

static inline int32_t luminkit_patch_add_text(struct luminkit_widget_patch_v1 *p,
                                              uint16_t node_id,
                                              const char *text)
{
    struct luminkit_widget_node_patch_v1 *item = luminkit_patch_alloc(p, node_id);
    if (item == 0) return -1;
    item->mask = LUMINKIT_WPATCH_TEXT;
    luminkit_dsl_copy_text(item->text, sizeof(item->text), text);
    return (int32_t)(p->patch_count - 1u);
}

static inline int32_t luminkit_patch_add_bar(struct luminkit_widget_patch_v1 *p,
                                             uint16_t node_id,
                                             int32_t cur_val)
{
    struct luminkit_widget_node_patch_v1 *item = luminkit_patch_alloc(p, node_id);
    if (item == 0) return -1;
    item->mask = LUMINKIT_WPATCH_BAR_VALUE;
    item->value_cur = cur_val;
    return (int32_t)(p->patch_count - 1u);
}

static inline int32_t luminkit_patch_add_colors(struct luminkit_widget_patch_v1 *p,
                                                uint16_t node_id,
                                                uint32_t bg_color,
                                                uint8_t bg_opa,
                                                uint32_t fg_color,
                                                uint8_t fg_opa)
{
    struct luminkit_widget_node_patch_v1 *item = luminkit_patch_alloc(p, node_id);
    if (item == 0) return -1;
    item->mask = LUMINKIT_WPATCH_BG_COLOR | LUMINKIT_WPATCH_FG_COLOR;
    item->bg_color = bg_color;
    item->bg_opa = bg_opa;
    item->fg_color = fg_color;
    item->fg_opa = fg_opa;
    return (int32_t)(p->patch_count - 1u);
}

static inline int32_t luminkit_patch_add_hidden(struct luminkit_widget_patch_v1 *p,
                                                uint16_t node_id,
                                                uint8_t hidden)
{
    struct luminkit_widget_node_patch_v1 *item = luminkit_patch_alloc(p, node_id);
    if (item == 0) return -1;
    item->mask = LUMINKIT_WPATCH_HIDDEN;
    item->hidden_val = hidden ? 1u : 0u;
    return (int32_t)(p->patch_count - 1u);
}

static inline int32_t luminkit_patch_add_geometry(struct luminkit_widget_patch_v1 *p,
                                                  uint16_t node_id,
                                                  uint8_t align,
                                                  int32_t x,
                                                  int32_t y,
                                                  int32_t w,
                                                  int32_t h)
{
    struct luminkit_widget_node_patch_v1 *item = luminkit_patch_alloc(p, node_id);
    if (item == 0) return -1;
    item->mask = LUMINKIT_WPATCH_GEOMETRY;
    item->align = align;
    item->x = x;
    item->y = y;
    item->w = w;
    item->h = h;
    return (int32_t)(p->patch_count - 1u);
}

static inline int32_t luminkit_patch_add_scale(struct luminkit_widget_patch_v1 *p,
                                               uint16_t node_id,
                                               uint16_t scale_x,
                                               uint16_t scale_y)
{
    struct luminkit_widget_node_patch_v1 *item = luminkit_patch_alloc(p, node_id);
    if (item == 0) return -1;
    item->mask = LUMINKIT_WPATCH_SCALE;
    item->scale_x = scale_x;
    item->scale_y = scale_y;
    return (int32_t)(p->patch_count - 1u);
}

#ifdef __cplusplus
}
#endif

#endif /* LUMINKIT_WIDGET_DSL_H */
