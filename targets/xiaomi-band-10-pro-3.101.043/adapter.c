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
#include "luminkit_focus_backend.h"
#include "luminkit_target.h"
#include "luminkit_widget_layout.h"
#include "luminkit_widget_draw.h"

static const struct luminkit_focus_hw_cfg s_p67_043_focus_cfg = {
    LUMINKIT_FOCUS_MODE_SINGLE_HANDLE,
    2u, /* scene=2: 3-zone ticket template + Super Island */
    0u, /* LVGL v9 icons */
    0u, /* remove_message returns int */
    "c52436d", /* handle_focus_msg_separately */
    "ca9abbd", /* lvx_notification_remove_message */
    0,
    0,
    0,
    "c201fe1", /* clock_gettime */
};

static int32_t p67_043_island_attach(const struct canopus_context_v1 *ctx,
                                     int32_t island_id,
                                     const struct luminkit_island_desc_v1 *desc)
{
    return luminkit_focus_backend_attach(&s_p67_043_focus_cfg, ctx, island_id, desc, 0);
}

static int32_t p67_043_island_attach_ext(const struct canopus_context_v1 *ctx,
                                         int32_t island_id,
                                         const struct luminkit_island_desc_v1 *desc,
                                         const struct luminkit_island_ext_v1 *ext)
{
    return luminkit_focus_backend_attach(&s_p67_043_focus_cfg, ctx, island_id, desc, ext);
}

static int32_t p67_043_island_refresh(const struct canopus_context_v1 *ctx,
                                      int32_t island_id,
                                      const struct luminkit_island_update_v1 *upd)
{
    return luminkit_focus_backend_refresh(&s_p67_043_focus_cfg, ctx, island_id, upd);
}

static int32_t p67_043_island_detach(const struct canopus_context_v1 *ctx,
                                     int32_t island_id)
{
    return luminkit_focus_backend_detach(&s_p67_043_focus_cfg, ctx, island_id);
}

static uint32_t p67_043_read_wall_sec(const struct canopus_context_v1 *ctx)
{
    (void)ctx;
    return luminkit_focus_read_wall_sec(&s_p67_043_focus_cfg);
}

#define P67_043_CC_ROOT_PTR_ADDR       UINT32_C(0x2010FE50)
#define P67_043_CC_ACTIVE_GRID_ADDR    UINT32_C(0x2010FE5C)
#define P67_043_CC_EDIT_MODE_ADDR      UINT32_C(0x2010FE6C)
#define P67_043_CC_EDIT_BTN_ADDR       UINT32_C(0x2010FE84)
#define P67_043_CC_INACTIVE_GRID_ADDR  UINT32_C(0x2010FE88)
#define P67_043_CC_DIVIDER_ADDR        UINT32_C(0x2010FE8C)
#define P67_043_REMIND_UID_ADDR        UINT32_C(0x20110F38)
#define P67_043_REMIND_CONT_ADDR       UINT32_C(0x20110F88)
#define P67_043_FOCUS_UID_ADDR         UINT32_C(0x20110F30)
#define P67_043_FOCUS_ROOT_ADDR        UINT32_C(0x20110F4C)
#define P67_043_WIDGET_ROOT_ADDR       UINT32_C(0x201100E0)
#define P67_043_WIDGET_LIST_ADDR       UINT32_C(0x201100DC)

#define P67_CC_ICON_DELETE "/resource/app/control_center/icon/delete.bin"
#define P67_CC_ICON_ADD    "/resource/app/control_center/icon/add.bin"

#define P67_LV_SIZE_CONTENT UINT32_C(0x200007D1)
#define P67_LV_FLAG_HIDDEN     UINT32_C(1)
#define P67_LV_FLAG_CLICKABLE  UINT32_C(2)
#define P67_LV_FLAG_SCROLLABLE UINT32_C(16)

#define P67_LV_ALIGN_TOP_LEFT       UINT32_C(1)
#define P67_LV_ALIGN_TOP_RIGHT      UINT32_C(3)
#define P67_LV_ALIGN_CENTER         UINT32_C(9)
#define P67_LV_ALIGN_OUT_BOTTOM_MID UINT32_C(14)
#define P67_TEXT_ALIGN_LEFT         UINT32_C(1)

#define P67_LV_EVT_SHORT_CLICKED UINT32_C(4)
#define P67_LV_EVT_LONG_PRESSED  FW_UI_EVENT_LONG_PRESSED
#define P67_LV_EVT_RELEASED      FW_UI_EVENT_RELEASED
#define P67_LV_EVT_DELETE        FW_UI_FONT_EVENT_DELETE

/* LVGL 9 local style property IDs (verified in target firmware + canopus_ui_host.c). */
#define P67_STYLE_RADIUS       FW_UI_STYLE_RADIUS /* 12 */
#define P67_STYLE_PAD_TOP      UINT32_C(16)
#define P67_STYLE_PAD_BOTTOM   UINT32_C(17)
#define P67_STYLE_PAD_LEFT     UINT32_C(18)
#define P67_STYLE_PAD_RIGHT    UINT32_C(19)
#define P67_STYLE_BG_COLOR     UINT32_C(28)
#define P67_STYLE_BG_OPA       UINT32_C(29)
#define P67_STYLE_BG_GRAD_DIR  UINT32_C(32)
#define P67_STYLE_BG_MAIN_STOP UINT32_C(33)
#define P67_STYLE_BG_GRAD_STOP UINT32_C(34)
#define P67_STYLE_BG_GRAD_COL  UINT32_C(35)
#define P67_STYLE_CLIP_CORNER  FW_UI_STYLE_CLIP_CORNER /* 45 */
#define P67_STYLE_BORDER_WIDTH UINT32_C(48)
#define P67_STYLE_BORDER_COLOR UINT32_C(49)
#define P67_STYLE_BORDER_OPA   UINT32_C(50)
#define P67_STYLE_TEXT_COLOR   UINT32_C(88)
#define P67_STYLE_TEXT_OPA     UINT32_C(89)
#define P67_STYLE_TEXT_ALIGN   UINT32_C(94)
#define P67_STYLE_OPA          FW_UI_STYLE_OPA /* 95 */
#define P67_LV_PART_INDICATOR  UINT32_C(0x20000)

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
    uint8_t user_hidden;
    uint8_t reserved_pad;
    int32_t tile_id;
    uint32_t tile_kind;
    uint32_t state;
    char tile_key[LUMINKIT_KEY_MAX];
    char label[LUMINKIT_TITLE_MAX];
    char subtitle[LUMINKIT_SUBTITLE_MAX];
    char icon_active[LUMINKIT_PATH_MAX];
    char icon_inactive[LUMINKIT_PATH_MAX];
    void *item_obj;
    void *btn_obj;
    void *img_obj;
    void *label_obj;
    void *sub_obj;
    void *badge_obj;
    void *edit_lbl_obj;
};

static struct {
    const struct canopus_context_v1 *ctx;
    uint8_t active;
    uint8_t struct_dirty;
    uint8_t visual_dirty;
    uint8_t parked;
    uint8_t last_edit_mode;
    uint8_t last_tiles_enabled;
    int32_t canopus_timer_id;
    void *fw_lv_timer;
    void *mounted_cc_root;
    void *mounted_active_grid;
    void *mounted_inactive_grid;
    void *mounted_edit_btn;
    void *park_obj;
    struct {
        void *last_root;
        uint64_t last_uid;
        uint32_t last_seq;
        uint32_t last_child_cnt;
    } focus_ui[2];
    struct p67_tile_entry tiles[LUMINKIT_MAX_TILES];
} s_p67_cc;

struct p67_lv_image_dsc_v9 {
    uint32_t header_word0;
    uint16_t w;
    uint16_t h;
    uint16_t stride;
    uint16_t reserved_2;
    uint32_t data_size;
    const uint8_t *data;
    const void *reserved;
};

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
    void *node_objs[LUMINKIT_WIDGET_MAX_NODES];
    void *node_sub_objs[LUMINKIT_WIDGET_MAX_NODES];
    void *draw_raw[LUMINKIT_WIDGET_MAX_NODES];
    uint32_t draw_raw_bytes[LUMINKIT_WIDGET_MAX_NODES];
    struct p67_lv_image_dsc_v9 draw_dsc[LUMINKIT_WIDGET_MAX_NODES];
};

