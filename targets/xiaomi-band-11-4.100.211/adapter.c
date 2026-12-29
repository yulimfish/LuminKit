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
#include "luminkit_target.h"

#define Q66_CTRL_CTX_ADDR UINT32_C(0x200C5C2C)
#define Q66_HOME_TV_ADDR  UINT32_C(0x200C61A4)
#include "../common/q66_quick_tile.inc"
#include "../common/q66_widget.inc"

static const struct luminkit_focus_hw_cfg s_q66_211_focus_cfg = {
    LUMINKIT_FOCUS_MODE_SINGLE_HANDLE,
    2u, /* scene=2: 3-zone ticket template + Super Island */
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
    luminkit_focus_backend_reset();
    return q66_tile_on_activate(ctx);
}

static int32_t q66_211_on_deactivate(const struct canopus_context_v1 *ctx)
{
    int32_t rc = q66_tile_on_deactivate(ctx);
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
        LUMINKIT_BACKEND_NATIVE,      /* super_island: native Focus V2 (scene=2, OS4 safe) */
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
