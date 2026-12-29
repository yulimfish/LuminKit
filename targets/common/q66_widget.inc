/*
 * targets/common/q66_widget.inc
 *
 * Shared Band 11 (q66, 212x520) native One-Widget-Per-Page engine injected
 * into `com.xiaomi.miwear.home`'s circular `lvx_tileview` (`s_home_tileview`).
 * Included after `q66_quick_tile.inc` by exact-target adapters (4.100.211
 * and 4.100.230) after defining:
 *   - Q66_HOME_TV_ADDR (exact SRAM pointer slot for s_home_tileview)
 *
 * Design invariants:
 *   - Band 11 natively displays ONE 212x520 full-screen widget per page inside
 *     `s_home_tileview` (`pages[0]` = Watchface, `pages[1..N]` = LuminKit widgets,
 *     followed by stock widgets and `pages[page_count - 1]` = Control Center).
 *   - Page-table reconciliation (`q66_tv_reconcile_pages`) only runs while
 *     `active_idx == 0` and tileview flag `(+0x8d & 1) != 0`, using only
 *     allowlisted LVGL/heap entry points.
 *   - Materialized LVGL sliding-window slots clean up cleanly on `on_destroy`
 *     (hiding objects before `FW_LV_OBJECT_DELETE` and freeing heap draw bufs).
 */
#if !defined(Q66_HOME_TV_ADDR)
#error "q66_widget.inc requires Q66_HOME_TV_ADDR"
#endif

#include "luminkit_widget_layout.h"
#include "luminkit_widget_draw.h"

#define Q66_TV_LV_PCT_100      ((int32_t)0x20000064u)
#define Q66_TV_FLAG_SCROLLABLE UINT32_C(16)
#define Q66_TV_MAX_RIGHT_SLOTS 16

#define Q66_LV_ALIGN_TOP_LEFT  UINT32_C(1)
#define Q66_TEXT_ALIGN_LEFT    UINT32_C(1)
#define Q66_STYLE_PAD_TOP      UINT32_C(16)
#define Q66_STYLE_PAD_BOTTOM   UINT32_C(17)
#define Q66_STYLE_PAD_LEFT     UINT32_C(18)
#define Q66_STYLE_PAD_RIGHT    UINT32_C(19)
#define Q66_STYLE_BG_GRAD_DIR  UINT32_C(32)
#define Q66_STYLE_BG_MAIN_STOP UINT32_C(33)
#define Q66_STYLE_BG_GRAD_STOP UINT32_C(34)
#define Q66_STYLE_BG_GRAD_COL  UINT32_C(35)
#define Q66_STYLE_BORDER_COLOR UINT32_C(49)
#define Q66_STYLE_BORDER_OPA   UINT32_C(50)
#define Q66_STYLE_TEXT_OPA     UINT32_C(89)
#define Q66_LV_PART_INDICATOR  UINT32_C(0x20000)

#define Q66_COLOR_WIDGET_BG    UINT32_C(0x00131C28)
#define Q66_COLOR_WIDGET_BG2   UINT32_C(0x00080C12)
#define Q66_COLOR_WIDGET_SUB   UINT32_C(0x00A8B3C5)
#define Q66_COLOR_WIDGET_VAL   UINT32_C(0x007FB3FF)
#define Q66_COLOR_ACCENT_CARD  UINT32_C(0x00277AF7)
#define Q66_COLOR_ACCENT_MET   UINT32_C(0x0018B87A)
#define Q66_COLOR_ACCENT_LIST  UINT32_C(0x00E68A00)
#define Q66_COLOR_ACCENT_CUST  UINT32_C(0x009B59B6)

struct q66_tv_page_desc {
    void (*on_create)(void *page_obj, void *user_data);
    void (*on_destroy)(void *page_obj, void *user_data);
    void (*on_active)(void *page_obj, void *user_data, int32_t active);
    void (*on_unused)(void *page_obj, void *user_data);
    void (*on_free)(void *page_handle, void *user_data);
    void *user_data;
    void *page_obj;
    uint32_t state;
};

struct q66_lv_image_dsc_v9 {
    uint32_t header_word0;
    uint16_t w;
    uint16_t h;
    uint16_t stride;
    uint16_t reserved_2;
    uint32_t data_size;
    const uint8_t *data;
    const void *reserved;
};

struct q66_widget_entry {
    uint8_t used;
    uint8_t has_icon;
    uint8_t has_action;
    uint8_t reserved;
    int32_t widget_id;
    uint32_t size_class;
    uint32_t layout_kind;
    uint32_t flags;
    char title[LUMINKIT_TITLE_MAX];
    char subtitle[LUMINKIT_SUBTITLE_MAX];
    char icon_path[LUMINKIT_PATH_MAX];
    char payload_text[LUMINKIT_PAYLOAD_MAX + 1u];
};

struct q66_page_slot {
    struct q66_tv_page_desc *desc;
    void *page_obj;
    void *lk_root;
    int32_t bound_widget_id;
    uint32_t bound_slot_idx;
    uint8_t last_hidden;
    uint8_t reserved[3];
    void *card_obj;
    void *accent_obj;
    void *img_obj;
    void *title_obj;
    void *sub_obj;
    void *val_obj;
    void *node_objs[LUMINKIT_WIDGET_MAX_NODES];
    void *node_sub_objs[LUMINKIT_WIDGET_MAX_NODES];
    void *draw_raw[LUMINKIT_WIDGET_MAX_NODES];
    uint32_t draw_raw_bytes[LUMINKIT_WIDGET_MAX_NODES];
};

static struct {
    uint8_t active;
    uint8_t struct_dirty;
    uint8_t visual_dirty;
    uint8_t reserved;
    void *mounted_tv;
    uint32_t page_desc_cnt;
    void *pending_free[64];
    uint32_t pending_free_cnt;
    struct q66_page_slot pages[LUMINKIT_MAX_WIDGETS];
    struct q66_widget_entry widgets[LUMINKIT_MAX_WIDGETS];
} s_q66_w;

static void q66_style_set_sel(void *obj, uint32_t prop, uint32_t val, uint32_t sel)
{
    ((void (*)(void *, uint32_t, uint32_t, uint32_t))(uintptr_t)
         FW_UI_STYLE_SET)(obj, prop, val, sel);
}

static void q66_widget_copy_payload(char *dst, uint32_t cap,
                                    const void *payload, uint32_t len)
{
    const uint8_t *src = (const uint8_t *)payload;
    uint32_t out = 0u;
    uint32_t i;

    if (dst == 0 || cap == 0u) return;
    dst[0] = '\0';
    if (src == 0 || len == 0u || src[0] == 0u) return;

    for (i = 0u; i < len && out + 1u < cap; i++) {
        uint8_t ch = src[i];
        if (ch == 0u) break;
        if (ch < 0x20u && ch != '\n' && ch != '\t') continue;
        dst[out++] = (ch == '\t') ? ' ' : (char)ch;
    }
    dst[out] = '\0';
}

static uint32_t q66_widget_accent_color(uint32_t layout_kind)
{
    switch (layout_kind) {
    case LUMINKIT_WIDGET_LAYOUT_METRIC: return Q66_COLOR_ACCENT_MET;
    case LUMINKIT_WIDGET_LAYOUT_LIST:   return Q66_COLOR_ACCENT_LIST;
    case LUMINKIT_WIDGET_LAYOUT_CUSTOM: return Q66_COLOR_ACCENT_CUST;
    default:                            return Q66_COLOR_ACCENT_CARD;
    }
}

static int32_t q66_widget_card_height(uint32_t size_class)
{
    switch (size_class) {
    case LUMINKIT_WIDGET_SIZE_COMPACT: return 104;
    case LUMINKIT_WIDGET_SIZE_LARGE:   return 196;
    default:                           return 144;
    }
}

