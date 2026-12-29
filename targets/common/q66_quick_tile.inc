/*
 * targets/common/q66_quick_tile.inc
 *
 * Shared Band 11 (q66, 212x520) native Control Center Quick Tile engine.
 * Included by exact-target adapters (4.100.211 and 4.100.230) after defining:
 *   - canopus_band11_addresses.h (exact firmware function addresses)
 *   - Q66_CTRL_CTX_ADDR (exact SRAM pointer slot for s_ctrl_ctx)
 *
 * Control Center layout (verified by disassembly on both 4.100.211 & 4.100.230):
 *   - *(void **)Q66_CTRL_CTX_ADDR -> struct ctrl_ctx (0x88 bytes)
 *   - ctrl_ctx + 0x54             -> lv_obj_t *tile_btns[0] (100x100 circle)
 *   - *(void **)(tile_btns[0] + 4)-> lv_obj_t *tiles_cont (212px flex-column)
 *
 * LuminKit appends one transparent container (`s_lk_group`) into `tiles_cont`,
 * rendering each registered Quick Tile as a stock-proportioned 100x100 circle
 * button plus centered 196px MiSans Medium 24 label below it.
 *
 * Every LVGL call executes exclusively on the LVGL UI thread via
 * `ctx->time->timer_create` (Canopus boot-resident LVGL heartbeat) and LVGL
 * event callbacks. Band 11 objects are always hidden before deletion so LVGL
 * invalidates their screen rectangle cleanly.
 */
#ifndef Q66_CTRL_CTX_ADDR
#error "q66_quick_tile.inc requires exact-target Q66_CTRL_CTX_ADDR"
#endif

#include "canopus_memory.h"
#include "luminkit_core.h"

#define Q66_LV_FLAG_HIDDEN     UINT32_C(1)
#define Q66_LV_FLAG_CLICKABLE  UINT32_C(2)
#define Q66_LV_FLAG_SCROLLABLE UINT32_C(16)

#define Q66_LV_ALIGN_TOP_MID   UINT32_C(2)
#define Q66_LV_ALIGN_CENTER    UINT32_C(9)

#define Q66_LV_EVT_SHORT_CLICKED UINT32_C(4)
#define Q66_LV_EVT_LONG_PRESSED  FW_UI_EVENT_LONG_PRESSED
#define Q66_LV_EVT_DELETE        FW_UI_FONT_EVENT_DELETE

#define Q66_STYLE_RADIUS       FW_UI_STYLE_RADIUS       /* 12 */
#define Q66_STYLE_BG_COLOR     UINT32_C(28)
#define Q66_STYLE_BG_OPA       UINT32_C(29)
#define Q66_STYLE_CLIP_CORNER  FW_UI_STYLE_CLIP_CORNER  /* 45 */
#define Q66_STYLE_BORDER_WIDTH FW_UI_STYLE_BORDER_WIDTH /* 48 */
#define Q66_STYLE_TEXT_COLOR   UINT32_C(88)
#define Q66_STYLE_TEXT_ALIGN   UINT32_C(94)
#define Q66_STYLE_OPA          FW_UI_STYLE_OPA          /* 95 */

#define Q66_TEXT_ALIGN_CENTER  UINT32_C(2)

#define Q66_COLOR_INACTIVE     UINT32_C(0x00222222)
#define Q66_COLOR_ACTIVE       UINT32_C(0x00277AF7)
#define Q66_COLOR_BUSY         UINT32_C(0x00E68A00)
#define Q66_COLOR_UNAVAILABLE  UINT32_C(0x001A1A1A)
#define Q66_COLOR_TEXT_MAIN    UINT32_C(0x00FFFFFF)
#define Q66_COLOR_TEXT_DIM     UINT32_C(0x00888888)

struct q66_tile_entry {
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
    void *badge_obj;
    void *label_obj;
};

static struct {
    uint8_t active;
    uint8_t struct_dirty;
    uint8_t visual_dirty;
    uint8_t last_hidden;
    int32_t timer_id;
    void *mounted_cont;
    void *dead_cont;
    void *lk_group;
    struct q66_tile_entry tiles[LUMINKIT_MAX_TILES];
} s_q66_cc;

