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