static void q66_widget_push_free(void *raw)
{
    if (raw == 0) return;
    if (s_q66_w.pending_free_cnt < 64u) {
        s_q66_w.pending_free[s_q66_w.pending_free_cnt++] = raw;
    } else {
        ((void (*)(void *))(uintptr_t)CANOPUS_SUP_HEAP_FREE)(raw);
    }
}

static void q66_flush_pending_frees(void)
{
    typedef void (*heap_free_fn)(void *);
    uint32_t i;
    for (i = 0u; i < s_q66_w.pending_free_cnt; i++) {
        if (s_q66_w.pending_free[i] != 0) {
            ((heap_free_fn)(uintptr_t)CANOPUS_SUP_HEAP_FREE)(s_q66_w.pending_free[i]);
            s_q66_w.pending_free[i] = 0;
        }
    }
    s_q66_w.pending_free_cnt = 0u;
}

static void q66_page_free_draw_bufs(struct q66_page_slot *ps)
{
    typedef void (*heap_free_fn)(void *);
    uint32_t j;
    if (ps == 0) return;
    for (j = 0u; j < LUMINKIT_WIDGET_MAX_NODES; j++) {
        if (ps->draw_raw[j] != 0) {
            ((heap_free_fn)(uintptr_t)CANOPUS_SUP_HEAP_FREE)(ps->draw_raw[j]);
            ps->draw_raw[j] = 0;
            ps->draw_raw_bytes[j] = 0u;
        }
    }
}

static void q66_page_clear_refs(struct q66_page_slot *ps)
{
    uint32_t j;
    if (ps == 0) return;
    ps->lk_root = 0;
    ps->bound_widget_id = 0;
    ps->bound_slot_idx = 0u;
    ps->last_hidden = 0u;
    ps->card_obj = 0;
    ps->accent_obj = 0;
    ps->img_obj = 0;
    ps->title_obj = 0;
    ps->sub_obj = 0;
    ps->val_obj = 0;
    for (j = 0u; j < LUMINKIT_WIDGET_MAX_NODES; j++) {
        ps->node_objs[j] = 0;
        ps->node_sub_objs[j] = 0;
    }
}

static void q66_apply_bg_grad_sel(void *obj,
                                  uint32_t grad_color,
                                  uint8_t grad_dir,
                                  uint8_t main_stop,
                                  uint8_t grad_stop,
                                  uint32_t sel)
{
    if (obj == 0) return;
    if (grad_dir == LUMINKIT_WGRAD_VER || grad_dir == LUMINKIT_WGRAD_HOR) {
        q66_style_set_sel(obj, Q66_STYLE_BG_GRAD_DIR, grad_dir, sel);
        q66_style_set_sel(obj, Q66_STYLE_BG_GRAD_COL, grad_color, sel);
        q66_style_set_sel(obj, Q66_STYLE_BG_MAIN_STOP, main_stop, sel);
        q66_style_set_sel(obj, Q66_STYLE_BG_GRAD_STOP, grad_stop > 0u ? grad_stop : 255u, sel);
    } else {
        q66_style_set_sel(obj, Q66_STYLE_BG_GRAD_DIR, 0u, sel);
    }
}

static uintptr_t q66_font_style_ptr(uint8_t font_size)
{
    if (font_size >= LUMINKIT_WFONT_MEDIUM) {
        return (uintptr_t)FW_STYLE_MISANS_MEDIUM_28;
    }
    return (uintptr_t)FW_STYLE_MISANS_MEDIUM_24;
}

static uint32_t q66_text_align_val(uint8_t text_align)
{
    switch (text_align) {
    case LUMINKIT_WTALIGN_CENTER: return Q66_TEXT_ALIGN_CENTER;
    case LUMINKIT_WTALIGN_RIGHT:  return 3u;
    default:                      return Q66_TEXT_ALIGN_LEFT;
    }
}

static int q66_canvas_is_full_page(const struct luminkit_widget_canvas_v1 *cv)
{
    if (cv == 0) return 1;
    if ((cv->flags & LUMINKIT_WCANVAS_FLAG_FULL_PAGE) != 0u) return 1;
    if (cv->height == 0 || cv->height == LUMINKIT_WCOORD_AUTO || cv->height >= 440) {
        return 1;
    }
    return 0;
}

static void q66_apply_node_visual(void *obj,
                                  void *sub_obj,
                                  void *parent,
                                  int32_t nx,
                                  int32_t ny,
                                  const struct luminkit_widget_node_v1 *n)
{
    uint32_t n_opa;
    if (obj == 0 || n == 0) return;

    if ((n->flags & LUMINKIT_WNODE_FLAG_HIDDEN) != 0u) {
        q66_add_flag(obj, Q66_LV_FLAG_HIDDEN);
    } else {
        q66_clear_flag(obj, Q66_LV_FLAG_HIDDEN);
    }

    n_opa = (n->opa == 0u) ? 255u : (uint32_t)n->opa;
    q66_style_set(obj, Q66_STYLE_OPA, n_opa);

    if (n->border_width > 0u) {
        q66_style_set(obj, Q66_STYLE_BORDER_WIDTH, n->border_width);
        q66_style_set(obj, Q66_STYLE_BORDER_COLOR, n->border_color);
        q66_style_set(obj, Q66_STYLE_BORDER_OPA, n->border_opa > 0u ? n->border_opa : 255u);
    } else {
        q66_style_set(obj, Q66_STYLE_BORDER_WIDTH, 0u);
    }

    switch (n->type) {
    case LUMINKIT_WNODE_BOX:
        q66_style_set(obj, Q66_STYLE_BG_COLOR, n->bg_color);
        q66_style_set(obj, Q66_STYLE_BG_OPA, n->bg_opa);
        q66_style_set(obj, Q66_STYLE_RADIUS, n->radius);
        q66_apply_bg_grad_sel(obj, n->bg_grad_color, n->bg_grad_dir,
                              n->bg_main_stop, n->bg_grad_stop, 0u);
        break;
    case LUMINKIT_WNODE_LABEL:
        ((void (*)(void *, const char *))(uintptr_t)FW_LV_LABEL_SET_TEXT)(obj, n->text);
        q66_style_set(obj, Q66_STYLE_TEXT_COLOR, n->fg_color);
        q66_style_set(obj, Q66_STYLE_TEXT_OPA, n->fg_opa > 0u ? n->fg_opa : 255u);
        q66_style_set(obj, Q66_STYLE_TEXT_ALIGN, q66_text_align_val(n->text_align));
        if (n->bg_opa > 0u) {
            q66_style_set(obj, Q66_STYLE_BG_COLOR, n->bg_color);
            q66_style_set(obj, Q66_STYLE_BG_OPA, n->bg_opa);
            q66_style_set(obj, Q66_STYLE_RADIUS, n->radius);
        }
        break;
    case LUMINKIT_WNODE_IMAGE:
        if (n->text[0] != '\0') {
            ((void (*)(void *, const void *))(uintptr_t)FW_LV_IMAGE_SET_SRC)(obj, n->text);
        }
        if (n->scale_x > 0u || n->scale_y > 0u) {
            int32_t sx = (n->scale_x > 0u) ? (int32_t)n->scale_x : 256;
            int32_t sy = (n->scale_y > 0u) ? (int32_t)n->scale_y : 256;
            ((void (*)(void *, int32_t, int32_t))(uintptr_t)FW_UI_IMAGE_SCALE)(obj, sx, sy);
        }
        break;
    case LUMINKIT_WNODE_BAR: {
        int32_t bmax = (n->value_max == n->value_min && n->value_min == 0) ? 100 : n->value_max;
        ((void (*)(void *, int32_t, int32_t))(uintptr_t)FW_LV_BAR_SET_RANGE)(
            obj, n->value_min, bmax);
        ((void (*)(void *, int32_t, uint32_t))(uintptr_t)FW_LV_BAR_SET_VALUE)(
            obj, n->value_cur, 0u);
        q66_style_set_sel(obj, Q66_STYLE_BG_COLOR, n->bg_color, 0u);
        q66_style_set_sel(obj, Q66_STYLE_BG_OPA, n->bg_opa > 0u ? n->bg_opa : 255u, 0u);
        q66_style_set_sel(obj, Q66_STYLE_RADIUS, n->radius, 0u);
        q66_style_set_sel(obj, Q66_STYLE_BG_COLOR, n->fg_color, Q66_LV_PART_INDICATOR);
        q66_style_set_sel(obj, Q66_STYLE_BG_OPA, n->fg_opa > 0u ? n->fg_opa : 255u,
                          Q66_LV_PART_INDICATOR);
        q66_style_set_sel(obj, Q66_STYLE_RADIUS, n->radius, Q66_LV_PART_INDICATOR);
        q66_apply_bg_grad_sel(obj, n->bg_grad_color, n->bg_grad_dir,
                              n->bg_main_stop, n->bg_grad_stop, Q66_LV_PART_INDICATOR);
        break;
    }
    case LUMINKIT_WNODE_BUTTON:
        q66_style_set(obj, Q66_STYLE_BG_COLOR, n->bg_color);
        q66_style_set(obj, Q66_STYLE_BG_OPA, n->bg_opa > 0u ? n->bg_opa : 255u);
        q66_style_set(obj, Q66_STYLE_RADIUS, n->radius);
        q66_apply_bg_grad_sel(obj, n->bg_grad_color, n->bg_grad_dir,
                              n->bg_main_stop, n->bg_grad_stop, 0u);
        if (sub_obj != 0) {
            ((void (*)(void *, const char *))(uintptr_t)FW_LV_LABEL_SET_TEXT)(
                sub_obj, n->text);
            q66_style_set(sub_obj, Q66_STYLE_TEXT_COLOR, n->fg_color);
            q66_style_set(sub_obj, Q66_STYLE_TEXT_OPA, n->fg_opa > 0u ? n->fg_opa : 255u);
            q66_style_set(sub_obj, Q66_STYLE_TEXT_ALIGN, q66_text_align_val(n->text_align));
        }
        break;
    case LUMINKIT_WNODE_DRAW:
        break;
    default:
        break;
    }
    if (parent != 0) {
        q66_align_to(obj, parent, Q66_LV_ALIGN_TOP_LEFT, nx, ny);
    }
}

