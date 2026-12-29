/*
 * targets/xiaomi-band-10-pro-3.101.043/adapter.c
 *
 * Exact firmware target adapter for Xiaomi Band 10 Pro (p67) 3.101.043.
 * Pinned AP SHA-256: 519307675665e4866d722a8119a98589c397b614ac3294cb87bfc86de45756ec
 * Loader: stock NuttX modlib + CMR1 registration (identity guard enforced in
 * canopus_module_entry.h before descriptor registration).
 */
#include "luminkit_target.h"

static int32_t p67_043_quickapp_probe(const struct canopus_context_v1 *ctx,
                                      uint8_t *out_backend_state)
{
    if (out_backend_state == 0) return LUMINKIT_ERR_ARGUMENT;
    if (canopus_services_has(ctx, CANOPUS_SVC_QUICKAPP, 1) &&
        ctx->quickapp != 0 && ctx->quickapp->register_feature != 0) {
        /* Canopus ADR-CAN-014 dispatch is present on .043; Feature descriptor
         * implementation for @app-module/luminkit is the next adaptation step. */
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
        LUMINKIT_BACKEND_STUB,     /* quick_tile: API ready, firmware hook pending */
        LUMINKIT_BACKEND_STUB,     /* quickapp: ADR-CAN-014 svc available on .043 */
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
        p67_043_quickapp_probe,
        p67_043_quickapp_bind,
    },
};

const struct luminkit_target_adapter *luminkit_target_get(void)
{
    return &s_p67_043_adapter;
}
