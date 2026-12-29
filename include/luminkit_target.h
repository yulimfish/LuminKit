/*
 * luminkit_target.h — Exact-target firmware adaptation contract.
 *
 * Every supported firmware target (e.g. xiaomi-band-10-pro-3.101.043,
 * xiaomi-band-11-4.100.211, xiaomi-band-11-4.100.230) implements one
 * `struct luminkit_target_adapter` inside `targets/<target_id>/adapter.c`.
 *
 * Unimplemented firmware injection hooks MUST report LUMINKIT_BACKEND_STUB or
 * LUMINKIT_BACKEND_UNSUPPORTED and return LUMINKIT_ERR_NOT_IMPLEMENTED /
 * LUMINKIT_ERR_UNSUPPORTED (fail-closed; never fabricate firmware addresses).
 */
#ifndef LUMINKIT_TARGET_H
#define LUMINKIT_TARGET_H

#include <stdint.h>
#include "canopus_services.h"
#include "luminkit_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

struct luminkit_target_info {
    const char *target_id;
    const char *device_family;     /* "p67" or "q66" */
    const char *device_model;      /* e.g. "Xiaomi Band 11" */
    const char *firmware_version;  /* e.g. "4.100.230" */
    const char *firmware_sha256;   /* pinned lowercase hex sha256 */
    uint8_t widget_backend;        /* enum luminkit_backend_state */
    uint8_t notify_backend;        /* enum luminkit_backend_state */
    uint8_t island_backend;        /* enum luminkit_backend_state */
    uint8_t tile_backend;          /* enum luminkit_backend_state */
    uint8_t quickapp_backend;      /* enum luminkit_backend_state */
    uint8_t widget_metric_flags;   /* LUMINKIT_WMETRIC_FLAG_* */
    uint8_t reserved[2];
    uint16_t screen_width;         /* display width in px */
    uint16_t screen_height;        /* display height in px */
    uint16_t widget_deck_width;    /* usable card width inside widget deck */
    uint16_t widget_default_radius;
};

struct luminkit_target_ops {
    /* Optional per-target prepare / activate / deactivate lifecycle hooks. */
    int32_t (*on_prepare)(const struct canopus_context_v1 *ctx);
    int32_t (*on_activate)(const struct canopus_context_v1 *ctx);
    int32_t (*on_deactivate)(const struct canopus_context_v1 *ctx);

    /* Domain 1: Widget injection hooks */
    int32_t (*widget_attach)(const struct canopus_context_v1 *ctx,
                             int32_t widget_id,
                             const struct luminkit_widget_desc_v1 *desc);
    int32_t (*widget_refresh)(const struct canopus_context_v1 *ctx,
                              int32_t widget_id,
                              const struct luminkit_widget_update_v1 *upd);
    int32_t (*widget_detach)(const struct canopus_context_v1 *ctx,
                             int32_t widget_id);
    int32_t (*widget_canvas_sync)(const struct canopus_context_v1 *ctx,
                                  int32_t widget_id,
                                  uint8_t structural_change);

    /* Domain 2: Notification injection hooks */
    int32_t (*notify_dispatch)(const struct canopus_context_v1 *ctx,
                               int32_t notify_id,
                               const struct luminkit_notification_req_v1 *req);
    int32_t (*notify_revoke)(const struct canopus_context_v1 *ctx,
                             int32_t notify_id);

    /* Domain 3: Super Island injection hooks */
    int32_t (*island_attach)(const struct canopus_context_v1 *ctx,
                             int32_t island_id,
                             const struct luminkit_island_desc_v1 *desc);
    int32_t (*island_refresh)(const struct canopus_context_v1 *ctx,
                              int32_t island_id,
                              const struct luminkit_island_update_v1 *upd);
    int32_t (*island_detach)(const struct canopus_context_v1 *ctx,
                             int32_t island_id);