static struct {
    uint8_t active;
    uint8_t struct_dirty;
    uint8_t visual_dirty;
    uint8_t last_hidden;
    void *mounted_list;
    void *lk_deck;
    void *pending_free[64];
    uint32_t pending_free_cnt;
    struct p67_widget_entry widgets[LUMINKIT_MAX_WIDGETS];
} s_p67_w;

static void p67_style_set_sel(void *obj, uint32_t prop, uint32_t val, uint32_t sel)
{
    ((void (*)(void *, uint32_t, uint32_t, uint32_t))(uintptr_t)
         FW_LV_OBJECT_SET_LOCAL_STYLE_PROP)(obj, prop, val, sel);
}

static void p67_style_set(void *obj, uint32_t prop, uint32_t val)
{
    p67_style_set_sel(obj, prop, val, 0u);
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

static void p67_align_to(void *obj, void *base, uint32_t align, int32_t x, int32_t y)
{
    ((void (*)(void *, void *, uint32_t, int32_t, int32_t))(uintptr_t)FW_LVX_ALIGN_TO)(
        obj, base, align, x, y);
}

static uint32_t p67_obj_get_child_cnt(void *obj)
{
    typedef uint32_t (*get_cnt_fn)(void *);
    uintptr_t addr = luminkit_focus_parse_hex("c5881d9");
    if (obj == 0 || addr == 0u) return 0u;
    return ((get_cnt_fn)addr)(obj);
}

static void *p67_obj_get_child(void *obj, int32_t idx)
{
    typedef void *(*get_child_fn)(void *, int32_t);
    uintptr_t addr = luminkit_focus_parse_hex("c5886e1");
    if (obj == 0 || addr == 0u) return 0;
    return ((get_child_fn)addr)(obj, idx);
}

static void p67_obj_set_parent(void *obj, void *parent)
{
    typedef void (*set_parent_fn)(void *, void *);
    uintptr_t addr = luminkit_focus_parse_hex("c588d01");
    if (obj == 0 || parent == 0 || addr == 0u) return;
    ((set_parent_fn)addr)(obj, parent);
}

static void p67_tile_kv_key(char *out, uint32_t cap, const char *tile_key)
{
    const char *prefix = "lk_p67_th_";
    uint32_t p = 0u;
    uint32_t i = 0u;
    if (out == 0 || cap == 0u) return;
    while (prefix[i] != '\0' && p + 1u < cap) out[p++] = prefix[i++];
    if (tile_key != 0) {
        i = 0u;
        while (tile_key[i] != '\0' && p + 1u < cap) out[p++] = tile_key[i++];
    }
    out[p] = '\0';
}

static uint8_t p67_load_tile_hidden(const struct canopus_context_v1 *ctx,
                                    const char *tile_key)
{
    char kv_key[LUMINKIT_KEY_MAX + 12u];

    if (ctx == 0 || tile_key == 0 || tile_key[0] == '\0' ||
        !canopus_services_has(ctx, CANOPUS_SVC_KV, 1) ||
        ctx->kv == 0 || ctx->kv->get_bool == 0) {
        return 0u;
    }
    p67_tile_kv_key(kv_key, sizeof(kv_key), tile_key);
    return ctx->kv->get_bool(ctx, kv_key, 0) ? 1u : 0u;
}

static void p67_save_tile_hidden(const struct canopus_context_v1 *ctx,
                                 const char *tile_key,
                                 uint8_t hidden)
{
    char kv_key[LUMINKIT_KEY_MAX + 12u];

    if (ctx == 0 || tile_key == 0 || tile_key[0] == '\0' ||
        !canopus_services_has(ctx, CANOPUS_SVC_KV, 1) ||
        ctx->kv == 0 || ctx->kv->set_bool == 0) {
        return;
    }
    p67_tile_kv_key(kv_key, sizeof(kv_key), tile_key);
    (void)ctx->kv->set_bool(ctx, kv_key, hidden ? 1 : 0);
}

static void p67_clear_widget_refs(void)
{
    uint32_t i;
    s_p67_cc.park_obj = 0;
    s_p67_cc.mounted_cc_root = 0;
    s_p67_cc.mounted_active_grid = 0;
    s_p67_cc.mounted_inactive_grid = 0;
    s_p67_cc.mounted_edit_btn = 0;
    s_p67_cc.parked = 0u;
    s_p67_cc.last_edit_mode = 0u;
    s_p67_cc.last_tiles_enabled = 1u;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        s_p67_cc.tiles[i].item_obj = 0;
        s_p67_cc.tiles[i].btn_obj = 0;
        s_p67_cc.tiles[i].img_obj = 0;
        s_p67_cc.tiles[i].label_obj = 0;
        s_p67_cc.tiles[i].sub_obj = 0;
        s_p67_cc.tiles[i].badge_obj = 0;
        s_p67_cc.tiles[i].edit_lbl_obj = 0;
    }
}

static void p67_apply_tile_visual(struct p67_tile_entry *e)
{
    uint32_t text_col;
    uint32_t opa;
    const char *icon_src;
    uint8_t edit_mode;
    uint8_t tiles_enabled;

    if (e == 0 || !e->used || e->btn_obj == 0 || e->item_obj == 0) return;

    edit_mode = *(volatile uint8_t *)(uintptr_t)P67_043_CC_EDIT_MODE_ADDR;
    tiles_enabled = luminkit_core_tile_enabled() ? 1u : 0u;

    if (!tiles_enabled || (e->user_hidden && edit_mode == 0u)) {
        p67_add_flag(e->item_obj, P67_LV_FLAG_HIDDEN);
    } else {
        p67_clear_flag(e->item_obj, P67_LV_FLAG_HIDDEN);
    }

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
    if (e->badge_obj != 0) {
        ((void (*)(void *, const void *))(uintptr_t)FW_LVX_IMAGE_SET_SRC)(
            e->badge_obj, e->user_hidden ? P67_CC_ICON_ADD : P67_CC_ICON_DELETE);
        p67_align_to(e->badge_obj, e->btn_obj, P67_LV_ALIGN_TOP_RIGHT, 0, 0);
        if (edit_mode != 0u) {
            p67_clear_flag(e->badge_obj, P67_LV_FLAG_HIDDEN);
        } else {
            p67_add_flag(e->badge_obj, P67_LV_FLAG_HIDDEN);
        }
    }
    if (e->edit_lbl_obj != 0) {
        ((void (*)(void *, const char *))(uintptr_t)FW_LVX_LABEL_SET_TEXT)(
            e->edit_lbl_obj, e->label);
        if (edit_mode != 0u) {
            p67_clear_flag(e->edit_lbl_obj, P67_LV_FLAG_HIDDEN);
        } else {
            p67_add_flag(e->edit_lbl_obj, P67_LV_FLAG_HIDDEN);
        }
    }
}

static void p67_sync_edit_containers(void)
{
    uint8_t edit_mode = *(volatile uint8_t *)(uintptr_t)P67_043_CC_EDIT_MODE_ADDR;
    void *inactive_grid = s_p67_cc.mounted_inactive_grid;
    void *divider = *(void *volatile *)(uintptr_t)P67_043_CC_DIVIDER_ADDR;
    void *cc_root = s_p67_cc.mounted_cc_root;

    if (inactive_grid != 0) {
        if (edit_mode != 0u && p67_obj_get_child_cnt(inactive_grid) > 0u) {
            p67_clear_flag(inactive_grid, P67_LV_FLAG_HIDDEN);
            if (divider != 0) p67_clear_flag(divider, P67_LV_FLAG_HIDDEN);
        } else {
            p67_add_flag(inactive_grid, P67_LV_FLAG_HIDDEN);
            if (divider != 0) p67_add_flag(divider, P67_LV_FLAG_HIDDEN);
        }
        ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(inactive_grid);
    }
    if (s_p67_cc.mounted_active_grid != 0) {
        ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(s_p67_cc.mounted_active_grid);
    }
    if (cc_root != 0) {
        ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(cc_root);
    }
}

