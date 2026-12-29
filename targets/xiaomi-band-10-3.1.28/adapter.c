/*
 * targets/xiaomi-band-10-3.1.28/adapter.c
 *
 * Exact firmware target adapter for Xiaomi Band 10 3.1.28.
 * Pinned AP SHA-256: fb726472416e99ba11d1c20ce8f0d4f0831a6e9a673d63bb5918e2c3921d8845
 *
 * Capability scope:
 *   - notification: BASELINE (Canopus ctx->notify)
 *   - super_island / widget / quick_tile / quickapp: UNSUPPORTED (fail-closed)
 */
#include "luminkit_focus_backend.h"
#include "luminkit_target.h"

static const struct luminkit_focus_hw_cfg s_b10_28_clock_cfg = {
    0u, 0u, 0u, 0u,
    0, 0, 0, 0, 0,
    "c0ea201", /* clock_gettime */
};

static uint32_t b10_28_read_wall_sec(const struct canopus_context_v1 *ctx)
{
    (void)ctx;
    return luminkit_focus_read_wall_sec(&s_b10_28_clock_cfg);
}

static const struct luminkit_target_adapter s_b10_28_adapter = {
    {
        "xiaomi-band-10-3.1.28",
        "xiaomi-band-10",
        "Xiaomi Band 10",
        "3.1.28",
        "fb726472416e99ba11d1c20ce8f0d4f0831a6e9a673d63bb5918e2c3921d8845",
        LUMINKIT_BACKEND_UNSUPPORTED, /* widget */
        LUMINKIT_BACKEND_BASELINE,    /* notification */
        LUMINKIT_BACKEND_UNSUPPORTED, /* super_island: no verified hook on 3.1.28 */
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
        0,
        0,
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
        b10_28_read_wall_sec,
    },
};

const struct luminkit_target_adapter *luminkit_target_get(void)
{
    return &s_b10_28_adapter;
}