static struct q66_lv_image_dsc_v9 s_q66_dsc_ring[128];
static uint32_t s_q66_dsc_seq = 0u;

static void q66_render_draw_node(struct q66_page_slot *ps,
                                 const struct q66_widget_entry *e,
                                 uint32_t j,
                                 void *nobj,
                                 int32_t nw,
                                 int32_t nh,
                                 const struct luminkit_widget_node_v1 *n)
{
    typedef void *(*heap_malloc_fn)(size_t);
    typedef void (*heap_free_fn)(void *);
    uint32_t cmd_total = 0u;
    const struct luminkit_draw_cmd_v1 *cmds;
    int32_t cw = (nw > 212) ? 212 : nw;
    int32_t ch = (nh > 260) ? 260 : nh;
    uint32_t stride;
    uint32_t data_size;
    void *new_raw = 0;
    void *old_raw = 0;
    uint8_t *pixels;
    struct q66_lv_image_dsc_v9 *dsc;

    if (ps == 0 || e == 0 || nobj == 0 || n == 0 || cw <= 0 || ch <= 0) return;
    cmds = luminkit_core_widget_get_draw_cmds(e->widget_id, &cmd_total);
    if (cmds == 0 || (uint32_t)n->draw_start + (uint32_t)n->draw_count > cmd_total) {
        return;
    }

    stride = (((uint32_t)cw * 4u) + 63u) & ~UINT32_C(63);
    data_size = stride * (uint32_t)ch;
    if (data_size == 0u || data_size > 220u * 1024u) return;

    if (ps->draw_raw[j] != 0 && ps->draw_raw_bytes[j] >= data_size + 64u) {
        new_raw = ps->draw_raw[j];
    } else {
        new_raw = ((heap_malloc_fn)(uintptr_t)CANOPUS_SUP_HEAP_MALLOC)(data_size + 64u);
        if (new_raw == 0) return;
        old_raw = ps->draw_raw[j];
        ps->draw_raw[j] = new_raw;
        ps->draw_raw_bytes[j] = data_size + 64u;
    }

    pixels = (uint8_t *)(((uintptr_t)new_raw + 63u) & ~(uintptr_t)63u);
    luminkit_widget_draw_render((uint32_t *)pixels, cw, ch, (int32_t)(stride / 4u),
                                cmds + n->draw_start, n->draw_count);
    (void)((int (*)(void))(uintptr_t)B11_CACHE_D_CLEAN)();

    dsc = &s_q66_dsc_ring[s_q66_dsc_seq & 127u];
    s_q66_dsc_seq++;
    dsc->header_word0 = UINT32_C(0x00001019); /* magic=25, cf=16 ARGB8888 */
    dsc->w = (uint16_t)cw;
    dsc->h = (uint16_t)ch;
    dsc->stride = (uint16_t)stride;
    dsc->reserved_2 = 0u;
    dsc->data_size = data_size;
    dsc->data = pixels;
    dsc->reserved = 0;

    ((void (*)(void *, const void *))(uintptr_t)FW_LV_IMAGE_SET_SRC)(nobj, dsc);
    if (old_raw != 0) {
        ((heap_free_fn)(uintptr_t)CANOPUS_SUP_HEAP_FREE)(old_raw);
    }
}

static void q66_page_apply_visual(struct q66_page_slot *ps)
{
    const struct q66_widget_entry *e;
    const struct luminkit_widget_canvas_v1 *canvas;
    const struct luminkit_widget_node_v1 *nodes = 0;
    uint32_t ncount = 0u;

    if (ps == 0 || ps->card_obj == 0 || ps->bound_widget_id <= 0) return;
    if (ps->bound_slot_idx >= LUMINKIT_MAX_WIDGETS) return;
    e = &s_q66_w.widgets[ps->bound_slot_idx];
    if (!e->used || e->widget_id != ps->bound_widget_id) return;

    canvas = luminkit_core_widget_get_canvas(e->widget_id, &nodes, &ncount);
    if (canvas != 0) {
        struct luminkit_resolved_canvas resolved;
        int is_full = q66_canvas_is_full_page(canvas);
        int32_t dw = is_full ? 212 : 196;
        int32_t dh = is_full ? 520 : q66_widget_card_height(e->size_class);
        uint32_t j;
        luminkit_widget_layout_solve(canvas, nodes, ncount, dw, dh, &resolved);
        for (j = 0u; j < ncount && j < LUMINKIT_WIDGET_MAX_NODES; j++) {
            void *nobj = ps->node_objs[j];
            void *parent;
            if (nobj == 0) continue;
            parent = (nodes[j].parent_index >= 0 && (uint32_t)nodes[j].parent_index < j &&
                      ps->node_objs[nodes[j].parent_index] != 0)
                ? ps->node_objs[nodes[j].parent_index]
                : ps->card_obj;
            q66_set_size(nobj, resolved.nodes[j].w, resolved.nodes[j].h);
            q66_apply_node_visual(nobj, ps->node_sub_objs[j], parent,
                                  resolved.nodes[j].x, resolved.nodes[j].y, &nodes[j]);
            if (ps->node_sub_objs[j] != 0) {
                q66_set_size(ps->node_sub_objs[j], resolved.nodes[j].w, 30);
                q66_align_to(ps->node_sub_objs[j], nobj, Q66_LV_ALIGN_CENTER, 0, 0);
            }
            if (nodes[j].type == LUMINKIT_WNODE_DRAW) {
                q66_render_draw_node(ps, e, j, nobj, resolved.nodes[j].w, resolved.nodes[j].h,
                                     &nodes[j]);
            }
        }
        ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(ps->card_obj);
        return;
    }

    if (ps->accent_obj != 0) {
        q66_style_set(ps->accent_obj, Q66_STYLE_BG_COLOR,
                      q66_widget_accent_color(e->layout_kind));
    }
    if (ps->title_obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LV_LABEL_SET_TEXT)(
            ps->title_obj, e->title);
    }
    if (ps->sub_obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LV_LABEL_SET_TEXT)(
            ps->sub_obj, e->subtitle);
    }
    if (ps->val_obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LV_LABEL_SET_TEXT)(
            ps->val_obj, e->payload_text);
    }
    if (ps->img_obj != 0 && e->icon_path[0] != '\0') {
        ((void (*)(void *, const void *))(uintptr_t)FW_LV_IMAGE_SET_SRC)(
            ps->img_obj, e->icon_path);
    }
}

