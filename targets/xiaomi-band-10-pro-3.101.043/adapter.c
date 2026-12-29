/*
 * targets/xiaomi-band-10-pro-3.101.043/adapter.c
 *
 * Exact firmware target adapter for Xiaomi Band 10 Pro (p67) 3.101.043.
 * Pinned AP SHA-256: 519307675665e4866d722a8119a98589c397b614ac3294cb87bfc86de45756ec
 * Loader: stock NuttX modlib + CMR1 registration (identity guard enforced in
 * canopus_module_entry.h before descriptor registration).
 *
 * Control Center Quick Tile anchors (recovered from pinned vela_ap.bin):
 *   - 0x2010FE50: lv_obj_t *s_cc_root (vertical flex-column scrollable container
 *                 populated by control_center page_main_create @ 0x0C504C20 and
 *                 cleared by page_main_destroy @ 0x0C504360).
 *   - 0x2010FE6C: uint8_t s_edit_mode (1 while Control Center Edit Mode is active).
 *
 * Design notes:
 *   - LuminKit mounts its own 2-column grid container (`s_lk_grid`) as a direct
 *     child of `s_cc_root` instead of mutating `active_grid_cont` (0x2010FE5C).
 *     This preserves the stock 9-tile child count invariant checked by Edit Mode
 *     (`0x0C504896: cmp r0, #9`) and hides `s_lk_grid` cleanly during Edit Mode.
 *   - All LVGL mutations execute exclusively on the LVGL UI thread via
 *     `ctx->time->timer_create` (with fallback to `FW_LV_TIMER_CREATE` for
 *     headless Supervisor test builds where LVGL is still active).
 */
#include "canopus_memory.h"
#include "canopus_target_config.h"
#include "luminkit_core.h"
#include "luminkit_target.h"

#define P67_043_CC_ROOT_PTR_ADDR       UINT32_C(0x2010FE50)
#define P67_043_CC_EDIT_MODE_ADDR      UINT32_C(0x2010FE6C)
#define P67_043_WIDGET_ROOT_ADDR       UINT32_C(0x201100E0)
#define P67_043_WIDGET_LIST_ADDR       UINT32_C(0x201100DC)

#define P67_LV_SIZE_CONTENT UINT32_C(0x200007D1)
#define P67_LV_FLAG_HIDDEN     UINT32_C(1)
#define P67_LV_FLAG_CLICKABLE  UINT32_C(2)
#define P67_LV_FLAG_SCROLLABLE UINT32_C(16)

#define P67_LV_ALIGN_TOP_LEFT  UINT32_C(1)
#define P67_LV_ALIGN_CENTER    UINT32_C(9)
#define P67_TEXT_ALIGN_LEFT    UINT32_C(1)

#define P67_LV_EVT_SHORT_CLICKED UINT32_C(4)
#define P67_LV_EVT_LONG_PRESSED  FW_UI_EVENT_LONG_PRESSED
#define P67_LV_EVT_DELETE        FW_UI_FONT_EVENT_DELETE

/* LVGL 9 local style property IDs (verified in target firmware + canopus_ui_host.c). */
#define P67_STYLE_RADIUS       FW_UI_STYLE_RADIUS /* 12 */
#define P67_STYLE_PAD_TOP      UINT32_C(16)
#define P67_STYLE_PAD_BOTTOM   UINT32_C(17)
#define P67_STYLE_PAD_LEFT     UINT32_C(18)
#define P67_STYLE_PAD_RIGHT    UINT32_C(19)
#define P67_STYLE_BG_COLOR     UINT32_C(28)
#define P67_STYLE_BG_OPA       UINT32_C(29)
#define P67_STYLE_CLIP_CORNER  FW_UI_STYLE_CLIP_CORNER /* 45 */
#define P67_STYLE_BORDER_WIDTH UINT32_C(48)
#define P67_STYLE_TEXT_COLOR   UINT32_C(76)
#define P67_STYLE_TEXT_ALIGN   UINT32_C(94)
#define P67_STYLE_OPA          FW_UI_STYLE_OPA /* 95 */

#define P67_TEXT_ALIGN_CENTER  UINT32_C(2)

#define P67_COLOR_INACTIVE     UINT32_C(0x00222222)
#define P67_COLOR_ACTIVE       UINT32_C(0x00277AF7)
#define P67_COLOR_BUSY         UINT32_C(0x00E68A00)
#define P67_COLOR_UNAVAILABLE  UINT32_C(0x001A1A1A)
#define P67_COLOR_TEXT_MAIN    UINT32_C(0x00FFFFFF)
#define P67_COLOR_TEXT_SUB     UINT32_C(0x00C8D6E5)
#define P67_COLOR_TEXT_DIM     UINT32_C(0x00888888)
#define P67_COLOR_WIDGET_BG    UINT32_C(0x00262626)
#define P67_COLOR_WIDGET_SUB   UINT32_C(0x00A8B3C5)
#define P67_COLOR_WIDGET_VAL   UINT32_C(0x007FB3FF)
#define P67_COLOR_ACCENT_CARD  UINT32_C(0x00277AF7)
#define P67_COLOR_ACCENT_MET   UINT32_C(0x0018B87A)
#define P67_COLOR_ACCENT_LIST  UINT32_C(0x00E68A00)
#define P67_COLOR_ACCENT_CUST  UINT32_C(0x009B59B6)

struct p67_tile_entry {
    uint8_t used;
    uint8_t has_icon;
    int32_t tile_id;
    uint32_t tile_kind;
    uint32_t state;
    char label[LUMINKIT_TITLE_MAX];
    char subtitle[LUMINKIT_SUBTITLE_MAX];
    char icon_active[LUMINKIT_PATH_MAX];
    char icon_inactive[LUMINKIT_PATH_MAX];
    void *btn_obj;
    void *img_obj;
    void *label_obj;
    void *sub_obj;
};

static struct {
    uint8_t active;
    uint8_t struct_dirty;
    uint8_t visual_dirty;
    uint8_t last_hidden;
    int32_t canopus_timer_id;
    void *fw_lv_timer;
    void *mounted_cc_root;
    void *lk_grid;
    struct p67_tile_entry tiles[LUMINKIT_MAX_TILES];
} s_p67_cc;