static void p67_sync_visuals_now(void)
{
    uint32_t i;
    if (s_p67_cc.park_obj == 0) return;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_p67_cc.tiles[i].used && s_p67_cc.tiles[i].btn_obj != 0) {
            p67_apply_tile_visual(&s_p67_cc.tiles[i]);
        }
    }
    s_p67_cc.visual_dirty = 0u;
}

static void p67_park_tiles(void)
{
    uint32_t i;
    if (s_p67_cc.park_obj == 0 || s_p67_cc.parked) return;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_p67_cc.tiles[i].used && s_p67_cc.tiles[i].item_obj != 0) {
            p67_obj_set_parent(s_p67_cc.tiles[i].item_obj, s_p67_cc.park_obj);
        }
    }
    s_p67_cc.parked = 1u;
}

static void p67_unpark_tiles(void)
{
    uint32_t i;
    void *active_grid = *(void *volatile *)(uintptr_t)P67_043_CC_ACTIVE_GRID_ADDR;
    void *inactive_grid = *(void *volatile *)(uintptr_t)P67_043_CC_INACTIVE_GRID_ADDR;

    if (!s_p67_cc.parked) return;
    s_p67_cc.mounted_active_grid = active_grid;
    s_p67_cc.mounted_inactive_grid = inactive_grid;

    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        struct p67_tile_entry *e = &s_p67_cc.tiles[i];
        void *target_grid;
        if (!e->used || e->item_obj == 0) continue;
        target_grid = (e->user_hidden && inactive_grid != 0) ? inactive_grid : active_grid;
        if (target_grid != 0) {
            p67_obj_set_parent(e->item_obj, target_grid);
        }
    }
    s_p67_cc.parked = 0u;
    p67_sync_visuals_now();
    p67_sync_edit_containers();
}

static void p67_on_park_delete(void *event)
{
    (void)event;
    p67_clear_widget_refs();
    s_p67_cc.struct_dirty = 1u;
}

static void p67_on_edit_btn_event(void *event)
{
    uint32_t code;
    if (!s_p67_cc.active || event == 0) return;
    code = ((uint32_t (*)(void *))(uintptr_t)FW_LVX_EVENT_GET_CODE)(event);
    if (code == P67_LV_EVT_SHORT_CLICKED) {
        p67_park_tiles();
    } else if (code == P67_LV_EVT_RELEASED) {
        p67_unpark_tiles();
        s_p67_cc.last_edit_mode = *(volatile uint8_t *)(uintptr_t)P67_043_CC_EDIT_MODE_ADDR;
    }
}

static struct p67_tile_entry *p67_find_tile_by_id(int32_t tile_id)
{
    uint32_t i;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_p67_cc.tiles[i].used && s_p67_cc.tiles[i].tile_id == tile_id) {
            return &s_p67_cc.tiles[i];
        }
    }
    return 0;
}

static void p67_on_tile_event(void *event)
{
    uint32_t code;
    void *ud;
    int32_t tile_id;
    uint8_t edit_mode;

    if (!s_p67_cc.active || event == 0) return;
    code = ((uint32_t (*)(void *))(uintptr_t)FW_LVX_EVENT_GET_CODE)(event);
    ud = ((void *(*)(void *))(uintptr_t)FW_LVX_EVENT_GET_USER_DATA)(event);
    tile_id = (int32_t)(intptr_t)ud;
    if (tile_id <= 0) return;

    edit_mode = *(volatile uint8_t *)(uintptr_t)P67_043_CC_EDIT_MODE_ADDR;
    if (edit_mode != 0u) {
        if (code == P67_LV_EVT_SHORT_CLICKED) {
            struct p67_tile_entry *e = p67_find_tile_by_id(tile_id);
            void *active_grid = s_p67_cc.mounted_active_grid;
            void *inactive_grid = s_p67_cc.mounted_inactive_grid;
            void *target_grid;
            if (e == 0 || e->item_obj == 0) return;
            e->user_hidden = e->user_hidden ? 0u : 1u;
            p67_save_tile_hidden(s_p67_cc.ctx, e->tile_key, e->user_hidden);
            target_grid = (e->user_hidden && inactive_grid != 0) ? inactive_grid : active_grid;
            if (target_grid != 0) {
                p67_obj_set_parent(e->item_obj, target_grid);
            }
            p67_apply_tile_visual(e);
            p67_sync_edit_containers();
        }
        return;
    }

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
    if (s_p67_cc.park_obj != 0 && s_p67_cc.mounted_cc_root == current_cc_root &&
        current_cc_root != 0) {
        void *park = s_p67_cc.park_obj;
        void *active_grid = s_p67_cc.mounted_active_grid;
        void *inactive_grid = s_p67_cc.mounted_inactive_grid;
        uint32_t i;
        void *items[LUMINKIT_MAX_TILES];
        for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
            items[i] = s_p67_cc.tiles[i].used ? s_p67_cc.tiles[i].item_obj : 0;
        }
        p67_clear_widget_refs();
        for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
            if (items[i] != 0) p67_obj_delete(items[i]);
        }
        p67_obj_delete(park);
        if (active_grid != 0) {
            ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(active_grid);
        }
        if (inactive_grid != 0) {
            ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(inactive_grid);
        }
        ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(current_cc_root);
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
    uint32_t i;
    void *active_grid;
    void *inactive_grid;
    void *edit_btn;
    void *park;

    count = p67_count_tiles();
    active_grid = *(void *volatile *)(uintptr_t)P67_043_CC_ACTIVE_GRID_ADDR;
    inactive_grid = *(void *volatile *)(uintptr_t)P67_043_CC_INACTIVE_GRID_ADDR;
    edit_btn = *(void *volatile *)(uintptr_t)P67_043_CC_EDIT_BTN_ADDR;
    if (cc_root == 0 || active_grid == 0 || count == 0u || !luminkit_core_tile_enabled()) {
        return;
    }

    /* Park anchor child inside cc_root tracks cc_root destruction safely. */
    park = p67_box_create(cc_root);
    if (park == 0) return;

    p67_clear_flag(park, P67_LV_FLAG_SCROLLABLE);
    p67_add_flag(park, P67_LV_FLAG_HIDDEN);
    p67_set_size(park, 0, 0);
    p67_add_event(park, p67_on_park_delete, P67_LV_EVT_DELETE, 0);

    s_p67_cc.park_obj = park;
    s_p67_cc.mounted_cc_root = cc_root;
    s_p67_cc.mounted_active_grid = active_grid;
    s_p67_cc.mounted_inactive_grid = inactive_grid;
    s_p67_cc.parked = 0u;

    if (edit_btn != 0 && edit_btn != s_p67_cc.mounted_edit_btn) {
        p67_add_event(edit_btn, p67_on_edit_btn_event, P67_LV_EVT_SHORT_CLICKED, 0);
        p67_add_event(edit_btn, p67_on_edit_btn_event, P67_LV_EVT_RELEASED, 0);
        s_p67_cc.mounted_edit_btn = edit_btn;
    }

    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        struct p67_tile_entry *e = &s_p67_cc.tiles[i];
        void *target_grid;
        void *item;
        void *btn;
        void *lbl;
        void *badge;
        void *edit_lbl;
        int has_sub;

        if (!e->used) continue;

        target_grid = (e->user_hidden && inactive_grid != 0) ? inactive_grid : active_grid;
        item = p67_box_create(target_grid);
        if (item == 0) continue;

        p67_clear_flag(item, P67_LV_FLAG_SCROLLABLE);
        p67_clear_flag(item, P67_LV_FLAG_CLICKABLE);
        p67_set_size(item, 156, (int32_t)P67_LV_SIZE_CONTENT);
        p67_style_set(item, P67_STYLE_BG_OPA, 0u);
        p67_style_set(item, P67_STYLE_CLIP_CORNER, 0u);
        p67_style_set(item, P67_STYLE_BORDER_WIDTH, 0u);
        p67_style_set(item, P67_STYLE_PAD_TOP, 0u);
        p67_style_set(item, P67_STYLE_PAD_BOTTOM, 0u);
        p67_style_set(item, P67_STYLE_PAD_LEFT, 0u);
        p67_style_set(item, P67_STYLE_PAD_RIGHT, 0u);

        btn = p67_box_create(item);
        if (btn == 0) {
            p67_obj_delete(item);
            continue;
        }

        p67_clear_flag(btn, P67_LV_FLAG_SCROLLABLE);
        p67_add_flag(btn, P67_LV_FLAG_CLICKABLE);
        p67_set_size(btn, 156, 128);
        p67_align(btn, P67_LV_ALIGN_TOP_LEFT, 0, 0);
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

        e->item_obj = item;
        e->btn_obj = btn;
        e->img_obj = 0;
        e->label_obj = 0;
        e->sub_obj = 0;
        e->badge_obj = 0;
        e->edit_lbl_obj = 0;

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

        badge = ((void *(*)(void *, const void *))(uintptr_t)
                     FW_LVX_IMAGE_CREATE)(item, 0);
        if (badge != 0) {
            p67_add_flag(badge, P67_LV_FLAG_CLICKABLE);
            ((void (*)(void *, const void *))(uintptr_t)FW_LVX_IMAGE_SET_SRC)(
                badge, e->user_hidden ? P67_CC_ICON_ADD : P67_CC_ICON_DELETE);
            p67_align_to(badge, btn, P67_LV_ALIGN_TOP_RIGHT, 0, 0);
            p67_add_event(badge, p67_on_tile_event, P67_LV_EVT_SHORT_CLICKED,
                          (void *)(intptr_t)e->tile_id);
            e->badge_obj = badge;
        }

        edit_lbl = ((void *(*)(void *))(uintptr_t)FW_LVX_LABEL_CREATE)(item);
        if (edit_lbl != 0) {
            ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                 FW_LVX_STYLE_APPLY)(edit_lbl,
                                     (const void *)(uintptr_t)FW_STYLE_MISANS_MEDIUM_24,
                                     255u, 0u);
            p67_set_size(edit_lbl, 156, (int32_t)P67_LV_SIZE_CONTENT);
            p67_style_set(edit_lbl, P67_STYLE_TEXT_COLOR, P67_COLOR_TEXT_MAIN);
            p67_style_set(edit_lbl, P67_STYLE_TEXT_ALIGN, P67_TEXT_ALIGN_CENTER);
            p67_align_to(edit_lbl, btn, P67_LV_ALIGN_OUT_BOTTOM_MID, 0, 8);
            e->edit_lbl_obj = edit_lbl;
        }

        p67_apply_tile_visual(e);
    }

    s_p67_cc.last_edit_mode = *(volatile uint8_t *)(uintptr_t)P67_043_CC_EDIT_MODE_ADDR;
    s_p67_cc.last_tiles_enabled = luminkit_core_tile_enabled() ? 1u : 0u;
    p67_sync_edit_containers();
    s_p67_cc.struct_dirty = 0u;
    s_p67_cc.visual_dirty = 0u;
}