static uint32_t q66_count_widgets(void)
{
    uint32_t i;
    uint32_t n = 0u;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_q66_w.widgets[i].used) n++;
    }
    return n;
}

static int32_t q66_nth_active_slot(uint32_t page_idx)
{
    uint32_t i;
    uint32_t seen = 0u;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (!s_q66_w.widgets[i].used) continue;
        if (seen == page_idx) return (int32_t)i;
        seen++;
    }
    return -1;
}

static void q66_widget_sync_visuals_now(void)
{
    uint32_t k;
    for (k = 0u; k < s_q66_w.page_desc_cnt; k++) {
        struct q66_page_slot *ps = &s_q66_w.pages[k];
        if (ps->page_obj != 0 && ps->lk_root != 0) {
            q66_page_apply_visual(ps);
        }
    }
    if (!s_q66_w.struct_dirty) {
        s_q66_w.visual_dirty = 0u;
    }
}

static void q66_unmount_page_slot(uint32_t page_idx)
{
    struct q66_page_slot *ps;
    if (page_idx >= LUMINKIT_MAX_WIDGETS) return;
    ps = &s_q66_w.pages[page_idx];
    if (ps->lk_root != 0 && ps->page_obj != 0) {
        void *root = ps->lk_root;
        q66_page_clear_refs(ps);
        q66_obj_delete(root);
        ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(ps->page_obj);
    } else {
        q66_page_clear_refs(ps);
    }
    q66_page_free_draw_bufs(ps);
}

static void q66_on_widget_event(void *event)
{
    uint32_t code;
    void *ud;
    uint32_t packed;
    uint32_t slot_idx;
    uint32_t tag;
    int32_t widget_id;
    uint32_t action_code;

    if (!s_q66_w.active || event == 0) return;
    code = (uint32_t)(*(const uint16_t *)((const uint8_t *)event + 8u)) & 0x7FFFu;
    ud = *(void *const *)((const uint8_t *)event + 12u);
    packed = (uint32_t)(uintptr_t)ud;
    slot_idx = (packed >> 8) - 1u;
    tag = packed & 0xFFu;
    if (slot_idx >= LUMINKIT_MAX_WIDGETS || !s_q66_w.widgets[slot_idx].used) return;
    widget_id = s_q66_w.widgets[slot_idx].widget_id;
    if (widget_id <= 0) return;

    if (code != Q66_LV_EVT_SHORT_CLICKED && code != Q66_LV_EVT_LONG_PRESSED) return;

    action_code = (code == Q66_LV_EVT_LONG_PRESSED)
        ? LUMINKIT_WIDGET_ACTION_LONG_PRESS
        : LUMINKIT_WIDGET_ACTION_CLICK;

    if (tag > 0u) {
        const struct luminkit_widget_node_v1 *nodes = 0;
        uint32_t ncount = 0u;
        uint32_t node_idx = tag - 1u;
        if (luminkit_core_widget_get_canvas(widget_id, &nodes, &ncount) != 0 &&
            node_idx < ncount) {
            if (code == Q66_LV_EVT_LONG_PRESSED && nodes[node_idx].long_press_action != 0u) {
                action_code = nodes[node_idx].long_press_action;
            } else if (code == Q66_LV_EVT_SHORT_CLICKED && nodes[node_idx].click_action != 0u) {
                action_code = nodes[node_idx].click_action;
            }
        }
    }

    (void)luminkit_core_dispatch_widget_action(widget_id, action_code);
    q66_widget_sync_visuals_now();
}

static void q66_mount_custom_nodes(struct q66_page_slot *ps,
                                   uint32_t slot_idx,
                                   const struct q66_widget_entry *e,
                                   void *card,
                                   const struct luminkit_widget_node_v1 *nodes,
                                   uint32_t ncount,
                                   const struct luminkit_resolved_canvas *resolved)
{
    uint32_t j;
    for (j = 0u; j < ncount && j < LUMINKIT_WIDGET_MAX_NODES; j++) {
        const struct luminkit_widget_node_v1 *n = &nodes[j];
        void *parent = (n->parent_index >= 0 && (uint32_t)n->parent_index < j &&
                        ps->node_objs[n->parent_index] != 0)
            ? ps->node_objs[n->parent_index]
            : card;
        void *nobj = 0;
        void *sub = 0;

        switch (n->type) {
        case LUMINKIT_WNODE_BOX:
            nobj = ((void *(*)(void *))(uintptr_t)FW_LV_OBJECT_CREATE)(parent);
            if (nobj != 0) {
                ((void (*)(void *))(uintptr_t)FW_LV_OBJECT_REMOVE_STYLES)(nobj);
                q66_clear_flag(nobj, Q66_LV_FLAG_SCROLLABLE);
                q66_style_set(nobj, Q66_STYLE_CLIP_CORNER,
                              (n->flags & LUMINKIT_WNODE_FLAG_CLIP_CORNER) ? 1u : 0u);
            }
            break;
        case LUMINKIT_WNODE_LABEL:
            nobj = ((void *(*)(void *))(uintptr_t)FW_LV_LABEL_CREATE)(parent);
            if (nobj != 0) {
                ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                     FW_LVX_STYLE_APPLY)(nobj,
                                         (const void *)q66_font_style_ptr(n->font_size),
                                         255u, 0u);
                ((void (*)(void *, uint32_t))(uintptr_t)FW_LV_LABEL_LONG_MODE)(nobj, 0u);
            }
            break;
        case LUMINKIT_WNODE_IMAGE:
        case LUMINKIT_WNODE_DRAW:
            nobj = ((void *(*)(void *))(uintptr_t)FW_LV_IMAGE_CREATE)(parent);
            if (nobj != 0) {
                q66_clear_flag(nobj, Q66_LV_FLAG_CLICKABLE);
            }
            break;
        case LUMINKIT_WNODE_BAR:
            nobj = ((void *(*)(void *))(uintptr_t)FW_LV_BAR_CREATE)(parent);
            if (nobj != 0) {
                q66_clear_flag(nobj, Q66_LV_FLAG_CLICKABLE);
            }
            break;
        case LUMINKIT_WNODE_BUTTON:
            nobj = ((void *(*)(void *))(uintptr_t)FW_LV_OBJECT_CREATE)(parent);
            if (nobj != 0) {
                ((void (*)(void *))(uintptr_t)FW_LV_OBJECT_REMOVE_STYLES)(nobj);
                q66_clear_flag(nobj, Q66_LV_FLAG_SCROLLABLE);
                q66_set_size(nobj, resolved->nodes[j].w, resolved->nodes[j].h);
                q66_style_set(nobj, Q66_STYLE_CLIP_CORNER, 1u);
                sub = ((void *(*)(void *))(uintptr_t)FW_LV_LABEL_CREATE)(nobj);
                if (sub != 0) {
                    ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                         FW_LVX_STYLE_APPLY)(sub,
                                             (const void *)q66_font_style_ptr(n->font_size),
                                             255u, 0u);
                    ((void (*)(void *, uint32_t))(uintptr_t)FW_LV_LABEL_LONG_MODE)(sub, 0u);
                    q66_clear_flag(sub, Q66_LV_FLAG_CLICKABLE);
                    q66_style_set(sub, Q66_STYLE_OPA, 255u);
                    q66_set_size(sub, resolved->nodes[j].w, 30);
                    q66_align_to(sub, nobj, Q66_LV_ALIGN_CENTER, 0, 0);
                }
            }
            break;
        default:
            break;
        }

        if (nobj == 0) continue;

        q66_set_size(nobj, resolved->nodes[j].w, resolved->nodes[j].h);
        if (n->type == LUMINKIT_WNODE_BUTTON ||
            (n->flags & LUMINKIT_WNODE_FLAG_CLICKABLE) != 0u) {
            void *ud = (void *)(uintptr_t)(((slot_idx + 1u) << 8) | ((j + 1u) & 0xFFu));
            q66_add_flag(nobj, Q66_LV_FLAG_CLICKABLE);
            q66_add_event(nobj, q66_on_widget_event, Q66_LV_EVT_SHORT_CLICKED, ud);
            q66_add_event(nobj, q66_on_widget_event, Q66_LV_EVT_LONG_PRESSED, ud);
        }

        ps->node_objs[j] = nobj;
        ps->node_sub_objs[j] = sub;
        q66_apply_node_visual(nobj, sub, parent,
                              resolved->nodes[j].x, resolved->nodes[j].y, n);
        if (n->type == LUMINKIT_WNODE_DRAW) {
            q66_render_draw_node(ps, e, j, nobj, resolved->nodes[j].w, resolved->nodes[j].h, n);
        }
    }
}

