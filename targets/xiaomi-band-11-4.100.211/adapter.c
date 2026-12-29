/*
 * targets/xiaomi-band-11-4.100.211/adapter.c
 *
 * Exact firmware target adapter for Xiaomi Band 11 (q66 CN/NFC/TC) 4.100.211.
 * Pinned AP SHA-256: 88b17bc5b6f7942985b59421ff0521ca37d14d51b388f0d8ad1ec2932e61126b
 * Loader: Canopus staged custom ELF32 loader (CANOPUS_SUP_CUSTOM_LOADER = 1).
 */
#include "luminkit_target.h"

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
        "Xiaomi Band 11",
        "4.100.211",
        "88b17bc5b6f7942985b59421ff0521ca37d14d51b388f0d8ad1ec2932e61126b",
        LUMINKIT_BACKEND_STUB,        /* widget: API ready, firmware hook pending */
        LUMINKIT_BACKEND_BASELINE,    /* notification: Canopus ctx->notify baseline */
        LUMINKIT_BACKEND_STUB,        /* super_island: API ready, firmware hook pending */
        LUMINKIT_BACKEND_STUB,        /* quick_tile: API ready, firmware hook pending */
        LUMINKIT_BACKEND_UNSUPPORTED, /* quickapp: pending Canopus ADR-CAN-014 q66 */
        {0u, 0u, 0u},
    },
    {
        0, /* on_prepare */
        0, /* on_activate */
        0, /* on_deactivate */
        luminkit_stub_widget_attach,
        luminkit_stub_widget_refresh,
        luminkit_stub_widget_detach,
        luminkit_target_baseline_notify_dispatch,
        luminkit_stub_notify_revoke,
        luminkit_stub_island_attach,
        luminkit_stub_island_refresh,
        luminkit_stub_island_detach,
        luminkit_stub_tile_attach,
        luminkit_stub_tile_refresh,
        luminkit_stub_tile_state_sync,
        luminkit_stub_tile_detach,
        q66_211_quickapp_probe,
        q66_211_quickapp_bind,
    },
};

const struct luminkit_target_adapter *luminkit_target_get(void)
{
    return &s_q66_211_adapter;
}
