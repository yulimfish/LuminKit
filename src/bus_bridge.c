/*
 * bus_bridge.c — Inter-module discovery and command dispatch over ctx->bus.
 *
 * Important Canopus bus invariant (canopus_supervisor_services.c):
 *   Bus callbacks execute synchronously during publish and MUST NOT call
 *   ctx->bus->publish or ctx->bus->subscribe recursively (which returns BUSY).
 *   Therefore:
 *     - luminkit/discover writes its reply directly to req->reply.
 *     - luminkit/cmd executes synchronously and writes to msg->reply.
 *     - luminkit/ready and luminkit/stopping are published only at top level
 *       during activate/deactivate, and luminkit/ready carries the service
 *       pointer directly so consumers never need to publish inside callbacks.
 */
#include "luminkit_bus.h"
#include "luminkit_abi.h"
#include "luminkit_core.h"

static int32_t s_discover_sub = -1;
static int32_t s_cmd_sub = -1;
static int s_bus_ready = 0;

static void on_discover(const struct canopus_context_v1 *ctx,
                        const char *topic,
                        const void *payload,
                        uint32_t len,
                        void *user_data)
{
    const struct luminkit_discover_req_v1 *req;
    (void)ctx;
    (void)topic;
    (void)user_data;

    if (payload == 0 || len < sizeof(*req)) return;
    req = (const struct luminkit_discover_req_v1 *)payload;
    if (req->magic != LUMINKIT_MAGIC_DISCOVER ||
        req->struct_size < sizeof(*req) ||
        req->reply == 0 ||
        req->reply->struct_size < sizeof(*req->reply)) {
        return;
    }

    if (req->abi_major != LUMINKIT_ABI_MAJOR) {
        req->reply->status = LUMINKIT_ERR_ABI_MISMATCH;
        req->reply->generation = 0u;
        req->reply->service = 0;
        return;
    }

    if (!luminkit_core_is_active()) {
        req->reply->status = LUMINKIT_ERR_STATE;
        req->reply->generation = 0u;
        req->reply->service = 0;
        return;
    }

    req->reply->service = luminkit_core_service();
    req->reply->generation = luminkit_core_generation();
    req->reply->status = LUMINKIT_OK;
}