static void p67_center_focus_tree(void *obj, uint32_t depth, uint32_t *budget)
{
    uint32_t cnt;
    uint32_t i;

    if (obj == 0 || depth > 8u || budget == 0 || *budget == 0u) return;
    (*budget)--;

    p67_style_set(obj, P67_STYLE_TEXT_ALIGN, P67_TEXT_ALIGN_CENTER);

    cnt = p67_obj_get_child_cnt(obj);
    if (cnt > 32u) cnt = 32u;
    for (i = 0u; i < cnt; i++) {
        void *child = p67_obj_get_child(obj, (int32_t)i);
        if (child != 0) {
            p67_center_focus_tree(child, depth + 1u, budget);
        }
    }
}

static void p67_center_focus_slot(uint32_t idx,
                                  uint32_t uid_addr,
                                  uint32_t root_addr)
{
    void *root = *(void *volatile *)(uintptr_t)root_addr;
    uint32_t child_cnt;
    uint64_t uid;
    uint32_t seq;
    uint32_t budget;

    if (root == 0) {
        canopus_memset(&s_p67_cc.focus_ui[idx], 0, sizeof(s_p67_cc.focus_ui[idx]));
        return;
    }

    {
        uint32_t uid_lo = *(volatile uint32_t *)(uintptr_t)uid_addr;
        uint32_t uid_hi = *(volatile uint32_t *)(uintptr_t)(uid_addr + 4u);
        uid = ((uint64_t)uid_hi << 32) | (uint64_t)uid_lo;
    }
    if (!luminkit_focus_owns_uid(uid)) return;

    child_cnt = p67_obj_get_child_cnt(root);
    if (child_cnt == 0u) return;

    seq = luminkit_focus_sequence();
    if (root == s_p67_cc.focus_ui[idx].last_root &&
        uid == s_p67_cc.focus_ui[idx].last_uid &&
        seq == s_p67_cc.focus_ui[idx].last_seq &&
        child_cnt == s_p67_cc.focus_ui[idx].last_child_cnt) {
        return;
    }

    budget = 96u;
    p67_center_focus_tree(root, 0u, &budget);
    ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(root);
    s_p67_cc.focus_ui[idx].last_root = root;
    s_p67_cc.focus_ui[idx].last_uid = uid;
    s_p67_cc.focus_ui[idx].last_seq = seq;
    s_p67_cc.focus_ui[idx].last_child_cnt = child_cnt;
}

static void p67_focus_center_tick(void)
{
    p67_center_focus_slot(0u, P67_043_REMIND_UID_ADDR, P67_043_REMIND_CONT_ADDR);
    p67_center_focus_slot(1u, P67_043_FOCUS_UID_ADDR, P67_043_FOCUS_ROOT_ADDR);
}

static void p67_widget_tick(void);