static void q66_mount_page_slot(uint32_t page_idx)
{
    struct q66_page_slot *ps;
    int32_t slot_raw;
    uint32_t slot_idx;
    const struct q66_widget_entry *e;
    const struct luminkit_widget_canvas_v1 *cv;
    const struct luminkit_widget_node_v1 *nodes = 0;
    uint32_t ncnt = 0u;
    void *page_obj;
    void *root;
    void *card;
    void *card_ud;

    if (page_idx >= LUMINKIT_MAX_WIDGETS) return;
    ps = &s_q66_w.pages[page_idx];
    page_obj = ps->page_obj;
    if (page_obj == 0) return;

    slot_raw = q66_nth_active_slot(page_idx);
    if (slot_raw < 0 || !luminkit_core_widget_enabled()) return;
    slot_idx = (uint32_t)slot_raw;
    e = &s_q66_w.widgets[slot_idx];

    root = ((void *(*)(void *))(uintptr_t)FW_LV_OBJECT_CREATE)(page_obj);
    if (root == 0) return;

    ((void (*)(void *))(uintptr_t)FW_LV_OBJECT_REMOVE_STYLES)(root);
    q66_clear_flag(root, Q66_LV_FLAG_SCROLLABLE);
    q66_clear_flag(root, Q66_LV_FLAG_CLICKABLE);
    q66_set_size(root, 212, 520);
    q66_align_to(root, page_obj, Q66_LV_ALIGN_TOP_LEFT, 0, 0);
    q66_style_set(root, Q66_STYLE_BG_COLOR, UINT32_C(0x00000000));
    q66_style_set(root, Q66_STYLE_BG_OPA, 255u);
    q66_style_set(root, Q66_STYLE_BORDER_WIDTH, 0u);
    if (!luminkit_core_widget_enabled()) {
        q66_add_flag(root, Q66_LV_FLAG_HIDDEN);
        ps->last_hidden = 1u;
    } else {
        ps->last_hidden = 0u;
    }

    ps->lk_root = root;
    ps->bound_widget_id = e->widget_id;
    ps->bound_slot_idx = slot_idx;
    card_ud = (void *)(uintptr_t)((slot_idx + 1u) << 8);

    cv = luminkit_core_widget_get_canvas(e->widget_id, &nodes, &ncnt);
    if (cv != 0) {
        struct luminkit_resolved_canvas resolved;
        int is_full = q66_canvas_is_full_page(cv);
        int32_t dw = is_full ? 212 : 196;
        int32_t dh = is_full ? 520 : q66_widget_card_height(e->size_class);
        int32_t cx;
        int32_t cy;

        luminkit_widget_layout_solve(cv, nodes, ncnt, dw, dh, &resolved);
        cx = (212 - resolved.card_w) / 2;
        cy = is_full ? 0 : ((520 - resolved.card_h) / 2);

        card = ((void *(*)(void *))(uintptr_t)FW_LV_OBJECT_CREATE)(root);
        if (card == 0) return;

        ((void (*)(void *))(uintptr_t)FW_LV_OBJECT_REMOVE_STYLES)(card);
        q66_clear_flag(card, Q66_LV_FLAG_SCROLLABLE);
        q66_set_size(card, resolved.card_w, resolved.card_h);
        q66_align_to(card, root, Q66_LV_ALIGN_TOP_LEFT, cx, cy);

        if ((e->flags & LUMINKIT_WIDGET_FLAG_INTERACTIVE) != 0u || e->has_action != 0u) {
            q66_add_flag(card, Q66_LV_FLAG_CLICKABLE);
            q66_add_event(card, q66_on_widget_event, Q66_LV_EVT_SHORT_CLICKED, card_ud);
            q66_add_event(card, q66_on_widget_event, Q66_LV_EVT_LONG_PRESSED, card_ud);
        }

        ps->card_obj = card;
        q66_style_set(card, Q66_STYLE_BG_COLOR, cv->bg_color);
        q66_style_set(card, Q66_STYLE_BG_OPA, cv->bg_opa);
        q66_apply_bg_grad_sel(card, cv->bg_grad_color, cv->bg_grad_dir,
                              cv->bg_main_stop, cv->bg_grad_stop, 0u);
        q66_style_set(card, Q66_STYLE_RADIUS, is_full ? 0u : cv->radius);
        q66_style_set(card, Q66_STYLE_CLIP_CORNER,
                      (cv->flags & LUMINKIT_WCANVAS_FLAG_NO_CLIP) ? 0u : 1u);
        if (cv->border_width > 0u) {
            q66_style_set(card, Q66_STYLE_BORDER_WIDTH, cv->border_width);
            q66_style_set(card, Q66_STYLE_BORDER_COLOR, cv->border_color);
            q66_style_set(card, Q66_STYLE_BORDER_OPA,
                          cv->border_opa > 0u ? cv->border_opa : 255u);
        } else {
            q66_style_set(card, Q66_STYLE_BORDER_WIDTH, 0u);
        }
        q66_mount_custom_nodes(ps, slot_idx, e, card, nodes, ncnt, &resolved);
        ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(page_obj);
        return;
    }

    /* Template widget (CARD / METRIC / LIST): native full-screen 212x520 page */
    card = ((void *(*)(void *))(uintptr_t)FW_LV_OBJECT_CREATE)(root);
    if (card == 0) return;

    ((void (*)(void *))(uintptr_t)FW_LV_OBJECT_REMOVE_STYLES)(card);
    q66_clear_flag(card, Q66_LV_FLAG_SCROLLABLE);
    q66_set_size(card, 212, 520);
    q66_align_to(card, root, Q66_LV_ALIGN_TOP_LEFT, 0, 0);
    q66_style_set(card, Q66_STYLE_BG_COLOR, Q66_COLOR_WIDGET_BG);
    q66_style_set(card, Q66_STYLE_BG_OPA, 255u);
    q66_apply_bg_grad_sel(card, Q66_COLOR_WIDGET_BG2, LUMINKIT_WGRAD_VER, 0u, 255u, 0u);
    q66_style_set(card, Q66_STYLE_RADIUS, 0u);
    q66_style_set(card, Q66_STYLE_BORDER_WIDTH, 0u);

    if ((e->flags & LUMINKIT_WIDGET_FLAG_INTERACTIVE) != 0u || e->has_action != 0u) {
        q66_add_flag(card, Q66_LV_FLAG_CLICKABLE);
        q66_add_event(card, q66_on_widget_event, Q66_LV_EVT_SHORT_CLICKED, card_ud);
        q66_add_event(card, q66_on_widget_event, Q66_LV_EVT_LONG_PRESSED, card_ud);
    }
    ps->card_obj = card;

    {
        void *accent = ((void *(*)(void *))(uintptr_t)FW_LV_OBJECT_CREATE)(card);
        if (accent != 0) {
            ((void (*)(void *))(uintptr_t)FW_LV_OBJECT_REMOVE_STYLES)(accent);
            q66_clear_flag(accent, Q66_LV_FLAG_SCROLLABLE);
            q66_clear_flag(accent, Q66_LV_FLAG_CLICKABLE);
            q66_set_size(accent, 64, 8);
            q66_align_to(accent, card, Q66_LV_ALIGN_TOP_MID, 0, 48);
            q66_style_set(accent, Q66_STYLE_RADIUS, 4u);
            q66_style_set(accent, Q66_STYLE_BG_OPA, 255u);
            q66_style_set(accent, Q66_STYLE_BORDER_WIDTH, 0u);
            ps->accent_obj = accent;
        }
    }

    if (e->has_icon && e->icon_path[0] != '\0') {
        void *img = ((void *(*)(void *))(uintptr_t)FW_LV_IMAGE_CREATE)(card);
        if (img != 0) {
            q66_clear_flag(img, Q66_LV_FLAG_CLICKABLE);
            q66_align_to(img, card, Q66_LV_ALIGN_TOP_MID, 0, 128);
            ps->img_obj = img;
        }
    }

    {
        void *lbl = ((void *(*)(void *))(uintptr_t)FW_LV_LABEL_CREATE)(card);
        if (lbl != 0) {
            ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                 FW_LVX_STYLE_APPLY)(lbl,
                                     (const void *)(uintptr_t)FW_STYLE_MISANS_MEDIUM_28,
                                     255u, 0u);
            ((void (*)(void *, uint32_t))(uintptr_t)FW_LV_LABEL_LONG_MODE)(lbl, 0u);
            q66_clear_flag(lbl, Q66_LV_FLAG_CLICKABLE);
            q66_style_set(lbl, Q66_STYLE_TEXT_COLOR, Q66_COLOR_TEXT_MAIN);
            q66_style_set(lbl, Q66_STYLE_TEXT_ALIGN, Q66_TEXT_ALIGN_CENTER);
            q66_set_size(lbl, 192, 36);
            q66_align_to(lbl, card, Q66_LV_ALIGN_TOP_MID, 0, 88);
            ps->title_obj = lbl;
        }
    }

    {
        void *val = ((void *(*)(void *))(uintptr_t)FW_LV_LABEL_CREATE)(card);
        if (val != 0) {
            ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                 FW_LVX_STYLE_APPLY)(val,
                                     (const void *)(uintptr_t)FW_STYLE_MISANS_MEDIUM_28,
                                     255u, 0u);
            ((void (*)(void *, uint32_t))(uintptr_t)FW_LV_LABEL_LONG_MODE)(val, 0u);
            q66_clear_flag(val, Q66_LV_FLAG_CLICKABLE);
            q66_style_set(val, Q66_STYLE_TEXT_COLOR,
                          e->layout_kind == LUMINKIT_WIDGET_LAYOUT_METRIC
                              ? Q66_COLOR_WIDGET_VAL : Q66_COLOR_TEXT_MAIN);
            q66_style_set(val, Q66_STYLE_TEXT_ALIGN, Q66_TEXT_ALIGN_CENTER);
            q66_set_size(val, 192, 42);
            q66_align_to(val, card, Q66_LV_ALIGN_TOP_MID, 0, 214);
            ps->val_obj = val;
        }
    }

    {
        void *sub = ((void *(*)(void *))(uintptr_t)FW_LV_LABEL_CREATE)(card);
        if (sub != 0) {
            ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                 FW_LVX_STYLE_APPLY)(sub,
                                     (const void *)(uintptr_t)FW_STYLE_MISANS_MEDIUM_24,
                                     255u, 0u);
            ((void (*)(void *, uint32_t))(uintptr_t)FW_LV_LABEL_LONG_MODE)(sub, 0u);
            q66_clear_flag(sub, Q66_LV_FLAG_CLICKABLE);
            q66_style_set(sub, Q66_STYLE_TEXT_COLOR, Q66_COLOR_WIDGET_SUB);
            q66_style_set(sub, Q66_STYLE_TEXT_ALIGN, Q66_TEXT_ALIGN_CENTER);
            q66_set_size(sub, 192, 32);
            q66_align_to(sub, card, Q66_LV_ALIGN_TOP_MID, 0, 290);
            ps->sub_obj = sub;
        }
    }

    q66_page_apply_visual(ps);
    ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(page_obj);
}

