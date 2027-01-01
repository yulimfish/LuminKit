/*
 * targets/xiaomi-band-11-4.100.211/adapter.c
 *
 * Exact firmware target adapter for Xiaomi Band 11 (q66nfc) 4.100.211.
 * Pinned AP SHA-256: 88b17bc5b6f7942985b59421ff0521ca37d14d51b388f0d8ad1ec2932e61126b
 * Loader: Canopus staged custom ELF32 loader (CANOPUS_SUP_CUSTOM_LOADER = 1).
 *
 * Control Center SRAM anchor (recovered from control_center_create @ 0x0C54EE7C):
 *   - Q66_CTRL_CTX_ADDR = 0x200C5C2C (struct ctrl_ctx *s_ctrl_ctx)
 */
#include "canopus_band11_addresses.h"
#include "luminkit_focus_backend.h"
#include "luminkit_manager_ui.h"
#include "luminkit_target.h"

#define Q66_CTRL_CTX_ADDR UINT32_C(0x200C5C2C)
#define Q66_HOME_TV_ADDR  UINT32_C(0x200C61A4)
#define Q66_211_REMIND_UID_ADDR  UINT32_C(0x200C62E0)
#define Q66_211_REMIND_LIST_ADDR UINT32_C(0x200C62EC)
#define Q66_211_REMIND_ROOT_ADDR UINT32_C(0x200C62F8)
#define Q66_211_REMIND_CONT_ADDR UINT32_C(0x200C6310)
#define Q66_211_FOCUS_UID_ADDR   UINT32_C(0x200C6560)
#define Q66_211_TOAST_MSG_ADDR   UINT32_C(0x200C6568)
#define Q66_211_FOCUS_ROOT_ADDR  UINT32_C(0x200C6570)
#define Q66_211_ACT_LL_MAIN_ADDR     UINT32_C(0x2009616C)
#define Q66_211_ACT_LL_OVR_ADDR      UINT32_C(0x2008833C)
#define Q66_211_PAGE_TOAST_DTL       UINT32_C(0x00140004)
#define Q66_211_CANOPUS_MGR_APP_ID   UINT16_C(0x00CA)
#define Q66_211_CANOPUS_MGR_MOD_PAGE 3u /* CANOPUS_TARGET_PAGE_MODULE_UI */
#define Q66_EXTRA_UI_TICK() q66_211_focus_center_tick()
static void q66_211_focus_center_tick(void);
#include "../common/q66_quick_tile.inc"
#include "../common/q66_widget.inc"

struct q66_211_focus_slot {
    void *last_root;
    uint64_t last_uid;
    uint32_t last_seq;
    uint32_t last_tree_sig;
};

static struct q66_211_focus_slot s_q66_211_focus_ui[4];
static void *s_q66_211_mgr_root;
static uint32_t s_q66_211_mgr_gen;
static uint32_t s_q66_211_mgr_sig;

static void *q66_211_ll_page_root(uint32_t ll_addr, uint32_t page_id)
{
    uint32_t n_size = *(volatile uint32_t *)(uintptr_t)ll_addr;
    void *node = *(void *volatile *)(uintptr_t)(ll_addr + 4u);
    uint32_t steps = 0u;

    if (n_size == 0u || n_size > 0x400u) return 0;
    while (node != 0 && steps < 16u) {
        if (*(volatile uint32_t *)(uintptr_t)node == page_id) {
            return *(void *volatile *)((uintptr_t)node + 4u);
        }
        node = *(void *volatile *)((uintptr_t)node + n_size + 4u);
        steps++;
    }
    return 0;
}

static void *q66_211_page_root(uint32_t page_id)
{
    void *root = q66_211_ll_page_root(Q66_211_ACT_LL_MAIN_ADDR, page_id);
    if (root != 0) return root;
    return q66_211_ll_page_root(Q66_211_ACT_LL_OVR_ADDR, page_id);
}