static void q66_style_set(void *obj, uint32_t prop, uint32_t val)
{
    ((void (*)(void *, uint32_t, uint32_t, uint32_t))(uintptr_t)
         FW_UI_STYLE_SET)(obj, prop, val, 0u);
}

static void q66_set_size(void *obj, int32_t w, int32_t h)
{
    ((void (*)(void *, int32_t, int32_t))(uintptr_t)FW_LV_OBJECT_SET_SIZE)(obj, w, h);
}

static void q66_align_to(void *obj, void *base, uint32_t align, int32_t x, int32_t y)
{
    ((void (*)(void *, void *, uint32_t, int32_t, int32_t))(uintptr_t)
         FW_LV_ALIGN_TO)(obj, base, align, x, y);
}

static void q66_add_flag(void *obj, uint32_t flag)
{
    ((void (*)(void *, uint32_t))(uintptr_t)FW_LV_OBJECT_ADD_FLAG)(obj, flag);
}

static void q66_clear_flag(void *obj, uint32_t flag)
{
    ((void (*)(void *, uint32_t))(uintptr_t)FW_LV_OBJECT_CLEAR_FLAG)(obj, flag);
}

static void q66_obj_delete(void *obj)
{
    /* Band 11 internal delete does not invalidate the old screen rect. */
    q66_add_flag(obj, Q66_LV_FLAG_HIDDEN);
    ((void (*)(void *))(uintptr_t)FW_LV_OBJECT_DELETE)(obj);
}

static void q66_add_event(void *obj, void (*cb)(void *), uint32_t code, void *user_data)
{
    ((void (*)(void *, void (*)(void *), uint32_t, void *))(uintptr_t)
         FW_LV_EVENT_ADD)(obj, cb, code, user_data);
}

static void *q66_find_tiles_cont(void)
{
    void *ctrl_ctx;
    void *btn0;
    void *cont;

#if defined(Q66_HOME_TV_ADDR)
    {
        void *tv = *(void *volatile *)(uintptr_t)Q66_HOME_TV_ADDR;
        if (tv != 0) {
            void **pages = *(void **volatile *)((uintptr_t)tv + 0x68u);
            int32_t pcnt = *(volatile int32_t *)((uintptr_t)tv + 0x70u);
            if (pages != 0 && pcnt >= 2) {
                void *cc_desc = pages[pcnt - 1];
                if (cc_desc == 0 ||
                    *(void *volatile *)((uintptr_t)cc_desc + 0x18u) == 0) {
                    s_q66_cc.dead_cont = 0;
                    return 0;
                }
            }
        }
    }
#endif

    ctrl_ctx = *(void *volatile *)(uintptr_t)Q66_CTRL_CTX_ADDR;
    if (ctrl_ctx == 0) return 0;
    btn0 = *(void *volatile *)((uintptr_t)ctrl_ctx + 0x54u);
    if (btn0 == 0) return 0;
    /* lv_obj_t->parent sits at +0x04 (verified in lv_obj_delete on 211 & 230). */
    cont = *(void *volatile *)((uintptr_t)btn0 + 0x04u);
    if (cont == 0 || cont == s_q66_cc.dead_cont) return 0;
    s_q66_cc.dead_cont = 0;
    return cont;
}

static uint32_t q66_state_bg_color(uint32_t state)
{
    switch (state) {
    case LUMINKIT_TILE_STATE_ACTIVE:      return Q66_COLOR_ACTIVE;
    case LUMINKIT_TILE_STATE_BUSY:        return Q66_COLOR_BUSY;
    case LUMINKIT_TILE_STATE_UNAVAILABLE: return Q66_COLOR_UNAVAILABLE;
    default:                              return Q66_COLOR_INACTIVE;
    }
}

static const char *q66_badge_text(const struct q66_tile_entry *e)
{
    if (e->state == LUMINKIT_TILE_STATE_UNAVAILABLE) return "--";
    if (e->state == LUMINKIT_TILE_STATE_BUSY) return "...";
    if (e->tile_kind == LUMINKIT_TILE_KIND_ACTION) return "GO";
    if (e->state == LUMINKIT_TILE_STATE_ACTIVE) return "ON";
    return "OFF";
}

static const char *q66_tile_icon_for_state(const struct q66_tile_entry *e)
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