static void q66_widget_page_on_create(void *page_obj, void *user_data)
{
    uint32_t page_idx = (uint32_t)(uintptr_t)user_data;
    struct q66_page_slot *ps;
    if (!s_q66_w.active || page_idx >= LUMINKIT_MAX_WIDGETS) return;
    ps = &s_q66_w.pages[page_idx];
    ps->page_obj = page_obj;
    q66_page_clear_refs(ps);
    if (luminkit_core_widget_enabled()) {
        q66_mount_page_slot(page_idx);
    }
}

static void q66_widget_page_on_destroy(void *page_obj, void *user_data)
{
    uint32_t page_idx = (uint32_t)(uintptr_t)user_data;
    struct q66_page_slot *ps;
    uint32_t j;
    if (page_idx >= LUMINKIT_MAX_WIDGETS) return;
    ps = &s_q66_w.pages[page_idx];
    if (ps->page_obj == page_obj) {
        void *root = ps->lk_root;
        q66_page_clear_refs(ps);
        ps->page_obj = 0;
        if (root != 0) {
            q66_obj_delete(root);
        }
        for (j = 0u; j < LUMINKIT_WIDGET_MAX_NODES; j++) {
            if (ps->draw_raw[j] != 0) {
                q66_widget_push_free(ps->draw_raw[j]);
                ps->draw_raw[j] = 0;
                ps->draw_raw_bytes[j] = 0u;
            }
        }
    }
}

static void q66_widget_page_on_active(void *page_obj, void *user_data, int32_t active)
{
    uint32_t page_idx = (uint32_t)(uintptr_t)user_data;
    (void)page_obj;
    if (active && s_q66_w.active && page_idx < s_q66_w.page_desc_cnt) {
        struct q66_page_slot *ps = &s_q66_w.pages[page_idx];
        int32_t expected_slot = q66_nth_active_slot(page_idx);
        int32_t expected_wid = (expected_slot >= 0) ? s_q66_w.widgets[expected_slot].widget_id : 0;
        if (ps->page_obj != 0 && ps->bound_widget_id != expected_wid) {
            q66_unmount_page_slot(page_idx);
            q66_mount_page_slot(page_idx);
        } else if (ps->page_obj != 0 && s_q66_w.visual_dirty) {
            q66_page_apply_visual(ps);
        }
    }
}

static void q66_tv_clean_view_slot(void *view_slot)
{
    uint32_t iter;
    if (view_slot == 0) return;

    for (iter = 0u; iter < 256u; iter++) {
        void *spec = *(void *volatile *)((uintptr_t)view_slot + 0x08u);
        uint16_t cnt;
        void **children;
        if (spec == 0) break;
        cnt = *(volatile uint16_t *)((uintptr_t)spec + 0x30u);
        if (cnt == 0u) break;
        children = *(void **volatile *)spec;
        if (children == 0 || children[0] == 0) break;
        q66_obj_delete(children[0]);
    }

    ((void (*)(void *))(uintptr_t)FW_LV_OBJECT_REMOVE_STYLES)(view_slot);
    q66_clear_flag(view_slot, Q66_TV_FLAG_SCROLLABLE);
    q66_set_size(view_slot, Q66_TV_LV_PCT_100, Q66_TV_LV_PCT_100);
}