static void p67_ui_tick(void)
{
    void *cc_root;
    uint8_t edit_mode;
    uint8_t tiles_enabled;
    uint32_t count;

    if (!s_p67_cc.active) return;

    p67_focus_center_tick();
    p67_widget_tick();

    cc_root = *(void *volatile *)(uintptr_t)P67_043_CC_ROOT_PTR_ADDR;
    if (cc_root == 0) {
        if (s_p67_cc.park_obj != 0 || s_p67_cc.mounted_cc_root != 0) {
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

    if (s_p67_cc.parked) {
        p67_unpark_tiles();
    }

    if (s_p67_cc.struct_dirty) {
        p67_unmount_grid_if_alive(cc_root);
        if (count > 0u && luminkit_core_tile_enabled()) {
            p67_mount_grid(cc_root);
        } else {
            s_p67_cc.struct_dirty = 0u;
            s_p67_cc.visual_dirty = 0u;
        }
    } else if (s_p67_cc.park_obj == 0 && count > 0u && luminkit_core_tile_enabled()) {
        p67_mount_grid(cc_root);
    } else if (s_p67_cc.visual_dirty) {
        p67_sync_visuals_now();
    }

    if (s_p67_cc.park_obj != 0) {
        edit_mode = *(volatile uint8_t *)(uintptr_t)P67_043_CC_EDIT_MODE_ADDR;
        tiles_enabled = luminkit_core_tile_enabled() ? 1u : 0u;
        if (edit_mode != s_p67_cc.last_edit_mode ||
            tiles_enabled != s_p67_cc.last_tiles_enabled) {
            s_p67_cc.last_edit_mode = edit_mode;
            s_p67_cc.last_tiles_enabled = tiles_enabled;
            p67_sync_visuals_now();
            p67_sync_edit_containers();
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

static void p67_widget_push_free(void *raw)
{
    if (raw == 0) return;
    if (s_p67_w.pending_free_cnt < 64u) {
        s_p67_w.pending_free[s_p67_w.pending_free_cnt++] = raw;
    } else {
        ((void (*)(void *))(uintptr_t)CANOPUS_SUP_HEAP_FREE)(raw);
    }
}

static void p67_widget_free_draw_bufs(void)
{
    typedef void (*heap_free_fn)(void *);
    uint32_t i;
    uint32_t j;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        for (j = 0u; j < LUMINKIT_WIDGET_MAX_NODES; j++) {
            if (s_p67_w.widgets[i].draw_raw[j] != 0) {
                ((heap_free_fn)(uintptr_t)CANOPUS_SUP_HEAP_FREE)(
                    s_p67_w.widgets[i].draw_raw[j]);
                s_p67_w.widgets[i].draw_raw[j] = 0;
                s_p67_w.widgets[i].draw_raw_bytes[j] = 0u;
                canopus_memset(&s_p67_w.widgets[i].draw_dsc[j], 0,
                               sizeof(s_p67_w.widgets[i].draw_dsc[j]));
            }
        }
    }
    for (i = 0u; i < s_p67_w.pending_free_cnt; i++) {
        if (s_p67_w.pending_free[i] != 0) {
            ((heap_free_fn)(uintptr_t)CANOPUS_SUP_HEAP_FREE)(s_p67_w.pending_free[i]);
            s_p67_w.pending_free[i] = 0;
        }
    }
    s_p67_w.pending_free_cnt = 0u;
}

static void p67_widget_clear_refs(void)
{
    uint32_t i;
    uint32_t j;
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
        for (j = 0u; j < LUMINKIT_WIDGET_MAX_NODES; j++) {
            s_p67_w.widgets[i].node_objs[j] = 0;
            s_p67_w.widgets[i].node_sub_objs[j] = 0;
        }
    }
}

static void p67_apply_bg_grad(void *obj,
                              uint32_t grad_color,
                              uint8_t grad_dir,
                              uint8_t main_stop,
                              uint8_t grad_stop)
{
    if (obj == 0) return;
    if (grad_dir == LUMINKIT_WGRAD_VER || grad_dir == LUMINKIT_WGRAD_HOR) {
        p67_style_set(obj, P67_STYLE_BG_GRAD_DIR, grad_dir);
        p67_style_set(obj, P67_STYLE_BG_GRAD_COL, grad_color);
        p67_style_set(obj, P67_STYLE_BG_MAIN_STOP, main_stop);
        p67_style_set(obj, P67_STYLE_BG_GRAD_STOP, grad_stop > 0u ? grad_stop : 255u);
    } else {
        p67_style_set(obj, P67_STYLE_BG_GRAD_DIR, 0u);
    }
}

static uintptr_t p67_font_style_ptr(uint8_t font_size)
{
    switch (font_size) {
    case LUMINKIT_WFONT_LARGE:  return (uintptr_t)FW_STYLE_MISANS_DEMIBOLD_32;
    case LUMINKIT_WFONT_MEDIUM: return (uintptr_t)FW_STYLE_MISANS_MEDIUM_28;
    default:                    return (uintptr_t)FW_STYLE_MISANS_MEDIUM_24;
    }
}

static uint32_t p67_text_align_val(uint8_t text_align)
{
    switch (text_align) {
    case LUMINKIT_WTALIGN_CENTER: return 2u;
    case LUMINKIT_WTALIGN_RIGHT:  return 3u;
    default:                      return P67_TEXT_ALIGN_LEFT;
    }
}

static void p67_apply_node_visual(void *obj,
                                  void *sub_obj,
                                  int32_t nw,
                                  int32_t nh,
                                  const struct luminkit_widget_node_v1 *n)
{
    uint32_t n_opa;
    if (obj == 0 || n == 0) return;

    if ((n->flags & LUMINKIT_WNODE_FLAG_HIDDEN) != 0u) {
        p67_add_flag(obj, P67_LV_FLAG_HIDDEN);
    } else {
        p67_clear_flag(obj, P67_LV_FLAG_HIDDEN);
    }

    n_opa = (n->opa == 0u) ? 255u : (uint32_t)n->opa;
    p67_style_set(obj, P67_STYLE_OPA, n_opa);

    if (n->border_width > 0u) {
        p67_style_set(obj, P67_STYLE_BORDER_WIDTH, n->border_width);
        p67_style_set(obj, P67_STYLE_BORDER_COLOR, n->border_color);
        p67_style_set(obj, P67_STYLE_BORDER_OPA, n->border_opa > 0u ? n->border_opa : 255u);
    } else {
        p67_style_set(obj, P67_STYLE_BORDER_WIDTH, 0u);
    }

    switch (n->type) {
    case LUMINKIT_WNODE_BOX:
        p67_style_set(obj, P67_STYLE_BG_COLOR, n->bg_color);
        p67_style_set(obj, P67_STYLE_BG_OPA, n->bg_opa);
        p67_style_set(obj, P67_STYLE_RADIUS, n->radius);
        p67_apply_bg_grad(obj, n->bg_grad_color, n->bg_grad_dir,
                          n->bg_main_stop, n->bg_grad_stop);
        break;
    case LUMINKIT_WNODE_LABEL:
        ((void (*)(void *, const char *))(uintptr_t)FW_LVX_LABEL_SET_TEXT)(obj, n->text);
        p67_style_set(obj, P67_STYLE_TEXT_COLOR, n->fg_color);
        p67_style_set(obj, P67_STYLE_TEXT_OPA, n->fg_opa > 0u ? n->fg_opa : 255u);
        p67_style_set(obj, P67_STYLE_TEXT_ALIGN, p67_text_align_val(n->text_align));
        if (n->bg_opa > 0u) {
            p67_style_set(obj, P67_STYLE_BG_COLOR, n->bg_color);
            p67_style_set(obj, P67_STYLE_BG_OPA, n->bg_opa);
            p67_style_set(obj, P67_STYLE_RADIUS, n->radius);
        }
        break;
    case LUMINKIT_WNODE_IMAGE:
        if (n->text[0] != '\0') {
            ((void (*)(void *, const void *))(uintptr_t)FW_LVX_IMAGE_SET_SRC)(obj, n->text);
        }
        if (n->scale_x > 0u || n->scale_y > 0u) {
            int32_t sx = (n->scale_x > 0u) ? (int32_t)n->scale_x : 256;
            int32_t sy = (n->scale_y > 0u) ? (int32_t)n->scale_y : 256;
            ((void (*)(void *, int32_t, int32_t))(uintptr_t)FW_UI_IMAGE_SCALE)(obj, sx, sy);
        }
        break;
    case LUMINKIT_WNODE_BAR: {
        int32_t bmin = n->value_min;
        int32_t bmax = (n->value_max == bmin && bmin == 0) ? 100 : n->value_max;
        int32_t span = bmax - bmin;
        int32_t cur = n->value_cur;
        int32_t fill_w = 0;
        p67_style_set(obj, P67_STYLE_BG_COLOR, n->bg_color);
        p67_style_set(obj, P67_STYLE_BG_OPA, n->bg_opa > 0u ? n->bg_opa : 255u);
        p67_style_set(obj, P67_STYLE_RADIUS, n->radius);
        if (sub_obj != 0) {
            if (cur < bmin) cur = bmin;
            if (cur > bmax) cur = bmax;
            if (span > 0 && nw > 0) {
                fill_w = (nw * (cur - bmin)) / span;
            }
            if (fill_w <= 0) {
                p67_add_flag(sub_obj, P67_LV_FLAG_HIDDEN);
            } else {
                p67_clear_flag(sub_obj, P67_LV_FLAG_HIDDEN);
                p67_set_size(sub_obj, fill_w, nh);
            }
            p67_style_set(sub_obj, P67_STYLE_BG_COLOR, n->fg_color);
            p67_style_set(sub_obj, P67_STYLE_BG_OPA, n->fg_opa > 0u ? n->fg_opa : 255u);
            p67_style_set(sub_obj, P67_STYLE_RADIUS, n->radius);
            p67_apply_bg_grad(sub_obj, n->bg_grad_color, n->bg_grad_dir,
                              n->bg_main_stop, n->bg_grad_stop);
        }
        break;
    }
    case LUMINKIT_WNODE_BUTTON:
        p67_style_set(obj, P67_STYLE_BG_COLOR, n->bg_color);
        p67_style_set(obj, P67_STYLE_BG_OPA, n->bg_opa > 0u ? n->bg_opa : 255u);
        p67_style_set(obj, P67_STYLE_RADIUS, n->radius);
        p67_apply_bg_grad(obj, n->bg_grad_color, n->bg_grad_dir,
                          n->bg_main_stop, n->bg_grad_stop);
        if (sub_obj != 0) {
            ((void (*)(void *, const char *))(uintptr_t)FW_LVX_LABEL_SET_TEXT)(
                sub_obj, n->text);
            p67_style_set(sub_obj, P67_STYLE_TEXT_COLOR, n->fg_color);
            p67_style_set(sub_obj, P67_STYLE_TEXT_OPA, n->fg_opa > 0u ? n->fg_opa : 255u);
            p67_style_set(sub_obj, P67_STYLE_TEXT_ALIGN, p67_text_align_val(n->text_align));
        }
        break;
    case LUMINKIT_WNODE_DRAW:
        break;
    default:
        break;
    }
}

static struct p67_lv_image_dsc_v9 s_p67_dsc_ring[128];
static uint32_t s_p67_dsc_seq = 0u;

static void p67_render_draw_node(struct p67_widget_entry *e,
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
    int32_t cw = (nw > 326) ? 326 : nw;
    int32_t ch = (nh > 240) ? 240 : nh;
    uint32_t stride;
    uint32_t data_size;
    void *new_raw = 0;
    void *old_raw = 0;
    uint8_t *pixels;
    struct p67_lv_image_dsc_v9 *dsc;

    if (e == 0 || nobj == 0 || n == 0 || cw <= 0 || ch <= 0) return;
    cmds = luminkit_core_widget_get_draw_cmds(e->widget_id, &cmd_total);
    if (cmds == 0 || (uint32_t)n->draw_start + (uint32_t)n->draw_count > cmd_total) {
        return;
    }

    stride = (((uint32_t)cw * 4u) + 63u) & ~UINT32_C(63);
    data_size = stride * (uint32_t)ch;
    if (data_size == 0u || data_size > 110u * 1024u) return;

    if (e->draw_raw[j] != 0 && e->draw_raw_bytes[j] >= data_size + 64u) {
        new_raw = e->draw_raw[j];
    } else {
        new_raw = ((heap_malloc_fn)(uintptr_t)CANOPUS_SUP_HEAP_MALLOC)(data_size + 64u);
        if (new_raw == 0) return;
        old_raw = e->draw_raw[j];
        e->draw_raw[j] = new_raw;
        e->draw_raw_bytes[j] = data_size + 64u;
    }

    pixels = (uint8_t *)(((uintptr_t)new_raw + 63u) & ~(uintptr_t)63u);
    luminkit_widget_draw_render((uint32_t *)pixels, cw, ch, (int32_t)(stride / 4u),
                                cmds + n->draw_start, n->draw_count);

    /* Use a rotating descriptor address so LVGL's image cache never returns
     * stale decoded pixels when another widget reuses the same slot/node index. */
    dsc = &s_p67_dsc_ring[s_p67_dsc_seq & 127u];
    s_p67_dsc_seq++;
    dsc->header_word0 = UINT32_C(0x00001019); /* magic=25, cf=16 ARGB8888 */
    dsc->w = (uint16_t)cw;
    dsc->h = (uint16_t)ch;
    dsc->stride = (uint16_t)stride;
    dsc->reserved_2 = 0u;
    dsc->data_size = data_size;
    dsc->data = pixels;
    dsc->reserved = 0;

    ((void (*)(void *, const void *))(uintptr_t)FW_LVX_IMAGE_SET_SRC)(nobj, dsc);
    if (old_raw != 0) {
        ((heap_free_fn)(uintptr_t)CANOPUS_SUP_HEAP_FREE)(old_raw);
    }
}

static void p67_widget_apply_visual(struct p67_widget_entry *e)
{
    const struct luminkit_widget_canvas_v1 *canvas;
    const struct luminkit_widget_node_v1 *nodes = 0;
    uint32_t ncount = 0u;

    if (e == 0 || !e->used || e->card_obj == 0) return;

    canvas = luminkit_core_widget_get_canvas(e->widget_id, &nodes, &ncount);
    if (canvas != 0) {
        struct luminkit_resolved_canvas resolved;
        uint32_t j;
        luminkit_widget_layout_solve(canvas, nodes, ncount, 326,
                                     p67_widget_card_height(e->size_class), &resolved);
        for (j = 0u; j < ncount && j < LUMINKIT_WIDGET_MAX_NODES; j++) {
            void *nobj = e->node_objs[j];
            if (nobj == 0) continue;
            if (nodes[j].type == LUMINKIT_WNODE_LABEL) {
                p67_set_size(nobj, resolved.nodes[j].w, (int32_t)P67_LV_SIZE_CONTENT);
            } else {
                p67_set_size(nobj, resolved.nodes[j].w, resolved.nodes[j].h);
            }
            p67_align(nobj, P67_LV_ALIGN_TOP_LEFT, resolved.nodes[j].x, resolved.nodes[j].y);
            p67_apply_node_visual(nobj, e->node_sub_objs[j],
                                  resolved.nodes[j].w, resolved.nodes[j].h, &nodes[j]);
            if (nodes[j].type == LUMINKIT_WNODE_DRAW) {
                p67_render_draw_node(e, j, nobj, resolved.nodes[j].w, resolved.nodes[j].h,
                                     &nodes[j]);
            }
        }
        ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(e->card_obj);
        return;
    }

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
    p67_widget_free_draw_bufs();
    s_p67_w.struct_dirty = 1u;
}

static void p67_on_widget_event(void *event)
{
    uint32_t code;
    void *ud;
    uint32_t packed;
    uint32_t slot_idx;
    uint32_t tag;
    int32_t widget_id;
    uint32_t action_code;

    if (!s_p67_w.active || event == 0) return;
    code = ((uint32_t (*)(void *))(uintptr_t)FW_LVX_EVENT_GET_CODE)(event);
    ud = ((void *(*)(void *))(uintptr_t)FW_LVX_EVENT_GET_USER_DATA)(event);
    packed = (uint32_t)(uintptr_t)ud;
    slot_idx = (packed >> 8) - 1u;
    tag = packed & 0xFFu;
    if (slot_idx >= LUMINKIT_MAX_WIDGETS || !s_p67_w.widgets[slot_idx].used) return;
    widget_id = s_p67_w.widgets[slot_idx].widget_id;
    if (widget_id <= 0) return;

    if (code != P67_LV_EVT_SHORT_CLICKED && code != P67_LV_EVT_LONG_PRESSED) return;

    action_code = (code == P67_LV_EVT_LONG_PRESSED)
        ? LUMINKIT_WIDGET_ACTION_LONG_PRESS
        : LUMINKIT_WIDGET_ACTION_CLICK;

    if (tag > 0u) {
        const struct luminkit_widget_node_v1 *nodes = 0;
        uint32_t ncount = 0u;
        uint32_t node_idx = tag - 1u;
        if (luminkit_core_widget_get_canvas(widget_id, &nodes, &ncount) != 0 &&
            node_idx < ncount) {
            if (code == P67_LV_EVT_LONG_PRESSED && nodes[node_idx].long_press_action != 0u) {
                action_code = nodes[node_idx].long_press_action;
            } else if (code == P67_LV_EVT_SHORT_CLICKED && nodes[node_idx].click_action != 0u) {
                action_code = nodes[node_idx].click_action;
            }
        }
    }

    (void)luminkit_core_dispatch_widget_action(widget_id, action_code);
    p67_widget_sync_visuals_now();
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
    p67_widget_free_draw_bufs();
}

static void p67_mount_custom_nodes(uint32_t slot_idx,
                                   struct p67_widget_entry *e,
                                   void *card,
                                   const struct luminkit_widget_canvas_v1 *canvas,
                                   const struct luminkit_widget_node_v1 *nodes,
                                   uint32_t ncount,
                                   const struct luminkit_resolved_canvas *resolved)
{
    uint32_t j;
    for (j = 0u; j < ncount && j < LUMINKIT_WIDGET_MAX_NODES; j++) {
        const struct luminkit_widget_node_v1 *n = &nodes[j];
        void *parent = (n->parent_index >= 0 && (uint32_t)n->parent_index < j &&
                        e->node_objs[n->parent_index] != 0)
            ? e->node_objs[n->parent_index]
            : card;
        void *nobj = 0;
        void *sub = 0;

        switch (n->type) {
        case LUMINKIT_WNODE_BOX:
            nobj = ((void *(*)(void *))(uintptr_t)FW_LVX_CONTENT_CREATE)(parent);
            if (nobj != 0) {
                p67_clear_flag(nobj, P67_LV_FLAG_SCROLLABLE);
                p67_clear_flag(nobj, P67_LV_FLAG_CLICKABLE);
                p67_style_set(nobj, P67_STYLE_CLIP_CORNER,
                              (n->flags & LUMINKIT_WNODE_FLAG_CLIP_CORNER) ? 1u : 0u);
                p67_style_set(nobj, P67_STYLE_PAD_TOP, 0u);
                p67_style_set(nobj, P67_STYLE_PAD_BOTTOM, 0u);
                p67_style_set(nobj, P67_STYLE_PAD_LEFT, 0u);
                p67_style_set(nobj, P67_STYLE_PAD_RIGHT, 0u);
            }
            break;
        case LUMINKIT_WNODE_LABEL:
            nobj = ((void *(*)(void *))(uintptr_t)FW_LVX_LABEL_CREATE)(parent);
            if (nobj != 0) {
                ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                     FW_LVX_STYLE_APPLY)(nobj,
                                         (const void *)p67_font_style_ptr(n->font_size),
                                         255u, 0u);
            }
            break;
        case LUMINKIT_WNODE_IMAGE:
        case LUMINKIT_WNODE_DRAW:
            nobj = ((void *(*)(void *, const void *))(uintptr_t)FW_LVX_IMAGE_CREATE)(parent, 0);
            if (nobj != 0) {
                p67_clear_flag(nobj, P67_LV_FLAG_CLICKABLE);
            }
            break;
        case LUMINKIT_WNODE_BAR:
            nobj = p67_box_create(parent);
            if (nobj != 0) {
                p67_clear_flag(nobj, P67_LV_FLAG_SCROLLABLE);
                p67_clear_flag(nobj, P67_LV_FLAG_CLICKABLE);
                p67_style_set(nobj, P67_STYLE_CLIP_CORNER, 1u);
                p67_style_set(nobj, P67_STYLE_PAD_TOP, 0u);
                p67_style_set(nobj, P67_STYLE_PAD_BOTTOM, 0u);
                p67_style_set(nobj, P67_STYLE_PAD_LEFT, 0u);
                p67_style_set(nobj, P67_STYLE_PAD_RIGHT, 0u);
                sub = p67_box_create(nobj);
                if (sub != 0) {
                    p67_clear_flag(sub, P67_LV_FLAG_SCROLLABLE);
                    p67_clear_flag(sub, P67_LV_FLAG_CLICKABLE);
                    p67_style_set(sub, P67_STYLE_BORDER_WIDTH, 0u);
                    p67_align(sub, P67_LV_ALIGN_TOP_LEFT, 0, 0);
                }
            }
            break;
        case LUMINKIT_WNODE_BUTTON:
            nobj = ((void *(*)(void *))(uintptr_t)FW_LVX_CONTENT_CREATE)(parent);
            if (nobj != 0) {
                p67_clear_flag(nobj, P67_LV_FLAG_SCROLLABLE);
                p67_set_size(nobj, resolved->nodes[j].w, resolved->nodes[j].h);
                p67_style_set(nobj, P67_STYLE_CLIP_CORNER, 1u);
                p67_style_set(nobj, P67_STYLE_PAD_TOP, 0u);
                p67_style_set(nobj, P67_STYLE_PAD_BOTTOM, 0u);
                p67_style_set(nobj, P67_STYLE_PAD_LEFT, 0u);
                p67_style_set(nobj, P67_STYLE_PAD_RIGHT, 0u);
                sub = ((void *(*)(void *))(uintptr_t)FW_LVX_LABEL_CREATE)(nobj);
                if (sub != 0) {
                    ((void (*)(void *, const void *, uint32_t, uint32_t))(uintptr_t)
                         FW_LVX_STYLE_APPLY)(sub,
                                             (const void *)p67_font_style_ptr(n->font_size),
                                             255u, 0u);
                    p67_clear_flag(sub, P67_LV_FLAG_CLICKABLE);
                    p67_set_size(sub, resolved->nodes[j].w, (int32_t)P67_LV_SIZE_CONTENT);
                    p67_align(sub, P67_LV_ALIGN_CENTER, 0, 0);
                }
            }
            break;
        default:
            break;
        }

        if (nobj == 0) continue;

        if (n->type == LUMINKIT_WNODE_LABEL) {
            p67_set_size(nobj, resolved->nodes[j].w, (int32_t)P67_LV_SIZE_CONTENT);
        } else {
            p67_set_size(nobj, resolved->nodes[j].w, resolved->nodes[j].h);
        }
        p67_align(nobj, P67_LV_ALIGN_TOP_LEFT, resolved->nodes[j].x, resolved->nodes[j].y);

        if (n->type == LUMINKIT_WNODE_BUTTON ||
            (n->flags & LUMINKIT_WNODE_FLAG_CLICKABLE) != 0u) {
            void *ud = (void *)(uintptr_t)(((slot_idx + 1u) << 8) | ((j + 1u) & 0xFFu));
            p67_add_flag(nobj, P67_LV_FLAG_CLICKABLE);
            p67_add_event(nobj, p67_on_widget_event, P67_LV_EVT_SHORT_CLICKED, ud);
            p67_add_event(nobj, p67_on_widget_event, P67_LV_EVT_LONG_PRESSED, ud);
        }

        e->node_objs[j] = nobj;
        e->node_sub_objs[j] = sub;
        p67_apply_node_visual(nobj, sub, resolved->nodes[j].w, resolved->nodes[j].h, n);
        if (n->type == LUMINKIT_WNODE_DRAW) {
            p67_render_draw_node(e, j, nobj, resolved->nodes[j].w, resolved->nodes[j].h, n);
        }
    }
    (void)canvas;
}

static void p67_mount_deck(void *widget_list)
{
    uint32_t count;
    uint32_t i;
    uint32_t slot_map[LUMINKIT_MAX_WIDGETS];
    int32_t card_w[LUMINKIT_MAX_WIDGETS];
    int32_t card_h[LUMINKIT_MAX_WIDGETS];
    uint8_t inline_flags[LUMINKIT_MAX_WIDGETS];
    uint8_t margins[LUMINKIT_MAX_WIDGETS];
    int32_t pack_x[LUMINKIT_MAX_WIDGETS];
    int32_t pack_y[LUMINKIT_MAX_WIDGETS];
    struct luminkit_resolved_canvas resolved_list[LUMINKIT_MAX_WIDGETS];
    const struct luminkit_widget_canvas_v1 *canvases[LUMINKIT_MAX_WIDGETS];
    const struct luminkit_widget_node_v1 *node_ptrs[LUMINKIT_MAX_WIDGETS];
    uint32_t node_cnts[LUMINKIT_MAX_WIDGETS];
    uint32_t active_n = 0u;
    int32_t total_h = 0;
    void *deck;
    void *sentinel;

    count = p67_count_widgets();
    if (widget_list == 0 || count == 0u || !luminkit_core_widget_enabled()) {
        return;
    }

    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        struct p67_widget_entry *e = &s_p67_w.widgets[i];
        if (!e->used) continue;
        slot_map[active_n] = i;
        node_ptrs[active_n] = 0;
        node_cnts[active_n] = 0u;
        canvases[active_n] = luminkit_core_widget_get_canvas(
            e->widget_id, &node_ptrs[active_n], &node_cnts[active_n]);
        if (canvases[active_n] != 0) {
            luminkit_widget_layout_solve(canvases[active_n], node_ptrs[active_n],
                                         node_cnts[active_n], 326,
                                         p67_widget_card_height(e->size_class),
                                         &resolved_list[active_n]);
            card_w[active_n] = resolved_list[active_n].card_w;
            card_h[active_n] = resolved_list[active_n].card_h;
            inline_flags[active_n] =
                (canvases[active_n]->flags & LUMINKIT_WCANVAS_FLAG_INLINE) ? 1u : 0u;
            margins[active_n] = canvases[active_n]->margin_bottom;
        } else {
            card_w[active_n] = 326;
            card_h[active_n] = p67_widget_card_height(e->size_class);
            inline_flags[active_n] = 0u;
            margins[active_n] = 0u;
        }
        active_n++;
    }
    if (active_n == 0u) return;

    luminkit_widget_deck_pack(card_w, card_h, inline_flags, margins, active_n,
                              326, 12, pack_x, pack_y, &total_h);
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

    for (i = 0u; i < active_n; i++) {
        uint32_t slot_idx = slot_map[i];
        struct p67_widget_entry *e = &s_p67_w.widgets[slot_idx];
        int32_t cw = card_w[i];
        int32_t ch = card_h[i];
        int32_t text_x;
        int32_t text_w;
        void *card;
        void *accent;
        void *lbl;
        void *card_ud = (void *)(uintptr_t)((slot_idx + 1u) << 8);

        card = ((canvases[i] != 0)
                    ? ((void *(*)(void *))(uintptr_t)FW_LVX_CONTENT_CREATE)(deck)
                    : p67_box_create(deck));
        if (card == 0) continue;

        p67_clear_flag(card, P67_LV_FLAG_SCROLLABLE);
        p67_set_size(card, cw, ch);
        p67_align(card, P67_LV_ALIGN_TOP_LEFT, pack_x[i], pack_y[i]);
        p67_style_set(card, P67_STYLE_PAD_TOP, 0u);
        p67_style_set(card, P67_STYLE_PAD_BOTTOM, 0u);
        p67_style_set(card, P67_STYLE_PAD_LEFT, 0u);
        p67_style_set(card, P67_STYLE_PAD_RIGHT, 0u);

        if ((canvases[i] == 0) &&
            ((e->flags & LUMINKIT_WIDGET_FLAG_INTERACTIVE) != 0u || e->has_action != 0u)) {
            p67_add_flag(card, P67_LV_FLAG_CLICKABLE);
            p67_add_event(card, p67_on_widget_event, P67_LV_EVT_SHORT_CLICKED, card_ud);
            p67_add_event(card, p67_on_widget_event, P67_LV_EVT_LONG_PRESSED, card_ud);
        } else if (canvases[i] != 0) {
            p67_clear_flag(card, P67_LV_FLAG_CLICKABLE);
        }

        e->card_obj = card;
        e->accent_obj = 0;
        e->img_obj = 0;
        e->title_obj = 0;
        e->sub_obj = 0;
        e->val_obj = 0;

        if (canvases[i] != 0) {
            const struct luminkit_widget_canvas_v1 *cv = canvases[i];
            p67_style_set(card, P67_STYLE_BG_COLOR, cv->bg_color);
            p67_style_set(card, P67_STYLE_BG_OPA, cv->bg_opa);
            p67_apply_bg_grad(card, cv->bg_grad_color, cv->bg_grad_dir,
                              cv->bg_main_stop, cv->bg_grad_stop);
            p67_style_set(card, P67_STYLE_RADIUS, cv->radius);
            p67_style_set(card, P67_STYLE_CLIP_CORNER,
                          (cv->flags & LUMINKIT_WCANVAS_FLAG_NO_CLIP) ? 0u : 1u);
            if (cv->border_width > 0u) {
                p67_style_set(card, P67_STYLE_BORDER_WIDTH, cv->border_width);
                p67_style_set(card, P67_STYLE_BORDER_COLOR, cv->border_color);
                p67_style_set(card, P67_STYLE_BORDER_OPA,
                              cv->border_opa > 0u ? cv->border_opa : 255u);
            } else {
                p67_style_set(card, P67_STYLE_BORDER_WIDTH, 0u);
            }
            p67_mount_custom_nodes(slot_idx, e, card, cv, node_ptrs[i], node_cnts[i],
                                   &resolved_list[i]);
            continue;
        }

        p67_style_set(card, P67_STYLE_BG_COLOR, P67_COLOR_WIDGET_BG);
        p67_style_set(card, P67_STYLE_BG_OPA, 255u);
        p67_style_set(card, P67_STYLE_RADIUS,
                      e->size_class == LUMINKIT_WIDGET_SIZE_COMPACT ? 32u : 36u);
        p67_style_set(card, P67_STYLE_CLIP_CORNER, 1u);
        p67_style_set(card, P67_STYLE_BORDER_WIDTH, 0u);

        accent = p67_box_create(card);
        if (accent != 0) {
            p67_clear_flag(accent, P67_LV_FLAG_SCROLLABLE);
            p67_set_size(accent, 6, ch - 32);
            p67_align(accent, P67_LV_ALIGN_TOP_LEFT, 14, 16);
            p67_style_set(accent, P67_STYLE_RADIUS, 3u);
            p67_style_set(accent, P67_STYLE_BG_OPA, 255u);
            p67_style_set(accent, P67_STYLE_BORDER_WIDTH, 0u);
        }

        e->accent_obj = accent;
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
    uint32_t j;
    (void)ctx;

    if (widget_id <= 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_p67_w.widgets[i].used && s_p67_w.widgets[i].widget_id == widget_id) {
            for (j = 0u; j < LUMINKIT_WIDGET_MAX_NODES; j++) {
                p67_widget_push_free(s_p67_w.widgets[i].draw_raw[j]);
            }
            canopus_memset(&s_p67_w.widgets[i], 0, sizeof(s_p67_w.widgets[i]));
            s_p67_w.struct_dirty = 1u;
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t p67_043_widget_canvas_sync(const struct canopus_context_v1 *ctx,
                                          int32_t widget_id,
                                          uint8_t structural_change)
{
    uint32_t i;
    (void)ctx;

    if (widget_id <= 0) return LUMINKIT_ERR_ARGUMENT;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_p67_w.widgets[i].used && s_p67_w.widgets[i].widget_id == widget_id) {
            if (structural_change) {
                s_p67_w.struct_dirty = 1u;
            } else {
                s_p67_w.visual_dirty = 1u;
            }
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t p67_043_on_activate(const struct canopus_context_v1 *ctx)
{
    luminkit_focus_backend_reset();
    canopus_memset(&s_p67_cc, 0, sizeof(s_p67_cc));
    canopus_memset(&s_p67_w, 0, sizeof(s_p67_w));
    s_p67_cc.ctx = ctx;
    s_p67_cc.canopus_timer_id = -1;
    s_p67_cc.last_tiles_enabled = 1u;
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
    luminkit_focus_backend_reset();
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
    (void)luminkit_str_copy(e->tile_key, sizeof(e->tile_key), desc->tile_key);
    e->user_hidden = p67_load_tile_hidden(ctx != 0 ? ctx : s_p67_cc.ctx, e->tile_key);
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
        LUMINKIT_BACKEND_NATIVE,   /* super_island: native Focus V2 (scene=2) */
        LUMINKIT_BACKEND_NATIVE,   /* quick_tile: native p67 Control Center backend */
        LUMINKIT_BACKEND_STUB,     /* quickapp: ADR-CAN-014 svc available on .043 */
        0u,
        {0u, 0u},
        336u,
        480u,
        326u,
        36u,
    },
    {
        0, /* on_prepare */
        p67_043_on_activate,
        p67_043_on_deactivate,
        p67_043_widget_attach,
        p67_043_widget_refresh,
        p67_043_widget_detach,
        p67_043_widget_canvas_sync,
        luminkit_target_baseline_notify_dispatch,
        luminkit_stub_notify_revoke,
        p67_043_island_attach,
        p67_043_island_refresh,
        p67_043_island_detach,
        p67_043_tile_attach,
        p67_043_tile_refresh,
        p67_043_tile_state_sync,
        p67_043_tile_detach,
        p67_043_open_page,
        p67_043_quickapp_probe,
        p67_043_quickapp_bind,
        p67_043_island_attach_ext,
        p67_043_read_wall_sec,
    },
};

const struct luminkit_target_adapter *luminkit_target_get(void)
{
    return &s_p67_043_adapter;
}