struct p67_widget_entry {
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
    void *card_obj;
    void *accent_obj;
    void *img_obj;
    void *title_obj;
    void *sub_obj;
    void *val_obj;
};

static struct {
    uint8_t active;
    uint8_t struct_dirty;
    uint8_t visual_dirty;
    uint8_t last_hidden;
    void *mounted_list;
    void *lk_deck;
    struct p67_widget_entry widgets[LUMINKIT_MAX_WIDGETS];
} s_p67_w;

static void p67_style_set(void *obj, uint32_t prop, uint32_t val)
{
    ((void (*)(void *, uint32_t, uint32_t, uint32_t))(uintptr_t)
         FW_LV_OBJECT_SET_LOCAL_STYLE_PROP)(obj, prop, val, 0u);
}

static void p67_set_size(void *obj, int32_t w, int32_t h)
{
    ((void (*)(void *, int32_t, int32_t))(uintptr_t)FW_LVX_OBJECT_SET_SIZE)(obj, w, h);
}

static void p67_align(void *obj, uint32_t align, int32_t x, int32_t y)
{
    ((void (*)(void *, uint32_t, int32_t, int32_t))(uintptr_t)FW_LVX_OBJECT_ALIGN)(
        obj, align, x, y);
}

static void p67_add_flag(void *obj, uint32_t flag)
{
    ((void (*)(void *, uint32_t))(uintptr_t)FW_LVX_OBJECT_ADD_FLAG)(obj, flag);
}

static void p67_clear_flag(void *obj, uint32_t flag)
{
    ((void (*)(void *, uint32_t))(uintptr_t)FW_LVX_OBJECT_CLEAR_FLAG)(obj, flag);
}

static void p67_obj_delete(void *obj)
{
    ((void (*)(void *))(uintptr_t)FW_LVX_OBJECT_DELETE)(obj);
}

static void p67_add_event(void *obj, void (*cb)(void *), uint32_t code, void *user_data)
{
    ((void (*)(void *, void (*)(void *), uint32_t, void *))(uintptr_t)
         FW_LVX_EVENT_ADD)(obj, cb, code, user_data);
}

static uint32_t p67_state_bg_color(uint32_t state)
{
    switch (state) {
    case LUMINKIT_TILE_STATE_ACTIVE:      return P67_COLOR_ACTIVE;
    case LUMINKIT_TILE_STATE_BUSY:        return P67_COLOR_BUSY;
    case LUMINKIT_TILE_STATE_UNAVAILABLE: return P67_COLOR_UNAVAILABLE;
    default:                              return P67_COLOR_INACTIVE;
    }
}

static const char *p67_tile_icon_for_state(const struct p67_tile_entry *e)
{
    if (e->state == LUMINKIT_TILE_STATE_ACTIVE && e->icon_active[0] != '\0') {
        return e->icon_active;
    }
    if (e->icon_inactive[0] != '\0') {
        return e->icon_inactive;
    }
    if (e->icon_active[0] != '\0') {
        return e->icon_active;
    }
    return 0;
}

static void p67_clear_widget_refs(void)
{
    uint32_t i;
    s_p67_cc.lk_grid = 0;
    s_p67_cc.mounted_cc_root = 0;
    s_p67_cc.last_hidden = 0u;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        s_p67_cc.tiles[i].btn_obj = 0;
        s_p67_cc.tiles[i].img_obj = 0;
        s_p67_cc.tiles[i].label_obj = 0;
        s_p67_cc.tiles[i].sub_obj = 0;
    }
}

static void p67_apply_tile_visual(struct p67_tile_entry *e)
{
    uint32_t text_col;
    uint32_t opa;
    const char *icon_src;

    if (e == 0 || !e->used || e->btn_obj == 0) return;

    text_col = (e->state == LUMINKIT_TILE_STATE_UNAVAILABLE)
        ? P67_COLOR_TEXT_DIM : P67_COLOR_TEXT_MAIN;
    opa = (e->state == LUMINKIT_TILE_STATE_UNAVAILABLE) ? 140u : 255u;

    p67_style_set(e->btn_obj, P67_STYLE_BG_COLOR, p67_state_bg_color(e->state));
    p67_style_set(e->btn_obj, P67_STYLE_OPA, opa);

    if (e->label_obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LVX_LABEL_SET_TEXT)(
            e->label_obj, e->label);
        p67_style_set(e->label_obj, P67_STYLE_TEXT_COLOR, text_col);
    }
    if (e->sub_obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LVX_LABEL_SET_TEXT)(
            e->sub_obj, e->subtitle);
        p67_style_set(e->sub_obj, P67_STYLE_TEXT_COLOR,
                      e->state == LUMINKIT_TILE_STATE_UNAVAILABLE
                          ? P67_COLOR_TEXT_DIM : P67_COLOR_TEXT_SUB);
    }
    if (e->img_obj != 0) {
        icon_src = p67_tile_icon_for_state(e);
        if (icon_src != 0) {
            ((void (*)(void *, const void *))(uintptr_t)FW_LVX_IMAGE_SET_SRC)(
                e->img_obj, icon_src);
        }
    }
}

static void p67_sync_visuals_now(void)
{
    uint32_t i;
    if (s_p67_cc.lk_grid == 0) return;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_p67_cc.tiles[i].used && s_p67_cc.tiles[i].btn_obj != 0) {
            p67_apply_tile_visual(&s_p67_cc.tiles[i]);
        }
    }
    s_p67_cc.visual_dirty = 0u;
}

static void p67_on_grid_delete(void *event)
{
    (void)event;
    p67_clear_widget_refs();
    s_p67_cc.struct_dirty = 1u;
}

