/*
 * luminkit_core.h — Core runtime state, slot registries, and status helpers.
 */
#ifndef LUMINKIT_CORE_H
#define LUMINKIT_CORE_H

#include <stdint.h>
#include "canopus_abi.h"
#include "canopus_services.h"
#include "luminkit_abi.h"
#include "luminkit_config.h"
#include "luminkit_target.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LUMINKIT_PROBE_LOG_FILE "luminkit_probe.txt"

struct luminkit_status_summary {
    uint32_t generation;
    uint32_t activations;
    uint32_t active;
    uint32_t bus_ready;
    uint32_t quickapp_bound;
    uint32_t enabled_mask;
    uint32_t supported_mask;
    uint8_t notify_backend;
    uint8_t quickapp_backend;
    uint8_t reserved_pad[2];
    uint16_t widget_count;
    uint16_t island_count;
    uint16_t tile_count;
    uint16_t notify_active;
    uint32_t notify_total;
    int32_t last_error;
};

/* Core lifecycle (invoked by src/module.c). */
void luminkit_core_reset_for_test(void);
int32_t luminkit_core_prepare(const struct canopus_context_v1 *ctx,
                              const struct luminkit_target_adapter *adapter);
int32_t luminkit_core_activate(const struct canopus_context_v1 *ctx,
                               const struct luminkit_target_adapter *adapter);
int32_t luminkit_core_deactivate(const struct canopus_context_v1 *ctx);
int32_t luminkit_core_query_status_record(struct canopus_status_writer_v1 *writer);

/* Runtime accessors for bridges and Manager UI. */
const struct luminkit_service_v1 *luminkit_core_service(void);
const struct luminkit_target_adapter *luminkit_core_adapter(void);
const struct canopus_context_v1 *luminkit_core_context(void);
uint32_t luminkit_core_generation(void);
int luminkit_core_is_active(void);
int luminkit_core_widget_enabled(void);
int32_t luminkit_core_dispatch_widget_action(int32_t widget_id, uint32_t action_code);
const struct luminkit_widget_canvas_v1 *luminkit_core_widget_get_canvas(
    int32_t widget_id,
    const struct luminkit_widget_node_v1 **out_nodes,
    uint32_t *out_count);
const struct luminkit_draw_cmd_v1 *luminkit_core_widget_get_draw_cmds(
    int32_t widget_id,
    uint32_t *out_count);
int luminkit_core_tile_enabled(void);
int32_t luminkit_core_dispatch_tile_click(int32_t tile_id);
int32_t luminkit_core_dispatch_tile_long_press(int32_t tile_id);
void luminkit_core_get_config(struct luminkit_config *out_cfg);
int32_t luminkit_core_update_config(const struct luminkit_config *new_cfg);
void luminkit_core_get_summary(struct luminkit_status_summary *out_summary);
void luminkit_core_set_bridge_state(uint32_t bus_ready,
                                    uint32_t quickapp_bound,
                                    uint8_t quickapp_backend);

/* Optional ABI 1.4 exact-timestamp scheduler tick & wall-clock helper. */
uint32_t luminkit_core_read_wall_sec(void);
int32_t luminkit_core_sched_tick(uint32_t now_utc_sec);
uint16_t luminkit_core_sched_count(void);

/* Bounded diagnostic probe logger (no-op unless probe_log_enabled == 1). */
void luminkit_probe_log(const struct canopus_context_v1 *ctx, const char *line);

/* Small freestanding string/number utilities shared across translation units. */
uint32_t luminkit_str_len(const char *s, uint32_t max_len);
int luminkit_str_eq(const char *a, const char *b);
int luminkit_str_copy(char *dst, uint32_t cap, const char *src);
void luminkit_u32_to_str(char *dst, uint32_t value);

#ifdef __cplusplus
}
#endif

#endif /* LUMINKIT_CORE_H */