static void q66_clear_widget_refs(void)
{
    uint32_t i;
    s_q66_cc.lk_group = 0;
    s_q66_cc.mounted_cont = 0;
    s_q66_cc.last_hidden = 0u;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        s_q66_cc.tiles[i].btn_obj = 0;
        s_q66_cc.tiles[i].img_obj = 0;
        s_q66_cc.tiles[i].badge_obj = 0;
        s_q66_cc.tiles[i].label_obj = 0;
    }
}

static void q66_apply_tile_visual(struct q66_tile_entry *e)
{
    uint32_t text_col;
    uint32_t opa;
    const char *icon_src;

    if (e == 0 || !e->used || e->btn_obj == 0) return;

    text_col = (e->state == LUMINKIT_TILE_STATE_UNAVAILABLE)
        ? Q66_COLOR_TEXT_DIM : Q66_COLOR_TEXT_MAIN;
    opa = (e->state == LUMINKIT_TILE_STATE_UNAVAILABLE) ? 140u : 255u;

    q66_style_set(e->btn_obj, Q66_STYLE_BG_COLOR, q66_state_bg_color(e->state));
    q66_style_set(e->btn_obj, Q66_STYLE_OPA, opa);

    if (e->badge_obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LV_LABEL_SET_TEXT)(
            e->badge_obj, q66_badge_text(e));
        q66_style_set(e->badge_obj, Q66_STYLE_TEXT_COLOR, text_col);
        q66_align_to(e->badge_obj, e->btn_obj, Q66_LV_ALIGN_CENTER, 0, 0);
    }
    if (e->label_obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LV_LABEL_SET_TEXT)(
            e->label_obj, e->label);
        q66_style_set(e->label_obj, Q66_STYLE_TEXT_COLOR, text_col);
    }
    if (e->img_obj != 0) {
        icon_src = q66_tile_icon_for_state(e);
        if (icon_src != 0) {
            ((void (*)(void *, const void *))(uintptr_t)FW_LV_IMAGE_SET_SRC)(
                e->img_obj, icon_src);
        }
    }
}

static void q66_sync_visuals_now(void)
{
    uint32_t i;
    if (s_q66_cc.lk_group == 0) return;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_q66_cc.tiles[i].used && s_q66_cc.tiles[i].btn_obj != 0) {
            q66_apply_tile_visual(&s_q66_cc.tiles[i]);
        }
    }
    s_q66_cc.visual_dirty = 0u;
}

static void q66_on_group_delete(void *event)
{
    void *old_cont = s_q66_cc.mounted_cont;
    (void)event;
    if (old_cont != 0) {
        s_q66_cc.dead_cont = old_cont;
    }
    q66_clear_widget_refs();
    s_q66_cc.struct_dirty = 1u;
}

static void q66_on_tile_event(void *event)
{
    uint32_t code;
    void *ud;
    int32_t tile_id;

    if (!s_q66_cc.active || event == 0) return;
    code = (uint32_t)(*(const uint16_t *)((const uint8_t *)event + 8u)) & 0x7FFFu;
    ud = *(void *const *)((const uint8_t *)event + 12u);
    tile_id = (int32_t)(intptr_t)ud;
    if (tile_id <= 0) return;

    if (code == Q66_LV_EVT_SHORT_CLICKED) {
        (void)luminkit_core_dispatch_tile_click(tile_id);
        q66_sync_visuals_now();
    } else if (code == Q66_LV_EVT_LONG_PRESSED) {
        (void)luminkit_core_dispatch_tile_long_press(tile_id);
        q66_sync_visuals_now();
    }
}

static uint32_t q66_count_tiles(void)
{
    uint32_t i;
    uint32_t n = 0u;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_q66_cc.tiles[i].used) n++;
    }
    return n;
}

static void q66_unmount_group_if_alive(void *current_cont)
{
    if (s_q66_cc.lk_group != 0 && s_q66_cc.mounted_cont == current_cont &&
        current_cont != 0) {
        void *grp = s_q66_cc.lk_group;
        q66_clear_widget_refs();
        q66_obj_delete(grp);
    } else {
        q66_clear_widget_refs();
    }
}

