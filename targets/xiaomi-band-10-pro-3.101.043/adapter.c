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

#define P67_043_CC_ROOT_PTR_ADDR  UINT32_C(0x2010FE50)
#define P67_043_CC_EDIT_MODE_ADDR UINT32_C(0x2010FE6C)

#define P67_LV_SIZE_CONTENT UINT32_C(0x200007D1)
#define P67_LV_FLAG_HIDDEN     UINT32_C(1)
#define P67_LV_FLAG_CLICKABLE  UINT32_C(2)
#define P67_LV_FLAG_SCROLLABLE UINT32_C(16)

#define P67_LV_ALIGN_TOP_LEFT  UINT32_C(1)
#define P67_LV_ALIGN_CENTER    UINT32_C(9)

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

static void p67_ui_tick(void)
{
    void *cc_root;
    uint8_t edit_mode;
    uint8_t should_hide;
    uint32_t count;

    if (!s_p67_cc.active) return;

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

static int32_t p67_043_on_activate(const struct canopus_context_v1 *ctx)
{
    canopus_memset(&s_p67_cc, 0, sizeof(s_p67_cc));
    s_p67_cc.canopus_timer_id = -1;
    s_p67_cc.active = 1u;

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
        p67_unmount_grid_if_alive(cc_root);
    }
    canopus_memset(&s_p67_cc, 0, sizeof(s_p67_cc));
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
        LUMINKIT_BACKEND_STUB,     /* widget: API ready, firmware hook pending */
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
        luminkit_stub_widget_attach,
        luminkit_stub_widget_refresh,
        luminkit_stub_widget_detach,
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