static uint32_t q66_211_tree_sig(void *obj, uint32_t depth, uint32_t *budget, uint32_t *count)
{
    void *spec;
    uint16_t cnt;
    void **children;
    uint32_t sig;
    uint32_t i;

    if (obj == 0 || depth > 8u || budget == 0 || *budget == 0u) return 0u;
    (*budget)--;
    if (count != 0) (*count)++;

    sig = (uint32_t)(uintptr_t)obj;
    spec = *(void *volatile *)((uintptr_t)obj + 0x08u);
    if (spec == 0) return sig;
    cnt = *(volatile uint16_t *)((uintptr_t)spec + 0x30u);
    children = *(void **volatile *)spec;
    if (children == 0) return sig;
    if (cnt > 32u) cnt = 32u;
    for (i = 0u; i < (uint32_t)cnt; i++) {
        if (children[i] != 0) {
            sig = (sig * 33u) ^ q66_211_tree_sig(children[i], depth + 1u, budget, count);
        }
    }
    return sig;
}

static void q66_211_center_focus_tree(void *obj, uint32_t depth, uint32_t *budget)
{
    void *spec;
    uint16_t cnt;
    void **children;
    uint32_t i;

    if (obj == 0 || depth > 8u || budget == 0 || *budget == 0u) return;
    (*budget)--;

    q66_style_set(obj, Q66_STYLE_TEXT_ALIGN, Q66_TEXT_ALIGN_CENTER);

    spec = *(void *volatile *)((uintptr_t)obj + 0x08u);
    if (spec == 0) return;
    cnt = *(volatile uint16_t *)((uintptr_t)spec + 0x30u);
    children = *(void **volatile *)spec;
    if (children == 0) return;
    if (cnt > 32u) cnt = 32u;
    for (i = 0u; i < (uint32_t)cnt; i++) {
        if (children[i] != 0) {
            q66_211_center_focus_tree(children[i], depth + 1u, budget);
        }
    }
}

static void q66_211_center_focus_slot(struct q66_211_focus_slot *slot,
                                      uint64_t uid,
                                      void *root)
{
    uint32_t sig_budget = 128u;
    uint32_t node_cnt = 0u;
    uint32_t sig;
    uint32_t seq;
    uint32_t budget;

    if (root == 0) {
        canopus_memset(slot, 0, sizeof(*slot));
        return;
    }

    if (!luminkit_focus_owns_uid(uid)) return;

    sig = q66_211_tree_sig(root, 0u, &sig_budget, &node_cnt);
    if (node_cnt <= 1u) return;

    seq = luminkit_focus_sequence();
    if (root == slot->last_root &&
        uid == slot->last_uid &&
        seq == slot->last_seq &&
        sig == slot->last_tree_sig) {
        return;
    }

    budget = 128u;
    q66_211_center_focus_tree(root, 0u, &budget);
    ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(root);
    slot->last_root = root;
    slot->last_uid = uid;
    slot->last_seq = seq;
    slot->last_tree_sig = sig;
}

static uint16_t q66_211_obj_children(void *obj, void ***out_children)
{
    void *spec;
    uint16_t cnt;
    void **children;

    if (out_children != 0) *out_children = 0;
    if (obj == 0) return 0u;
    spec = *(void *volatile *)((uintptr_t)obj + 0x08u);
    if (spec == 0) return 0u;
    cnt = *(volatile uint16_t *)((uintptr_t)spec + 0x30u);
    children = *(void **volatile *)spec;
    if (children == 0 || cnt == 0u) return 0u;
    if (cnt > 32u) cnt = 32u;
    if (out_children != 0) *out_children = children;
    return cnt;
}

static int q66_211_ptr_in(void *needle, void **arr, uint16_t cnt)
{
    uint16_t i;
    if (needle == 0 || arr == 0) return 0;
    for (i = 0u; i < cnt; i++) {
        if (arr[i] == needle) return 1;
    }
    return 0;
}

static void *q66_211_module_ui_root(void)
{
    void *app = ((void *(*)(uint16_t))(uintptr_t)FW_APP_LOOKUP)(Q66_211_CANOPUS_MGR_APP_ID);
    void *reg;
    uint16_t count;
    void *page;

    if (app == 0) return 0;
    reg = *(void *volatile *)((uintptr_t)app + 0x38u);
    if (reg == 0) return 0;
    count = *(volatile uint16_t *)(uintptr_t)reg;
    if (count <= Q66_211_CANOPUS_MGR_MOD_PAGE) return 0;
    page = *(void *volatile *)((uintptr_t)reg + (2u + Q66_211_CANOPUS_MGR_MOD_PAGE) * 4u);
    if (page == 0) return 0;
    return *(void *volatile *)((uintptr_t)page + 0x30u);
}