    /* Domain 4: Control Center Quick Tile injection hooks */
    int32_t (*tile_attach)(const struct canopus_context_v1 *ctx,
                           int32_t tile_id,
                           const struct luminkit_tile_desc_v1 *desc);
    int32_t (*tile_refresh)(const struct canopus_context_v1 *ctx,
                            int32_t tile_id,
                            const struct luminkit_tile_update_v1 *upd);
    int32_t (*tile_state_sync)(const struct canopus_context_v1 *ctx,
                               int32_t tile_id,
                               uint32_t new_state);
    int32_t (*tile_detach)(const struct canopus_context_v1 *ctx,
                           int32_t tile_id);
    int32_t (*open_page)(const struct canopus_context_v1 *ctx,
                         uint32_t app_id,
                         uint32_t page_id);

    /* QuickApp Native Feature bridge hook (ADR-CAN-014 where supported). */
    int32_t (*quickapp_probe)(const struct canopus_context_v1 *ctx,
                              uint8_t *out_backend_state);
    int32_t (*quickapp_bind)(const struct canopus_context_v1 *ctx);

    /* Optional ABI 1.4 Focus V2 extended attach and wall-clock reader. */
    int32_t (*island_attach_ext)(const struct canopus_context_v1 *ctx,
                                 int32_t island_id,
                                 const struct luminkit_island_desc_v1 *desc,
                                 const struct luminkit_island_ext_v1 *ext);
    uint32_t (*read_wall_sec)(const struct canopus_context_v1 *ctx);
};

struct luminkit_target_adapter {
    struct luminkit_target_info info;
    struct luminkit_target_ops ops;
};

/* Returns the active target adapter compiled into this build. */
const struct luminkit_target_adapter *luminkit_target_get(void);

/* Shared helper: dispatches baseline notification via Canopus ctx->notify. */
int32_t luminkit_target_baseline_notify_dispatch(
    const struct canopus_context_v1 *ctx,
    int32_t notify_id,
    const struct luminkit_notification_req_v1 *req);

/* Shared fail-closed stub ops for unimplemented injection domains. */
int32_t luminkit_stub_widget_attach(const struct canopus_context_v1 *ctx,
                                    int32_t widget_id,
                                    const struct luminkit_widget_desc_v1 *desc);
int32_t luminkit_stub_widget_refresh(const struct canopus_context_v1 *ctx,
                                     int32_t widget_id,
                                     const struct luminkit_widget_update_v1 *upd);
int32_t luminkit_stub_widget_detach(const struct canopus_context_v1 *ctx,
                                    int32_t widget_id);
int32_t luminkit_stub_notify_revoke(const struct canopus_context_v1 *ctx,
                                    int32_t notify_id);
int32_t luminkit_stub_island_attach(const struct canopus_context_v1 *ctx,
                                    int32_t island_id,
                                    const struct luminkit_island_desc_v1 *desc);
int32_t luminkit_stub_island_refresh(const struct canopus_context_v1 *ctx,
                                     int32_t island_id,
                                     const struct luminkit_island_update_v1 *upd);
int32_t luminkit_stub_island_detach(const struct canopus_context_v1 *ctx,
                                    int32_t island_id);
int32_t luminkit_stub_tile_attach(const struct canopus_context_v1 *ctx,
                                  int32_t tile_id,
                                  const struct luminkit_tile_desc_v1 *desc);
int32_t luminkit_stub_tile_refresh(const struct canopus_context_v1 *ctx,
                                   int32_t tile_id,
                                   const struct luminkit_tile_update_v1 *upd);
int32_t luminkit_stub_tile_state_sync(const struct canopus_context_v1 *ctx,
                                      int32_t tile_id,
                                      uint32_t new_state);
int32_t luminkit_stub_tile_detach(const struct canopus_context_v1 *ctx,
                                  int32_t tile_id);
int32_t luminkit_stub_open_page(const struct canopus_context_v1 *ctx,
                                uint32_t app_id,
                                uint32_t page_id);

#ifdef __cplusplus
}
#endif

#endif /* LUMINKIT_TARGET_H */