static void p67_on_tile_event(void *event)
{
    uint32_t code;
    void *ud;
    int32_t tile_id;

    if (!s_p67_cc.active || event == 0) return;
    code = ((uint32_t (*)(void *))(uintptr_t)FW_LVX_EVENT_GET_CODE)(event);
    ud = ((void *(*)(void *))(uintptr_t)FW_LVX_EVENT_GET_USER_DATA)(event);
    tile_id = (int32_t)(intptr_t)ud;
    if (tile_id <= 0) return;

    if (code == P67_LV_EVT_SHORT_CLICKED) {
        (void)luminkit_core_dispatch_tile_click(tile_id);
        p67_sync_visuals_now();
    } else if (code == P67_LV_EVT_LONG_PRESSED) {
        (void)luminkit_core_dispatch_tile_long_press(tile_id);
        p67_sync_visuals_now();
    }
}

static uint32_t p67_count_tiles(void)
{
    uint32_t i;
    uint32_t n = 0u;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_p67_cc.tiles[i].used) n++;
    }
    return n;
}

static void p67_unmount_grid_if_alive(void *current_cc_root)
{
    if (s_p67_cc.lk_grid != 0 && s_p67_cc.mounted_cc_root == current_cc_root &&
        current_cc_root != 0) {
        void *grid = s_p67_cc.lk_grid;
        p67_clear_widget_refs();
        p67_obj_delete(grid);
    } else {
        p67_clear_widget_refs();
    }
}

static void *p67_box_create(void *parent)
{
    /* lv_label inherits directly from lv_obj_class without xwin viewport hooks. */
    void *obj = ((void *(*)(void *))(uintptr_t)FW_LVX_LABEL_CREATE)(parent);
    if (obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LVX_LABEL_SET_TEXT)(obj, "");
    }
    return obj;
}

static void p67_mount_grid(void *cc_root)
{
    uint32_t count;
    uint32_t rows;
    int32_t grid_h;
    uint32_t i;
    uint32_t idx = 0u;
    void *grid;

    count = p67_count_tiles();
    if (cc_root == 0 || count == 0u || !luminkit_core_tile_enabled()) {
        return;
    }

    grid = p67_box_create(cc_root);
    if (grid == 0) return;

    rows = (count + 1u) / 2u;
    grid_h = (int32_t)(rows * 128u + (rows > 0u ? (rows - 1u) * 12u : 0u) + 12u);

    p67_clear_flag(grid, P67_LV_FLAG_SCROLLABLE);
    p67_set_size(grid, 336, grid_h);
    p67_style_set(grid, P67_STYLE_BG_OPA, 0u);
    p67_style_set(grid, P67_STYLE_BORDER_WIDTH, 0u);
    p67_style_set(grid, P67_STYLE_PAD_TOP, 0u);
    p67_style_set(grid, P67_STYLE_PAD_BOTTOM, 0u);
    p67_style_set(grid, P67_STYLE_PAD_LEFT, 0u);
    p67_style_set(grid, P67_STYLE_PAD_RIGHT, 0u);
    p67_add_event(grid, p67_on_grid_delete, P67_LV_EVT_DELETE, 0);

    s_p67_cc.lk_grid = grid;
    s_p67_cc.mounted_cc_root = cc_root;

    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        struct p67_tile_entry *e = &s_p67_cc.tiles[i];
        void *btn;
        void *lbl;
        int32_t col;
        int32_t row;
        int has_sub;

        if (!e->used) continue;

        btn = p67_box_create(grid);
        if (btn == 0) continue;

        col = (int32_t)(idx & 1u);
        row = (int32_t)(idx >> 1u);

        p67_clear_flag(btn, P67_LV_FLAG_SCROLLABLE);
        p67_add_flag(btn, P67_LV_FLAG_CLICKABLE);
        p67_set_size(btn, 156, 128);
        p67_align(btn, P67_LV_ALIGN_TOP_LEFT, 6 + col * 168, row * 140);
        p67_style_set(btn, P67_STYLE_RADIUS, 36u);
        p67_style_set(btn, P67_STYLE_CLIP_CORNER, 1u);
        p67_style_set(btn, P67_STYLE_BORDER_WIDTH, 0u);
        p67_style_set(btn, P67_STYLE_BG_OPA, 255u);
        p67_style_set(btn, P67_STYLE_PAD_TOP, 0u);
        p67_style_set(btn, P67_STYLE_PAD_BOTTOM, 0u);
        p67_style_set(btn, P67_STYLE_PAD_LEFT, 0u);
        p67_style_set(btn, P67_STYLE_PAD_RIGHT, 0u);

        p67_add_event(btn, p67_on_tile_event, P67_LV_EVT_SHORT_CLICKED,
                      (void *)(intptr_t)e->tile_id);
        p67_add_event(btn, p67_on_tile_event, P67_LV_EVT_LONG_PRESSED,
                      (void *)(intptr_t)e->tile_id);

        e->btn_obj = btn;
        e->img_obj = 0;
        e->label_obj = 0;
        e->sub_obj = 0;

        e->has_icon = (p67_tile_icon_for_state(e) != 0) ? 1u : 0u;
        has_sub = (!e->has_icon && e->subtitle[0] != '\0') ? 1 : 0;

        if (e->has_icon) {
            void *img = ((void *(*)(void *, const void *))(uintptr_t)
                             FW_LVX_IMAGE_CREATE)(btn, 0);
            if (img != 0) {
                p67_align(img, P67_LV_ALIGN_CENTER, 0, -18);
                e->img_obj = img;
            }
        }

        lbl = ((void *(*)(void *))(uintptr_t)FW_LVX_LABEL_CREATE)(btn);
        if (lbl != 0) {
            ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                 FW_LVX_STYLE_APPLY)(lbl,
                                     (const void *)(uintptr_t)FW_STYLE_MISANS_MEDIUM_24,
                                     255u, 0u);
            p67_set_size(lbl, 144, (int32_t)P67_LV_SIZE_CONTENT);
            p67_style_set(lbl, P67_STYLE_TEXT_ALIGN, P67_TEXT_ALIGN_CENTER);
            p67_align(lbl, P67_LV_ALIGN_CENTER, 0,
                      e->has_icon ? 28 : (has_sub ? -14 : 0));
            e->label_obj = lbl;
        }

        if (has_sub) {
            void *sub = ((void *(*)(void *))(uintptr_t)FW_LVX_LABEL_CREATE)(btn);
            if (sub != 0) {
                ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                     FW_LVX_STYLE_APPLY)(sub,
                                         (const void *)(uintptr_t)FW_STYLE_MISANS_MEDIUM_24,
                                         255u, 0u);
                p67_set_size(sub, 144, (int32_t)P67_LV_SIZE_CONTENT);
                p67_style_set(sub, P67_STYLE_TEXT_ALIGN, P67_TEXT_ALIGN_CENTER);
                p67_align(sub, P67_LV_ALIGN_CENTER, 0, 18);
                e->sub_obj = sub;
            }
        }

        p67_apply_tile_visual(e);
        idx++;
    }

    ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(cc_root);
    s_p67_cc.struct_dirty = 0u;
    s_p67_cc.visual_dirty = 0u;
}