static void q66_211_center_manager_tree(void *obj, uint32_t depth, uint32_t *budget)
{
    void **children = 0;
    uint16_t cnt;
    uint32_t i;

    if (obj == 0 || depth > 8u || budget == 0 || *budget == 0u) return;
    (*budget)--;

    cnt = q66_211_obj_children(obj, &children);
    if (cnt == 0u) {
        q66_style_set(obj, Q66_STYLE_TEXT_ALIGN, Q66_TEXT_ALIGN_CENTER);
        return;
    }

    if (cnt <= 4u) {
        void *tb = *(void *volatile *)((uintptr_t)obj + 0x38u);
        if (q66_211_ptr_in(tb, children, cnt)) {
            void **tb_ch = 0;
            uint16_t tb_cnt = q66_211_obj_children(tb, &tb_ch);
            void *pri = *(void *volatile *)((uintptr_t)obj + 0x3Cu);
            void *sec = *(void *volatile *)((uintptr_t)obj + 0x40u);
            if (q66_211_ptr_in(pri, tb_ch, tb_cnt) &&
                q66_211_ptr_in(sec, tb_ch, tb_cnt)) {
                void *trailing = *(void *volatile *)((uintptr_t)obj + 0x54u);
                if (trailing == 0) {
                    int32_t w = *(volatile int32_t *)((uintptr_t)obj + 0x48u);
                    if (w < 64 || w > 212) w = 204;
                    q66_style_set(pri, Q66_STYLE_TEXT_ALIGN, Q66_TEXT_ALIGN_CENTER);
                    ((void (*)(void *, int32_t))(uintptr_t)FW_LV_OBJECT_WIDTH)(sec, w);
                    q66_style_set(sec, Q66_STYLE_TEXT_ALIGN, Q66_TEXT_ALIGN_CENTER);
                    ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(tb);
                    ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(obj);
                }
                return;
            }
        }
    }

    for (i = 0u; i < (uint32_t)cnt; i++) {
        if (children[i] != 0) {
            q66_211_center_manager_tree(children[i], depth + 1u, budget);
        }
    }
}

static void q66_211_center_manager_ui_tick(void)
{
    void *page_root;
    uint32_t sig_budget = 256u;
    uint32_t walk_budget = 256u;
    uint32_t node_cnt = 0u;
    uint32_t sig;
    uint32_t gen;

    if (!luminkit_manager_ui_is_open()) {
        s_q66_211_mgr_root = 0;
        s_q66_211_mgr_gen = 0u;
        s_q66_211_mgr_sig = 0u;
        return;
    }

    page_root = q66_211_module_ui_root();
    if (page_root == 0) return;

    sig = q66_211_tree_sig(page_root, 0u, &sig_budget, &node_cnt);
    if (node_cnt <= 2u) return;

    gen = luminkit_manager_ui_render_gen();
    if (page_root == s_q66_211_mgr_root &&
        gen == s_q66_211_mgr_gen &&
        sig == s_q66_211_mgr_sig) {
        return;
    }

    q66_211_center_manager_tree(page_root, 0u, &walk_budget);
    ((void (*)(void *))(uintptr_t)FW_UI_UPDATE_LAYOUT)(page_root);
    s_q66_211_mgr_root = page_root;
    s_q66_211_mgr_gen = gen;
    s_q66_211_mgr_sig = sig;
}