static void q66_tv_detach_page(struct q66_tv_page_desc *d)
{
    void *obj;
    if (d == 0 || d->page_obj == 0) return;
    obj = d->page_obj;
    if ((d->state & 1u) != 0u && d->on_active != 0) {
        d->on_active(obj, d->user_data, 0);
        d->state &= ~1u;
    }
    if (d->on_destroy != 0) {
        d->on_destroy(obj, d->user_data);
    }
    *(void *volatile *)((uintptr_t)obj + 0x34u) = 0;
    q66_tv_clean_view_slot(obj);
    d->page_obj = 0;
    d->state = 0u;
}

static void q66_tv_attach_page(struct q66_tv_page_desc *d, void *view_slot)
{
    if (d == 0 || view_slot == 0 || d->on_create == 0) return;
    d->on_create(view_slot, d->user_data);
    d->page_obj = view_slot;
    *(void *volatile *)((uintptr_t)view_slot + 0x34u) = d;
}

static int32_t q66_tv_reconcile_pages(void *tv, uint32_t desired_cnt)
{
    typedef void *(*heap_malloc_fn)(size_t);
    typedef void (*heap_free_fn)(void *);
    struct q66_tv_page_desc **old_pages;
    struct q66_tv_page_desc **new_pages;
    int32_t old_total;
    int32_t view_cnt;
    uint32_t old_lk_cnt = s_q66_w.page_desc_cnt;
    int32_t stock_tail_cnt;
    int32_t new_total;
    uint8_t flags_75;
    int32_t right_slots;
    int32_t n_slots = 0;
    int32_t k;
    uint32_t u;
    void *slots[Q66_TV_MAX_RIGHT_SLOTS];

    if (tv == 0 || desired_cnt > LUMINKIT_MAX_WIDGETS) return 0;
    if (desired_cnt == old_lk_cnt) return 1;

    old_pages = *(struct q66_tv_page_desc **volatile *)((uintptr_t)tv + 0x68u);
    old_total = *(volatile int32_t *)((uintptr_t)tv + 0x70u);
    view_cnt = *(volatile int32_t *)((uintptr_t)tv + 0x78u);
    if (old_pages == 0 || old_total < 2 + (int32_t)old_lk_cnt ||
        view_cnt < 3 || view_cnt > old_total) {
        return 0;
    }

    stock_tail_cnt = old_total - 1 - (int32_t)old_lk_cnt;
    if (stock_tail_cnt < 1) return 0;
    new_total = 1 + (int32_t)desired_cnt + stock_tail_cnt;
    if (new_total < 2) return 0;

    flags_75 = *(volatile uint8_t *)((uintptr_t)tv + 0x75u);
    right_slots = ((flags_75 & 1u) == 0u) ? (view_cnt - 2) : (view_cnt - 1);
    if (right_slots <= 0) return 0;
    if (right_slots > Q66_TV_MAX_RIGHT_SLOTS) right_slots = Q66_TV_MAX_RIGHT_SLOTS;
    if (right_slots >= old_total) right_slots = old_total - 1;
    if (right_slots >= new_total) right_slots = new_total - 1;

    for (k = 1; k <= right_slots; k++) {
        if (old_pages[k] == 0 || old_pages[k]->page_obj == 0) break;
        slots[k - 1] = old_pages[k]->page_obj;
        n_slots++;
    }
    if (n_slots < 1) return 0;

    /* Pre-allocate descriptors and page pointer table before mutating tv */
    for (u = old_lk_cnt; u < desired_cnt; u++) {
        if (s_q66_w.pages[u].desc == 0) {
            struct q66_tv_page_desc *d = (struct q66_tv_page_desc *)
                ((heap_malloc_fn)(uintptr_t)CANOPUS_SUP_HEAP_MALLOC)(sizeof(*d));
            if (d == 0) {
                uint32_t r;
                for (r = old_lk_cnt; r < u; r++) {
                    if (s_q66_w.pages[r].desc != 0) {
                        ((heap_free_fn)(uintptr_t)CANOPUS_SUP_HEAP_FREE)(s_q66_w.pages[r].desc);
                        s_q66_w.pages[r].desc = 0;
                    }
                }
                return 0;
            }
            canopus_memset(d, 0, sizeof(*d));
            d->on_create = q66_widget_page_on_create;
            d->on_destroy = q66_widget_page_on_destroy;
            d->on_active = q66_widget_page_on_active;
            d->user_data = (void *)(uintptr_t)u;
            s_q66_w.pages[u].desc = d;
        }
    }

    new_pages = (struct q66_tv_page_desc **)
        ((heap_malloc_fn)(uintptr_t)CANOPUS_SUP_HEAP_MALLOC)(
            (size_t)new_total * sizeof(*new_pages));
    if (new_pages == 0) {
        for (u = old_lk_cnt; u < desired_cnt; u++) {
            if (s_q66_w.pages[u].desc != 0) {
                ((heap_free_fn)(uintptr_t)CANOPUS_SUP_HEAP_FREE)(s_q66_w.pages[u].desc);
                s_q66_w.pages[u].desc = 0;
            }
        }
        return 0;
    }

    new_pages[0] = old_pages[0];
    for (u = 0u; u < desired_cnt; u++) {
        new_pages[1u + u] = s_q66_w.pages[u].desc;
    }
    for (k = 0; k < stock_tail_cnt; k++) {
        new_pages[1 + (int32_t)desired_cnt + k] = old_pages[1 + (int32_t)old_lk_cnt + k];
    }

    for (k = 1; k <= n_slots; k++) {
        q66_tv_detach_page(old_pages[k]);
    }

    for (u = desired_cnt; u < old_lk_cnt; u++) {
        if (s_q66_w.pages[u].desc != 0) {
            if (s_q66_w.pages[u].desc->page_obj != 0) {
                q66_tv_detach_page(s_q66_w.pages[u].desc);
            }
            q66_page_free_draw_bufs(&s_q66_w.pages[u]);
            q66_page_clear_refs(&s_q66_w.pages[u]);
            s_q66_w.pages[u].page_obj = 0;
            ((heap_free_fn)(uintptr_t)CANOPUS_SUP_HEAP_FREE)(s_q66_w.pages[u].desc);
            s_q66_w.pages[u].desc = 0;
        }
    }

    *(struct q66_tv_page_desc **volatile *)((uintptr_t)tv + 0x68u) = new_pages;
    *(volatile int32_t *)((uintptr_t)tv + 0x70u) = new_total;
    {
        int32_t page_span = *(volatile int32_t *)((uintptr_t)tv + 0x50u);
        if (page_span > 0) {
            *(volatile int32_t *)((uintptr_t)tv + 0x54u) = page_span * new_total;
        }
    }
    ((heap_free_fn)(uintptr_t)CANOPUS_SUP_HEAP_FREE)(old_pages);

    for (k = 1; k <= n_slots; k++) {
        q66_tv_attach_page(new_pages[k], slots[k - 1]);
    }

    s_q66_w.mounted_tv = tv;
    s_q66_w.page_desc_cnt = desired_cnt;
    return 1;
}