static void p67_widget_tick(void);

static void p67_ui_tick(void)
{
    void *cc_root;
    uint8_t edit_mode;
    uint8_t should_hide;
    uint32_t count;

    if (!s_p67_cc.active) return;

    p67_widget_tick();

    cc_root = *(void *volatile *)(uintptr_t)P67_043_CC_ROOT_PTR_ADDR;
    if (cc_root == 0) {
        if (s_p67_cc.lk_grid != 0 || s_p67_cc.mounted_cc_root != 0) {
            p67_clear_widget_refs();
            s_p67_cc.struct_dirty = 1u;
        }
        return;
    }

    count = p67_count_tiles();
    if (cc_root != s_p67_cc.mounted_cc_root) {
        p67_clear_widget_refs();
        s_p67_cc.struct_dirty = 1u;
    }

    if (s_p67_cc.struct_dirty) {
        p67_unmount_grid_if_alive(cc_root);
        if (count > 0u && luminkit_core_tile_enabled()) {
            p67_mount_grid(cc_root);
        } else {
            s_p67_cc.struct_dirty = 0u;
            s_p67_cc.visual_dirty = 0u;
        }
    } else if (s_p67_cc.lk_grid == 0 && count > 0u && luminkit_core_tile_enabled()) {
        p67_mount_grid(cc_root);
    } else if (s_p67_cc.visual_dirty) {
        p67_sync_visuals_now();
    }

    if (s_p67_cc.lk_grid != 0) {
        edit_mode = *(volatile uint8_t *)(uintptr_t)P67_043_CC_EDIT_MODE_ADDR;
        should_hide = (edit_mode != 0u || !luminkit_core_tile_enabled()) ? 1u : 0u;
        if (should_hide != s_p67_cc.last_hidden) {
            if (should_hide) {
                p67_add_flag(s_p67_cc.lk_grid, P67_LV_FLAG_HIDDEN);
            } else {
                p67_clear_flag(s_p67_cc.lk_grid, P67_LV_FLAG_HIDDEN);
            }
            ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(cc_root);
            s_p67_cc.last_hidden = should_hide;
        }
    }
}

static void p67_canopus_timer_cb(const struct canopus_context_v1 *ctx,
                                 int32_t timer_id,
                                 void *user_data)
{
    (void)ctx;
    (void)timer_id;
    (void)user_data;
    p67_ui_tick();
}

static void p67_fw_lv_timer_cb(void *timer)
{
    (void)timer;
    p67_ui_tick();
}

/* -------------------------------------------------------------------------- */
/* Domain 1: Native Band 10 Pro (p67) Widget Deck                             */
/* -------------------------------------------------------------------------- */

static void p67_widget_copy_payload(char *dst, uint32_t cap,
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

static uint32_t p67_widget_accent_color(uint32_t layout_kind)
{
    switch (layout_kind) {
    case LUMINKIT_WIDGET_LAYOUT_METRIC: return P67_COLOR_ACCENT_MET;
    case LUMINKIT_WIDGET_LAYOUT_LIST:   return P67_COLOR_ACCENT_LIST;
    case LUMINKIT_WIDGET_LAYOUT_CUSTOM: return P67_COLOR_ACCENT_CUST;
    default:                            return P67_COLOR_ACCENT_CARD;
    }
}

static int32_t p67_widget_card_height(uint32_t size_class)
{
    switch (size_class) {
    case LUMINKIT_WIDGET_SIZE_COMPACT: return 116;
    case LUMINKIT_WIDGET_SIZE_LARGE:   return 220;
    default:                           return 168;
    }
}

static void p67_widget_clear_refs(void)
{
    uint32_t i;
    s_p67_w.lk_deck = 0;
    s_p67_w.mounted_list = 0;
    s_p67_w.last_hidden = 0u;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        s_p67_w.widgets[i].card_obj = 0;
        s_p67_w.widgets[i].accent_obj = 0;
        s_p67_w.widgets[i].img_obj = 0;
        s_p67_w.widgets[i].title_obj = 0;
        s_p67_w.widgets[i].sub_obj = 0;
        s_p67_w.widgets[i].val_obj = 0;
    }
}

static void p67_widget_apply_visual(struct p67_widget_entry *e)
{
    if (e == 0 || !e->used || e->card_obj == 0) return;

    if (e->accent_obj != 0) {
        p67_style_set(e->accent_obj, P67_STYLE_BG_COLOR,
                      p67_widget_accent_color(e->layout_kind));
    }
    if (e->title_obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LVX_LABEL_SET_TEXT)(
            e->title_obj, e->title);
    }
    if (e->sub_obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LVX_LABEL_SET_TEXT)(
            e->sub_obj, e->subtitle);
    }
    if (e->val_obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LVX_LABEL_SET_TEXT)(
            e->val_obj, e->payload_text);
    }
    if (e->img_obj != 0 && e->icon_path[0] != '\0') {
        ((void (*)(void *, const void *))(uintptr_t)FW_LVX_IMAGE_SET_SRC)(
            e->img_obj, e->icon_path);
    }
}

static void p67_widget_sync_visuals_now(void)
{
    uint32_t i;
    if (s_p67_w.lk_deck == 0) return;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_p67_w.widgets[i].used && s_p67_w.widgets[i].card_obj != 0) {
            p67_widget_apply_visual(&s_p67_w.widgets[i]);
        }
    }
    s_p67_w.visual_dirty = 0u;
}

static void p67_on_deck_delete(void *event)
{
    (void)event;
    p67_widget_clear_refs();
    s_p67_w.struct_dirty = 1u;
}