static void on_cmd(const struct canopus_context_v1 *ctx,
                   const char *topic,
                   const void *payload,
                   uint32_t len,
                   void *user_data)
{
    const struct luminkit_cmd_msg_v1 *msg;
    const struct luminkit_service_v1 *svc;
    uint32_t gen;
    int32_t rc = LUMINKIT_ERR_ARGUMENT;

    (void)ctx;
    (void)topic;
    (void)user_data;

    if (payload == 0 || len < sizeof(*msg)) return;
    msg = (const struct luminkit_cmd_msg_v1 *)payload;
    if (msg->magic != LUMINKIT_MAGIC_CMD ||
        msg->struct_size < sizeof(*msg) ||
        msg->reply == 0 ||
        msg->reply->struct_size < sizeof(*msg->reply)) {
        return;
    }

    if (msg->abi_major != LUMINKIT_ABI_MAJOR) {
        msg->reply->result = LUMINKIT_ERR_ABI_MISMATCH;
        return;
    }
    if (!luminkit_core_is_active()) {
        msg->reply->result = LUMINKIT_ERR_STATE;
        return;
    }

    svc = luminkit_core_service();
    gen = luminkit_core_generation();

    switch (msg->op) {
    case LUMINKIT_CMD_QUERY_CAPS:
        rc = svc->query_caps(gen, (struct luminkit_capabilities_v1 *)msg->out_data);
        break;
    case LUMINKIT_CMD_WIDGET_REG:
        rc = svc->widget_register(gen, (const struct luminkit_widget_desc_v1 *)msg->in_data);
        break;
    case LUMINKIT_CMD_WIDGET_UNREG:
        rc = svc->widget_unregister(gen, msg->handle_id);
        break;
    case LUMINKIT_CMD_NOTIFY_POST:
        rc = svc->notify_post(gen, (const struct luminkit_notification_req_v1 *)msg->in_data);
        break;
    case LUMINKIT_CMD_ISLAND_PUBLISH:
        rc = svc->island_publish(gen, (const struct luminkit_island_desc_v1 *)msg->in_data);
        break;
    case LUMINKIT_CMD_ISLAND_DISMISS:
        rc = svc->island_dismiss(gen, msg->handle_id);
        break;
    case LUMINKIT_CMD_TILE_REG:
        rc = svc->tile_register(gen, (const struct luminkit_tile_desc_v1 *)msg->in_data);
        break;
    case LUMINKIT_CMD_TILE_SET_STATE:
        rc = svc->tile_set_state(gen, msg->handle_id, msg->arg_u32);
        break;
    case LUMINKIT_CMD_TILE_UNREG:
        rc = svc->tile_unregister(gen, msg->handle_id);
        break;
    case LUMINKIT_CMD_UNREG_OWNER:
        rc = svc->unregister_owner(gen, (const char *)msg->in_data);
        break;
    case LUMINKIT_CMD_WIDGET_UPDATE:
        rc = svc->widget_update(gen, msg->handle_id,
                                (const struct luminkit_widget_update_v1 *)msg->in_data);
        break;
    case LUMINKIT_CMD_NOTIFY_CANCEL:
        rc = svc->notify_cancel(gen, msg->handle_id);
        break;
    case LUMINKIT_CMD_NOTIFY_QUERY_QUOTA:
        rc = svc->notify_query_quota(gen,
                                     (struct luminkit_notification_quota_v1 *)msg->out_data);
        break;
    case LUMINKIT_CMD_ISLAND_UPDATE:
        rc = svc->island_update(gen, msg->handle_id,
                                (const struct luminkit_island_update_v1 *)msg->in_data);
        break;
    case LUMINKIT_CMD_TILE_UPDATE:
        rc = svc->tile_update(gen, msg->handle_id,
                              (const struct luminkit_tile_update_v1 *)msg->in_data);
        break;
    case LUMINKIT_CMD_OPEN_PAGE: {
        const struct luminkit_page_req_v1 *preq =
            (const struct luminkit_page_req_v1 *)msg->in_data;
        if (preq == 0 || preq->struct_size < sizeof(*preq)) {
            rc = LUMINKIT_ERR_ARGUMENT;
        } else {
            rc = svc->open_page(gen, preq->app_id, preq->page_id);
        }
        break;
    }
    case LUMINKIT_CMD_WIDGET_SET_CANVAS:
        rc = svc->widget_set_canvas(
            gen, msg->handle_id,
            (const struct luminkit_widget_canvas_v1 *)msg->in_data);
        break;
    case LUMINKIT_CMD_WIDGET_PATCH_NODES:
        rc = svc->widget_patch_nodes(
            gen, msg->handle_id,
            (const struct luminkit_widget_patch_v1 *)msg->in_data);
        break;
    case LUMINKIT_CMD_WIDGET_METRICS:
        rc = svc->widget_query_metrics(
            gen, (struct luminkit_widget_metrics_v1 *)msg->out_data);
        break;
    case LUMINKIT_CMD_ISLAND_PUBLISH_EXT: {
        const struct luminkit_island_ext_req_v1 *ereq =
            (const struct luminkit_island_ext_req_v1 *)msg->in_data;
        if (ereq == 0 || ereq->struct_size < sizeof(*ereq)) {
            rc = LUMINKIT_ERR_ARGUMENT;
        } else {
            rc = svc->island_publish_ext(gen, ereq->desc, ereq->ext);
        }
        break;
    }
    case LUMINKIT_CMD_SCHED_UPSERT:
        rc = svc->sched_upsert(
            gen, (const struct luminkit_sched_job_v1 *)msg->in_data);
        break;
    case LUMINKIT_CMD_SCHED_CANCEL: {
        const struct luminkit_sched_cancel_req_v1 *creq =
            (const struct luminkit_sched_cancel_req_v1 *)msg->in_data;
        if (creq == 0 || creq->struct_size < sizeof(*creq)) {
            rc = LUMINKIT_ERR_ARGUMENT;
        } else {
            rc = svc->sched_cancel(gen, creq->owner_id, creq->job_key);
        }
        break;
    }
    case LUMINKIT_CMD_SCHED_CLEAR_OWNER:
        rc = svc->sched_clear_owner(gen, (const char *)msg->in_data);
        break;
    default:
        rc = LUMINKIT_ERR_ARGUMENT;
        break;
    }

    msg->reply->result = rc;
}