static void q66_mount_group(void *tiles_cont)
{
    uint32_t count;
    uint32_t i;
    uint32_t idx = 0u;
    void *grp;

    count = q66_count_tiles();
    if (tiles_cont == 0 || count == 0u || !luminkit_core_tile_enabled()) {
        return;
    }

    grp = ((void *(*)(void *))(uintptr_t)FW_LV_OBJECT_CREATE)(tiles_cont);
    if (grp == 0) return;
    ((void (*)(void *))(uintptr_t)FW_LV_OBJECT_REMOVE_STYLES)(grp);
    q66_clear_flag(grp, Q66_LV_FLAG_SCROLLABLE);
    q66_set_size(grp, 196, (int32_t)(count * 148u + 8u));
    q66_style_set(grp, Q66_STYLE_BG_OPA, 0u);
    q66_style_set(grp, Q66_STYLE_BORDER_WIDTH, 0u);
    q66_add_event(grp, q66_on_group_delete, Q66_LV_EVT_DELETE, 0);

    s_q66_cc.lk_group = grp;
    s_q66_cc.mounted_cont = tiles_cont;

    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        struct q66_tile_entry *e = &s_q66_cc.tiles[i];
        void *btn;
        void *lbl;
        int32_t y0;

        if (!e->used) continue;

        y0 = (int32_t)(idx * 148u);
        btn = ((void *(*)(void *))(uintptr_t)FW_LV_OBJECT_CREATE)(grp);
        if (btn == 0) continue;

        ((void (*)(void *))(uintptr_t)FW_LV_OBJECT_REMOVE_STYLES)(btn);
        q66_clear_flag(btn, Q66_LV_FLAG_SCROLLABLE);
        q66_add_flag(btn, Q66_LV_FLAG_CLICKABLE);
        q66_set_size(btn, 100, 100);
        q66_align_to(btn, grp, Q66_LV_ALIGN_TOP_MID, 0, y0);
        q66_style_set(btn, Q66_STYLE_RADIUS, 50u);
        q66_style_set(btn, Q66_STYLE_CLIP_CORNER, 1u);
        q66_style_set(btn, Q66_STYLE_BORDER_WIDTH, 0u);
        q66_style_set(btn, Q66_STYLE_BG_OPA, 255u);

        q66_add_event(btn, q66_on_tile_event, Q66_LV_EVT_SHORT_CLICKED,
                      (void *)(intptr_t)e->tile_id);
        q66_add_event(btn, q66_on_tile_event, Q66_LV_EVT_LONG_PRESSED,
                      (void *)(intptr_t)e->tile_id);

        e->btn_obj = btn;
        e->img_obj = 0;
        e->badge_obj = 0;
        e->label_obj = 0;
        e->has_icon = (q66_tile_icon_for_state(e) != 0) ? 1u : 0u;

        if (e->has_icon) {
            void *img = ((void *(*)(void *))(uintptr_t)FW_LV_IMAGE_CREATE)(btn);
            if (img != 0) {
                q66_align_to(img, btn, Q66_LV_ALIGN_CENTER, 0, 0);
                e->img_obj = img;
            }
        } else {
            void *badge = ((void *(*)(void *))(uintptr_t)FW_LV_LABEL_CREATE)(btn);
            if (badge != 0) {
                ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                     FW_LVX_STYLE_APPLY)(badge,
                                         (const void *)(uintptr_t)FW_STYLE_MISANS_MEDIUM_24,
                                         255u, 0u);
                q66_style_set(badge, Q66_STYLE_TEXT_ALIGN, Q66_TEXT_ALIGN_CENTER);
                ((void (*)(void *, const char *))(uintptr_t)FW_LV_LABEL_SET_TEXT)(
                    badge, q66_badge_text(e));
                q66_align_to(badge, btn, Q66_LV_ALIGN_CENTER, 0, 0);
                e->badge_obj = badge;
            }
        }

        lbl = ((void *(*)(void *))(uintptr_t)FW_LV_LABEL_CREATE)(grp);
        if (lbl != 0) {
            ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                 FW_LVX_STYLE_APPLY)(lbl,
                                     (const void *)(uintptr_t)FW_STYLE_MISANS_MEDIUM_24,
                                     255u, 0u);
            ((void (*)(void *, uint32_t))(uintptr_t)FW_LV_LABEL_LONG_MODE)(lbl, 0u);
            q66_style_set(lbl, Q66_STYLE_TEXT_ALIGN, Q66_TEXT_ALIGN_CENTER);
            q66_set_size(lbl, 196, 36);
            ((void (*)(void *, const char *))(uintptr_t)FW_LV_LABEL_SET_TEXT)(
                lbl, e->label);
            q66_align_to(lbl, grp, Q66_LV_ALIGN_TOP_MID, 0, y0 + 106);
            q66_add_flag(lbl, Q66_LV_FLAG_CLICKABLE);
            q66_add_event(lbl, q66_on_tile_event, Q66_LV_EVT_SHORT_CLICKED,
                          (void *)(intptr_t)e->tile_id);
            q66_add_event(lbl, q66_on_tile_event, Q66_LV_EVT_LONG_PRESSED,
                          (void *)(intptr_t)e->tile_id);
            e->label_obj = lbl;
        }

        q66_apply_tile_visual(e);
        idx++;
    }

    ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(tiles_cont);
    s_q66_cc.struct_dirty = 0u;
    s_q66_cc.visual_dirty = 0u;
}