static void p67_on_widget_event(void *event)
{
    uint32_t code;
    void *ud;
    int32_t widget_id;

    if (!s_p67_w.active || event == 0) return;
    code = ((uint32_t (*)(void *))(uintptr_t)FW_LVX_EVENT_GET_CODE)(event);
    ud = ((void *(*)(void *))(uintptr_t)FW_LVX_EVENT_GET_USER_DATA)(event);
    widget_id = (int32_t)(intptr_t)ud;
    if (widget_id <= 0) return;

    if (code == P67_LV_EVT_SHORT_CLICKED) {
        (void)luminkit_core_dispatch_widget_action(widget_id, LUMINKIT_WIDGET_ACTION_CLICK);
        p67_widget_sync_visuals_now();
    } else if (code == P67_LV_EVT_LONG_PRESSED) {
        (void)luminkit_core_dispatch_widget_action(widget_id, LUMINKIT_WIDGET_ACTION_LONG_PRESS);
        p67_widget_sync_visuals_now();
    }
}

static uint32_t p67_count_widgets(void)
{
    uint32_t i;
    uint32_t n = 0u;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_p67_w.widgets[i].used) n++;
    }
    return n;
}

static void p67_unmount_deck_if_alive(void *current_list)
{
    if (s_p67_w.lk_deck != 0 && s_p67_w.mounted_list == current_list &&
        current_list != 0) {
        void *deck = s_p67_w.lk_deck;
        p67_widget_clear_refs();
        p67_obj_delete(deck);
        ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(current_list);
    } else {
        p67_widget_clear_refs();
    }
}

static void p67_mount_deck(void *widget_list)
{
    uint32_t count;
    uint32_t i;
    int32_t y_off = 0;
    int32_t total_h = 0;
    void *deck;
    void *sentinel;

    count = p67_count_widgets();
    if (widget_list == 0 || count == 0u || !luminkit_core_widget_enabled()) {
        return;
    }

    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_p67_w.widgets[i].used) {
            total_h += p67_widget_card_height(s_p67_w.widgets[i].size_class) + 12;
        }
    }
    if (total_h <= 0) return;

    deck = p67_box_create(widget_list);
    if (deck == 0) return;

    p67_clear_flag(deck, P67_LV_FLAG_SCROLLABLE);
    p67_set_size(deck, 326, total_h);
    p67_style_set(deck, P67_STYLE_BG_OPA, 0u);
    p67_style_set(deck, P67_STYLE_BORDER_WIDTH, 0u);
    p67_style_set(deck, P67_STYLE_PAD_TOP, 0u);
    p67_style_set(deck, P67_STYLE_PAD_BOTTOM, 0u);
    p67_style_set(deck, P67_STYLE_PAD_LEFT, 0u);
    p67_style_set(deck, P67_STYLE_PAD_RIGHT, 0u);
    p67_add_event(deck, p67_on_deck_delete, P67_LV_EVT_DELETE, 0);

    /* Child 0 sentinel uses allowlisted FW_LVX_CONTENT_CREATE (0x5c-byte
     * object >= 0x4c with flags+0x48 bit 0 cleared) so stock scroll/pause
     * handlers checking lv_obj_get_child(deck, 0) stay in-bounds and safe. */
    sentinel = ((void *(*)(void *))(uintptr_t)FW_LVX_CONTENT_CREATE)(deck);
    if (sentinel != 0) {
        p67_set_size(sentinel, 0, 0);
        p67_add_flag(sentinel, P67_LV_FLAG_HIDDEN);
    }

    s_p67_w.lk_deck = deck;
    s_p67_w.mounted_list = widget_list;

    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        struct p67_widget_entry *e = &s_p67_w.widgets[i];
        int32_t card_h;
        int32_t text_x;
        int32_t text_w;
        void *card;
        void *accent;
        void *lbl;

        if (!e->used) continue;

        card_h = p67_widget_card_height(e->size_class);
        card = p67_box_create(deck);
        if (card == 0) continue;

        p67_clear_flag(card, P67_LV_FLAG_SCROLLABLE);
        p67_set_size(card, 326, card_h);
        p67_align(card, P67_LV_ALIGN_TOP_LEFT, 0, y_off);
        p67_style_set(card, P67_STYLE_BG_COLOR, P67_COLOR_WIDGET_BG);
        p67_style_set(card, P67_STYLE_BG_OPA, 255u);
        p67_style_set(card, P67_STYLE_RADIUS,
                      e->size_class == LUMINKIT_WIDGET_SIZE_COMPACT ? 32u : 36u);
        p67_style_set(card, P67_STYLE_CLIP_CORNER, 1u);
        p67_style_set(card, P67_STYLE_BORDER_WIDTH, 0u);
        p67_style_set(card, P67_STYLE_PAD_TOP, 0u);
        p67_style_set(card, P67_STYLE_PAD_BOTTOM, 0u);
        p67_style_set(card, P67_STYLE_PAD_LEFT, 0u);
        p67_style_set(card, P67_STYLE_PAD_RIGHT, 0u);

        if ((e->flags & LUMINKIT_WIDGET_FLAG_INTERACTIVE) != 0u || e->has_action != 0u) {
            p67_add_flag(card, P67_LV_FLAG_CLICKABLE);
            p67_add_event(card, p67_on_widget_event, P67_LV_EVT_SHORT_CLICKED,
                          (void *)(intptr_t)e->widget_id);
            p67_add_event(card, p67_on_widget_event, P67_LV_EVT_LONG_PRESSED,
                          (void *)(intptr_t)e->widget_id);
        }

        accent = p67_box_create(card);
        if (accent != 0) {
            p67_clear_flag(accent, P67_LV_FLAG_SCROLLABLE);
            p67_set_size(accent, 6, card_h - 32);
            p67_align(accent, P67_LV_ALIGN_TOP_LEFT, 14, 16);
            p67_style_set(accent, P67_STYLE_RADIUS, 3u);
            p67_style_set(accent, P67_STYLE_BG_OPA, 255u);
            p67_style_set(accent, P67_STYLE_BORDER_WIDTH, 0u);
        }

        e->card_obj = card;
        e->accent_obj = accent;
        e->img_obj = 0;
        e->title_obj = 0;
        e->sub_obj = 0;
        e->val_obj = 0;
        e->has_icon = (e->icon_path[0] != '\0') ? 1u : 0u;

        text_x = 30;
        text_w = 282;
        if (e->has_icon) {
            void *img = ((void *(*)(void *, const void *))(uintptr_t)
                             FW_LVX_IMAGE_CREATE)(card, 0);
            if (img != 0) {
                p67_align(img, P67_LV_ALIGN_TOP_LEFT, 30, 18);
                e->img_obj = img;
                text_x = 76;
                text_w = 236;
            }
        }

        lbl = ((void *(*)(void *))(uintptr_t)FW_LVX_LABEL_CREATE)(card);
        if (lbl != 0) {
            ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                 FW_LVX_STYLE_APPLY)(lbl,
                                     (const void *)(uintptr_t)FW_STYLE_MISANS_MEDIUM_28,
                                     255u, 0u);
            p67_set_size(lbl, text_w, (int32_t)P67_LV_SIZE_CONTENT);
            p67_style_set(lbl, P67_STYLE_TEXT_COLOR, P67_COLOR_TEXT_MAIN);
            p67_style_set(lbl, P67_STYLE_TEXT_ALIGN, P67_TEXT_ALIGN_LEFT);
            p67_align(lbl, P67_LV_ALIGN_TOP_LEFT, text_x, 16);
            e->title_obj = lbl;
        }

        {
            void *sub = ((void *(*)(void *))(uintptr_t)FW_LVX_LABEL_CREATE)(card);
            if (sub != 0) {
                ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                     FW_LVX_STYLE_APPLY)(sub,
                                         (const void *)(uintptr_t)FW_STYLE_MISANS_MEDIUM_24,
                                         255u, 0u);
                p67_set_size(sub, text_w, (int32_t)P67_LV_SIZE_CONTENT);
                p67_style_set(sub, P67_STYLE_TEXT_COLOR, P67_COLOR_WIDGET_SUB);
                p67_style_set(sub, P67_STYLE_TEXT_ALIGN, P67_TEXT_ALIGN_LEFT);
                p67_align(sub, P67_LV_ALIGN_TOP_LEFT, text_x,
                          e->size_class == LUMINKIT_WIDGET_SIZE_COMPACT ? 48 : 52);
                e->sub_obj = sub;
            }
        }

        {
            void *val = ((void *(*)(void *))(uintptr_t)FW_LVX_LABEL_CREATE)(card);
            if (val != 0) {
                uintptr_t font_style = (e->layout_kind == LUMINKIT_WIDGET_LAYOUT_METRIC)
                    ? (uintptr_t)FW_STYLE_MISANS_DEMIBOLD_32
                    : (uintptr_t)FW_STYLE_MISANS_MEDIUM_24;
                ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                     FW_LVX_STYLE_APPLY)(val, (const void *)font_style, 255u, 0u);
                p67_set_size(val, text_w, (int32_t)P67_LV_SIZE_CONTENT);
                p67_style_set(val, P67_STYLE_TEXT_COLOR,
                              e->layout_kind == LUMINKIT_WIDGET_LAYOUT_METRIC
                                  ? P67_COLOR_WIDGET_VAL : P67_COLOR_TEXT_MAIN);
                p67_style_set(val, P67_STYLE_TEXT_ALIGN, P67_TEXT_ALIGN_LEFT);
                p67_align(val, P67_LV_ALIGN_TOP_LEFT, text_x,
                          e->size_class == LUMINKIT_WIDGET_SIZE_COMPACT ? 78 : 96);
                e->val_obj = val;
            }
        }

        p67_widget_apply_visual(e);
        y_off += card_h + 12;
    }

    ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(widget_list);
    s_p67_w.struct_dirty = 0u;
    s_p67_w.visual_dirty = 0u;
}

