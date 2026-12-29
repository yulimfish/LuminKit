/*
 * targets/xiaomi-band-9-pro-3.1.190/adapter.c
 *
 * Exact firmware target adapter for Xiaomi Band 9 Pro 3.1.190.
 * Pinned AP SHA-256: 3e264bc267431ec71843cc7c2e4acd928b9280ea39ee1cd888636adcebabf82f
 *
 * Capability scope:
 *   - notification: BASELINE (Canopus ctx->notify)
 *   - super_island: NATIVE Focus V2 (scene=0 generic focus card, LVGL v8 icon
 *                   4B header conversion, heap_free on msg[7..8] only)
 *   - widget / quick_tile / quickapp: UNSUPPORTED (fail-closed)
 */
#include "luminkit_focus_backend.h"
#include "luminkit_target.h"

static const struct luminkit_focus_hw_cfg s_b9p_190_focus_cfg = {
    LUMINKIT_FOCUS_MODE_ANALYZE_INSERT_V8_9P,
    0u, /* scene=0: generic focus card (no Super Island pill on 9 Pro) */
    1u, /* LVGL v8 4-byte icon header conversion */
    1u, /* remove_message_list returns void */
    0,
    "c4ed955", /* lvx_notification_remove_message_list */
    "c5008c1", /* analyze_notify_data */
    "c4f1f29", /* lvx_notification_insert_message */
    "c0f0791", /* heap_free */
    "c0bb095", /* clock_gettime */
};

static int32_t b9p_190_on_activate(const struct canopus_context_v1 *ctx)
{
    (void)ctx;
    luminkit_focus_backend_reset();
    return LUMINKIT_OK;
}

static int32_t b9p_190_on_deactivate(const struct canopus_context_v1 *ctx)
{
    (void)ctx;
    luminkit_focus_backend_reset();
    return LUMINKIT_OK;
}

static int32_t b9p_190_island_attach(const struct canopus_context_v1 *ctx,
                                     int32_t island_id,
                                     const struct luminkit_island_desc_v1 *desc)
{
    return luminkit_focus_backend_attach(&s_b9p_190_focus_cfg, ctx, island_id, desc, 0);
}

static int32_t b9p_190_island_attach_ext(const struct canopus_context_v1 *ctx,
                                         int32_t island_id,
                                         const struct luminkit_island_desc_v1 *desc,
                                         const struct luminkit_island_ext_v1 *ext)
{
    return luminkit_focus_backend_attach(&s_b9p_190_focus_cfg, ctx, island_id, desc, ext);
}

static int32_t b9p_190_island_refresh(const struct canopus_context_v1 *ctx,
                                      int32_t island_id,
                                      const struct luminkit_island_update_v1 *upd)
{
    return luminkit_focus_backend_refresh(&s_b9p_190_focus_cfg, ctx, island_id, upd);
}

static int32_t b9p_190_island_detach(const struct canopus_context_v1 *ctx,
                                     int32_t island_id)
{
    return luminkit_focus_backend_detach(&s_b9p_190_focus_cfg, ctx, island_id);
}

static uint32_t b9p_190_read_wall_sec(const struct canopus_context_v1 *ctx)
{
    (void)ctx;
    return luminkit_focus_read_wall_sec(&s_b9p_190_focus_cfg);
}

static const struct luminkit_target_adapter s_b9p_190_adapter = {
    {
        "xiaomi-band-9-pro-3.1.190",
        "xiaomi-band-9-pro",
        "Xiaomi Band 9 Pro",
        "3.1.190",
        "3e264bc267431ec71843cc7c2e4acd928b9280ea39ee1cd888636adcebabf82f",
        LUMINKIT_BACKEND_UNSUPPORTED, /* widget */
        LUMINKIT_BACKEND_BASELINE,    /* notification */
        LUMINKIT_BACKEND_NATIVE,      /* super_island: Focus V2 style=0 card */
        LUMINKIT_BACKEND_UNSUPPORTED, /* quick_tile */
        LUMINKIT_BACKEND_UNSUPPORTED, /* quickapp */
        0u,
        {0u, 0u},
        336u,
        480u,
        326u,
        36u,
    },
    {
        0,
        b9p_190_on_activate,
        b9p_190_on_deactivate,
        luminkit_stub_widget_attach,
        luminkit_stub_widget_refresh,
        luminkit_stub_widget_detach,
        0,
        luminkit_target_baseline_notify_dispatch,
        luminkit_stub_notify_revoke,
        b9p_190_island_attach,
        b9p_190_island_refresh,
        b9p_190_island_detach,
        luminkit_stub_tile_attach,
        luminkit_stub_tile_refresh,
        luminkit_stub_tile_state_sync,
        luminkit_stub_tile_detach,
        luminkit_stub_open_page,
        0,
        0,
        b9p_190_island_attach_ext,
        b9p_190_read_wall_sec,
    },
};

const struct luminkit_target_adapter *luminkit_target_get(void)
{
    return &s_b9p_190_adapter;
}
