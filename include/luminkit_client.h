/*
 * luminkit_client.h — Header-only C client helper for consumer Canopus modules.
 *
 * Consumer modules include this header alongside <canopus_services.h> to
 * discover LuminKit over ctx->bus and call its four capability domains safely
 * with generation checking.
 */
#ifndef LUMINKIT_CLIENT_H
#define LUMINKIT_CLIENT_H

#include "canopus_services.h"
#include "luminkit_abi.h"

#ifdef __cplusplus
extern "C" {
#endif

struct luminkit_client {
    const struct luminkit_service_v1 *service;
    uint32_t generation;
};

static inline void luminkit_client_reset(struct luminkit_client *client)
{
    if (client == 0) return;
    client->service = 0;
    client->generation = 0u;
}

static inline int luminkit_client_is_bound(const struct luminkit_client *client)
{
    return client != 0 && client->service != 0 &&
           client->service->magic == LUMINKIT_MAGIC_SERVICE &&
           client->service->abi_major == LUMINKIT_ABI_MAJOR &&
           client->generation != 0u;
}

/* Synchronously discovers an active LuminKit instance via ctx->bus.
 * Do NOT invoke this inside a ctx->bus callback (Canopus forbids reentrant publish). */
static inline int32_t luminkit_client_discover(
    const struct canopus_context_v1 *ctx,
    struct luminkit_client *out_client)
{
    struct luminkit_discover_reply_v1 reply;
    struct luminkit_discover_req_v1 req;
    int32_t bus_rc;

    if (out_client == 0) return LUMINKIT_ERR_ARGUMENT;
    luminkit_client_reset(out_client);
    if (!canopus_services_has(ctx, CANOPUS_SVC_BUS, 1) ||
        ctx->bus == 0 || ctx->bus->publish == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }

    reply.struct_size = sizeof(reply);
    reply.status = LUMINKIT_ERR_NOTFOUND;
    reply.generation = 0u;
    reply.service = 0;

    req.magic = LUMINKIT_MAGIC_DISCOVER;
    req.struct_size = sizeof(req);
    req.abi_major = LUMINKIT_ABI_MAJOR;
    req.abi_minor = LUMINKIT_ABI_MINOR;
    req.reply = &reply;

    bus_rc = ctx->bus->publish(ctx, LUMINKIT_BUS_TOPIC_DISCOVER, &req, sizeof(req));
    if (bus_rc < 0) return bus_rc;
    if (reply.status != LUMINKIT_OK || reply.service == 0 ||
        reply.service->magic != LUMINKIT_MAGIC_SERVICE ||
        reply.service->abi_major != LUMINKIT_ABI_MAJOR) {
        return reply.status != LUMINKIT_OK ? reply.status : LUMINKIT_ERR_NOTFOUND;
    }

    out_client->service = reply.service;
    out_client->generation = reply.generation;
    return LUMINKIT_OK;
}

/* Binds directly from a LUMINKIT_BUS_TOPIC_READY event payload (safe inside callback). */
static inline int32_t luminkit_client_bind_ready_event(
    const void *payload,
    uint32_t len,
    struct luminkit_client *out_client)
{
    const struct luminkit_ready_event_v1 *evt;
    if (out_client == 0 || payload == 0 || len < sizeof(*evt)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    evt = (const struct luminkit_ready_event_v1 *)payload;
    if (evt->magic != LUMINKIT_MAGIC_READY ||
        evt->struct_size < sizeof(*evt) ||
        evt->abi_major != LUMINKIT_ABI_MAJOR ||
        evt->service == 0 ||
        evt->service->magic != LUMINKIT_MAGIC_SERVICE) {
        return LUMINKIT_ERR_ABI_MISMATCH;
    }
    out_client->service = evt->service;
    out_client->generation = evt->generation;
    return LUMINKIT_OK;
}

static inline int32_t luminkit_query_caps(
    const struct luminkit_client *client,
    struct luminkit_capabilities_v1 *out_caps)
{
    if (!luminkit_client_is_bound(client) || client->service->query_caps == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->query_caps(client->generation, out_caps);
}

static inline int32_t luminkit_widget_register(
    const struct luminkit_client *client,
    const struct luminkit_widget_desc_v1 *desc)
{
    if (!luminkit_client_is_bound(client) || client->service->widget_register == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->widget_register(client->generation, desc);
}

static inline int32_t luminkit_widget_update(
    const struct luminkit_client *client,
    int32_t widget_id,
    const struct luminkit_widget_update_v1 *upd)
{
    if (!luminkit_client_is_bound(client) || client->service->widget_update == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->widget_update(client->generation, widget_id, upd);
}

static inline int32_t luminkit_widget_unregister(
    const struct luminkit_client *client,
    int32_t widget_id)
{
    if (!luminkit_client_is_bound(client) || client->service->widget_unregister == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->widget_unregister(client->generation, widget_id);
}

static inline int32_t luminkit_notify_post(
    const struct luminkit_client *client,
    const struct luminkit_notification_req_v1 *req)
{
    if (!luminkit_client_is_bound(client) || client->service->notify_post == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->notify_post(client->generation, req);
}

static inline int32_t luminkit_notify_cancel(
    const struct luminkit_client *client,
    int32_t notify_id)
{
    if (!luminkit_client_is_bound(client) || client->service->notify_cancel == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->notify_cancel(client->generation, notify_id);
}

static inline int32_t luminkit_notify_query_quota(
    const struct luminkit_client *client,
    struct luminkit_notification_quota_v1 *out_quota)
{
    if (!luminkit_client_is_bound(client) || client->service->notify_query_quota == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->notify_query_quota(client->generation, out_quota);
}

static inline int32_t luminkit_island_publish(
    const struct luminkit_client *client,
    const struct luminkit_island_desc_v1 *desc)
{
    if (!luminkit_client_is_bound(client) || client->service->island_publish == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->island_publish(client->generation, desc);
}

static inline int32_t luminkit_island_update(
    const struct luminkit_client *client,
    int32_t island_id,
    const struct luminkit_island_update_v1 *upd)
{
    if (!luminkit_client_is_bound(client) || client->service->island_update == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->island_update(client->generation, island_id, upd);
}

static inline int32_t luminkit_island_dismiss(
    const struct luminkit_client *client,
    int32_t island_id)
{
    if (!luminkit_client_is_bound(client) || client->service->island_dismiss == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->island_dismiss(client->generation, island_id);
}

static inline int32_t luminkit_tile_register(
    const struct luminkit_client *client,
    const struct luminkit_tile_desc_v1 *desc)
{
    if (!luminkit_client_is_bound(client) || client->service->tile_register == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->tile_register(client->generation, desc);
}

static inline int32_t luminkit_tile_update(
    const struct luminkit_client *client,
    int32_t tile_id,
    const struct luminkit_tile_update_v1 *upd)
{
    if (!luminkit_client_is_bound(client) || client->service->tile_update == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->tile_update(client->generation, tile_id, upd);
}

static inline int32_t luminkit_tile_set_state(
    const struct luminkit_client *client,
    int32_t tile_id,
    uint32_t new_state)
{
    if (!luminkit_client_is_bound(client) || client->service->tile_set_state == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->tile_set_state(client->generation, tile_id, new_state);
}

static inline int32_t luminkit_tile_unregister(
    const struct luminkit_client *client,
    int32_t tile_id)
{
    if (!luminkit_client_is_bound(client) || client->service->tile_unregister == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->tile_unregister(client->generation, tile_id);
}

static inline int32_t luminkit_unregister_owner(
    const struct luminkit_client *client,
    const char *owner_id)
{
    if (!luminkit_client_is_bound(client) || client->service->unregister_owner == 0) {
        return LUMINKIT_ERR_STATE;
    }
    return client->service->unregister_owner(client->generation, owner_id);
}

static inline int32_t luminkit_open_page(
    const struct luminkit_client *client,
    uint32_t app_id,
    uint32_t page_id)
{
    if (!luminkit_client_is_bound(client)) {
        return LUMINKIT_ERR_STATE;
    }
    if (client->service->abi_minor < 2u ||
        client->service->struct_size <
            offsetof(struct luminkit_service_v1, open_page) +
                sizeof(client->service->open_page) ||
        client->service->open_page == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }
    return client->service->open_page(client->generation, app_id, page_id);
}

static inline int32_t luminkit_widget_set_canvas(
    const struct luminkit_client *client,
    int32_t widget_id,
    const struct luminkit_widget_canvas_v1 *canvas)
{
    if (!luminkit_client_is_bound(client)) {
        return LUMINKIT_ERR_STATE;
    }
    if (client->service->abi_minor < 3u ||
        client->service->struct_size < sizeof(struct luminkit_service_v1) ||
        client->service->widget_set_canvas == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }
    return client->service->widget_set_canvas(client->generation, widget_id, canvas);
}

static inline int32_t luminkit_widget_patch_nodes(
    const struct luminkit_client *client,
    int32_t widget_id,
    const struct luminkit_widget_patch_v1 *patch)
{
    if (!luminkit_client_is_bound(client)) {
        return LUMINKIT_ERR_STATE;
    }
    if (client->service->abi_minor < 3u ||
        client->service->struct_size < sizeof(struct luminkit_service_v1) ||
        client->service->widget_patch_nodes == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }
    return client->service->widget_patch_nodes(client->generation, widget_id, patch);
}

static inline int32_t luminkit_widget_query_metrics(
    const struct luminkit_client *client,
    struct luminkit_widget_metrics_v1 *out_metrics)
{
    if (!luminkit_client_is_bound(client)) {
        return LUMINKIT_ERR_STATE;
    }
    if (client->service->abi_minor < 3u ||
        client->service->struct_size < sizeof(struct luminkit_service_v1) ||
        client->service->widget_query_metrics == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }
    return client->service->widget_query_metrics(client->generation, out_metrics);
}

static inline int32_t luminkit_island_publish_ext(
    const struct luminkit_client *client,
    const struct luminkit_island_desc_v1 *desc,
    const struct luminkit_island_ext_v1 *ext)
{
    if (!luminkit_client_is_bound(client)) {
        return LUMINKIT_ERR_STATE;
    }
    if (client->service->abi_minor < 5u ||
        client->service->struct_size <
            offsetof(struct luminkit_service_v1, island_publish_ext) +
                sizeof(client->service->island_publish_ext) ||
        client->service->island_publish_ext == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }
    return client->service->island_publish_ext(client->generation, desc, ext);
}

static inline int32_t luminkit_sched_upsert(
    const struct luminkit_client *client,
    const struct luminkit_sched_job_v1 *job)
{
    if (!luminkit_client_is_bound(client)) {
        return LUMINKIT_ERR_STATE;
    }
    if (client->service->abi_minor < 5u ||
        client->service->struct_size <
            offsetof(struct luminkit_service_v1, sched_upsert) +
                sizeof(client->service->sched_upsert) ||
        client->service->sched_upsert == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }
    return client->service->sched_upsert(client->generation, job);
}

static inline int32_t luminkit_sched_cancel(
    const struct luminkit_client *client,
    const char *owner_id,
    const char *job_key)
{
    if (!luminkit_client_is_bound(client)) {
        return LUMINKIT_ERR_STATE;
    }
    if (client->service->abi_minor < 5u ||
        client->service->struct_size <
            offsetof(struct luminkit_service_v1, sched_cancel) +
                sizeof(client->service->sched_cancel) ||
        client->service->sched_cancel == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }
    return client->service->sched_cancel(client->generation, owner_id, job_key);
}

static inline int32_t luminkit_sched_clear_owner(
    const struct luminkit_client *client,
    const char *owner_id)
{
    if (!luminkit_client_is_bound(client)) {
        return LUMINKIT_ERR_STATE;
    }
    if (client->service->abi_minor < 5u ||
        client->service->struct_size <
            offsetof(struct luminkit_service_v1, sched_clear_owner) +
                sizeof(client->service->sched_clear_owner) ||
        client->service->sched_clear_owner == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }
    return client->service->sched_clear_owner(client->generation, owner_id);
}

#ifdef __cplusplus
}
#endif

#endif /* LUMINKIT_CLIENT_H */