static void p67_widget_tick(void)
{
    void *widget_list;
    uint8_t should_hide;
    uint32_t count;

    if (!s_p67_w.active) return;

    widget_list = *(void *volatile *)(uintptr_t)P67_043_WIDGET_LIST_ADDR;
    if (widget_list == 0) {
        if (s_p67_w.lk_deck != 0 || s_p67_w.mounted_list != 0) {
            p67_widget_clear_refs();
            s_p67_w.struct_dirty = 1u;
        }
        return;
    }

    count = p67_count_widgets();
    if (widget_list != s_p67_w.mounted_list) {
        p67_widget_clear_refs();
        s_p67_w.struct_dirty = 1u;
    }

    if (s_p67_w.struct_dirty) {
        p67_unmount_deck_if_alive(widget_list);
        if (count > 0u && luminkit_core_widget_enabled()) {
            p67_mount_deck(widget_list);
        } else {
            s_p67_w.struct_dirty = 0u;
            s_p67_w.visual_dirty = 0u;
        }
    } else if (s_p67_w.lk_deck == 0 && count > 0u && luminkit_core_widget_enabled()) {
        p67_mount_deck(widget_list);
    } else if (s_p67_w.visual_dirty) {
        p67_widget_sync_visuals_now();
    }

    if (s_p67_w.lk_deck != 0) {
        should_hide = luminkit_core_widget_enabled() ? 0u : 1u;
        if (should_hide != s_p67_w.last_hidden) {
            if (should_hide) {
                p67_add_flag(s_p67_w.lk_deck, P67_LV_FLAG_HIDDEN);
            } else {
                p67_clear_flag(s_p67_w.lk_deck, P67_LV_FLAG_HIDDEN);
            }
            ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(widget_list);
            s_p67_w.last_hidden = should_hide;
        }
    }
}