static void q66_211_focus_center_tick(void)
{
    uint64_t remind_uid = 0u;
    uint64_t detail_uid;
    void *list_node = *(void *volatile *)(uintptr_t)Q66_211_REMIND_LIST_ADDR;
    void *toast_root;

    if (list_node != 0) {
        void *msg = *(void *volatile *)((uintptr_t)list_node + 4u);
        if (msg != 0) {
            uint32_t lo = *(volatile uint32_t *)(uintptr_t)msg;
            uint32_t hi = *(volatile uint32_t *)((uintptr_t)msg + 4u);
            remind_uid = ((uint64_t)hi << 32) | (uint64_t)lo;
        }
    }
    if (remind_uid == 0u) {
        uint32_t lo = *(volatile uint32_t *)(uintptr_t)Q66_211_REMIND_UID_ADDR;
        uint32_t hi = *(volatile uint32_t *)(uintptr_t)(Q66_211_REMIND_UID_ADDR + 4u);
        remind_uid = ((uint64_t)hi << 32) | (uint64_t)lo;
    }
    q66_211_center_focus_slot(&s_q66_211_focus_ui[0],
                              remind_uid,
                              *(void *volatile *)(uintptr_t)Q66_211_REMIND_ROOT_ADDR);
    q66_211_center_focus_slot(&s_q66_211_focus_ui[1],
                              remind_uid,
                              *(void *volatile *)(uintptr_t)Q66_211_REMIND_CONT_ADDR);

    {
        uint32_t uid_lo = *(volatile uint32_t *)(uintptr_t)Q66_211_FOCUS_UID_ADDR;
        uint32_t uid_hi = *(volatile uint32_t *)(uintptr_t)(Q66_211_FOCUS_UID_ADDR + 4u);
        detail_uid = ((uint64_t)uid_hi << 32) | (uint64_t)uid_lo;
    }
    q66_211_center_focus_slot(&s_q66_211_focus_ui[2],
                              detail_uid,
                              *(void *volatile *)(uintptr_t)Q66_211_FOCUS_ROOT_ADDR);

    toast_root = q66_211_page_root(Q66_211_PAGE_TOAST_DTL);
    if (toast_root != 0) {
        uint64_t toast_uid = 0u;
        void *msg = *(void *volatile *)(uintptr_t)Q66_211_TOAST_MSG_ADDR;
        if (msg != 0) {
            uint32_t lo = *(volatile uint32_t *)(uintptr_t)msg;
            uint32_t hi = *(volatile uint32_t *)((uintptr_t)msg + 4u);
            toast_uid = ((uint64_t)hi << 32) | (uint64_t)lo;
        }
        q66_211_center_focus_slot(&s_q66_211_focus_ui[3], toast_uid, toast_root);
    } else {
        q66_211_center_focus_slot(&s_q66_211_focus_ui[3], 0u, 0);
    }

    q66_211_center_manager_ui_tick();
}

static const struct luminkit_focus_hw_cfg s_q66_211_focus_cfg = {
    LUMINKIT_FOCUS_MODE_SINGLE_HANDLE,
    1u, /* scene=1: single-column adaptive taxi template + Super Island resident */
    0u, /* LVGL v9 icons */
    0u, /* remove_message returns int */
    "c5594c5", /* handle_focus_msg_separately (OS4 +0x140 zeroed) */
    "c8fbc61", /* lvx_notification_remove_message */
    0,
    0,
    0,
    "c34d58d", /* clock_gettime */
};

static int32_t q66_211_on_activate(const struct canopus_context_v1 *ctx)
{
    canopus_memset(&s_q66_211_focus_ui, 0, sizeof(s_q66_211_focus_ui));
    s_q66_211_mgr_root = 0;
    s_q66_211_mgr_gen = 0u;
    s_q66_211_mgr_sig = 0u;
    luminkit_focus_backend_reset();
    return q66_tile_on_activate(ctx);
}

static int32_t q66_211_on_deactivate(const struct canopus_context_v1 *ctx)
{
    int32_t rc = q66_tile_on_deactivate(ctx);
    canopus_memset(&s_q66_211_focus_ui, 0, sizeof(s_q66_211_focus_ui));
    s_q66_211_mgr_root = 0;
    s_q66_211_mgr_gen = 0u;
    s_q66_211_mgr_sig = 0u;
    luminkit_focus_backend_reset();
    return rc;
}

static int32_t q66_211_island_attach(const struct canopus_context_v1 *ctx,
                                     int32_t island_id,
                                     const struct luminkit_island_desc_v1 *desc)
{
    return luminkit_focus_backend_attach(&s_q66_211_focus_cfg, ctx, island_id, desc, 0);
}

