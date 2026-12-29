/*
 * target_adapter.c — Shared target helpers and compile-time target selector.
 */
#include "luminkit_target.h"

int32_t luminkit_target_baseline_notify_dispatch(
    const struct canopus_context_v1 *ctx,
    int32_t notify_id,
    const struct luminkit_notification_req_v1 *req)
{
    int vibrate;
    int32_t rc;
    (void)notify_id;

    if (ctx == 0 || req == 0) return LUMINKIT_ERR_ARGUMENT;
    if (!canopus_services_has(ctx, CANOPUS_SVC_NOTIFY, 1) || ctx->notify == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }

    vibrate = ((req->flags & LUMINKIT_NOTIFY_FLAG_VIBRATE) != 0u &&
               (req->flags & LUMINKIT_NOTIFY_FLAG_SILENT) == 0u) ? 1 : 0;

    if (ctx->notify->post_with_icon != 0 &&
        (req->icon_path != 0 || vibrate != 0)) {
        rc = ctx->notify->post_with_icon(ctx, req->title, req->body,
                                         req->icon_path, vibrate);
    } else if (ctx->notify->post != 0) {
        rc = ctx->notify->post(ctx, req->title, req->body);
    } else {
        return LUMINKIT_ERR_UNSUPPORTED;
    }

    /* CANOPUS_NOTIFY_HAPTIC_SKIPPED (1) still means the notification posted. */
    if (rc >= 0) return LUMINKIT_OK;
    return rc;
}

int32_t luminkit_stub_widget_attach(const struct canopus_context_v1 *ctx,
                                    int32_t widget_id,
                                    const struct luminkit_widget_desc_v1 *desc)
{
    (void)ctx;
    (void)widget_id;
    (void)desc;
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

int32_t luminkit_stub_widget_refresh(const struct canopus_context_v1 *ctx,
                                     int32_t widget_id,
                                     const struct luminkit_widget_update_v1 *upd)
{
    (void)ctx;
    (void)widget_id;
    (void)upd;
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

int32_t luminkit_stub_widget_detach(const struct canopus_context_v1 *ctx,
                                    int32_t widget_id)
{
    (void)ctx;
    (void)widget_id;
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

int32_t luminkit_stub_notify_revoke(const struct canopus_context_v1 *ctx,
                                    int32_t notify_id)
{
    (void)ctx;
    (void)notify_id;
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

int32_t luminkit_stub_island_attach(const struct canopus_context_v1 *ctx,
                                    int32_t island_id,
                                    const struct luminkit_island_desc_v1 *desc)
{
    (void)ctx;
    (void)island_id;
    (void)desc;
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

int32_t luminkit_stub_island_refresh(const struct canopus_context_v1 *ctx,
                                     int32_t island_id,
                                     const struct luminkit_island_update_v1 *upd)
{
    (void)ctx;
    (void)island_id;
    (void)upd;
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

int32_t luminkit_stub_island_detach(const struct canopus_context_v1 *ctx,
                                    int32_t island_id)
{
    (void)ctx;
    (void)island_id;
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

int32_t luminkit_stub_tile_attach(const struct canopus_context_v1 *ctx,
                                  int32_t tile_id,
                                  const struct luminkit_tile_desc_v1 *desc)
{
    (void)ctx;
    (void)tile_id;
    (void)desc;
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

int32_t luminkit_stub_tile_refresh(const struct canopus_context_v1 *ctx,
                                   int32_t tile_id,
                                   const struct luminkit_tile_update_v1 *upd)
{
    (void)ctx;
    (void)tile_id;
    (void)upd;
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

int32_t luminkit_stub_tile_state_sync(const struct canopus_context_v1 *ctx,
                                      int32_t tile_id,
                                      uint32_t new_state)
{
    (void)ctx;
    (void)tile_id;
    (void)new_state;
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

int32_t luminkit_stub_tile_detach(const struct canopus_context_v1 *ctx,
                                  int32_t tile_id)
{
    (void)ctx;
    (void)tile_id;
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

int32_t luminkit_stub_open_page(const struct canopus_context_v1 *ctx,
                                uint32_t app_id,
                                uint32_t page_id)
{
    (void)ctx;
    (void)app_id;
    (void)page_id;
    return LUMINKIT_ERR_NOT_IMPLEMENTED;
}

/* Compile-time target adapter inclusion keeps Canopus.toml source list unified
 * across all exact firmware targets while isolating firmware-specific code. */
#if defined(LUMINKIT_TARGET_P67_043) && LUMINKIT_TARGET_P67_043
#include "../targets/xiaomi-band-10-pro-3.101.043/adapter.c"
#elif defined(LUMINKIT_TARGET_Q66_211) && LUMINKIT_TARGET_Q66_211
#include "../targets/xiaomi-band-11-4.100.211/adapter.c"
#elif defined(LUMINKIT_TARGET_Q66_230) && LUMINKIT_TARGET_Q66_230
#include "../targets/xiaomi-band-11-4.100.230/adapter.c"
#elif defined(LUMINKIT_TARGET_BAND10_33) && LUMINKIT_TARGET_BAND10_33
#include "../targets/xiaomi-band-10-3.1.33/adapter.c"
#elif defined(LUMINKIT_TARGET_BAND10_28) && LUMINKIT_TARGET_BAND10_28
#include "../targets/xiaomi-band-10-3.1.28/adapter.c"
#elif defined(LUMINKIT_TARGET_BAND9P_190) && LUMINKIT_TARGET_BAND9P_190
#include "../targets/xiaomi-band-9-pro-3.1.190/adapter.c"
#elif defined(LUMINKIT_HOST_TEST)
static const struct luminkit_target_adapter *s_host_override = 0;

void luminkit_host_set_target_adapter(const struct luminkit_target_adapter *a)
{
    s_host_override = a;
}

static const struct luminkit_target_adapter s_host_default_adapter = {
    {
        "host-test",
        "host",
        "Host Synthetic Target",
        "0.0.0",
        "0000000000000000000000000000000000000000000000000000000000000000",
        LUMINKIT_BACKEND_STUB,
        LUMINKIT_BACKEND_BASELINE,
        LUMINKIT_BACKEND_STUB,
        LUMINKIT_BACKEND_STUB,
        LUMINKIT_BACKEND_STUB,
        0u,
        {0u, 0u},
        212u,
        520u,
        196u,
        28u,
    },
    {
        0, 0, 0,
        luminkit_stub_widget_attach,
        luminkit_stub_widget_refresh,
        luminkit_stub_widget_detach,
        0,
        luminkit_target_baseline_notify_dispatch,
        luminkit_stub_notify_revoke,
        luminkit_stub_island_attach,
        luminkit_stub_island_refresh,
        luminkit_stub_island_detach,
        luminkit_stub_tile_attach,
        luminkit_stub_tile_refresh,
        luminkit_stub_tile_state_sync,
        luminkit_stub_tile_detach,
        luminkit_stub_open_page,
        0,
        0,
        0,
        0,
    },
};

const struct luminkit_target_adapter *luminkit_target_get(void)
{
    return s_host_override != 0 ? s_host_override : &s_host_default_adapter;
}
#else
#error "LuminKit requires an exact target macro (LUMINKIT_TARGET_P67_043 / Q66_211 / Q66_230 / BAND10_33 / BAND10_28 / BAND9P_190)"
#endif
