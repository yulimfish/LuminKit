/*
 * targets/xiaomi-band-10-3.1.33/adapter.c
 *
 * Exact firmware target adapter for Xiaomi Band 10 3.1.33.
 * Pinned AP SHA-256: f8d5e314c6297e43d24078c5dc1f3b7205612d9a49f8d29d2ec45a2f959b9df7
 *
 * Capability scope:
 *   - notification: BASELINE (Canopus ctx->notify)
 *   - super_island: NATIVE Focus V2 combined path (memset 88B -> analyze -> insert)
 *   - widget / quick_tile / quickapp: UNSUPPORTED (fail-closed)
 */
#include "luminkit_focus_backend.h"
#include "luminkit_target.h"

static const struct luminkit_focus_hw_cfg s_b10_33_focus_cfg = {
    LUMINKIT_FOCUS_MODE_ANALYZE_INSERT_V9,
    0u, /* scene=0: single-column Focus V2 card (scene=2 shifts hints by -92px off 212px screen) */
    0u, /* LVGL v9 icons */
    1u, /* lvx_notification_remove_message returns void */
    0,
    "c52a779", /* lvx_notification_remove_message */
    "c53f029", /* analyze_notify_data */
    "c52f1b9", /* lvx_notification_insert_message */
    0,
    "c0ea201", /* clock_gettime */
};

static int32_t b10_33_on_activate(const struct canopus_context_v1 *ctx)
{
    (void)ctx;
    luminkit_focus_backend_reset();
    return LUMINKIT_OK;
}

static int32_t b10_33_on_deactivate(const struct canopus_context_v1 *ctx)
{
    (void)ctx;
    luminkit_focus_backend_reset();
    return LUMINKIT_OK;
}

static int32_t b10_33_island_attach(const struct canopus_context_v1 *ctx,
                                    int32_t island_id,
                                    const struct luminkit_island_desc_v1 *desc)
{
    return luminkit_focus_backend_attach(&s_b10_33_focus_cfg, ctx, island_id, desc, 0);
}

static int32_t b10_33_island_attach_ext(const struct canopus_context_v1 *ctx,
                                        int32_t island_id,
                                        const struct luminkit_island_desc_v1 *desc,
                                        const struct luminkit_island_ext_v1 *ext)
{
    return luminkit_focus_backend_attach(&s_b10_33_focus_cfg, ctx, island_id, desc, ext);
}

static int32_t b10_33_island_refresh(const struct canopus_context_v1 *ctx,
                                     int32_t island_id,
                                     const struct luminkit_island_update_v1 *upd)
{
    return luminkit_focus_backend_refresh(&s_b10_33_focus_cfg, ctx, island_id, upd);
}

static int32_t b10_33_island_detach(const struct canopus_context_v1 *ctx,
                                    int32_t island_id)
{
    return luminkit_focus_backend_detach(&s_b10_33_focus_cfg, ctx, island_id);
}

static uint32_t b10_33_read_wall_sec(const struct canopus_context_v1 *ctx)
{
    (void)ctx;
    return luminkit_focus_read_wall_sec(&s_b10_33_focus_cfg);
}

static const struct luminkit_target_adapter s_b10_33_adapter = {
    {
        "xiaomi-band-10-3.1.33",
        "xiaomi-band-10",
        "Xiaomi Band 10",
        "3.1.33",
        "f8d5e314c6297e43d24078c5dc1f3b7205612d9a49f8d29d2ec45a2f959b9df7",
        LUMINKIT_BACKEND_UNSUPPORTED, /* widget */
        LUMINKIT_BACKEND_BASELINE,    /* notification */
        LUMINKIT_BACKEND_NATIVE,      /* super_island: Focus V2 combined path */
        LUMINKIT_BACKEND_UNSUPPORTED, /* quick_tile */
        LUMINKIT_BACKEND_UNSUPPORTED, /* quickapp */
        0u,
        {0u, 0u},
        212u,
        520u,
        196u,
        28u,
    },
    {
        0,
        b10_33_on_activate,
        b10_33_on_deactivate,
        luminkit_stub_widget_attach,
        luminkit_stub_widget_refresh,
        luminkit_stub_widget_detach,
        0,
        luminkit_target_baseline_notify_dispatch,
        luminkit_stub_notify_revoke,
        b10_33_island_attach,
        b10_33_island_refresh,
        b10_33_island_detach,
        luminkit_stub_tile_attach,
        luminkit_stub_tile_refresh,
        luminkit_stub_tile_state_sync,
        luminkit_stub_tile_detach,
        luminkit_stub_open_page,
        0,
        0,
        b10_33_island_attach_ext,
        b10_33_read_wall_sec,
    },
};

const struct luminkit_target_adapter *luminkit_target_get(void)
{
    return &s_b10_33_adapter;
}