static int32_t q66_211_island_attach_ext(const struct canopus_context_v1 *ctx,
                                         int32_t island_id,
                                         const struct luminkit_island_desc_v1 *desc,
                                         const struct luminkit_island_ext_v1 *ext)
{
    return luminkit_focus_backend_attach(&s_q66_211_focus_cfg, ctx, island_id, desc, ext);
}

static int32_t q66_211_island_refresh(const struct canopus_context_v1 *ctx,
                                      int32_t island_id,
                                      const struct luminkit_island_update_v1 *upd)
{
    return luminkit_focus_backend_refresh(&s_q66_211_focus_cfg, ctx, island_id, upd);
}

static int32_t q66_211_island_detach(const struct canopus_context_v1 *ctx,
                                     int32_t island_id)
{
    return luminkit_focus_backend_detach(&s_q66_211_focus_cfg, ctx, island_id);
}

static uint32_t q66_211_read_wall_sec(const struct canopus_context_v1 *ctx)
{
    (void)ctx;
    return luminkit_focus_read_wall_sec(&s_q66_211_focus_cfg);
}

static int32_t q66_211_quickapp_probe(const struct canopus_context_v1 *ctx,
                                      uint8_t *out_backend_state)
{
    if (out_backend_state == 0) return LUMINKIT_ERR_ARGUMENT;
    if (canopus_services_has(ctx, CANOPUS_SVC_QUICKAPP, 1) &&
        ctx->quickapp != 0 && ctx->quickapp->register_feature != 0) {
        *out_backend_state = LUMINKIT_BACKEND_STUB;
        return LUMINKIT_OK;
    }
    /* Canopus ADR-CAN-014 is not yet implemented for Band 11 (q66). */
    *out_backend_state = LUMINKIT_BACKEND_UNSUPPORTED;
    return LUMINKIT_OK;
}

static int32_t q66_211_quickapp_bind(const struct canopus_context_v1 *ctx)
{
    if (!canopus_services_has(ctx, CANOPUS_SVC_QUICKAPP, 1) ||
        ctx->quickapp == 0 || ctx->quickapp->register_feature == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

static const struct luminkit_target_adapter s_q66_211_adapter = {
    {
        "xiaomi-band-11-4.100.211",
        "q66",
        "Xiaomi Band 11 (q66nfc)",
        "4.100.211",
        "88b17bc5b6f7942985b59421ff0521ca37d14d51b388f0d8ad1ec2932e61126b",
        LUMINKIT_BACKEND_NATIVE,      /* widget: native q66 Home tileview page */
        LUMINKIT_BACKEND_BASELINE,    /* notification: Canopus ctx->notify baseline */
        LUMINKIT_BACKEND_NATIVE,      /* super_island: native Focus V2 (scene=1, OS4 safe) */
        LUMINKIT_BACKEND_NATIVE,      /* quick_tile: native q66 Control Center backend */
        LUMINKIT_BACKEND_UNSUPPORTED, /* quickapp: pending Canopus ADR-CAN-014 q66 */
        LUMINKIT_WMETRIC_FLAG_PAGE_PER_WIDGET,
        {0u, 0u},
        212u,
        520u,
        212u,
        28u,
    },
    {
        0, /* on_prepare */
        q66_211_on_activate,
        q66_211_on_deactivate,
        q66_widget_attach,
        q66_widget_refresh,
        q66_widget_detach,
        q66_widget_canvas_sync,
        luminkit_target_baseline_notify_dispatch,
        luminkit_stub_notify_revoke,
        q66_211_island_attach,
        q66_211_island_refresh,
        q66_211_island_detach,
        q66_tile_attach,
        q66_tile_refresh,
        q66_tile_state_sync,
        q66_tile_detach,
        q66_open_page,
        q66_211_quickapp_probe,
        q66_211_quickapp_bind,
        q66_211_island_attach_ext,
        q66_211_read_wall_sec,
    },
};

const struct luminkit_target_adapter *luminkit_target_get(void)
{
    return &s_q66_211_adapter;
}
