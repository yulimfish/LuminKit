/*
 * targets/xiaomi-band-11-4.100.230/adapter.c
 *
 * Exact firmware target adapter for Xiaomi Band 11 (q66ys) 4.100.230.
 * Pinned AP SHA-256: 44388c5afac1381767abd2c5e72605cb78b3697d9a812233d8f89369953c5f7c
 * Loader: Canopus staged custom ELF32 loader (CANOPUS_SUP_CUSTOM_LOADER = 1).
 *
 * Control Center SRAM anchor (recovered from control_center_create @ 0x0C54A494):
 *   - Q66_CTRL_CTX_ADDR = 0x200C5684 (struct ctrl_ctx *s_ctrl_ctx)
 */
#include "canopus_band11_addresses.h"
#include "luminkit_target.h"

#define Q66_CTRL_CTX_ADDR UINT32_C(0x200C5684)
#define Q66_HOME_TV_ADDR  UINT32_C(0x200C5DFC)
#include "../common/q66_quick_tile.inc"
#include "../common/q66_widget.inc"

static int32_t q66_230_quickapp_probe(const struct canopus_context_v1 *ctx,
                                      uint8_t *out_backend_state)
{
    if (out_backend_state == 0) return LUMINKIT_ERR_ARGUMENT;
    if (canopus_services_has(ctx, CANOPUS_SVC_QUICKAPP, 1) &&
        ctx->quickapp != 0 && ctx->quickapp->register_feature != 0) {
        *out_backend_state = LUMINKIT_BACKEND_STUB;
        return LUMINKIT_OK;
    }
    /* Canopus ADR-CAN-014 is not yet implemented for Band 11 (q66ys). */
    *out_backend_state = LUMINKIT_BACKEND_UNSUPPORTED;
    return LUMINKIT_OK;
}

static int32_t q66_230_quickapp_bind(const struct canopus_context_v1 *ctx)
{
    if (!canopus_services_has(ctx, CANOPUS_SVC_QUICKAPP, 1) ||
        ctx->quickapp == 0 || ctx->quickapp->register_feature == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

static const struct luminkit_target_adapter s_q66_230_adapter = {
    {
        "xiaomi-band-11-4.100.230",
        "q66",
        "Xiaomi Band 11 (q66ys)",
        "4.100.230",
        "44388c5afac1381767abd2c5e72605cb78b3697d9a812233d8f89369953c5f7c",
        LUMINKIT_BACKEND_NATIVE,      /* widget: native q66 Home tileview page */
        LUMINKIT_BACKEND_BASELINE,    /* notification: Canopus ctx->notify baseline */
        LUMINKIT_BACKEND_STUB,        /* super_island: API ready, firmware hook pending */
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
        q66_tile_on_activate,
        q66_tile_on_deactivate,
        q66_widget_attach,
        q66_widget_refresh,
        q66_widget_detach,
        q66_widget_canvas_sync,
        luminkit_target_baseline_notify_dispatch,
        luminkit_stub_notify_revoke,
        luminkit_stub_island_attach,
        luminkit_stub_island_refresh,
        luminkit_stub_island_detach,
        q66_tile_attach,
        q66_tile_refresh,
        q66_tile_state_sync,
        q66_tile_detach,
        q66_open_page,
        q66_230_quickapp_probe,
        q66_230_quickapp_bind,
        0,
        0,
    },
};

const struct luminkit_target_adapter *luminkit_target_get(void)
{
    return &s_q66_230_adapter;
}
