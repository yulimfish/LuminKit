/*
 * config.c — Persistent capability gate configuration via ctx->kv.
 */
#include "luminkit_config.h"

#define KV_KEY_WIDGET   "lk.widget"
#define KV_KEY_NOTIFY   "lk.notify"
#define KV_KEY_ISLAND   "lk.island"
#define KV_KEY_TILE     "lk.tile"
#define KV_KEY_QUICKAPP "lk.quickapp"
#define KV_KEY_PROBE    "lk.probe"

void luminkit_config_defaults(struct luminkit_config *cfg)
{
    if (cfg == 0) return;
    cfg->widget_enabled = 1u;
    cfg->notify_enabled = 1u;
    cfg->island_enabled = 1u;
    cfg->tile_enabled = 1u;
    cfg->quickapp_enabled = 1u;
    cfg->probe_log_enabled = 0u;
    cfg->reserved[0] = 0u;
    cfg->reserved[1] = 0u;
}

int32_t luminkit_config_load(const struct canopus_context_v1 *ctx,
                             struct luminkit_config *cfg)
{
    if (cfg == 0) return LUMINKIT_ERR_ARGUMENT;
    luminkit_config_defaults(cfg);
    if (!canopus_services_has(ctx, CANOPUS_SVC_KV, 1) ||
        ctx->kv == 0 || ctx->kv->get_bool == 0) {
        return LUMINKIT_OK;
    }

    cfg->widget_enabled = ctx->kv->get_bool(ctx, KV_KEY_WIDGET, 1) ? 1u : 0u;
    cfg->notify_enabled = ctx->kv->get_bool(ctx, KV_KEY_NOTIFY, 1) ? 1u : 0u;
    cfg->island_enabled = ctx->kv->get_bool(ctx, KV_KEY_ISLAND, 1) ? 1u : 0u;
    cfg->tile_enabled = ctx->kv->get_bool(ctx, KV_KEY_TILE, 1) ? 1u : 0u;
    cfg->quickapp_enabled = ctx->kv->get_bool(ctx, KV_KEY_QUICKAPP, 1) ? 1u : 0u;
    cfg->probe_log_enabled = ctx->kv->get_bool(ctx, KV_KEY_PROBE, 0) ? 1u : 0u;
    return LUMINKIT_OK;
}

int32_t luminkit_config_save(const struct canopus_context_v1 *ctx,
                             const struct luminkit_config *cfg)
{
    int32_t rc = LUMINKIT_OK;
    int32_t step;

    if (cfg == 0) return LUMINKIT_ERR_ARGUMENT;
    if (!canopus_services_has(ctx, CANOPUS_SVC_KV, 1) ||
        ctx->kv == 0 || ctx->kv->set_bool == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }

    step = ctx->kv->set_bool(ctx, KV_KEY_WIDGET, cfg->widget_enabled ? 1 : 0);
    if (step < 0 && rc == LUMINKIT_OK) rc = step;
    step = ctx->kv->set_bool(ctx, KV_KEY_NOTIFY, cfg->notify_enabled ? 1 : 0);
    if (step < 0 && rc == LUMINKIT_OK) rc = step;
    step = ctx->kv->set_bool(ctx, KV_KEY_ISLAND, cfg->island_enabled ? 1 : 0);
    if (step < 0 && rc == LUMINKIT_OK) rc = step;
    step = ctx->kv->set_bool(ctx, KV_KEY_TILE, cfg->tile_enabled ? 1 : 0);
    if (step < 0 && rc == LUMINKIT_OK) rc = step;
    step = ctx->kv->set_bool(ctx, KV_KEY_QUICKAPP, cfg->quickapp_enabled ? 1 : 0);
    if (step < 0 && rc == LUMINKIT_OK) rc = step;
    step = ctx->kv->set_bool(ctx, KV_KEY_PROBE, cfg->probe_log_enabled ? 1 : 0);
    if (step < 0 && rc == LUMINKIT_OK) rc = step;

    return rc;
}

uint32_t luminkit_config_enabled_mask(const struct luminkit_config *cfg)
{
    uint32_t mask = LUMINKIT_CAP_BUS_DISCOVERY;
    if (cfg == 0) return mask;
    if (cfg->widget_enabled) mask |= LUMINKIT_CAP_WIDGET;
    if (cfg->notify_enabled) mask |= LUMINKIT_CAP_NOTIFICATION;
    if (cfg->island_enabled) mask |= LUMINKIT_CAP_SUPER_ISLAND;
    if (cfg->tile_enabled) mask |= LUMINKIT_CAP_QUICK_TILE;
    if (cfg->quickapp_enabled) mask |= LUMINKIT_CAP_QUICKAPP_BRIDGE;
    return mask;
}