static int32_t p67_043_widget_attach(const struct canopus_context_v1 *ctx,
                                     int32_t widget_id,
                                     const struct luminkit_widget_desc_v1 *desc)
{
    uint32_t i;
    int32_t free_idx = -1;
    struct p67_widget_entry *e;
    (void)ctx;

    if (widget_id <= 0 || desc == 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_p67_w.widgets[i].used && s_p67_w.widgets[i].widget_id == widget_id) {
            return LUMINKIT_ERR_EXIST;
        }
        if (!s_p67_w.widgets[i].used && free_idx < 0) free_idx = (int32_t)i;
    }
    if (free_idx < 0) return LUMINKIT_ERR_NOMEM;

    e = &s_p67_w.widgets[free_idx];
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
    p67_widget_copy_payload(e->payload_text, sizeof(e->payload_text),
                            desc->payload, desc->payload_len);
    e->has_icon = (e->icon_path[0] != '\0') ? 1u : 0u;
    s_p67_w.struct_dirty = 1u;
    return LUMINKIT_OK;
}

static int32_t p67_043_widget_refresh(const struct canopus_context_v1 *ctx,
                                      int32_t widget_id,
                                      const struct luminkit_widget_update_v1 *upd)
{
    uint32_t i;
    (void)ctx;

    if (widget_id <= 0 || upd == 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        struct p67_widget_entry *e = &s_p67_w.widgets[i];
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
                p67_widget_copy_payload(e->payload_text, sizeof(e->payload_text),
                                        upd->payload, upd->payload_len);
            }
            new_has_icon = (e->icon_path[0] != '\0') ? 1u : 0u;
            if (new_has_icon != old_has_icon) {
                s_p67_w.struct_dirty = 1u;
            } else {
                s_p67_w.visual_dirty = 1u;
            }
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t p67_043_widget_detach(const struct canopus_context_v1 *ctx,
                                     int32_t widget_id)
{
    uint32_t i;
    (void)ctx;

    if (widget_id <= 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_p67_w.widgets[i].used && s_p67_w.widgets[i].widget_id == widget_id) {
            canopus_memset(&s_p67_w.widgets[i], 0, sizeof(s_p67_w.widgets[i]));
            s_p67_w.struct_dirty = 1u;
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t p67_043_on_activate(const struct canopus_context_v1 *ctx)
{
    canopus_memset(&s_p67_cc, 0, sizeof(s_p67_cc));
    canopus_memset(&s_p67_w, 0, sizeof(s_p67_w));
    s_p67_cc.canopus_timer_id = -1;
    s_p67_cc.active = 1u;
    s_p67_w.active = 1u;

    if (ctx != 0 && canopus_services_has(ctx, CANOPUS_SVC_TIME, 1) &&
        ctx->time != 0 && ctx->time->timer_create != 0 &&
        ctx->time->timer_start != 0) {
        int32_t tid = ctx->time->timer_create(ctx, 150u, 1, p67_canopus_timer_cb, 0);
        if (tid >= 0) {
            if (ctx->time->timer_start(ctx, tid) == CANOPUS_SVC_OK) {
                s_p67_cc.canopus_timer_id = tid;
            } else if (ctx->time->timer_destroy != 0) {
                (void)ctx->time->timer_destroy(ctx, tid);
            }
        }
    }

    if (s_p67_cc.canopus_timer_id < 0) {
        /* Headless Supervisor builds omit the Canopus timer pump while MiWear's
         * LVGL loop is still live; attach a direct LVGL timer as fallback. */
        typedef void *(*lv_timer_create_fn)(void (*)(void *), uint32_t, void *);
        s_p67_cc.fw_lv_timer = ((lv_timer_create_fn)(uintptr_t)FW_LV_TIMER_CREATE)(
            p67_fw_lv_timer_cb, 150u, 0);
    }

    return LUMINKIT_OK;
}

static int32_t p67_043_on_deactivate(const struct canopus_context_v1 *ctx)
{
    s_p67_cc.active = 0u;

    if (s_p67_cc.canopus_timer_id >= 0 && ctx != 0 &&
        canopus_services_has(ctx, CANOPUS_SVC_TIME, 1) && ctx->time != 0) {
        if (ctx->time->timer_stop != 0) {
            (void)ctx->time->timer_stop(ctx, s_p67_cc.canopus_timer_id);
        }
        if (ctx->time->timer_destroy != 0) {
            (void)ctx->time->timer_destroy(ctx, s_p67_cc.canopus_timer_id);
        }
        s_p67_cc.canopus_timer_id = -1;
    }

    if (s_p67_cc.fw_lv_timer != 0) {
        ((void (*)(void *))(uintptr_t)FW_LV_TIMER_DEL)(s_p67_cc.fw_lv_timer);
        s_p67_cc.fw_lv_timer = 0;
    }

    {
        void *cc_root = *(void *volatile *)(uintptr_t)P67_043_CC_ROOT_PTR_ADDR;
        void *widget_list = *(void *volatile *)(uintptr_t)P67_043_WIDGET_LIST_ADDR;
        p67_unmount_grid_if_alive(cc_root);
        p67_unmount_deck_if_alive(widget_list);
    }
    canopus_memset(&s_p67_cc, 0, sizeof(s_p67_cc));
    canopus_memset(&s_p67_w, 0, sizeof(s_p67_w));
    s_p67_cc.canopus_timer_id = -1;
    return LUMINKIT_OK;
}

static int32_t p67_043_tile_attach(const struct canopus_context_v1 *ctx,
                                   int32_t tile_id,
                                   const struct luminkit_tile_desc_v1 *desc)
{
    uint32_t i;
    int32_t free_idx = -1;
    struct p67_tile_entry *e;
    (void)ctx;

    if (tile_id <= 0 || desc == 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_p67_cc.tiles[i].used && s_p67_cc.tiles[i].tile_id == tile_id) {
            return LUMINKIT_ERR_EXIST;
        }
        if (!s_p67_cc.tiles[i].used && free_idx < 0) free_idx = (int32_t)i;
    }
    if (free_idx < 0) return LUMINKIT_ERR_NOMEM;

    e = &s_p67_cc.tiles[free_idx];
    canopus_memset(e, 0, sizeof(*e));
    e->used = 1u;
    e->tile_id = tile_id;
    e->tile_kind = desc->tile_kind;
    e->state = desc->initial_state;
    (void)luminkit_str_copy(e->label, sizeof(e->label), desc->label);
    (void)luminkit_str_copy(e->subtitle, sizeof(e->subtitle), desc->subtitle);
    (void)luminkit_str_copy(e->icon_active, sizeof(e->icon_active), desc->icon_active_path);
    (void)luminkit_str_copy(e->icon_inactive, sizeof(e->icon_inactive), desc->icon_inactive_path);
    e->has_icon = (p67_tile_icon_for_state(e) != 0) ? 1u : 0u;
    s_p67_cc.struct_dirty = 1u;
    return LUMINKIT_OK;
}

static int32_t p67_043_tile_refresh(const struct canopus_context_v1 *ctx,
                                    int32_t tile_id,
                                    const struct luminkit_tile_update_v1 *upd)
{
    uint32_t i;
    (void)ctx;

    if (tile_id <= 0 || upd == 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        struct p67_tile_entry *e = &s_p67_cc.tiles[i];
        if (e->used && e->tile_id == tile_id) {
            uint8_t old_has_icon = e->has_icon;
            uint8_t old_has_sub = (e->subtitle[0] != '\0') ? 1u : 0u;
            uint8_t new_has_icon;
            uint8_t new_has_sub;

            if (upd->label != 0) {
                (void)luminkit_str_copy(e->label, sizeof(e->label), upd->label);
            }
            if (upd->subtitle != 0) {
                (void)luminkit_str_copy(e->subtitle, sizeof(e->subtitle), upd->subtitle);
            }
            if (upd->icon_active_path != 0) {
                (void)luminkit_str_copy(e->icon_active, sizeof(e->icon_active),
                                        upd->icon_active_path);
            }
            if (upd->icon_inactive_path != 0) {
                (void)luminkit_str_copy(e->icon_inactive, sizeof(e->icon_inactive),
                                        upd->icon_inactive_path);
            }
            if (upd->has_state) {
                e->state = upd->state;
            }
            new_has_icon = (p67_tile_icon_for_state(e) != 0) ? 1u : 0u;
            new_has_sub = (e->subtitle[0] != '\0') ? 1u : 0u;
            if (new_has_icon != old_has_icon || new_has_sub != old_has_sub) {
                s_p67_cc.struct_dirty = 1u;
            } else {
                s_p67_cc.visual_dirty = 1u;
            }
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t p67_043_tile_state_sync(const struct canopus_context_v1 *ctx,
                                       int32_t tile_id,
                                       uint32_t new_state)
{
    uint32_t i;
    (void)ctx;

    if (tile_id <= 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_p67_cc.tiles[i].used && s_p67_cc.tiles[i].tile_id == tile_id) {
            s_p67_cc.tiles[i].state = new_state;
            s_p67_cc.visual_dirty = 1u;
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t p67_043_tile_detach(const struct canopus_context_v1 *ctx,
                                   int32_t tile_id)
{
    uint32_t i;
    (void)ctx;

    if (tile_id <= 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_p67_cc.tiles[i].used && s_p67_cc.tiles[i].tile_id == tile_id) {
            canopus_memset(&s_p67_cc.tiles[i], 0, sizeof(s_p67_cc.tiles[i]));
            s_p67_cc.struct_dirty = 1u;
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t p67_043_open_page(const struct canopus_context_v1 *ctx,
                                 uint32_t app_id,
                                 uint32_t page_id)
{
    typedef int32_t (*page_goto_fn)(uint32_t, uint32_t, uint32_t, uint32_t);
    int32_t rc;
    (void)ctx;

    rc = ((page_goto_fn)(uintptr_t)FW_ACTIVITY_NAVIGATE)(
        ((app_id & 0xFFFFu) << 16) | (page_id & 0xFFFFu), 0u, 0u, 0u);
    return rc < 0 ? LUMINKIT_ERR_STATE : LUMINKIT_OK;
}

static int32_t p67_043_quickapp_probe(const struct canopus_context_v1 *ctx,
                                      uint8_t *out_backend_state)
{
    if (out_backend_state == 0) return LUMINKIT_ERR_ARGUMENT;
    if (canopus_services_has(ctx, CANOPUS_SVC_QUICKAPP, 1) &&
        ctx->quickapp != 0 && ctx->quickapp->register_feature != 0) {
        *out_backend_state = LUMINKIT_BACKEND_STUB;
        return LUMINKIT_OK;
    }
    *out_backend_state = LUMINKIT_BACKEND_UNSUPPORTED;
    return LUMINKIT_OK;
}

static int32_t p67_043_quickapp_bind(const struct canopus_context_v1 *ctx)
{
    if (!canopus_services_has(ctx, CANOPUS_SVC_QUICKAPP, 1) ||
        ctx->quickapp == 0 || ctx->quickapp->register_feature == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

static const struct luminkit_target_adapter s_p67_043_adapter = {
    {
        "xiaomi-band-10-pro-3.101.043",
        "p67",
        "Xiaomi Band 10 Pro",
        "3.101.043",
        "519307675665e4866d722a8119a98589c397b614ac3294cb87bfc86de45756ec",
        LUMINKIT_BACKEND_NATIVE,   /* widget: native p67 Widget Deck backend */
        LUMINKIT_BACKEND_BASELINE, /* notification: Canopus ctx->notify baseline */
        LUMINKIT_BACKEND_STUB,     /* super_island: API ready, firmware hook pending */
        LUMINKIT_BACKEND_NATIVE,   /* quick_tile: native p67 Control Center backend */
        LUMINKIT_BACKEND_STUB,     /* quickapp: ADR-CAN-014 svc available on .043 */
        {0u, 0u, 0u},
    },
    {
        0, /* on_prepare */
        p67_043_on_activate,
        p67_043_on_deactivate,
        p67_043_widget_attach,
        p67_043_widget_refresh,
        p67_043_widget_detach,
        luminkit_target_baseline_notify_dispatch,
        luminkit_stub_notify_revoke,
        luminkit_stub_island_attach,
        luminkit_stub_island_refresh,
        luminkit_stub_island_detach,
        p67_043_tile_attach,
        p67_043_tile_refresh,
        p67_043_tile_state_sync,
        p67_043_tile_detach,
        p67_043_open_page,
        p67_043_quickapp_probe,
        p67_043_quickapp_bind,
    },
};

const struct luminkit_target_adapter *luminkit_target_get(void)
{
    return &s_p67_043_adapter;
}