int32_t luminkit_bus_start(const struct canopus_context_v1 *ctx)
{
    s_bus_ready = 0;
    s_discover_sub = -1;
    s_cmd_sub = -1;

    if (!canopus_services_has(ctx, CANOPUS_SVC_BUS, 1) ||
        ctx->bus == 0 || ctx->bus->subscribe == 0 ||
        ctx->bus->unsubscribe == 0 || ctx->bus->publish == 0) {
        return LUMINKIT_ERR_UNSUPPORTED;
    }

    s_discover_sub = ctx->bus->subscribe(ctx, LUMINKIT_BUS_TOPIC_DISCOVER,
                                         on_discover, 0);
    if (s_discover_sub < 0) return s_discover_sub;

    s_cmd_sub = ctx->bus->subscribe(ctx, LUMINKIT_BUS_TOPIC_CMD, on_cmd, 0);
    if (s_cmd_sub < 0) {
        (void)ctx->bus->unsubscribe(ctx, s_discover_sub);
        s_discover_sub = -1;
        return s_cmd_sub;
    }

    s_bus_ready = 1;
    return LUMINKIT_OK;
}

void luminkit_bus_announce_ready(const struct canopus_context_v1 *ctx)
{
    struct luminkit_ready_event_v1 ready_evt;

    if (!s_bus_ready || !luminkit_core_is_active()) return;
    if (!canopus_services_has(ctx, CANOPUS_SVC_BUS, 1) ||
        ctx->bus == 0 || ctx->bus->publish == 0) {
        return;
    }

    ready_evt.magic = LUMINKIT_MAGIC_READY;
    ready_evt.struct_size = sizeof(ready_evt);
    ready_evt.abi_major = LUMINKIT_ABI_MAJOR;
    ready_evt.abi_minor = LUMINKIT_ABI_MINOR;
    ready_evt.generation = luminkit_core_generation();
    ready_evt.service = luminkit_core_service();
    (void)ctx->bus->publish(ctx, LUMINKIT_BUS_TOPIC_READY,
                            &ready_evt, sizeof(ready_evt));
}

void luminkit_bus_stop(const struct canopus_context_v1 *ctx)
{
    struct luminkit_stop_event_v1 stop_evt;

    if (s_bus_ready &&
        canopus_services_has(ctx, CANOPUS_SVC_BUS, 1) &&
        ctx->bus != 0 && ctx->bus->publish != 0) {
        stop_evt.magic = LUMINKIT_MAGIC_STOP;
        stop_evt.struct_size = sizeof(stop_evt);
        stop_evt.generation = luminkit_core_generation();
        (void)ctx->bus->publish(ctx, LUMINKIT_BUS_TOPIC_STOPPING,
                                &stop_evt, sizeof(stop_evt));
    }

    if (canopus_services_has(ctx, CANOPUS_SVC_BUS, 1) &&
        ctx->bus != 0 && ctx->bus->unsubscribe != 0) {
        if (s_cmd_sub >= 0) (void)ctx->bus->unsubscribe(ctx, s_cmd_sub);
        if (s_discover_sub >= 0) (void)ctx->bus->unsubscribe(ctx, s_discover_sub);
    }

    s_cmd_sub = -1;
    s_discover_sub = -1;
    s_bus_ready = 0;
}

int luminkit_bus_is_ready(void)
{
    return s_bus_ready;
}