static void q66_widget_on_activate(void);
static void q66_widget_on_deactivate(void);
static void q66_widget_tick(void);

static void q66_ui_tick(const struct canopus_context_v1 *ctx,
                        int32_t timer_id,
                        void *user_data)
{
    void *tiles_cont;
    uint8_t should_hide;
    uint32_t count;
    (void)ctx;
    (void)timer_id;
    (void)user_data;

    if (!s_q66_cc.active) return;

    q66_widget_tick();
#ifdef Q66_EXTRA_UI_TICK
    Q66_EXTRA_UI_TICK();
#endif

    tiles_cont = q66_find_tiles_cont();
    if (tiles_cont == 0) {
        if (s_q66_cc.lk_group != 0 || s_q66_cc.mounted_cont != 0) {
            q66_clear_widget_refs();
            s_q66_cc.struct_dirty = 1u;
        }
        return;
    }

    count = q66_count_tiles();
    if (tiles_cont != s_q66_cc.mounted_cont) {
        q66_clear_widget_refs();
        s_q66_cc.struct_dirty = 1u;
    }

    if (s_q66_cc.struct_dirty) {
        q66_unmount_group_if_alive(tiles_cont);
        if (count > 0u && luminkit_core_tile_enabled()) {
            q66_mount_group(tiles_cont);
        } else {
            s_q66_cc.struct_dirty = 0u;
            s_q66_cc.visual_dirty = 0u;
        }
    } else if (s_q66_cc.lk_group == 0 && count > 0u && luminkit_core_tile_enabled()) {
        q66_mount_group(tiles_cont);
    } else if (s_q66_cc.visual_dirty) {
        q66_sync_visuals_now();
    }

    if (s_q66_cc.lk_group != 0) {
        should_hide = luminkit_core_tile_enabled() ? 0u : 1u;
        if (should_hide != s_q66_cc.last_hidden) {
            if (should_hide) {
                q66_add_flag(s_q66_cc.lk_group, Q66_LV_FLAG_HIDDEN);
            } else {
                q66_clear_flag(s_q66_cc.lk_group, Q66_LV_FLAG_HIDDEN);
            }
            ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(tiles_cont);
            s_q66_cc.last_hidden = should_hide;
        }
    }
}

static int32_t q66_tile_on_activate(const struct canopus_context_v1 *ctx)
{
    canopus_memset(&s_q66_cc, 0, sizeof(s_q66_cc));
    s_q66_cc.timer_id = -1;
    s_q66_cc.active = 1u;
    q66_widget_on_activate();

    if (ctx != 0 && canopus_services_has(ctx, CANOPUS_SVC_TIME, 1) &&
        ctx->time != 0 && ctx->time->timer_create != 0 &&
        ctx->time->timer_start != 0) {
        int32_t tid = ctx->time->timer_create(ctx, 150u, 1, q66_ui_tick, 0);
        if (tid >= 0) {
            if (ctx->time->timer_start(ctx, tid) == CANOPUS_SVC_OK) {
                s_q66_cc.timer_id = tid;
            } else if (ctx->time->timer_destroy != 0) {
                (void)ctx->time->timer_destroy(ctx, tid);
            }
        }
    }
    return LUMINKIT_OK;
}