static void q66_widget_tick(void)
{
    void *tv;
    uint32_t count;
    uint32_t desired;
    uint32_t k;
    uint8_t enabled;

    if (!s_q66_w.active) return;

    tv = *(void *volatile *)(uintptr_t)Q66_HOME_TV_ADDR;
    if (tv == 0) {
        if (s_q66_w.mounted_tv != 0 || s_q66_w.page_desc_cnt != 0u) {
            for (k = 0u; k < LUMINKIT_MAX_WIDGETS; k++) {
                q66_page_clear_refs(&s_q66_w.pages[k]);
                q66_page_free_draw_bufs(&s_q66_w.pages[k]);
                s_q66_w.pages[k].page_obj = 0;
                s_q66_w.pages[k].desc = 0;
            }
            s_q66_w.mounted_tv = 0;
            s_q66_w.page_desc_cnt = 0u;
            s_q66_w.struct_dirty = 1u;
        }
        q66_flush_pending_frees();
        return;
    }

    if (s_q66_w.mounted_tv != 0 && tv != s_q66_w.mounted_tv) {
        for (k = 0u; k < LUMINKIT_MAX_WIDGETS; k++) {
            q66_page_clear_refs(&s_q66_w.pages[k]);
            q66_page_free_draw_bufs(&s_q66_w.pages[k]);
            s_q66_w.pages[k].page_obj = 0;
            s_q66_w.pages[k].desc = 0;
        }
        s_q66_w.mounted_tv = 0;
        s_q66_w.page_desc_cnt = 0u;
        s_q66_w.struct_dirty = 1u;
    }

    count = q66_count_widgets();
    enabled = luminkit_core_widget_enabled() ? 1u : 0u;
    desired = enabled ? count : 0u;

    if (desired != s_q66_w.page_desc_cnt) {
        uint8_t tv_flags = *(volatile uint8_t *)((uintptr_t)tv + 0x8du);
        int32_t active_idx = *(volatile int32_t *)((uintptr_t)tv + 0x64u);
        if ((tv_flags & 1u) != 0u && active_idx == 0) {
            (void)q66_tv_reconcile_pages(tv, desired);
        }
    }

    for (k = 0u; k < s_q66_w.page_desc_cnt; k++) {
        struct q66_page_slot *ps = &s_q66_w.pages[k];
        int32_t exp_slot;
        int32_t exp_wid;
        uint8_t should_hide;

        if (ps->page_obj == 0) continue;

        exp_slot = q66_nth_active_slot(k);
        exp_wid = (exp_slot >= 0 && enabled) ? s_q66_w.widgets[exp_slot].widget_id : 0;

        if (s_q66_w.struct_dirty || ps->bound_widget_id != exp_wid) {
            q66_unmount_page_slot(k);
            if (exp_wid > 0) {
                q66_mount_page_slot(k);
            }
        } else if (ps->lk_root == 0 && exp_wid > 0) {
            q66_mount_page_slot(k);
        } else if (s_q66_w.visual_dirty) {
            q66_page_apply_visual(ps);
        }

        if (ps->lk_root != 0) {
            should_hide = enabled ? 0u : 1u;
            if (should_hide != ps->last_hidden) {
                if (should_hide) {
                    q66_add_flag(ps->lk_root, Q66_LV_FLAG_HIDDEN);
                } else {
                    q66_clear_flag(ps->lk_root, Q66_LV_FLAG_HIDDEN);
                }
                ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(ps->page_obj);
                ps->last_hidden = should_hide;
            }
        }
    }

    s_q66_w.struct_dirty = 0u;
    s_q66_w.visual_dirty = 0u;
    q66_flush_pending_frees();
}

static void q66_widget_on_activate(void)
{
    canopus_memset(&s_q66_w, 0, sizeof(s_q66_w));
    s_q66_w.active = 1u;
}

static void q66_widget_on_deactivate(void)
{
    uint32_t k;
    void *tv = *(void *volatile *)(uintptr_t)Q66_HOME_TV_ADDR;
    s_q66_w.active = 0u;

    for (k = 0u; k < LUMINKIT_MAX_WIDGETS; k++) {
        q66_unmount_page_slot(k);
    }
    if (tv != 0 && s_q66_w.page_desc_cnt > 0u) {
        uint8_t tv_flags = *(volatile uint8_t *)((uintptr_t)tv + 0x8du);
        int32_t active_idx = *(volatile int32_t *)((uintptr_t)tv + 0x64u);
        if ((tv_flags & 1u) != 0u && active_idx == 0) {
            (void)q66_tv_reconcile_pages(tv, 0u);
        }
    }
    for (k = 0u; k < LUMINKIT_MAX_WIDGETS; k++) {
        if (s_q66_w.pages[k].desc != 0) {
            s_q66_w.pages[k].desc->on_create = 0;
            s_q66_w.pages[k].desc->on_destroy = 0;
            s_q66_w.pages[k].desc->on_active = 0;
            s_q66_w.pages[k].desc->on_unused = 0;
            s_q66_w.pages[k].desc->on_free = 0;
        }
        q66_page_free_draw_bufs(&s_q66_w.pages[k]);
    }
    q66_flush_pending_frees();
    canopus_memset(&s_q66_w, 0, sizeof(s_q66_w));
}

static int32_t q66_widget_attach(const struct canopus_context_v1 *ctx,
                                 int32_t widget_id,
                                 const struct luminkit_widget_desc_v1 *desc)
{
    uint32_t i;
    int32_t free_idx = -1;
    struct q66_widget_entry *e;
    (void)ctx;

    if (widget_id <= 0 || desc == 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_q66_w.widgets[i].used && s_q66_w.widgets[i].widget_id == widget_id) {
            return LUMINKIT_ERR_EXIST;
        }
        if (!s_q66_w.widgets[i].used && free_idx < 0) free_idx = (int32_t)i;
    }
    if (free_idx < 0) return LUMINKIT_ERR_NOMEM;

    e = &s_q66_w.widgets[free_idx];
    canopus_memset(e, 0, sizeof(*e));
    e->used = 1u;
    e->widget_id = widget_id;
    e->size_class = desc->size_class;
    e->layout_kind = desc->layout_kind;
    e->flags = desc->flags;
    e->has_action = (desc->on_action != 0) ? 1u : 0u;
    (void)luminkit_str_copy(e->title, sizeof(e->title), desc->title);
    (void)luminkit_str_copy(e->subtitle, sizeof(e->subtitle), desc->subtitle);
    (void)luminkit_str_copy(e->icon_path, sizeof(e->icon_path), desc->icon_path);
    q66_widget_copy_payload(e->payload_text, sizeof(e->payload_text),
                            desc->payload, desc->payload_len);
    e->has_icon = (e->icon_path[0] != '\0') ? 1u : 0u;
    s_q66_w.struct_dirty = 1u;
    return LUMINKIT_OK;
}

static int32_t q66_widget_refresh(const struct canopus_context_v1 *ctx,
                                  int32_t widget_id,
                                  const struct luminkit_widget_update_v1 *upd)
{
    uint32_t i;
    (void)ctx;

    if (widget_id <= 0 || upd == 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        struct q66_widget_entry *e = &s_q66_w.widgets[i];
        if (e->used && e->widget_id == widget_id) {
            uint8_t old_has_icon = e->has_icon;
            uint8_t new_has_icon;

            if (upd->title != 0) {
                (void)luminkit_str_copy(e->title, sizeof(e->title), upd->title);
            }
            if (upd->subtitle != 0) {
                (void)luminkit_str_copy(e->subtitle, sizeof(e->subtitle), upd->subtitle);
            }
            if (upd->icon_path != 0) {
                (void)luminkit_str_copy(e->icon_path, sizeof(e->icon_path), upd->icon_path);
            }
            if (upd->payload != 0) {
                q66_widget_copy_payload(e->payload_text, sizeof(e->payload_text),
                                        upd->payload, upd->payload_len);
            }
            new_has_icon = (e->icon_path[0] != '\0') ? 1u : 0u;
            if (new_has_icon != old_has_icon) {
                s_q66_w.struct_dirty = 1u;
            } else {
                s_q66_w.visual_dirty = 1u;
            }
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t q66_widget_detach(const struct canopus_context_v1 *ctx,
                                 int32_t widget_id)
{
    uint32_t i;
    (void)ctx;

    if (widget_id <= 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_q66_w.widgets[i].used && s_q66_w.widgets[i].widget_id == widget_id) {
            canopus_memset(&s_q66_w.widgets[i], 0, sizeof(s_q66_w.widgets[i]));
            s_q66_w.struct_dirty = 1u;
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t q66_widget_canvas_sync(const struct canopus_context_v1 *ctx,
                                      int32_t widget_id,
                                      uint8_t structural_change)
{
    uint32_t i;
    (void)ctx;

    if (widget_id <= 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_q66_w.widgets[i].used && s_q66_w.widgets[i].widget_id == widget_id) {
            if (structural_change) {
                s_q66_w.struct_dirty = 1u;
            } else {
                s_q66_w.visual_dirty = 1u;
            }
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}
