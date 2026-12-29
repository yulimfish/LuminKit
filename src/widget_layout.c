/*
 * src/widget_layout.c — Portable free-form widget canvas validation,
 * coordinate resolution, container layout solver, and 2-column deck packer.
 */
#include "luminkit_widget_layout.h"

static int32_t clamp_i32(int32_t v, int32_t lo, int32_t hi)
{
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static int valid_cstr(const char *s, uint32_t max_len)
{
    uint32_t i;
    if (s == 0) return 0;
    for (i = 0u; i < max_len; i++) {
        if (s[i] == '\0') return 1;
    }
    return 0;
}

static int32_t default_auto_height(const struct luminkit_widget_node_v1 *n)
{
    switch (n->type) {
    case LUMINKIT_WNODE_LABEL:
        if (n->font_size == LUMINKIT_WFONT_LARGE) return 38;
        if (n->font_size == LUMINKIT_WFONT_MEDIUM) return 34;
        return 28;
    case LUMINKIT_WNODE_BUTTON:
        return (n->font_size == LUMINKIT_WFONT_LARGE) ? 44 : 38;
    case LUMINKIT_WNODE_BAR:
        return 12;
    case LUMINKIT_WNODE_IMAGE:
    case LUMINKIT_WNODE_BOX:
    default:
        return 40;
    }
}

static int32_t default_abs_width(const struct luminkit_widget_node_v1 *n, int32_t inner_w)
{
    switch (n->type) {
    case LUMINKIT_WNODE_IMAGE:
        return 40;
    case LUMINKIT_WNODE_BUTTON:
        return inner_w < 96 ? inner_w : 96;
    default:
        return inner_w;
    }
}

static int32_t resolve_offset(int32_t spec, int32_t parent_span)
{
    if (spec == LUMINKIT_WCOORD_AUTO) return 0;
    if (LUMINKIT_WCOORD_IS_PCT(spec)) {
        int32_t pct = clamp_i32(LUMINKIT_WCOORD_PCT_VAL(spec), 0, 100);
        return (parent_span * pct) / 100;
    }
    return spec;
}

static int32_t cross_offset(int32_t span, int32_t item, uint8_t cross_align)
{
    if (cross_align == LUMINKIT_WCROSS_CENTER) return (span - item) / 2;
    if (cross_align == LUMINKIT_WCROSS_END) return span - item;
    return 0;
}

static void apply_anchor(uint8_t align,
                         int32_t ix,
                         int32_t iy,
                         int32_t iw,
                         int32_t ih,
                         int32_t cw,
                         int32_t ch,
                         int32_t xo,
                         int32_t yo,
                         int32_t *out_x,
                         int32_t *out_y)
{
    uint8_t a = (align == 0u) ? (uint8_t)LUMINKIT_WALIGN_TOP_LEFT : align;
    int32_t rx = ix;
    int32_t ry = iy;

    switch (a) {
    case LUMINKIT_WALIGN_TOP_MID:
    case LUMINKIT_WALIGN_BOTTOM_MID:
    case LUMINKIT_WALIGN_CENTER:
        rx = ix + (iw - cw) / 2;
        break;
    case LUMINKIT_WALIGN_TOP_RIGHT:
    case LUMINKIT_WALIGN_BOTTOM_RIGHT:
    case LUMINKIT_WALIGN_RIGHT_MID:
        rx = ix + (iw - cw);
        break;
    default:
        rx = ix;
        break;
    }

    switch (a) {
    case LUMINKIT_WALIGN_LEFT_MID:
    case LUMINKIT_WALIGN_RIGHT_MID:
    case LUMINKIT_WALIGN_CENTER:
        ry = iy + (ih - ch) / 2;
        break;
    case LUMINKIT_WALIGN_BOTTOM_LEFT:
    case LUMINKIT_WALIGN_BOTTOM_MID:
    case LUMINKIT_WALIGN_BOTTOM_RIGHT:
        ry = iy + (ih - ch);
        break;
    default:
        ry = iy;
        break;
    }

    *out_x = rx + xo;
    *out_y = ry + yo;
}

int32_t luminkit_widget_canvas_validate(const struct luminkit_widget_canvas_v1 *canvas)
{
    uint32_t i;
    if (canvas == 0) return LUMINKIT_ERR_ARGUMENT;
    if (canvas->magic != LUMINKIT_MAGIC_WIDGET_CANVAS ||
        canvas->struct_size < sizeof(*canvas)) {
        return LUMINKIT_ERR_ABI_MISMATCH;
    }
    if (canvas->layout_mode > LUMINKIT_WLAYOUT_GRID ||
        canvas->cross_align > LUMINKIT_WCROSS_END ||
        canvas->grid_cols > 6u ||
        canvas->bg_grad_dir > LUMINKIT_WGRAD_DIAG_BL_TR ||
        canvas->node_count > LUMINKIT_WIDGET_MAX_NODES ||
        canvas->draw_cmd_count > LUMINKIT_WIDGET_MAX_DRAW_CMDS) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (canvas->node_count > 0u && canvas->nodes == 0) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (canvas->draw_cmd_count > 0u && canvas->draw_cmds == 0) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    for (i = 0u; i < canvas->draw_cmd_count; i++) {
        if (canvas->draw_cmds[i].op < LUMINKIT_DRAW_GRAD_RECT ||
            canvas->draw_cmds[i].op > LUMINKIT_DRAW_CIRCLE) {
            return LUMINKIT_ERR_ARGUMENT;
        }
    }

    for (i = 0u; i < canvas->node_count; i++) {
        const struct luminkit_widget_node_v1 *n = &canvas->nodes[i];
        if (n->type < LUMINKIT_WNODE_BOX || n->type > LUMINKIT_WNODE_DRAW) {
            return LUMINKIT_ERR_ARGUMENT;
        }
        if (n->parent_index < -1) {
            return LUMINKIT_ERR_ARGUMENT;
        }
        if (n->parent_index >= 0) {
            if ((uint32_t)n->parent_index >= i ||
                canvas->nodes[n->parent_index].type != LUMINKIT_WNODE_BOX) {
                return LUMINKIT_ERR_ARGUMENT;
            }
        }
        if (n->align > LUMINKIT_WALIGN_CENTER ||
            n->layout_mode > LUMINKIT_WLAYOUT_GRID ||
            n->cross_align > LUMINKIT_WCROSS_END ||
            n->grid_cols > 6u ||
            n->bg_grad_dir > LUMINKIT_WGRAD_DIAG_BL_TR ||
            n->font_size > LUMINKIT_WFONT_LARGE ||
            n->text_align > LUMINKIT_WTALIGN_RIGHT) {
            return LUMINKIT_ERR_ARGUMENT;
        }
        if (n->type == LUMINKIT_WNODE_DRAW &&
            ((uint32_t)n->draw_start + (uint32_t)n->draw_count > canvas->draw_cmd_count)) {
            return LUMINKIT_ERR_ARGUMENT;
        }
        if (!valid_cstr(n->text, LUMINKIT_WIDGET_NODE_TEXT_MAX)) {
            return LUMINKIT_ERR_ARGUMENT;
        }
    }
    return LUMINKIT_OK;
}

int32_t luminkit_widget_patch_validate(const struct luminkit_widget_patch_v1 *patch)
{
    uint32_t i;
    if (patch == 0) return LUMINKIT_ERR_ARGUMENT;
    if (patch->magic != LUMINKIT_MAGIC_WIDGET_PATCH ||
        patch->struct_size < sizeof(*patch)) {
        return LUMINKIT_ERR_ABI_MISMATCH;
    }
    if (patch->patch_count == 0u ||
        patch->patch_count > LUMINKIT_WIDGET_MAX_NODES ||
        patch->patches == 0) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    for (i = 0u; i < patch->patch_count; i++) {
        const struct luminkit_widget_node_patch_v1 *p = &patch->patches[i];
        if (p->node_id == 0u || p->mask == 0u) {
            return LUMINKIT_ERR_ARGUMENT;
        }
        if ((p->mask & LUMINKIT_WPATCH_TEXT) != 0u &&
            !valid_cstr(p->text, LUMINKIT_WIDGET_NODE_TEXT_MAX)) {
            return LUMINKIT_ERR_ARGUMENT;
        }
        if ((p->mask & LUMINKIT_WPATCH_GEOMETRY) != 0u &&
            p->align > LUMINKIT_WALIGN_CENTER) {
            return LUMINKIT_ERR_ARGUMENT;
        }
    }
    return LUMINKIT_OK;
}

int32_t luminkit_widget_resolve_coord(int32_t spec,
                                      int32_t parent_span,
                                      int32_t fallback)
{
    if (spec == LUMINKIT_WCOORD_AUTO) return fallback;
    if (LUMINKIT_WCOORD_IS_PCT(spec)) {
        int32_t pct = clamp_i32(LUMINKIT_WCOORD_PCT_VAL(spec), 0, 100);
        return (parent_span * pct) / 100;
    }
    return spec;
}

static void solve_container(int32_t parent_idx,
                            int32_t pw,
                            int32_t ph,
                            uint8_t pad_top,
                            uint8_t pad_bottom,
                            uint8_t pad_left,
                            uint8_t pad_right,
                            uint8_t layout_mode,
                            uint8_t cross_align,
                            uint8_t gap,
                            uint8_t row_gap,
                            uint8_t grid_cols,
                            const struct luminkit_widget_node_v1 *nodes,
                            uint32_t node_count,
                            struct luminkit_resolved_node *out_nodes)
{
    int32_t ix = (int32_t)pad_left;
    int32_t iy = (int32_t)pad_top;
    int32_t iw = pw - (int32_t)pad_left - (int32_t)pad_right;
    int32_t ih = ph - (int32_t)pad_top - (int32_t)pad_bottom;
    int32_t auto_row_w = 0;
    int32_t grid_cell_w = 0;
    int32_t cols = 1;
    int32_t cur_x;
    int32_t cur_y;
    uint32_t vis_count = 0u;
    uint32_t i;

    if (iw < 1) iw = 1;
    if (ih < 1) ih = 1;

    if (layout_mode == LUMINKIT_WLAYOUT_ROW) {
        uint32_t auto_cnt = 0u;
        int32_t fixed_sum = 0;
        for (i = 0u; i < node_count; i++) {
            if ((int32_t)nodes[i].parent_index != parent_idx) continue;
            if ((nodes[i].flags & LUMINKIT_WNODE_FLAG_HIDDEN) != 0u) continue;
            vis_count++;
            if (nodes[i].w == LUMINKIT_WCOORD_AUTO) {
                auto_cnt++;
            } else {
                int32_t rw = luminkit_widget_resolve_coord(nodes[i].w, iw, 40);
                if (rw < 0) rw = 0;
                fixed_sum += rw;
            }
        }
        if (auto_cnt > 0u) {
            int32_t gaps = (vis_count > 1u) ? ((int32_t)(vis_count - 1u) * (int32_t)gap) : 0;
            int32_t avail = iw - fixed_sum - gaps;
            auto_row_w = (avail > (int32_t)auto_cnt) ? (avail / (int32_t)auto_cnt) : 1;
        }
    } else if (layout_mode == LUMINKIT_WLAYOUT_GRID) {
        cols = (grid_cols >= 1u && grid_cols <= 6u) ? (int32_t)grid_cols : 2;
        grid_cell_w = iw - (cols - 1) * (int32_t)gap;
        grid_cell_w = (grid_cell_w > cols) ? (grid_cell_w / cols) : 1;
    }

    cur_x = ix;
    cur_y = iy;

    if (layout_mode == LUMINKIT_WLAYOUT_GRID) {
        /* Place visible items row-by-row so each row uses its own max item height. */
        uint32_t vis_indices[LUMINKIT_WIDGET_MAX_NODES];
        uint32_t vtot = 0u;
        uint32_t rstart;
        for (i = 0u; i < node_count; i++) {
            if ((int32_t)nodes[i].parent_index != parent_idx) continue;
            if ((nodes[i].flags & LUMINKIT_WNODE_FLAG_HIDDEN) != 0u) {
                int32_t dh = default_auto_height(&nodes[i]);
                int32_t cw = luminkit_widget_resolve_coord(nodes[i].w, grid_cell_w, grid_cell_w);
                int32_t ch = luminkit_widget_resolve_coord(nodes[i].h, ih, dh);
                out_nodes[i].w = cw < 0 ? 0 : cw;
                out_nodes[i].h = ch < 0 ? 0 : ch;
                out_nodes[i].x = ix + resolve_offset(nodes[i].x, iw);
                out_nodes[i].y = iy + resolve_offset(nodes[i].y, ih);
                continue;
            }
            vis_indices[vtot++] = i;
        }
        for (rstart = 0u; rstart < vtot; rstart += (uint32_t)cols) {
            int32_t row_h = 0;
            int32_t c;
            int32_t eff_row_gap = (row_gap > 0u) ? (int32_t)row_gap : (int32_t)gap;
            for (c = 0; c < cols && (rstart + (uint32_t)c) < vtot; c++) {
                uint32_t ni = vis_indices[rstart + (uint32_t)c];
                int32_t dh = default_auto_height(&nodes[ni]);
                int32_t cw = luminkit_widget_resolve_coord(nodes[ni].w, grid_cell_w, grid_cell_w);
                int32_t ch = luminkit_widget_resolve_coord(nodes[ni].h, ih, dh);
                if (cw < 0) cw = 0;
                if (ch < 0) ch = 0;
                out_nodes[ni].w = cw;
                out_nodes[ni].h = ch;
                out_nodes[ni].x = ix + c * (grid_cell_w + (int32_t)gap) +
                                  cross_offset(grid_cell_w, cw, cross_align);
                out_nodes[ni].y = cur_y;
                if (ch > row_h) row_h = ch;
            }
            cur_y += row_h + eff_row_gap;
        }
        return;
    }

    for (i = 0u; i < node_count; i++) {
        const struct luminkit_widget_node_v1 *n = &nodes[i];
        int32_t cw;
        int32_t ch;
        int32_t xo;
        int32_t yo;
        int32_t dh;
        if ((int32_t)n->parent_index != parent_idx) continue;

        dh = default_auto_height(n);
        if (layout_mode == LUMINKIT_WLAYOUT_ROW && n->w == LUMINKIT_WCOORD_AUTO) {
            cw = auto_row_w;
        } else if (layout_mode == LUMINKIT_WLAYOUT_ABSOLUTE) {
            cw = luminkit_widget_resolve_coord(n->w, iw, default_abs_width(n, iw));
        } else {
            cw = luminkit_widget_resolve_coord(n->w, iw, iw);
        }
        ch = luminkit_widget_resolve_coord(n->h, ih, dh);
        if (cw < 0) cw = 0;
        if (ch < 0) ch = 0;
        xo = resolve_offset(n->x, iw);
        yo = resolve_offset(n->y, ih);

        out_nodes[i].w = cw;
        out_nodes[i].h = ch;

        if (layout_mode == LUMINKIT_WLAYOUT_ABSOLUTE) {
            apply_anchor(n->align, ix, iy, iw, ih, cw, ch, xo, yo,
                         &out_nodes[i].x, &out_nodes[i].y);
        } else if ((n->flags & LUMINKIT_WNODE_FLAG_HIDDEN) != 0u) {
            out_nodes[i].x = cur_x + xo;
            out_nodes[i].y = cur_y + yo;
        } else if (layout_mode == LUMINKIT_WLAYOUT_COLUMN) {
            out_nodes[i].x = ix + cross_offset(iw, cw, cross_align) + xo;
            out_nodes[i].y = cur_y + yo;
            cur_y += ch + (int32_t)gap;
        } else { /* LUMINKIT_WLAYOUT_ROW */
            out_nodes[i].x = cur_x + xo;
            out_nodes[i].y = iy + cross_offset(ih, ch, cross_align) + yo;
            cur_x += cw + (int32_t)gap;
        }
    }
}

void luminkit_widget_layout_solve(const struct luminkit_widget_canvas_v1 *canvas,
                                  const struct luminkit_widget_node_v1 *nodes,
                                  uint32_t node_count,
                                  int32_t deck_width,
                                  int32_t default_height,
                                  struct luminkit_resolved_canvas *out)
{
    int32_t cw;
    int32_t ch;
    uint32_t count;
    uint32_t i;

    if (out == 0) return;
    for (i = 0u; i < LUMINKIT_WIDGET_MAX_NODES; i++) {
        out->nodes[i].x = 0;
        out->nodes[i].y = 0;
        out->nodes[i].w = 0;
        out->nodes[i].h = 0;
    }

    if (deck_width < 40) deck_width = 40;
    if (default_height < 40) default_height = 40;

    if (canvas == 0) {
        out->card_w = deck_width;
        out->card_h = default_height;
        return;
    }

    cw = (canvas->width == 0 || canvas->width == LUMINKIT_WCOORD_AUTO)
        ? deck_width
        : luminkit_widget_resolve_coord(canvas->width, deck_width, deck_width);
    ch = (canvas->height == 0 || canvas->height == LUMINKIT_WCOORD_AUTO)
        ? default_height
        : luminkit_widget_resolve_coord(canvas->height, default_height, default_height);

    cw = clamp_i32(cw, 40, deck_width);
    ch = clamp_i32(ch, 40, 420);
    out->card_w = cw;
    out->card_h = ch;

    count = (node_count > LUMINKIT_WIDGET_MAX_NODES) ? LUMINKIT_WIDGET_MAX_NODES : node_count;
    if (count == 0u || nodes == 0) return;

    solve_container(-1, cw, ch,
                    canvas->pad_top, canvas->pad_bottom, canvas->pad_left, canvas->pad_right,
                    canvas->layout_mode, canvas->cross_align, canvas->gap, canvas->row_gap,
                    canvas->grid_cols, nodes, count, out->nodes);

    for (i = 0u; i < count; i++) {
        if (nodes[i].type == LUMINKIT_WNODE_BOX) {
            solve_container((int32_t)i,
                            out->nodes[i].w, out->nodes[i].h,
                            nodes[i].pad_top, nodes[i].pad_bottom,
                            nodes[i].pad_left, nodes[i].pad_right,
                            nodes[i].layout_mode, nodes[i].cross_align,
                            nodes[i].gap, nodes[i].row_gap, nodes[i].grid_cols,
                            nodes, count, out->nodes);
        }
    }
}

void luminkit_widget_deck_pack(const int32_t *card_w,
                               const int32_t *card_h,
                               const uint8_t *inline_flags,
                               const uint8_t *margins,
                               uint32_t count,
                               int32_t deck_width,
                               int32_t default_gap,
                               int32_t *out_x,
                               int32_t *out_y,
                               int32_t *out_total_h)
{
    int32_t cur_y = 0;
    int32_t row_x = 0;
    int32_t row_h = 0;
    uint8_t row_margin = 0u;
    int in_inline_row = 0;
    uint32_t i;

    if (out_total_h != 0) *out_total_h = 0;
    if (count == 0u || card_w == 0 || card_h == 0 || out_x == 0 || out_y == 0) return;

    for (i = 0u; i < count; i++) {
        int32_t w = card_w[i];
        int32_t h = card_h[i];
        uint8_t is_inline = (inline_flags != 0) ? inline_flags[i] : 0u;
        uint8_t m_bot = (margins != 0) ? margins[i] : 0u;
        int32_t row_gap = (row_margin > (uint8_t)default_gap) ? (int32_t)row_margin : default_gap;

        if (in_inline_row && is_inline && row_x + default_gap + w <= deck_width) {
            out_x[i] = row_x + default_gap;
            out_y[i] = cur_y;
            row_x += default_gap + w;
            if (h > row_h) row_h = h;
            if (m_bot > row_margin) row_margin = m_bot;
            continue;
        }

        if (in_inline_row) {
            cur_y += row_h + row_gap;
            in_inline_row = 0;
            row_x = 0;
            row_h = 0;
            row_margin = 0u;
        }

        if (is_inline) {
            out_x[i] = 0;
            out_y[i] = cur_y;
            row_x = w;
            row_h = h;
            row_margin = m_bot;
            in_inline_row = 1;
        } else {
            int32_t gap_bot = (m_bot > (uint8_t)default_gap) ? (int32_t)m_bot : default_gap;
            out_x[i] = (deck_width > w) ? ((deck_width - w) / 2) : 0;
            out_y[i] = cur_y;
            cur_y += h + gap_bot;
        }
    }

    if (in_inline_row) {
        int32_t row_gap = (row_margin > (uint8_t)default_gap) ? (int32_t)row_margin : default_gap;
        cur_y += row_h + row_gap;
    }

    if (out_total_h != 0) {
        *out_total_h = cur_y;
    }
}