static int32_t q66_tile_on_deactivate(const struct canopus_context_v1 *ctx)
{
    s_q66_cc.active = 0u;
    if (s_q66_cc.timer_id >= 0 && ctx != 0 &&
        canopus_services_has(ctx, CANOPUS_SVC_TIME, 1) && ctx->time != 0) {
        if (ctx->time->timer_stop != 0) {
            (void)ctx->time->timer_stop(ctx, s_q66_cc.timer_id);
        }
        if (ctx->time->timer_destroy != 0) {
            (void)ctx->time->timer_destroy(ctx, s_q66_cc.timer_id);
        }
        s_q66_cc.timer_id = -1;
    }
    q66_unmount_group_if_alive(q66_find_tiles_cont());
    q66_widget_on_deactivate();
    canopus_memset(&s_q66_cc, 0, sizeof(s_q66_cc));
    s_q66_cc.timer_id = -1;
    return LUMINKIT_OK;
}

static int32_t q66_tile_attach(const struct canopus_context_v1 *ctx,
                               int32_t tile_id,
                               const struct luminkit_tile_desc_v1 *desc)
{
    uint32_t i;
    int32_t free_idx = -1;
    struct q66_tile_entry *e;
    (void)ctx;

    if (tile_id <= 0 || desc == 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_q66_cc.tiles[i].used && s_q66_cc.tiles[i].tile_id == tile_id) {
            return LUMINKIT_ERR_EXIST;
        }
        if (!s_q66_cc.tiles[i].used && free_idx < 0) free_idx = (int32_t)i;
    }
    if (free_idx < 0) return LUMINKIT_ERR_NOMEM;

    e = &s_q66_cc.tiles[free_idx];
    canopus_memset(e, 0, sizeof(*e));
    e->used = 1u;
    e->tile_id = tile_id;
    e->tile_kind = desc->tile_kind;
    e->state = desc->initial_state;
    (void)luminkit_str_copy(e->label, sizeof(e->label), desc->label);
    (void)luminkit_str_copy(e->subtitle, sizeof(e->subtitle), desc->subtitle);
    (void)luminkit_str_copy(e->icon_active, sizeof(e->icon_active), desc->icon_active_path);
    (void)luminkit_str_copy(e->icon_inactive, sizeof(e->icon_inactive), desc->icon_inactive_path);
    e->has_icon = (q66_tile_icon_for_state(e) != 0) ? 1u : 0u;
    s_q66_cc.struct_dirty = 1u;
    return LUMINKIT_OK;
}

static int32_t q66_tile_refresh(const struct canopus_context_v1 *ctx,
                                int32_t tile_id,
                                const struct luminkit_tile_update_v1 *upd)
{
    uint32_t i;
    (void)ctx;

    if (tile_id <= 0 || upd == 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        struct q66_tile_entry *e = &s_q66_cc.tiles[i];
        if (e->used && e->tile_id == tile_id) {
            uint8_t old_has_icon = e->has_icon;
            uint8_t new_has_icon;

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
            new_has_icon = (q66_tile_icon_for_state(e) != 0) ? 1u : 0u;
            if (new_has_icon != old_has_icon) {
                s_q66_cc.struct_dirty = 1u;
            } else {
                s_q66_cc.visual_dirty = 1u;
            }
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t q66_tile_state_sync(const struct canopus_context_v1 *ctx,
                                   int32_t tile_id,
                                   uint32_t new_state)
{
    uint32_t i;
    (void)ctx;

    if (tile_id <= 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_q66_cc.tiles[i].used && s_q66_cc.tiles[i].tile_id == tile_id) {
            s_q66_cc.tiles[i].state = new_state;
            s_q66_cc.visual_dirty = 1u;
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t q66_tile_detach(const struct canopus_context_v1 *ctx,
                               int32_t tile_id)
{
    uint32_t i;
    (void)ctx;

    if (tile_id <= 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_q66_cc.tiles[i].used && s_q66_cc.tiles[i].tile_id == tile_id) {
            canopus_memset(&s_q66_cc.tiles[i], 0, sizeof(s_q66_cc.tiles[i]));
            s_q66_cc.struct_dirty = 1u;
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t q66_open_page(const struct canopus_context_v1 *ctx,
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
