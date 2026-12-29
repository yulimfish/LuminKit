/*
 * luminkit_config.h — Persistent runtime configuration stored via ctx->kv.
 */
#ifndef LUMINKIT_CONFIG_H
#define LUMINKIT_CONFIG_H

#include <stdint.h>
#include "canopus_services.h"
#include "luminkit_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

struct luminkit_config {
    uint8_t widget_enabled;
    uint8_t notify_enabled;
    uint8_t island_enabled;
    uint8_t tile_enabled;
    uint8_t quickapp_enabled;
    uint8_t probe_log_enabled;
    uint8_t reserved[2];
};

void luminkit_config_defaults(struct luminkit_config *cfg);
int32_t luminkit_config_load(const struct canopus_context_v1 *ctx,
                             struct luminkit_config *cfg);
int32_t luminkit_config_save(const struct canopus_context_v1 *ctx,
                             const struct luminkit_config *cfg);
uint32_t luminkit_config_enabled_mask(const struct luminkit_config *cfg);

#ifdef __cplusplus
}
#endif

#endif /* LUMINKIT_CONFIG_H */
