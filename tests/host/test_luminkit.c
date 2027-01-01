/*
 * test_luminkit.c — Comprehensive host C unit & integration test suite.
 *
 * Compiles with ASan/UBSan on host Clang/GCC against Canopus's real
 * sdk/c headers and runtime/diagnostics/canopus_status_writer.c.
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "canopus_abi.h"
#include "canopus_services.h"
#include "canopus_ui.h"
#include "luminkit_abi.h"
#include "luminkit_bus.h"
#include "luminkit_client.h"
#include "luminkit_config.h"
#include "luminkit_core.h"
#include "luminkit_focus_backend.h"
#include "luminkit_ipc_mailbox.h"
#include "luminkit_manager_ui.h"
#include "luminkit_quickapp.h"
#include "luminkit_target.h"
#include "luminkit_widget_dsl.h"
#include "luminkit_widget_draw.h"
#include "luminkit_widget_layout.h"
#include "luminkit_widget_presets.h"

extern void luminkit_host_set_target_adapter(const struct luminkit_target_adapter *a);
extern const struct canopus_module_descriptor_v1 *luminkit_host_descriptor(void);

/* -------------------------------------------------------------------------- */
/* Fake Canopus Supervisor Services (Bus, KV, Notify, UI, QuickApp, FS)       */
/* -------------------------------------------------------------------------- */

struct fake_bus_sub {
    int used;
    char topic[32];
    canopus_bus_callback_t cb;
    void *user_data;
};

struct fake_kv_entry {
    int used;
    char key[32];
    int val;
};

static struct {
    struct fake_bus_sub subs[16];
    int bus_dispatching;
    struct fake_kv_entry kv[32];
    int notify_posts;
    int notify_icon_posts;
    int notify_return_code;
    int notify_icon_return_code;
    char last_notify_title[64];
    char last_notify_body[256];
    char last_notify_icon[128];
    int last_notify_vibrate;
    struct canopus_ui_entry_v1 ui_entry;
    int ui_entry_set;
    int ui_tree_commits;
    struct canopus_ui_snapshot_v1 last_snapshot;
    uint32_t last_page_key;
    int launcher_register_calls;
    int quickapp_register_calls;
    int native_notify_revokes;
    char probe_buf[2048];
    uint32_t probe_len;
} F;

static void fake_reset(void)
{
    memset(&F, 0, sizeof(F));
}

static int32_t fake_bus_subscribe(const struct canopus_context_v1 *ctx,
                                  const char *topic,
                                  canopus_bus_callback_t cb,
                                  void *user_data)
{
    int i;
    (void)ctx;
    if (F.bus_dispatching) return CANOPUS_SVC_ERR_BUSY;
    if (!topic || !cb || strlen(topic) == 0 || strlen(topic) >= 32) {
        return CANOPUS_SVC_ERR_ARGUMENT;
    }
    for (i = 0; i < 16; i++) {
        if (!F.subs[i].used) {
            F.subs[i].used = 1;
            strncpy(F.subs[i].topic, topic, 31);
            F.subs[i].topic[31] = '\0';
            F.subs[i].cb = cb;
            F.subs[i].user_data = user_data;
            return i;
        }
    }
    return CANOPUS_SVC_ERR_NOMEM;
}

static int32_t fake_bus_unsubscribe(const struct canopus_context_v1 *ctx, int32_t id)
{
    (void)ctx;
    if (id < 0 || id >= 16 || !F.subs[id].used) return CANOPUS_SVC_ERR_ARGUMENT;
    memset(&F.subs[id], 0, sizeof(F.subs[id]));
    return 0;
}

static int32_t fake_bus_publish(const struct canopus_context_v1 *ctx,
                                const char *topic,
                                const void *payload,
                                uint32_t len)
{
    int i;
    int32_t dispatched = 0;
    if (F.bus_dispatching) return CANOPUS_SVC_ERR_BUSY;
    if (!topic || strlen(topic) == 0 || strlen(topic) >= 32) {
        return CANOPUS_SVC_ERR_ARGUMENT;
    }
    F.bus_dispatching = 1;
    for (i = 0; i < 16; i++) {
        if (F.subs[i].used &&
            (strcmp(F.subs[i].topic, "*") == 0 || strcmp(F.subs[i].topic, topic) == 0)) {
            F.subs[i].cb(ctx, topic, payload, len, F.subs[i].user_data);
            dispatched++;
        }
    }
    F.bus_dispatching = 0;
    return dispatched;
}

static int fake_kv_get_bool(const struct canopus_context_v1 *ctx, const char *key, int def)
{
    int i;
    (void)ctx;
    for (i = 0; i < 32; i++) {
        if (F.kv[i].used && strcmp(F.kv[i].key, key) == 0) return F.kv[i].val;
    }
    return def;
}

static int32_t fake_kv_set_bool(const struct canopus_context_v1 *ctx, const char *key, int val)
{
    int i, free_idx = -1;
    (void)ctx;
    for (i = 0; i < 32; i++) {
        if (F.kv[i].used && strcmp(F.kv[i].key, key) == 0) {
            F.kv[i].val = val ? 1 : 0;
            return 0;
        }
        if (!F.kv[i].used && free_idx < 0) free_idx = i;
    }
    if (free_idx < 0) return CANOPUS_SVC_ERR_NOMEM;
    F.kv[free_idx].used = 1;
    strncpy(F.kv[free_idx].key, key, 31);
    F.kv[free_idx].key[31] = '\0';
    F.kv[free_idx].val = val ? 1 : 0;
    return 0;
}

static int32_t fake_notify_post(const struct canopus_context_v1 *ctx,
                                const char *title,
                                const char *body)
{
    (void)ctx;
    F.notify_posts++;
    strncpy(F.last_notify_title, title ? title : "", sizeof(F.last_notify_title) - 1);
    strncpy(F.last_notify_body, body ? body : "", sizeof(F.last_notify_body) - 1);
    F.last_notify_icon[0] = '\0';
    F.last_notify_vibrate = 0;
    return F.notify_return_code;
}

static int32_t fake_notify_post_with_icon(const struct canopus_context_v1 *ctx,
                                          const char *title,
                                          const char *body,
                                          const char *icon_path,
                                          int vibrate)
{
    (void)ctx;
    F.notify_icon_posts++;
    strncpy(F.last_notify_title, title ? title : "", sizeof(F.last_notify_title) - 1);
    strncpy(F.last_notify_body, body ? body : "", sizeof(F.last_notify_body) - 1);
    strncpy(F.last_notify_icon, icon_path ? icon_path : "", sizeof(F.last_notify_icon) - 1);
    F.last_notify_vibrate = vibrate;
    return F.notify_icon_return_code != 0 ? F.notify_icon_return_code : F.notify_return_code;
}

static int32_t fake_fs_open(const struct canopus_context_v1 *ctx, const char *path, uint32_t flags)
{
    (void)ctx;
    (void)path;
    (void)flags;
    return 1;
}

static int32_t fake_fs_write(const struct canopus_context_v1 *ctx, int32_t fd, const void *buf, uint32_t size)
{
    uint32_t copy = size;
    (void)ctx;
    (void)fd;
    if (F.probe_len + copy >= sizeof(F.probe_buf)) {
        copy = (uint32_t)(sizeof(F.probe_buf) - 1 - F.probe_len);
    }
    memcpy(F.probe_buf + F.probe_len, buf, copy);
    F.probe_len += copy;
    F.probe_buf[F.probe_len] = '\0';
    return (int32_t)copy;
}

static int32_t fake_fs_close(const struct canopus_context_v1 *ctx, int32_t fd)
{
    (void)ctx;
    (void)fd;
    return 0;
}

static int32_t real_ui_backend_apply(void *cookie,
                                     const struct canopus_ui_snapshot_v1 *snapshot)
{
    (void)cookie;
    assert(snapshot != NULL);
    assert(snapshot->node_count > 0u && snapshot->node_count <= CANOPUS_UI_MAX_NODES);
    assert(snapshot->string_used <= CANOPUS_UI_STRING_CAPACITY);
    assert(snapshot->nodes[0].type == CANOPUS_UI_NODE_NAVIGATION_PAGE);
    F.ui_tree_commits++;
    F.last_snapshot = *snapshot;
    F.last_page_key = snapshot->nodes[0].key;
    return CANOPUS_UI_OK;
}

static const struct canopus_ui_backend_v1 s_real_ui_backend = {
    sizeof(struct canopus_ui_backend_v1),
    CANOPUS_UI_ABI_MAJOR,
    CANOPUS_UI_ABI_MINOR,
    0u,
    real_ui_backend_apply,
    0,
};

struct ui_event_bridge {
    const struct canopus_context_v1 *ctx;
    struct canopus_ui_context_v1 *ui;
};

static int32_t bridge_ui_event(void *cookie, const struct canopus_ui_event_v1 *event)
{
    struct ui_event_bridge *b = (struct ui_event_bridge *)cookie;
    assert(F.ui_entry_set && F.ui_entry.on_event != NULL);
    return F.ui_entry.on_event(b->ctx, b->ui, event, F.ui_entry.user_data);
}

static int32_t fake_ui_set_entry(const struct canopus_context_v1 *ctx,
                                 const struct canopus_ui_entry_v1 *entry)
{
    (void)ctx;
    if (entry == 0) {
        F.ui_entry_set = 0;
        memset(&F.ui_entry, 0, sizeof(F.ui_entry));
    } else {
        assert(entry->struct_size == sizeof(*entry));
        assert(entry->on_open != NULL);
        if (entry->label != NULL) {
            assert(strlen(entry->label) < CANOPUS_UI_ENTRY_LABEL_MAX);
        }
        F.ui_entry_set = 1;
        F.ui_entry = *entry;
    }
    return CANOPUS_UI_OK;
}

static int32_t fake_launcher_register_app(const struct canopus_context_v1 *ctx,
                                          const struct canopus_app_entry_v1 *entry)
{
    (void)ctx; (void)entry;
    F.launcher_register_calls++;
    return 1;
}

static int32_t fake_quickapp_register_feature(const struct canopus_context_v1 *ctx,
                                              const void *desc)
{
    (void)ctx; (void)desc;
    F.quickapp_register_calls++;
    return 0;
}

static struct canopus_services_v1 s_services;
static struct canopus_bus_obj s_bus_obj;
static struct canopus_kv_obj s_kv_obj;
static struct canopus_notify_obj s_notify_obj;
static struct canopus_fs_obj s_fs_obj;
static struct canopus_ui_obj s_ui_obj;
static struct canopus_launcher_obj s_launcher_obj;
static struct canopus_quickapp_obj s_quickapp_obj;

static struct canopus_context_v1 make_ctx(const char *target_id, int with_quickapp)
{
    struct canopus_context_v1 ctx;
    memset(&ctx, 0, sizeof(ctx));
    memset(&s_services, 0, sizeof(s_services));
    memset(&s_bus_obj, 0, sizeof(s_bus_obj));
    memset(&s_kv_obj, 0, sizeof(s_kv_obj));
    memset(&s_notify_obj, 0, sizeof(s_notify_obj));
    memset(&s_fs_obj, 0, sizeof(s_fs_obj));
    memset(&s_ui_obj, 0, sizeof(s_ui_obj));
    memset(&s_launcher_obj, 0, sizeof(s_launcher_obj));
    memset(&s_quickapp_obj, 0, sizeof(s_quickapp_obj));

    s_services.struct_size = sizeof(s_services);
    s_services.group_version[CANOPUS_SVC_BUS] = 1;
    s_services.group_version[CANOPUS_SVC_KV] = 1;
    s_services.group_version[CANOPUS_SVC_NOTIFY] = 1;
    s_services.group_version[CANOPUS_SVC_FS] = 1;
    s_services.group_version[CANOPUS_SVC_LAUNCHER] = 1;
    s_services.group_version[CANOPUS_SVC_QUICKAPP] = with_quickapp ? 1 : 0;

    s_bus_obj.publish = fake_bus_publish;
    s_bus_obj.subscribe = fake_bus_subscribe;
    s_bus_obj.unsubscribe = fake_bus_unsubscribe;

    s_kv_obj.get_bool = fake_kv_get_bool;
    s_kv_obj.set_bool = fake_kv_set_bool;

    s_notify_obj.post = fake_notify_post;
    s_notify_obj.post_with_icon = fake_notify_post_with_icon;

    s_fs_obj.open = fake_fs_open;
    s_fs_obj.write = fake_fs_write;
    s_fs_obj.close = fake_fs_close;

    s_ui_obj.capabilities = canopus_ui_context_capabilities;
    s_ui_obj.tree_begin = canopus_ui_tree_begin;
    s_ui_obj.tree_commit = canopus_ui_tree_commit;
    s_ui_obj.tree_abort = canopus_ui_tree_abort;
    s_ui_obj.end = canopus_ui_end;
    s_ui_obj.navigation_page = canopus_ui_navigation_page;
    s_ui_obj.section = canopus_ui_section;
    s_ui_obj.text = canopus_ui_text;
    s_ui_obj.status_row = canopus_ui_status_row;
    s_ui_obj.button = canopus_ui_button;
    s_ui_obj.action_row = canopus_ui_action_row;
    s_ui_obj.switch_row = canopus_ui_switch_row;
    s_ui_obj.set_entry = fake_ui_set_entry;

    s_launcher_obj.register_app = fake_launcher_register_app;
    s_quickapp_obj.register_feature = fake_quickapp_register_feature;

    ctx.struct_size = sizeof(ctx);
    ctx.abi = (CANOPUS_ABI_MAJOR << 16) | CANOPUS_ABI_MINOR;
    ctx.services = &s_services;
    ctx.target_id = target_id;
    ctx.module_id = "luminkit";
    ctx.bus = &s_bus_obj;
    ctx.kv = &s_kv_obj;
    ctx.notify = &s_notify_obj;
    ctx.fs = &s_fs_obj;
    ctx.ui = &s_ui_obj;
    ctx.launcher = &s_launcher_obj;
    ctx.quickapp = with_quickapp ? &s_quickapp_obj : 0;
    return ctx;
}

/* -------------------------------------------------------------------------- */
/* Tests                                                                      */
/* -------------------------------------------------------------------------- */

static int s_ready_event_seen = 0;
static int s_stop_event_seen = 0;
static struct luminkit_client s_async_client;

static void consumer_on_ready(const struct canopus_context_v1 *ctx,
                              const char *topic,
                              const void *payload,
                              uint32_t len,
                              void *user_data)
{
    struct luminkit_capabilities_v1 caps;
    (void)ctx; (void)topic; (void)user_data;
    s_ready_event_seen++;
    assert(luminkit_client_bind_ready_event(payload, len, &s_async_client) == LUMINKIT_OK);
    memset(&caps, 0, sizeof(caps));
    caps.struct_size = sizeof(caps);
    /* Direct vtable call inside ready callback must succeed without bus reentrancy
     * AND must already see LUMINKIT_CAP_BUS_DISCOVERY set! */
    assert(luminkit_query_caps(&s_async_client, &caps) == LUMINKIT_OK);
    assert(caps.abi_major == LUMINKIT_ABI_MAJOR);
    assert((caps.supported_mask & LUMINKIT_CAP_BUS_DISCOVERY) != 0u);
    /* Recursive bus publish inside callback must fail with BUSY. */
    assert(ctx->bus->publish(ctx, LUMINKIT_BUS_TOPIC_DISCOVER, &caps, sizeof(caps)) == CANOPUS_SVC_ERR_BUSY);
}

static void consumer_on_stop(const struct canopus_context_v1 *ctx,
                             const char *topic,
                             const void *payload,
                             uint32_t len,
                             void *user_data)
{
    const struct luminkit_stop_event_v1 *evt = (const struct luminkit_stop_event_v1 *)payload;
    (void)ctx; (void)topic; (void)user_data;
    assert(len == sizeof(*evt));
    assert(evt->magic == LUMINKIT_MAGIC_STOP);
    s_stop_event_seen++;
}

static void test_lifecycle_and_target_guard(void)
{
    struct canopus_context_v1 ctx = make_ctx("wrong-target", 0);
    fake_reset();
    luminkit_core_reset_for_test();
    luminkit_host_set_target_adapter(0);

    /* Fail closed on target mismatch */
    assert(luminkit_core_prepare(&ctx, luminkit_target_get()) == LUMINKIT_ERR_STATE);
    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_ERR_STATE);

    /* Correct target succeeds; double activation fails closed */
    ctx = make_ctx("host-test", 0);
    assert(luminkit_core_prepare(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_ERR_STATE);
    assert(luminkit_core_is_active());
    assert(luminkit_core_generation() == 1u);

    /* Never calls launcher->register_app */
    assert(luminkit_manager_ui_register(&ctx) == LUMINKIT_OK);
    assert(F.launcher_register_calls == 0);
    assert(F.ui_entry_set == 1);

    /* Deactivate bumps generation and invalidates old handles */
    assert(luminkit_core_deactivate(&ctx) == LUMINKIT_OK);
    assert(!luminkit_core_is_active());
    assert(luminkit_core_generation() == 2u);

    struct luminkit_capabilities_v1 caps;
    memset(&caps, 0, sizeof(caps));
    caps.struct_size = sizeof(caps);
    assert(luminkit_core_service()->query_caps(1u, &caps) == LUMINKIT_ERR_STATE);
}

static void test_bus_discovery_and_cmd(void)
{
    struct canopus_context_v1 ctx = make_ctx("host-test", 1);
    struct luminkit_client client;
    struct luminkit_capabilities_v1 caps;
    struct luminkit_discover_reply_v1 bad_reply;
    struct luminkit_discover_req_v1 bad_req;
    struct luminkit_cmd_reply_v1 cmd_reply;
    struct luminkit_cmd_msg_v1 cmd_msg;

    fake_reset();
    luminkit_core_reset_for_test();
    s_ready_event_seen = 0;
    s_stop_event_seen = 0;
    luminkit_client_reset(&s_async_client);

    /* Consumer subscribes BEFORE LuminKit activates */
    assert(ctx.bus->subscribe(&ctx, LUMINKIT_BUS_TOPIC_READY, consumer_on_ready, 0) >= 0);
    assert(ctx.bus->subscribe(&ctx, LUMINKIT_BUS_TOPIC_STOPPING, consumer_on_stop, 0) >= 0);

    /* Discovery before LuminKit is active returns NOTFOUND */
    assert(luminkit_client_discover(&ctx, &client) == LUMINKIT_ERR_NOTFOUND);

    /* Activate via real module.c descriptor so ordering between bus_start,
     * quickapp_start, core_set_bridge_state, manager_ui, and bus_announce_ready
     * is genuinely verified! */
    const struct canopus_module_descriptor_v1 *desc = luminkit_host_descriptor();
    assert(desc->flags == 0u);
    assert(desc->prepare(&ctx) == LUMINKIT_OK);
    assert(desc->activate(&ctx) == LUMINKIT_OK);
    assert(s_ready_event_seen == 1);
    assert(luminkit_client_is_bound(&s_async_client));
    assert(F.launcher_register_calls == 0);

    /* Synchronous discovery after activation */
    assert(luminkit_client_discover(&ctx, &client) == LUMINKIT_OK);
    assert(luminkit_client_is_bound(&client));
    assert(client.generation == luminkit_core_generation());

    /* ABI major mismatch fails closed */
    memset(&bad_reply, 0, sizeof(bad_reply));
    bad_reply.struct_size = sizeof(bad_reply);
    bad_req.magic = LUMINKIT_MAGIC_DISCOVER;
    bad_req.struct_size = sizeof(bad_req);
    bad_req.abi_major = 99u;
    bad_req.abi_minor = 0u;
    bad_req.reply = &bad_reply;
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_DISCOVER, &bad_req, sizeof(bad_req)) == 1);
    assert(bad_reply.status == LUMINKIT_ERR_ABI_MISMATCH);
    assert(bad_reply.service == 0);

    /* Command envelope dispatch via luminkit/cmd */
    memset(&caps, 0, sizeof(caps));
    caps.struct_size = sizeof(caps);
    memset(&cmd_reply, 0, sizeof(cmd_reply));
    cmd_reply.struct_size = sizeof(cmd_reply);
    memset(&cmd_msg, 0, sizeof(cmd_msg));
    cmd_msg.magic = LUMINKIT_MAGIC_CMD;
    cmd_msg.struct_size = sizeof(cmd_msg);
    cmd_msg.abi_major = LUMINKIT_ABI_MAJOR;
    cmd_msg.abi_minor = LUMINKIT_ABI_MINOR;
    cmd_msg.op = LUMINKIT_CMD_QUERY_CAPS;
    cmd_msg.out_data = &caps;
    cmd_msg.reply = &cmd_reply;
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg)) == 1);
    assert(cmd_reply.result == LUMINKIT_OK);
    assert(strcmp(caps.target_id, "host-test") == 0);
    assert((caps.supported_mask & LUMINKIT_CAP_BUS_DISCOVERY) != 0u);

    /* Exercise ABI 1.1 extended command envelope ops: widget/island/tile update,
     * notify cancel & quota query. */
    struct luminkit_widget_desc_v1 wdesc;
    struct luminkit_widget_update_v1 wupd;
    struct luminkit_notification_req_v1 nreq;
    struct luminkit_notification_quota_v1 nquota;
    struct luminkit_island_desc_v1 idesc;
    struct luminkit_island_update_v1 iupd;
    struct luminkit_tile_desc_v1 tdesc;
    struct luminkit_tile_update_v1 tupd;

    memset(&wdesc, 0, sizeof(wdesc));
    wdesc.struct_size = sizeof(wdesc);
    wdesc.owner_id = "cmd_mod";
    wdesc.widget_key = "cw1";
    wdesc.title = "CmdW";
    wdesc.size_class = LUMINKIT_WIDGET_SIZE_COMPACT;
    wdesc.layout_kind = LUMINKIT_WIDGET_LAYOUT_CARD;
    wdesc.flags = LUMINKIT_WIDGET_FLAG_DRY_RUN;
    cmd_msg.op = LUMINKIT_CMD_WIDGET_REG;
    cmd_msg.in_data = &wdesc;
    cmd_msg.out_data = 0;
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg)) == 1);
    int32_t cwid = cmd_reply.result;
    assert(cwid > 0);

    memset(&wupd, 0, sizeof(wupd));
    wupd.struct_size = sizeof(wupd);
    wupd.title = "CmdW2";
    cmd_msg.op = LUMINKIT_CMD_WIDGET_UPDATE;
    cmd_msg.handle_id = cwid;
    cmd_msg.in_data = &wupd;
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg)) == 1);
    assert(cmd_reply.result == LUMINKIT_OK);

    memset(&nreq, 0, sizeof(nreq));
    nreq.struct_size = sizeof(nreq);
    nreq.owner_id = "cmd_mod";
    nreq.title = "CmdN";
    nreq.body = "Body";
    nreq.flags = LUMINKIT_NOTIFY_FLAG_DRY_RUN;
    cmd_msg.op = LUMINKIT_CMD_NOTIFY_POST;
    cmd_msg.in_data = &nreq;
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg)) == 1);
    int32_t cnid = cmd_reply.result;
    assert(cnid > 0);

    memset(&nquota, 0, sizeof(nquota));
    nquota.struct_size = sizeof(nquota);
    cmd_msg.op = LUMINKIT_CMD_NOTIFY_QUERY_QUOTA;
    cmd_msg.in_data = 0;
    cmd_msg.out_data = &nquota;
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg)) == 1);
    assert(cmd_reply.result == LUMINKIT_OK && nquota.active_tracked == 1u);

    cmd_msg.op = LUMINKIT_CMD_NOTIFY_CANCEL;
    cmd_msg.handle_id = cnid;
    cmd_msg.out_data = 0;
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg)) == 1);
    assert(cmd_reply.result == LUMINKIT_OK);

    memset(&idesc, 0, sizeof(idesc));
    idesc.struct_size = sizeof(idesc);
    idesc.owner_id = "cmd_mod";
    idesc.island_key = "ci1";
    idesc.title = "CmdI";
    idesc.template_kind = LUMINKIT_ISLAND_TPL_PILL;
    idesc.flags = LUMINKIT_ISLAND_FLAG_DRY_RUN;
    cmd_msg.op = LUMINKIT_CMD_ISLAND_PUBLISH;
    cmd_msg.in_data = &idesc;
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg)) == 1);
    int32_t ciid = cmd_reply.result;
    assert(ciid > 0);

    memset(&iupd, 0, sizeof(iupd));
    iupd.struct_size = sizeof(iupd);
    iupd.title = "CmdI2";
    cmd_msg.op = LUMINKIT_CMD_ISLAND_UPDATE;
    cmd_msg.handle_id = ciid;
    cmd_msg.in_data = &iupd;
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg)) == 1);
    assert(cmd_reply.result == LUMINKIT_OK);

    memset(&tdesc, 0, sizeof(tdesc));
    tdesc.struct_size = sizeof(tdesc);
    tdesc.owner_id = "cmd_mod";
    tdesc.tile_key = "ct1";
    tdesc.label = "CmdT";
    tdesc.tile_kind = LUMINKIT_TILE_KIND_ACTION;
    tdesc.flags = LUMINKIT_TILE_FLAG_DRY_RUN;
    cmd_msg.op = LUMINKIT_CMD_TILE_REG;
    cmd_msg.in_data = &tdesc;
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg)) == 1);
    int32_t ctid = cmd_reply.result;
    assert(ctid > 0);

    memset(&tupd, 0, sizeof(tupd));
    tupd.struct_size = sizeof(tupd);
    tupd.label = "CmdT2";
    tupd.has_state = 1u;
    tupd.state = LUMINKIT_TILE_STATE_ACTIVE;
    cmd_msg.op = LUMINKIT_CMD_TILE_UPDATE;
    cmd_msg.handle_id = ctid;
    cmd_msg.in_data = &tupd;
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg)) == 1);
    assert(cmd_reply.result == LUMINKIT_OK);

    /* Teardown via real module.c descriptor publishes stopping event and invalidates stale client */
    assert(desc->deactivate(&ctx) == LUMINKIT_OK);
    assert(s_stop_event_seen == 1);
    assert(luminkit_query_caps(&client, &caps) == LUMINKIT_ERR_STATE);
}

static void test_four_domains_and_edge_cases(void)
{
    struct canopus_context_v1 ctx = make_ctx("host-test", 0);
    struct luminkit_client client;
    struct luminkit_config cfg;
    struct luminkit_widget_desc_v1 wdesc;
    struct luminkit_widget_update_v1 wupd;
    struct luminkit_notification_req_v1 nreq;
    struct luminkit_notification_quota_v1 nquota;
    struct luminkit_island_desc_v1 idesc;
    struct luminkit_island_update_v1 iupd;
    struct luminkit_tile_desc_v1 tdesc;
    struct luminkit_tile_update_v1 tupd;
    int32_t ids[LUMINKIT_MAX_WIDGETS];
    char keybuf[24];
    uint32_t i;

    fake_reset();
    luminkit_core_reset_for_test();
    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    assert(luminkit_bus_start(&ctx) == LUMINKIT_OK);
    assert(luminkit_client_discover(&ctx, &client) == LUMINKIT_OK);

    /* --- 1. Widget domain --- */
    memset(&wdesc, 0, sizeof(wdesc));
    wdesc.struct_size = sizeof(wdesc);
    wdesc.owner_id = "mod_a";
    wdesc.widget_key = "w1";
    wdesc.title = "Weather";
    wdesc.size_class = LUMINKIT_WIDGET_SIZE_MEDIUM;
    wdesc.layout_kind = LUMINKIT_WIDGET_LAYOUT_CARD;

    /* Non-dry-run hits stub and fails closed without leaking a slot */
    assert(luminkit_widget_register(&client, &wdesc) == LUMINKIT_ERR_NOT_IMPLEMENTED);

    /* Invalid inputs rejected */
    wdesc.flags = LUMINKIT_WIDGET_FLAG_DRY_RUN;
    wdesc.size_class = 99u;
    assert(luminkit_widget_register(&client, &wdesc) == LUMINKIT_ERR_ARGUMENT);
    wdesc.size_class = LUMINKIT_WIDGET_SIZE_MEDIUM;
    wdesc.payload = 0;
    wdesc.payload_len = 10u;
    assert(luminkit_widget_register(&client, &wdesc) == LUMINKIT_ERR_ARGUMENT);
    wdesc.payload_len = 0u;

    /* Dry-run register, duplicate rejection, update, capacity bound */
    ids[0] = luminkit_widget_register(&client, &wdesc);
    assert(ids[0] > 0);
    assert(luminkit_widget_register(&client, &wdesc) == LUMINKIT_ERR_EXIST);

    memset(&wupd, 0, sizeof(wupd));
    wupd.struct_size = sizeof(wupd);
    wupd.title = "";
    assert(luminkit_widget_update(&client, ids[0], &wupd) == LUMINKIT_ERR_ARGUMENT);
    wupd.title = "Weather 24C";
    assert(luminkit_widget_update(&client, ids[0], &wupd) == LUMINKIT_OK);
    assert(luminkit_widget_update(&client, 99999, &wupd) == LUMINKIT_ERR_NOTFOUND);

    for (i = 1u; i < LUMINKIT_MAX_WIDGETS; i++) {
        snprintf(keybuf, sizeof(keybuf), "w_%u", i);
        wdesc.widget_key = keybuf;
        ids[i] = luminkit_widget_register(&client, &wdesc);
        assert(ids[i] > 0);
    }
    wdesc.widget_key = "overflow";
    assert(luminkit_widget_register(&client, &wdesc) == LUMINKIT_ERR_NOMEM);

    /* Disable widget gate -> blocks registration & update */
    luminkit_core_get_config(&cfg);
    cfg.widget_enabled = 0u;
    assert(luminkit_core_update_config(&cfg) == LUMINKIT_OK);
    assert(luminkit_widget_update(&client, ids[0], &wupd) == LUMINKIT_ERR_DISABLED);
    cfg.widget_enabled = 1u;
    assert(luminkit_core_update_config(&cfg) == LUMINKIT_OK);

    /* --- 2. Notification domain (Canopus baseline + tag replacement) --- */
    memset(&nreq, 0, sizeof(nreq));
    nreq.struct_size = sizeof(nreq);
    nreq.owner_id = "mod_a";
    nreq.tag = "sync";
    nreq.title = "Sync";
    nreq.body = "Completed";
    nreq.priority = LUMINKIT_NOTIFY_PRIORITY_DEFAULT;
    nreq.flags = LUMINKIT_NOTIFY_FLAG_REPLACE_TAG;

    int32_t n1 = luminkit_notify_post(&client, &nreq);
    assert(n1 > 0);
    assert(F.notify_posts == 1);
    assert(strcmp(F.last_notify_title, "Sync") == 0);

    /* Post with icon + vibrate; CANOPUS_NOTIFY_HAPTIC_SKIPPED (1) counts as success */
    F.notify_return_code = CANOPUS_NOTIFY_HAPTIC_SKIPPED;
    nreq.icon_path = "/data/canopus/m.mod_a/icon.bin";
    nreq.flags = LUMINKIT_NOTIFY_FLAG_VIBRATE | LUMINKIT_NOTIFY_FLAG_REPLACE_TAG;
    int32_t n2 = luminkit_notify_post(&client, &nreq);
    assert(n2 == n1); /* Replaced same tag slot! */
    assert(F.notify_icon_posts == 1);
    assert(F.last_notify_vibrate == 1);

    /* Fallback: post_with_icon error falls back gracefully to ctx->notify->post */
    {
        int32_t saved_posts = F.notify_posts;
        int32_t saved_icon_posts = F.notify_icon_posts;
        F.notify_icon_return_code = -2;
        F.notify_return_code = 0;
        nreq.icon_path = "/data/missing/icon.bin";
        nreq.flags = LUMINKIT_NOTIFY_FLAG_VIBRATE | LUMINKIT_NOTIFY_FLAG_REPLACE_TAG;
        assert(luminkit_notify_post(&client, &nreq) == n1);
        assert(F.notify_icon_posts == saved_icon_posts + 1);
        assert(F.notify_posts == saved_posts + 1);
        F.notify_icon_return_code = 0;
    }
    F.notify_return_code = 0;

    memset(&nquota, 0, sizeof(nquota));
    nquota.struct_size = sizeof(nquota);
    assert(luminkit_notify_query_quota(&client, &nquota) == LUMINKIT_OK);
    assert(nquota.posted_total == 3u);
    assert(nquota.active_tracked == 1u);
    /* Non-dry-run cancel hits stub */
    assert(luminkit_notify_cancel(&client, n1) == LUMINKIT_ERR_NOT_IMPLEMENTED);

    /* Baseline notifications > LUMINKIT_MAX_NOTIFS must FIFO-evict instead of permanently
     * returning LUMINKIT_ERR_NOMEM. */
    nreq.tag = 0;
    nreq.icon_path = 0;
    nreq.flags = 0u;
    for (i = 0u; i < LUMINKIT_MAX_NOTIFS + 8u; i++) {
        assert(luminkit_notify_post(&client, &nreq) > 0);
    }
    assert(luminkit_notify_query_quota(&client, &nquota) == LUMINKIT_OK);
    assert(nquota.active_tracked == LUMINKIT_MAX_NOTIFS);
    assert(nquota.posted_total == 3u + LUMINKIT_MAX_NOTIFS + 8u);

    /* Clear owner notifications and verify strictly bounded dry-run notification table */
    assert(luminkit_unregister_owner(&client, "mod_a") == (int32_t)(LUMINKIT_MAX_WIDGETS + LUMINKIT_MAX_NOTIFS));
    nreq.flags = LUMINKIT_NOTIFY_FLAG_DRY_RUN;
    for (i = 0u; i < LUMINKIT_MAX_NOTIFS; i++) {
        assert(luminkit_notify_post(&client, &nreq) > 0);
    }
    assert(luminkit_notify_post(&client, &nreq) == LUMINKIT_ERR_NOMEM);
    assert(luminkit_unregister_owner(&client, "mod_a") == (int32_t)LUMINKIT_MAX_NOTIFS);

    /* Re-register one widget and one baseline notification for mod_a cleanup test below */
    wdesc.widget_key = "w_keep";
    assert(luminkit_widget_register(&client, &wdesc) > 0);
    nreq.flags = 0u;
    assert(luminkit_notify_post(&client, &nreq) > 0);

    /* --- 3. Super Island domain --- */
    memset(&idesc, 0, sizeof(idesc));
    idesc.struct_size = sizeof(idesc);
    idesc.owner_id = "mod_a";
    idesc.island_key = "ride";
    idesc.title = "Taxi";
    idesc.short_text = "3m";
    idesc.template_kind = LUMINKIT_ISLAND_TPL_PROGRESS;
    idesc.progress_permille = 1001u; /* invalid > 1000 */
    idesc.flags = LUMINKIT_ISLAND_FLAG_DRY_RUN;
    assert(luminkit_island_publish(&client, &idesc) == LUMINKIT_ERR_ARGUMENT);

    idesc.progress_permille = 400u;
    idesc.flags = 0u;
    assert(luminkit_island_publish(&client, &idesc) == LUMINKIT_ERR_NOT_IMPLEMENTED);

    idesc.flags = LUMINKIT_ISLAND_FLAG_DRY_RUN;
    int32_t iid = luminkit_island_publish(&client, &idesc);
    assert(iid > 0);
    memset(&iupd, 0, sizeof(iupd));
    iupd.struct_size = sizeof(iupd);
    iupd.title = "";
    assert(luminkit_island_update(&client, iid, &iupd) == LUMINKIT_ERR_ARGUMENT);
    iupd.title = 0;
    iupd.progress_permille = 800u;
    iupd.update_mask = LUMINKIT_ISLAND_UPD_PROGRESS;
    assert(luminkit_island_update(&client, iid, &iupd) == LUMINKIT_OK);

    /* --- 4. Quick Tile domain --- */
    memset(&tdesc, 0, sizeof(tdesc));
    tdesc.struct_size = sizeof(tdesc);
    tdesc.owner_id = "mod_b";
    tdesc.tile_key = "dnd_custom";
    tdesc.label = "Focus";
    tdesc.tile_kind = LUMINKIT_TILE_KIND_TOGGLE;
    tdesc.initial_state = LUMINKIT_TILE_STATE_INACTIVE;
    assert(luminkit_tile_register(&client, &tdesc) == LUMINKIT_ERR_NOT_IMPLEMENTED);

    tdesc.flags = LUMINKIT_TILE_FLAG_DRY_RUN;
    int32_t tid = luminkit_tile_register(&client, &tdesc);
    assert(tid > 0);
    assert(luminkit_tile_set_state(&client, tid, 99u) == LUMINKIT_ERR_ARGUMENT);
    assert(luminkit_tile_set_state(&client, tid, LUMINKIT_TILE_STATE_ACTIVE) == LUMINKIT_OK);
    memset(&tupd, 0, sizeof(tupd));
    tupd.struct_size = sizeof(tupd);
    tupd.label = "";
    assert(luminkit_tile_update(&client, tid, &tupd) == LUMINKIT_ERR_ARGUMENT);
    tupd.label = "Focus On";
    tupd.has_state = 1u;
    tupd.state = LUMINKIT_TILE_STATE_BUSY;
    assert(luminkit_tile_update(&client, tid, &tupd) == LUMINKIT_OK);

    /* Bulk cleanup removes only mod_a resources and keeps mod_b's tile */
    int32_t removed = luminkit_unregister_owner(&client, "mod_a");
    assert(removed == 3); /* 1 widget + 1 island + 1 notif */
    assert(luminkit_tile_set_state(&client, tid, LUMINKIT_TILE_STATE_INACTIVE) == LUMINKIT_OK);
    assert(luminkit_tile_unregister(&client, tid) == LUMINKIT_OK);

    luminkit_bus_stop(&ctx);
    assert(luminkit_core_deactivate(&ctx) == LUMINKIT_OK);
}

static int32_t fake_native_notify_dispatch(const struct canopus_context_v1 *ctx,
                                           int32_t notify_id,
                                           const struct luminkit_notification_req_v1 *req)
{
    (void)ctx; (void)notify_id; (void)req;
    return LUMINKIT_OK;
}

static int32_t fake_native_notify_revoke(const struct canopus_context_v1 *ctx,
                                         int32_t notify_id)
{
    (void)ctx; (void)notify_id;
    F.native_notify_revokes++;
    return LUMINKIT_OK;
}

static void test_runtime_probing_and_native_notify_cleanup(void)
{
    struct canopus_context_v1 ctx = make_ctx("host-test", 0);
    struct luminkit_capabilities_v1 caps;
    struct luminkit_notification_req_v1 nreq;
    struct luminkit_client client;

    /* 1. Headless ctx->notify == NULL must honestly downgrade notify_backend to UNSUPPORTED */
    fake_reset();
    luminkit_core_reset_for_test();
    luminkit_host_set_target_adapter(0);
    s_services.group_version[CANOPUS_SVC_NOTIFY] = 0;
    ctx.notify = 0;
    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    assert(luminkit_bus_start(&ctx) == LUMINKIT_OK);
    luminkit_core_set_bridge_state(1u, 0u, LUMINKIT_BACKEND_UNSUPPORTED);
    assert(luminkit_client_discover(&ctx, &client) == LUMINKIT_OK);
    memset(&caps, 0, sizeof(caps));
    caps.struct_size = sizeof(caps);
    assert(luminkit_query_caps(&client, &caps) == LUMINKIT_OK);
    assert(caps.notify_backend == LUMINKIT_BACKEND_UNSUPPORTED);
    assert((caps.supported_mask & LUMINKIT_CAP_NOTIFICATION) == 0u);
    luminkit_bus_stop(&ctx);
    assert(luminkit_core_deactivate(&ctx) == LUMINKIT_OK);

    /* 2. Native revocable notify backend must call notify_revoke on unregister_owner and deactivate */
    struct luminkit_target_adapter native_adapter = *luminkit_target_get();
    native_adapter.info.notify_backend = LUMINKIT_BACKEND_NATIVE;
    native_adapter.ops.notify_dispatch = fake_native_notify_dispatch;
    native_adapter.ops.notify_revoke = fake_native_notify_revoke;

    ctx = make_ctx("host-test", 0);
    fake_reset();
    luminkit_core_reset_for_test();
    luminkit_host_set_target_adapter(&native_adapter);
    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    assert(luminkit_bus_start(&ctx) == LUMINKIT_OK);
    assert(luminkit_client_discover(&ctx, &client) == LUMINKIT_OK);

    memset(&nreq, 0, sizeof(nreq));
    nreq.struct_size = sizeof(nreq);
    nreq.owner_id = "mod_x";
    nreq.title = "Native";
    nreq.body = "Revocable";
    assert(luminkit_notify_post(&client, &nreq) > 0);
    nreq.owner_id = "mod_y";
    assert(luminkit_notify_post(&client, &nreq) > 0);
    assert(luminkit_unregister_owner(&client, "mod_x") == 1);
    assert(F.native_notify_revokes == 1);
    luminkit_bus_stop(&ctx);
    assert(luminkit_core_deactivate(&ctx) == LUMINKIT_OK);
    assert(F.native_notify_revokes == 2);
    luminkit_host_set_target_adapter(0);
}

static void test_manager_ui_kv_and_status_record(void)
{
    struct canopus_context_v1 ctx = make_ctx("host-test", 1);
    struct canopus_ui_context_v1 ui_ctx;
    struct ui_event_bridge bridge;
    struct canopus_ui_event_v1 evt;
    struct luminkit_config cfg;
    struct luminkit_quickapp_status qa;
    struct canopus_status_writer_v1 writer;
    uint8_t status_buf[CANOPUS_STATUS_RECORD_MAX];
    const struct canopus_module_descriptor_v1 *desc = luminkit_host_descriptor();

    fake_reset();
    luminkit_core_reset_for_test();
    luminkit_host_set_target_adapter(0);
    assert(desc->prepare(&ctx) == LUMINKIT_OK);
    assert(desc->activate(&ctx) == LUMINKIT_OK);
    luminkit_quickapp_get_status(&qa);
    assert(qa.svc_present == 1u);

    /* Real Canopus UI runtime context backed by our verifying snapshot backend */
    bridge.ctx = &ctx;
    bridge.ui = &ui_ctx;
    assert(canopus_ui_context_init(&ui_ctx, &s_real_ui_backend, 0,
                                   bridge_ui_event, &bridge) == CANOPUS_UI_OK);

    assert(F.ui_entry_set == 1);
    assert(F.launcher_register_calls == 0);

    assert(F.ui_entry.on_open(&ctx, &ui_ctx, F.ui_entry.user_data) == CANOPUS_UI_OK);
    assert(F.ui_tree_commits == 1);
    assert(F.last_page_key == 1u); /* ROUTE_MAIN page key */

    /* Toggle Widgets OFF (key=21, event_id=1) and Probe ON (key=26, event_id=6) via REAL dispatcher */
    memset(&evt, 0, sizeof(evt));
    evt.struct_size = sizeof(evt);
    evt.generation = ui_ctx.committed.generation;
    evt.key = 21u;
    evt.event_id = 1u;
    evt.type = CANOPUS_UI_EVENT_VALUE_CHANGED;
    assert(canopus_ui_dispatch_event(&ui_ctx, &evt) == CANOPUS_UI_OK);

    evt.generation = ui_ctx.committed.generation;
    evt.key = 26u;
    evt.event_id = 6u;
    assert(canopus_ui_dispatch_event(&ui_ctx, &evt) == CANOPUS_UI_OK);

    /* Navigate to Details (key=27, event_id=7) -> root page key MUST change to 2u! */
    evt.generation = ui_ctx.committed.generation;
    evt.key = 27u;
    evt.event_id = 7u;
    evt.type = CANOPUS_UI_EVENT_ACTIVATE;
    assert(canopus_ui_dispatch_event(&ui_ctx, &evt) == CANOPUS_UI_OK);
    assert(F.last_page_key == 2u); /* ROUTE_DETAILS distinct page key! */

    /* on_back pops to Main (returns 0, page key returns to 1u), second on_back closes (returns 1) */
    assert(F.ui_entry.on_back(&ctx, &ui_ctx, F.ui_entry.user_data) == 0);
    assert(F.last_page_key == 1u);
    assert(F.ui_entry.on_back(&ctx, &ui_ctx, F.ui_entry.user_data) == 1);
    F.ui_entry.on_close(&ctx, F.ui_entry.user_data);
    assert(strstr(F.probe_buf, "ui_close") != NULL);

    /* Verify LMK1 status record via real descriptor.query */
    assert(canopus_status_writer_init(&writer, status_buf, sizeof(status_buf)) == 0);
    assert(desc->query(&writer) == 0);
    assert(canopus_status_writer_publish(&writer) == 0);
    assert(writer.used == 40u);
    assert(status_buf[0] == 'L' && status_buf[1] == 'M' &&
           status_buf[2] == 'K' && status_buf[3] == '1');

    /* Reactivate and confirm KV config persisted (widget=0, probe=1) */
    assert(desc->deactivate(&ctx) == LUMINKIT_OK);
    assert(desc->activate(&ctx) == LUMINKIT_OK);
    luminkit_core_get_config(&cfg);
    assert(cfg.widget_enabled == 0u);
    assert(cfg.probe_log_enabled == 1u);
    assert(desc->deactivate(&ctx) == LUMINKIT_OK);
}

static struct {
    int attach_calls;
    int refresh_calls;
    int state_sync_calls;
    int detach_calls;
    int open_page_calls;
    uint32_t last_state;
    uint32_t last_app_id;
    uint32_t last_page_id;
    int click_cb_calls;
    int long_press_cb_calls;
    uint32_t cb_seen_state;
} T;

static int32_t mock_tile_attach(const struct canopus_context_v1 *ctx,
                                int32_t tile_id,
                                const struct luminkit_tile_desc_v1 *desc)
{
    (void)ctx; (void)tile_id; (void)desc;
    T.attach_calls++;
    T.last_state = desc->initial_state;
    return LUMINKIT_OK;
}

static int32_t mock_tile_refresh(const struct canopus_context_v1 *ctx,
                                 int32_t tile_id,
                                 const struct luminkit_tile_update_v1 *upd)
{
    (void)ctx; (void)tile_id;
    T.refresh_calls++;
    if (upd->has_state) T.last_state = upd->state;
    return LUMINKIT_OK;
}

static int32_t mock_tile_state_sync(const struct canopus_context_v1 *ctx,
                                    int32_t tile_id,
                                    uint32_t new_state)
{
    (void)ctx; (void)tile_id;
    T.state_sync_calls++;
    T.last_state = new_state;
    return LUMINKIT_OK;
}

static int32_t mock_tile_detach(const struct canopus_context_v1 *ctx,
                                int32_t tile_id)
{
    (void)ctx; (void)tile_id;
    T.detach_calls++;
    return LUMINKIT_OK;
}

static int32_t mock_open_page(const struct canopus_context_v1 *ctx,
                              uint32_t app_id,
                              uint32_t page_id)
{
    (void)ctx;
    T.open_page_calls++;
    T.last_app_id = app_id;
    T.last_page_id = page_id;
    return LUMINKIT_OK;
}

static void on_test_tile_click(int32_t tile_id, uint32_t state, void *ud)
{
    struct luminkit_client *client = (struct luminkit_client *)ud;
    T.click_cb_calls++;
    T.cb_seen_state = state;
    assert(luminkit_tile_set_state(client, tile_id,
           state == LUMINKIT_TILE_STATE_ACTIVE ? LUMINKIT_TILE_STATE_INACTIVE
                                               : LUMINKIT_TILE_STATE_ACTIVE) == LUMINKIT_OK);
}

static void on_test_tile_long_press(int32_t tile_id, uint32_t state, void *ud)
{
    struct luminkit_client *client = (struct luminkit_client *)ud;
    (void)tile_id;
    T.long_press_cb_calls++;
    T.cb_seen_state = state;
    assert(luminkit_open_page(client, 0x001Au, 0u) == LUMINKIT_OK);
}

static void test_native_quick_tile_and_open_page(void)
{
    struct canopus_context_v1 ctx = make_ctx("host-test", 0);
    struct luminkit_target_adapter native_adapter;
    struct luminkit_client client;
    struct luminkit_tile_desc_v1 desc;
    struct luminkit_page_req_v1 preq;
    struct luminkit_cmd_reply_v1 creply;
    struct luminkit_cmd_msg_v1 cmsg;
    struct luminkit_config cfg;
    int32_t tid_cb, tid_auto, tid_dry;

    fake_reset();
    memset(&T, 0, sizeof(T));
    luminkit_core_reset_for_test();
    luminkit_host_set_target_adapter(0);

    native_adapter = *luminkit_target_get();
    native_adapter.info.tile_backend = LUMINKIT_BACKEND_NATIVE;
    native_adapter.ops.tile_attach = mock_tile_attach;
    native_adapter.ops.tile_refresh = mock_tile_refresh;
    native_adapter.ops.tile_state_sync = mock_tile_state_sync;
    native_adapter.ops.tile_detach = mock_tile_detach;
    native_adapter.ops.open_page = mock_open_page;
    luminkit_host_set_target_adapter(&native_adapter);

    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    assert(luminkit_bus_start(&ctx) == LUMINKIT_OK);
    assert(luminkit_client_discover(&ctx, &client) == LUMINKIT_OK);
    assert(luminkit_core_tile_enabled() == 1);

    /* 1. Native tile with click + long-press callbacks */
    memset(&desc, 0, sizeof(desc));
    desc.struct_size = sizeof(desc);
    desc.owner_id = "mod_tile";
    desc.tile_key = "toggle_cb";
    desc.label = "Toggle";
    desc.tile_kind = LUMINKIT_TILE_KIND_TOGGLE;
    desc.initial_state = LUMINKIT_TILE_STATE_INACTIVE;
    desc.flags = LUMINKIT_TILE_FLAG_LONG_PRESS;
    desc.on_click = on_test_tile_click;
    desc.on_long_press = on_test_tile_long_press;
    desc.user_data = &client;
    tid_cb = luminkit_tile_register(&client, &desc);
    assert(tid_cb > 0 && T.attach_calls == 1);

    assert(luminkit_core_dispatch_tile_click(tid_cb) == LUMINKIT_OK);
    assert(T.click_cb_calls == 1 && T.cb_seen_state == LUMINKIT_TILE_STATE_INACTIVE);
    assert(T.state_sync_calls == 1 && T.last_state == LUMINKIT_TILE_STATE_ACTIVE);

    assert(luminkit_core_dispatch_tile_long_press(tid_cb) == LUMINKIT_OK);
    assert(T.long_press_cb_calls == 1 && T.cb_seen_state == LUMINKIT_TILE_STATE_ACTIVE);
    assert(T.open_page_calls == 1 && T.last_app_id == 0x001Au && T.last_page_id == 0u);

    /* 2. Native toggle tile without callbacks auto-toggles on click, rejects long-press */
    desc.tile_key = "toggle_auto";
    desc.on_click = 0;
    desc.on_long_press = 0;
    desc.flags = 0u;
    tid_auto = luminkit_tile_register(&client, &desc);
    assert(tid_auto > 0);
    assert(luminkit_core_dispatch_tile_click(tid_auto) == LUMINKIT_OK);
    assert(T.last_state == LUMINKIT_TILE_STATE_ACTIVE);
    assert(luminkit_core_dispatch_tile_long_press(tid_auto) == LUMINKIT_ERR_UNSUPPORTED);

    /* Unavailable tile ignores click and long-press */
    assert(luminkit_tile_set_state(&client, tid_auto, LUMINKIT_TILE_STATE_UNAVAILABLE) == LUMINKIT_OK);
    assert(luminkit_core_dispatch_tile_click(tid_auto) == LUMINKIT_ERR_STATE);
    assert(luminkit_core_dispatch_tile_long_press(tid_auto) == LUMINKIT_ERR_STATE);

    /* Dry-run tiles are not dispatched as native clicks */
    desc.tile_key = "dry_only";
    desc.flags = LUMINKIT_TILE_FLAG_DRY_RUN;
    tid_dry = luminkit_tile_register(&client, &desc);
    assert(tid_dry > 0);
    assert(luminkit_core_dispatch_tile_click(tid_dry) == LUMINKIT_ERR_NOTFOUND);

    /* 3. open_page validation + LUMINKIT_CMD_OPEN_PAGE over bus */
    assert(luminkit_open_page(&client, 0u, 0u) == LUMINKIT_ERR_ARGUMENT);
    assert(luminkit_open_page(&client, 0x10000u, 0u) == LUMINKIT_ERR_ARGUMENT);
    memset(&preq, 0, sizeof(preq));
    preq.struct_size = sizeof(preq);
    preq.app_id = 0x00CAu;
    preq.page_id = 1u;
    memset(&creply, 0, sizeof(creply));
    creply.struct_size = sizeof(creply);
    memset(&cmsg, 0, sizeof(cmsg));
    cmsg.magic = LUMINKIT_MAGIC_CMD;
    cmsg.struct_size = sizeof(cmsg);
    cmsg.abi_major = LUMINKIT_ABI_MAJOR;
    cmsg.abi_minor = LUMINKIT_ABI_MINOR;
    cmsg.op = LUMINKIT_CMD_OPEN_PAGE;
    cmsg.in_data = &preq;
    cmsg.reply = &creply;
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_CMD, &cmsg, sizeof(cmsg)) >= 1);
    assert(creply.result == LUMINKIT_OK);
    assert(T.open_page_calls == 2 && T.last_app_id == 0x00CAu && T.last_page_id == 1u);

    /* 4. Disabling quick_tile gate rejects dispatch */
    luminkit_core_get_config(&cfg);
    cfg.tile_enabled = 0u;
    assert(luminkit_core_update_config(&cfg) == LUMINKIT_OK);
    assert(luminkit_core_tile_enabled() == 0);
    assert(luminkit_core_dispatch_tile_click(tid_cb) == LUMINKIT_ERR_DISABLED);
    assert(luminkit_core_dispatch_tile_long_press(tid_cb) == LUMINKIT_ERR_DISABLED);

    luminkit_bus_stop(&ctx);
    assert(luminkit_core_deactivate(&ctx) == LUMINKIT_OK);
    assert(T.detach_calls == 2); /* tid_cb + tid_auto; not tid_dry */
    luminkit_host_set_target_adapter(0);
}

static struct {
    int attach_calls;
    int refresh_calls;
    int detach_calls;
    int canvas_sync_struct_calls;
    int canvas_sync_visual_calls;
    int action_calls;
    uint32_t last_action_code;
    int32_t last_widget_id;
} W;

static int32_t mock_widget_attach(const struct canopus_context_v1 *ctx,
                                  int32_t widget_id,
                                  const struct luminkit_widget_desc_v1 *desc)
{
    (void)ctx;
    (void)desc;
    W.attach_calls++;
    W.last_widget_id = widget_id;
    return LUMINKIT_OK;
}

static int32_t mock_widget_refresh(const struct canopus_context_v1 *ctx,
                                   int32_t widget_id,
                                   const struct luminkit_widget_update_v1 *upd)
{
    (void)ctx;
    (void)upd;
    W.refresh_calls++;
    W.last_widget_id = widget_id;
    return LUMINKIT_OK;
}

static int32_t mock_widget_detach(const struct canopus_context_v1 *ctx,
                                  int32_t widget_id)
{
    (void)ctx;
    W.detach_calls++;
    W.last_widget_id = widget_id;
    return LUMINKIT_OK;
}

static int32_t mock_widget_canvas_sync(const struct canopus_context_v1 *ctx,
                                       int32_t widget_id,
                                       uint8_t structural_change)
{
    (void)ctx;
    W.last_widget_id = widget_id;
    if (structural_change) {
        W.canvas_sync_struct_calls++;
    } else {
        W.canvas_sync_visual_calls++;
    }
    return LUMINKIT_OK;
}

static void on_test_widget_action(int32_t widget_id,
                                  uint32_t action_code,
                                  void *user_data)
{
    const struct luminkit_client *client = (const struct luminkit_client *)user_data;
    struct luminkit_widget_update_v1 upd;
    W.action_calls++;
    W.last_action_code = action_code;
    if (action_code == LUMINKIT_WIDGET_ACTION_CLICK && client != 0) {
        memset(&upd, 0, sizeof(upd));
        upd.struct_size = sizeof(upd);
        upd.payload = "99";
        upd.payload_len = 2u;
        assert(luminkit_widget_update(client, widget_id, &upd) == LUMINKIT_OK);
    }
}

static void test_native_widget_dispatch(void)
{
    struct canopus_context_v1 ctx = make_ctx("host-test", 0);
    struct luminkit_target_adapter native_adapter;
    struct luminkit_client client;
    struct luminkit_widget_desc_v1 desc;
    struct luminkit_config cfg;
    int32_t wid_cb;
    int32_t wid_no_cb;
    int32_t wid_dry;

    fake_reset();
    memset(&W, 0, sizeof(W));
    luminkit_core_reset_for_test();
    luminkit_host_set_target_adapter(0);

    native_adapter = *luminkit_target_get();
    native_adapter.info.widget_backend = LUMINKIT_BACKEND_NATIVE;
    native_adapter.ops.widget_attach = mock_widget_attach;
    native_adapter.ops.widget_refresh = mock_widget_refresh;
    native_adapter.ops.widget_detach = mock_widget_detach;
    luminkit_host_set_target_adapter(&native_adapter);

    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    assert(luminkit_bus_start(&ctx) == LUMINKIT_OK);
    assert(luminkit_client_discover(&ctx, &client) == LUMINKIT_OK);
    assert(luminkit_core_widget_enabled() == 1);

    memset(&desc, 0, sizeof(desc));
    desc.struct_size = sizeof(desc);
    desc.owner_id = "mod_widget";
    desc.widget_key = "w_cb";
    desc.title = "Metric";
    desc.subtitle = "Live";
    desc.size_class = LUMINKIT_WIDGET_SIZE_MEDIUM;
    desc.layout_kind = LUMINKIT_WIDGET_LAYOUT_METRIC;
    desc.flags = LUMINKIT_WIDGET_FLAG_INTERACTIVE;
    desc.payload = "42";
    desc.payload_len = 2u;
    desc.on_action = on_test_widget_action;
    desc.user_data = &client;
    wid_cb = luminkit_widget_register(&client, &desc);
    assert(wid_cb > 0 && W.attach_calls == 1);

    assert(luminkit_core_dispatch_widget_action(wid_cb, LUMINKIT_WIDGET_ACTION_CLICK) == LUMINKIT_OK);
    assert(W.action_calls == 1 && W.last_action_code == LUMINKIT_WIDGET_ACTION_CLICK);
    assert(W.refresh_calls == 1);

    assert(luminkit_core_dispatch_widget_action(wid_cb, LUMINKIT_WIDGET_ACTION_LONG_PRESS) == LUMINKIT_OK);
    assert(W.action_calls == 2 && W.last_action_code == LUMINKIT_WIDGET_ACTION_LONG_PRESS);

    /* Widget without on_action rejects action dispatch */
    desc.widget_key = "w_no_cb";
    desc.on_action = 0;
    desc.flags = 0u;
    wid_no_cb = luminkit_widget_register(&client, &desc);
    assert(wid_no_cb > 0);
    assert(luminkit_core_dispatch_widget_action(wid_no_cb, LUMINKIT_WIDGET_ACTION_CLICK) == LUMINKIT_ERR_UNSUPPORTED);

    /* Dry-run widget is not dispatched as native */
    desc.widget_key = "w_dry";
    desc.flags = LUMINKIT_WIDGET_FLAG_DRY_RUN;
    desc.on_action = on_test_widget_action;
    wid_dry = luminkit_widget_register(&client, &desc);
    assert(wid_dry > 0);
    assert(luminkit_core_dispatch_widget_action(wid_dry, LUMINKIT_WIDGET_ACTION_CLICK) == LUMINKIT_ERR_NOTFOUND);

    /* Disabling widget gate rejects dispatch */
    luminkit_core_get_config(&cfg);
    cfg.widget_enabled = 0u;
    assert(luminkit_core_update_config(&cfg) == LUMINKIT_OK);
    assert(luminkit_core_widget_enabled() == 0);
    assert(luminkit_core_dispatch_widget_action(wid_cb, LUMINKIT_WIDGET_ACTION_CLICK) == LUMINKIT_ERR_DISABLED);

    assert(luminkit_unregister_owner(&client, "mod_widget") == 3);
    assert(W.detach_calls == 2); /* wid_cb + wid_no_cb; not wid_dry */

    luminkit_bus_stop(&ctx);
    assert(luminkit_core_deactivate(&ctx) == LUMINKIT_OK);
    luminkit_host_set_target_adapter(0);
}

static void test_widget_layout_solver(void)
{
    struct luminkit_widget_canvas_v1 canvas;
    struct luminkit_widget_node_v1 nodes[LUMINKIT_WIDGET_MAX_NODES];
    struct luminkit_resolved_canvas resolved;
    int32_t row_idx;
    int32_t grid_idx;
    int32_t i0, i1, i2, i3, abs_idx;

    /* 1. Nested COLUMN root + ROW + GRID + ABSOLUTE anchors */
    luminkit_canvas_init(&canvas, nodes, LUMINKIT_WCOORD_PCT(100), 220);
    luminkit_canvas_set_padding(&canvas, 10u, 10u, 10u, 10u);
    luminkit_canvas_set_layout(&canvas, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_START, 10u, 0u, 0u);

    row_idx = luminkit_canvas_add_box(&canvas, -1, 1u, LUMINKIT_WCOORD_AUTO, 40, 0u, 0u, 0u);
    luminkit_node_set_box_layout(&canvas, row_idx, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 10u, 0u, 0u);
    i0 = luminkit_canvas_add_button(&canvas, (int8_t)row_idx, 2u, "L", LUMINKIT_WCOORD_AUTO, 30, 0u, 0u, 0u, 0u, 10u);
    i1 = luminkit_canvas_add_button(&canvas, (int8_t)row_idx, 3u, "R", 60, 30, 0u, 0u, 0u, 0u, 11u);

    grid_idx = luminkit_canvas_add_box(&canvas, -1, 4u, LUMINKIT_WCOORD_AUTO, 100, 0u, 0u, 0u);
    luminkit_node_set_box_layout(&canvas, grid_idx, LUMINKIT_WLAYOUT_GRID, LUMINKIT_WCROSS_START, 10u, 8u, 2u);
    i2 = luminkit_canvas_add_box(&canvas, (int8_t)grid_idx, 5u, LUMINKIT_WCOORD_AUTO, 30, 0u, 0u, 0u);
    i3 = luminkit_canvas_add_box(&canvas, (int8_t)grid_idx, 6u, LUMINKIT_WCOORD_AUTO, 40, 0u, 0u, 0u);

    assert(luminkit_widget_canvas_validate(&canvas) == LUMINKIT_OK);
    luminkit_widget_layout_solve(&canvas, nodes, canvas.node_count, 200, 140, &resolved);
    assert(resolved.card_w == 200 && resolved.card_h == 220);
    /* inner_w = 180; ROW children: fixed=60, gap=10 -> auto_w = 180 - 60 - 10 = 110 */
    assert(resolved.nodes[row_idx].x == 10 && resolved.nodes[row_idx].y == 10 && resolved.nodes[row_idx].w == 180);
    assert(resolved.nodes[i0].x == 0 && resolved.nodes[i0].y == 5 && resolved.nodes[i0].w == 110 && resolved.nodes[i0].h == 30);
    assert(resolved.nodes[i1].x == 120 && resolved.nodes[i1].y == 5 && resolved.nodes[i1].w == 60 && resolved.nodes[i1].h == 30);
    /* GRID: cell_w = (180 - 10) / 2 = 85 */
    assert(resolved.nodes[grid_idx].x == 10 && resolved.nodes[grid_idx].y == 60);
    assert(resolved.nodes[i2].x == 0 && resolved.nodes[i2].y == 0 && resolved.nodes[i2].w == 85 && resolved.nodes[i2].h == 30);
    assert(resolved.nodes[i3].x == 95 && resolved.nodes[i3].y == 0 && resolved.nodes[i3].w == 85 && resolved.nodes[i3].h == 40);

    /* 2. ABSOLUTE bottom-right anchor */
    luminkit_canvas_init(&canvas, nodes, 300, 120);
    luminkit_canvas_set_padding(&canvas, 10u, 10u, 10u, 10u);
    abs_idx = luminkit_canvas_add_box(&canvas, -1, 1u, 40, 20, 0u, 0u, 0u);
    luminkit_node_set_pos(&canvas, abs_idx, LUMINKIT_WALIGN_BOTTOM_RIGHT, -5, -4);
    luminkit_widget_layout_solve(&canvas, nodes, canvas.node_count, 326, 140, &resolved);
    assert(resolved.nodes[abs_idx].x == (10 + (280 - 40) - 5));
    assert(resolved.nodes[abs_idx].y == (10 + (100 - 20) - 4));

    /* 3. Deck inline 2-column packing */
    {
        const int32_t cw[3] = {150, 150, 326};
        const int32_t ch[3] = {100, 110, 120};
        const uint8_t inl[3] = {1u, 1u, 0u};
        const uint8_t mgn[3] = {0u, 16u, 0u};
        int32_t px[3], py[3], tot = 0;
        luminkit_widget_deck_pack(cw, ch, inl, mgn, 3u, 326, 12, px, py, &tot);
        assert(px[0] == 0 && py[0] == 0);
        assert(px[1] == 162 && py[1] == 0);
        assert(px[2] == 0 && py[2] == 126); /* row_h=110 + max(gap=12, margin=16)=126 */
        assert(tot == 258);
    }
}

static void test_widget_canvas_api_and_patch(void)
{
    struct canopus_context_v1 ctx = make_ctx("host-test", 0);
    struct luminkit_target_adapter native_adapter;
    struct luminkit_client client;
    struct luminkit_widget_metrics_v1 metrics;
    struct luminkit_widget_desc_v1 desc;
    struct luminkit_widget_canvas_v1 canvas;
    struct luminkit_widget_node_v1 nodes[LUMINKIT_WIDGET_MAX_NODES];
    struct luminkit_widget_patch_v1 patch;
    struct luminkit_widget_node_patch_v1 pnodes[3];
    const struct luminkit_widget_canvas_v1 *stored_c;
    const struct luminkit_widget_node_v1 *stored_n = 0;
    uint32_t stored_cnt = 0u;
    int32_t wid1, wid2;
    struct luminkit_cmd_msg_v1 cmsg;
    struct luminkit_cmd_reply_v1 creply;

    fake_reset();
    memset(&W, 0, sizeof(W));
    luminkit_core_reset_for_test();
    luminkit_host_set_target_adapter(0);

    native_adapter = *luminkit_target_get();
    native_adapter.info.widget_backend = LUMINKIT_BACKEND_NATIVE;
    native_adapter.info.screen_width = 212u;
    native_adapter.info.screen_height = 520u;
    native_adapter.info.widget_deck_width = 212u;
    native_adapter.info.widget_default_radius = 28u;
    native_adapter.info.widget_metric_flags = LUMINKIT_WMETRIC_FLAG_PAGE_PER_WIDGET;
    native_adapter.ops.widget_attach = mock_widget_attach;
    native_adapter.ops.widget_refresh = mock_widget_refresh;
    native_adapter.ops.widget_detach = mock_widget_detach;
    native_adapter.ops.widget_canvas_sync = mock_widget_canvas_sync;
    luminkit_host_set_target_adapter(&native_adapter);

    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    assert(luminkit_bus_start(&ctx) == LUMINKIT_OK);
    assert(luminkit_client_discover(&ctx, &client) == LUMINKIT_OK);

    /* Metrics query via client & via bus cmd op 19 */
    memset(&metrics, 0, sizeof(metrics));
    metrics.struct_size = sizeof(metrics);
    assert(luminkit_widget_query_metrics(&client, &metrics) == LUMINKIT_OK);
    assert(metrics.screen_width == 212u && metrics.deck_width == 212u &&
           metrics.flags == LUMINKIT_WMETRIC_FLAG_PAGE_PER_WIDGET &&
           metrics.max_nodes_per_widget == LUMINKIT_WIDGET_MAX_NODES &&
           metrics.node_pool_free == LUMINKIT_WIDGET_NODE_POOL_MAX);

    /* Inline canvas registration via desc.payload */
    luminkit_canvas_init(&canvas, nodes, LUMINKIT_WCOORD_AUTO, 148);
    (void)luminkit_canvas_add_label(&canvas, -1, 10u, "Init", 0x00FFFFFFu, 0u, 1u);
    (void)luminkit_canvas_add_bar(&canvas, -1, 20u, LUMINKIT_WCOORD_AUTO, 14, 0, 100, 35, 0x00222222u, 0x0018B87Au, 7u);
    (void)luminkit_canvas_add_button(&canvas, -1, 30u, "Go", 80, 36, 0x00277AF7u, 0x00FFFFFFu, 0u, 16u, 10u);

    memset(&desc, 0, sizeof(desc));
    desc.struct_size = sizeof(desc);
    desc.owner_id = "mod_canvas";
    desc.widget_key = "c1";
    desc.title = "Custom1";
    desc.size_class = LUMINKIT_WIDGET_SIZE_MEDIUM;
    desc.layout_kind = LUMINKIT_WIDGET_LAYOUT_CUSTOM;
    desc.flags = LUMINKIT_WIDGET_FLAG_INTERACTIVE;
    desc.payload = &canvas;
    desc.payload_len = (uint32_t)sizeof(canvas);
    desc.on_action = on_test_widget_action;
    desc.user_data = &client;
    wid1 = luminkit_widget_register(&client, &desc);
    assert(wid1 > 0);
    assert(luminkit_widget_query_metrics(&client, &metrics) == LUMINKIT_OK);
    assert(metrics.node_pool_free == LUMINKIT_WIDGET_NODE_POOL_MAX - 3u);

    /* Second widget using widget_set_canvas() */
    desc.widget_key = "c2";
    desc.payload = "plain";
    desc.payload_len = 5u;
    wid2 = luminkit_widget_register(&client, &desc);
    assert(wid2 > 0);
    assert(luminkit_widget_set_canvas(&client, wid2, &canvas) == LUMINKIT_OK);
    assert(W.canvas_sync_struct_calls == 1);
    assert(luminkit_widget_query_metrics(&client, &metrics) == LUMINKIT_OK);
    assert(metrics.node_pool_free == LUMINKIT_WIDGET_NODE_POOL_MAX - 6u);

    /* Targeted patch */
    luminkit_patch_init(&patch, pnodes);
    (void)luminkit_patch_add_text(&patch, 10u, "Patched");
    (void)luminkit_patch_add_bar(&patch, 20u, 85);
    (void)luminkit_patch_add_hidden(&patch, 30u, 1u);
    assert(luminkit_widget_patch_nodes(&client, wid1, &patch) == LUMINKIT_OK);
    assert(W.canvas_sync_visual_calls == 1);

    stored_c = luminkit_core_widget_get_canvas(wid1, &stored_n, &stored_cnt);
    assert(stored_c != 0 && stored_cnt == 3u && stored_n != 0);
    assert(strcmp(stored_n[0].text, "Patched") == 0);
    assert(stored_n[1].value_cur == 85);
    assert((stored_n[2].flags & LUMINKIT_WNODE_FLAG_HIDDEN) != 0u);

    /* Custom per-node action code passes straight through dispatch */
    assert(luminkit_core_dispatch_widget_action(wid1, 10u) == LUMINKIT_OK);
    assert(W.last_action_code == 10u);

    /* Validation rejections: bad parent cycle / non-BOX parent / unknown node_id */
    {
        struct luminkit_widget_node_v1 bad_nodes[2];
        struct luminkit_widget_canvas_v1 bad_c;
        luminkit_canvas_init(&bad_c, bad_nodes, 200, 100);
        (void)luminkit_canvas_add_label(&bad_c, -1, 1u, "not_a_box", 0u, 0u, 0u);
        (void)luminkit_canvas_add_label(&bad_c, 0, 2u, "bad_parent", 0u, 0u, 0u);
        assert(luminkit_widget_set_canvas(&client, wid1, &bad_c) == LUMINKIT_ERR_ARGUMENT);

        luminkit_patch_init(&patch, pnodes);
        (void)luminkit_patch_add_text(&patch, 999u, "missing");
        assert(luminkit_widget_patch_nodes(&client, wid1, &patch) == LUMINKIT_ERR_NOTFOUND);
    }

    /* Bus LUMINKIT_CMD_WIDGET_PATCH_NODES op 18 & pool compaction on unregister(wid1) */
    luminkit_patch_init(&patch, pnodes);
    (void)luminkit_patch_add_bar(&patch, 20u, 95);
    memset(&creply, 0, sizeof(creply));
    creply.struct_size = sizeof(creply);
    memset(&cmsg, 0, sizeof(cmsg));
    cmsg.magic = LUMINKIT_MAGIC_CMD;
    cmsg.struct_size = sizeof(cmsg);
    cmsg.abi_major = LUMINKIT_ABI_MAJOR;
    cmsg.abi_minor = LUMINKIT_ABI_MINOR;
    cmsg.op = LUMINKIT_CMD_WIDGET_PATCH_NODES;
    cmsg.handle_id = wid2;
    cmsg.in_data = &patch;
    cmsg.reply = &creply;
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_CMD, &cmsg, sizeof(cmsg)) >= 1);
    assert(creply.result == LUMINKIT_OK);

    assert(luminkit_widget_unregister(&client, wid1) == LUMINKIT_OK);
    assert(luminkit_widget_query_metrics(&client, &metrics) == LUMINKIT_OK);
    assert(metrics.node_pool_free == LUMINKIT_WIDGET_NODE_POOL_MAX - 3u);
    /* Verify wid2 survived pool compaction with bar=95 */
    stored_c = luminkit_core_widget_get_canvas(wid2, &stored_n, &stored_cnt);
    assert(stored_c != 0 && stored_cnt == 3u && stored_n[1].value_cur == 95);

    assert(luminkit_unregister_owner(&client, "mod_canvas") == 1);
    assert(luminkit_widget_query_metrics(&client, &metrics) == LUMINKIT_OK);
    assert(metrics.node_pool_free == LUMINKIT_WIDGET_NODE_POOL_MAX);

    luminkit_bus_stop(&ctx);
    assert(luminkit_core_deactivate(&ctx) == LUMINKIT_OK);
    luminkit_host_set_target_adapter(0);
}

static void test_widget_draw_rasterizer_and_presets(void)
{
    uint32_t px[120 * 80];
    struct luminkit_draw_cmd_v1 draws[LUMINKIT_WIDGET_MAX_DRAW_CMDS];
    struct luminkit_widget_node_v1 nodes[LUMINKIT_WIDGET_MAX_NODES];
    struct luminkit_widget_canvas_v1 cv;
    struct canopus_context_v1 ctx;
    struct luminkit_client client;
    struct luminkit_target_adapter native_adapter;
    struct luminkit_widget_desc_v1 desc;
    struct luminkit_widget_metrics_v1 metrics;
    int32_t wid;
    uint32_t i;
    int non_zero = 0;

    /* 1. Rasterize all 7 draw ops and confirm pixel output */
    memset(draws, 0, sizeof(draws));
    luminkit_canvas_init(&cv, nodes, 120, 80);
    luminkit_canvas_set_draw_storage(&cv, draws);
    {
        int32_t drw = luminkit_canvas_add_draw(&cv, -1, 1u, 120, 80);
        static const int16_t k_poly[8] = { 0, 800, 333, 300, 666, 600, 1000, 150 };
        static const int16_t k_bars[4] = { 300, 700, 900, 500 };
        assert(drw == 0);
        assert(luminkit_draw_add_grad_rect(&cv, drw, 0, 0, 120, 80, 12u, LUMINKIT_WGRAD_DIAG_TL_BR,
                                           0x00102030u, 255u, 0x00305070u, 255u) == 0);
        assert(luminkit_draw_add_radial_glow(&cv, drw, 60, 40, 28,
                                             0x00FF8800u, 220u, 0x00FF8800u, 0u, 0u) == 0);
        assert(luminkit_draw_add_line(&cv, drw, 10, 70, 110, 70, 2u, 0x00FFFFFFu, 0x0000FF00u, 4, 2, 0u) == 0);
        assert(luminkit_draw_add_polyline(&cv, drw, k_poly, 4u, 2u, 0x00FF3B5Cu, 0x00FFD43Bu,
                                         0x00FF2D55u, 80u,
                                         LUMINKIT_DRAW_FLAG_NORM_1000 | LUMINKIT_DRAW_FLAG_AREA_FILL |
                                         LUMINKIT_DRAW_FLAG_DOTS) == 0);
        assert(luminkit_draw_add_arc(&cv, drw, 25, 25, 16, 0, 240, 360, 4u,
                                     0x0028CD41u, 0x000A84FFu, 0x00222222u, 180u,
                                     LUMINKIT_DRAW_FLAG_ROUND_CAP) == 0);
        assert(luminkit_draw_add_bars(&cv, drw, 65, 10, 45, 50, k_bars, 4u, 2u, 2u,
                                     0x005E5CE6u, 0x0032ADE6u, LUMINKIT_DRAW_FLAG_STAGE_PALETTE) == 0);
        assert(luminkit_draw_add_circle(&cv, drw, 95, 65, 6, 0u, 0x00FFFFFFu, 255u, 0u) == 0);
        assert(luminkit_widget_canvas_validate(&cv) == LUMINKIT_OK);
    }

    luminkit_widget_draw_render(px, 120, 80, 120, draws, cv.draw_cmd_count);
    for (i = 0u; i < 120u * 80u; i++) {
        if ((px[i] >> 24) != 0u) non_zero++;
    }
    assert(non_zero > 5000);
    /* Circle center at (95, 65) should be opaque white */
    assert(px[65 * 120 + 95] == 0xFFFFFFFFu);

    /* 2. Validate & register all 25 presets at both p67 (326px deck) and q66 (212x520 full page) */
    fake_reset();
    memset(&W, 0, sizeof(W));
    luminkit_core_reset_for_test();
    luminkit_host_set_target_adapter(0);
    ctx = make_ctx("host-test", 0);
    native_adapter = *luminkit_target_get();
    native_adapter.info.widget_backend = LUMINKIT_BACKEND_NATIVE;
    native_adapter.info.screen_width = 336u;
    native_adapter.info.screen_height = 480u;
    native_adapter.info.widget_deck_width = 326u;
    native_adapter.info.widget_default_radius = 28u;
    native_adapter.ops.widget_attach = mock_widget_attach;
    native_adapter.ops.widget_refresh = mock_widget_refresh;
    native_adapter.ops.widget_detach = mock_widget_detach;
    native_adapter.ops.widget_canvas_sync = mock_widget_canvas_sync;
    luminkit_host_set_target_adapter(&native_adapter);

    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    assert(luminkit_bus_start(&ctx) == LUMINKIT_OK);
    assert(luminkit_client_discover(&ctx, &client) == LUMINKIT_OK);

    {
        static const uint16_t k_widths[2] = { 326u, 212u };
        uint32_t wi;
        for (wi = 0u; wi < 2u; wi++) {
            uint16_t dw = k_widths[wi];
            struct luminkit_resolved_canvas res;
            uint32_t p_idx;

            for (p_idx = 0u; p_idx < 25u; p_idx++) {
                const struct luminkit_draw_cmd_v1 *stored_d = 0;
                uint32_t stored_dc = 0u;
                switch (p_idx) {
                case 0:  luminkit_preset_activities(&cv, nodes, draws, dw, 0); break;
                case 1:  luminkit_preset_heartrate(&cv, nodes, draws, dw, 0); break;
                case 2:  luminkit_preset_sleep(&cv, nodes, draws, dw, 0); break;
                case 3:  luminkit_preset_spo2(&cv, nodes, draws, dw, 0); break;
                case 4:  luminkit_preset_stress(&cv, nodes, draws, dw, 0); break;
                case 5:  luminkit_preset_weather(&cv, nodes, draws, dw, 0); break;
                case 6:  luminkit_preset_breath(&cv, nodes, draws, dw, 0); break;
                case 7:  luminkit_preset_sport(&cv, nodes, draws, dw, 0); break;
                case 8:  luminkit_preset_sport_record(&cv, nodes, draws, dw, 0); break;
                case 9:  luminkit_preset_sport_course(&cv, nodes, draws, dw, 0); break;
                case 10: luminkit_preset_calendar(&cv, nodes, draws, dw, 0); break;
                case 11: luminkit_preset_alarm(&cv, nodes, draws, dw, 0); break;
                case 12: luminkit_preset_stopwatch(&cv, nodes, draws, dw, 0); break;
                case 13: luminkit_preset_timer(&cv, nodes, draws, dw, 0); break;
                case 14: luminkit_preset_worldclock(&cv, nodes, draws, dw, 0); break;
                case 15: luminkit_preset_music(&cv, nodes, draws, dw, 0); break;
                case 16: luminkit_preset_compass(&cv, nodes, draws, dw, 0); break;
                case 17: luminkit_preset_womenhealth(&cv, nodes, draws, dw, 0); break;
                case 18: luminkit_preset_per_calendar(&cv, nodes, draws, dw, 0); break;
                case 19: luminkit_preset_aivs(&cv, nodes, draws, dw, 0); break;
                case 20: luminkit_preset_alipay(&cv, nodes, draws, dw, 0); break;
                case 21: luminkit_preset_wxpay(&cv, nodes, draws, dw, 0); break;
                case 22: luminkit_preset_nfccard(&cv, nodes, draws, dw, 0); break;
                case 23: luminkit_preset_battery(&cv, nodes, draws, dw, 0); break;
                default: luminkit_preset_mijia(&cv, nodes, draws, dw, 0); break;
                }
                assert(luminkit_widget_canvas_validate(&cv) == LUMINKIT_OK);
                luminkit_widget_layout_solve(&cv, nodes, cv.node_count, dw,
                                             dw == 212u ? 520 : 130, &res);
                assert(res.card_w == (int32_t)dw);
                if (dw == 212u) assert(res.card_h == 520);

                memset(&desc, 0, sizeof(desc));
                desc.struct_size = sizeof(desc);
                desc.owner_id = "preset_test";
                desc.widget_key = "preset_item";
                desc.title = "Preset";
                desc.size_class = LUMINKIT_WIDGET_SIZE_MEDIUM;
                desc.layout_kind = LUMINKIT_WIDGET_LAYOUT_CUSTOM;
                desc.flags = LUMINKIT_WIDGET_FLAG_INTERACTIVE;
                desc.payload = &cv;
                desc.payload_len = (uint32_t)sizeof(cv);
                wid = luminkit_widget_register(&client, &desc);
                assert(wid > 0);
                stored_d = luminkit_core_widget_get_draw_cmds(wid, &stored_dc);
                assert(stored_dc == cv.draw_cmd_count);
                if (stored_dc > 0u) assert(stored_d != 0);
                assert(luminkit_widget_unregister(&client, wid) == LUMINKIT_OK);
            }
        }
    }

    memset(&metrics, 0, sizeof(metrics));
    metrics.struct_size = sizeof(metrics);
    assert(luminkit_widget_query_metrics(&client, &metrics) == LUMINKIT_OK);
    assert(metrics.node_pool_free == LUMINKIT_WIDGET_NODE_POOL_MAX);

    luminkit_bus_stop(&ctx);
    assert(luminkit_core_deactivate(&ctx) == LUMINKIT_OK);
    luminkit_host_set_target_adapter(0);
}

static struct {
    int calls;
    int remove_before_handle;
    int remove_calls;
    int handle_calls;
    int analyze_calls;
    int insert_calls;
    int remove_list_calls;
    int heap_free_calls;
    int freed_user_data;
    int last_scene;
    uint32_t last_seq;
    uint8_t last_has_v3;
    uint8_t last_progress;
    uint8_t last_has_updatable;
    uint8_t last_updatable;
    uint8_t last_has_basic_sub_title;
    uint8_t last_has_basic_content;
    uint8_t last_has_hint_info;
    uint8_t last_sub_has_color;
    uint32_t last_sub_rgb;
    int64_t clock_sec;
    int clock_sec_set;
    const char *last_basic_sub_content;
    const char *last_hint_sub_content;
    char last_basic_sub_title[96];
    char last_ticker[64];
} TF;

static int tf_clock(uint32_t clock_id, void *ts)
{
    struct {
        int64_t tv_sec;
        int32_t tv_nsec;
        int32_t _pad;
    } *p = ts;
    (void)clock_id;
    /* Default: 2026-12-29 12:30:00 UTC -> 20:30:00 UTC+8 */
    p->tv_sec = TF.clock_sec_set ? TF.clock_sec : 1798547400LL;
    p->tv_nsec = 0;
    p->_pad = 0;
    return 0;
}

static int tf_remove(uint32_t lo, uint32_t hi, uint32_t id)
{
    (void)lo; (void)hi; (void)id;
    TF.remove_calls++;
    TF.calls++;
    return 1;
}

static int tf_handle(const void *nd)
{
    const struct luminkit_pb_notify_data *d = (const struct luminkit_pb_notify_data *)nd;
    if (TF.remove_calls > TF.handle_calls) TF.remove_before_handle = 1;
    TF.handle_calls++;
    TF.calls++;
    TF.last_scene = d->focus_v2.scene;
    TF.last_seq = d->focus_v2.sequence;
    TF.last_has_v3 = d->has_focus_v3;
    TF.last_progress = d->focus_v2.progress;
    TF.last_has_updatable = d->focus_v2.has_updatable;
    TF.last_updatable = d->focus_v2.updatable;
    TF.last_has_basic_sub_title = d->focus_v2.has_basic_sub_title;
    TF.last_has_basic_content = d->focus_v2.has_basic_content;
    TF.last_has_hint_info = d->focus_v2.has_hint_info;
    TF.last_sub_has_color = d->focus_v2.basic_sub_title.has_color;
    TF.last_sub_rgb = ((uint32_t)d->focus_v2.basic_sub_title.r << 16) |
                      ((uint32_t)d->focus_v2.basic_sub_title.g << 8) |
                      (uint32_t)d->focus_v2.basic_sub_title.b;
    TF.last_basic_sub_content = d->focus_v2.basic_sub_content.chars;
    TF.last_hint_sub_content = d->focus_v2.hint_sub_content.chars;
    strncpy(TF.last_basic_sub_title,
            d->focus_v2.basic_sub_title.chars ? d->focus_v2.basic_sub_title.chars : "",
            sizeof(TF.last_basic_sub_title) - 1u);
    TF.last_basic_sub_title[sizeof(TF.last_basic_sub_title) - 1u] = '\0';
    strncpy(TF.last_ticker, d->focus_v2.ticker ? d->focus_v2.ticker : "", 63);
    return 1;
}

static uint32_t s_fake_icon_a = 1u;
static uint32_t s_fake_icon_b = 2u;
static uint32_t s_fake_user_data = 3u;

static void tf_analyze_write_nul(const char *s)
{
    /* Mirrors Band 9 Pro 3.1.190 title_string_deal (0x0C2AA6F4), which writes
     * back every byte including trailing '\0' in place (faults on .rodata). */
    char *w = (char *)(uintptr_t)s;
    size_t n;
    if (w == NULL) return;
    n = strlen(w);
    w[n] = '\0';
}

static void tf_analyze(void *msg, const void *nd)
{
    const struct luminkit_pb_notify_data *d = (const struct luminkit_pb_notify_data *)nd;
    uint32_t *m = (uint32_t *)msg;
    TF.analyze_calls++;
    TF.last_scene = d->focus_v2.scene;
    TF.last_has_updatable = d->focus_v2.has_updatable;
    TF.last_updatable = d->focus_v2.updatable;
    TF.last_basic_sub_content = d->focus_v2.basic_sub_content.chars;
    TF.last_hint_sub_content = d->focus_v2.hint_sub_content.chars;
    /* Verify msg was zeroed by caller before analyze */
    assert(m[0] == 0u && m[21] == 0u);
    /* Verify all text fields point to writable memory (never .rodata literals) */
    tf_analyze_write_nul(d->focus_v2.basic_title.chars);
    tf_analyze_write_nul(d->focus_v2.basic_sub_title.chars);
    tf_analyze_write_nul(d->focus_v2.basic_content.chars);
    tf_analyze_write_nul(d->focus_v2.basic_sub_content.chars);
    tf_analyze_write_nul(d->focus_v2.basic_special_title.chars);
    tf_analyze_write_nul(d->focus_v2.hint_title.chars);
    tf_analyze_write_nul(d->focus_v2.hint_content.chars);
    tf_analyze_write_nul(d->focus_v2.hint_sub_title.chars);
    tf_analyze_write_nul(d->focus_v2.hint_sub_content.chars);
    tf_analyze_write_nul(d->focus_v2.hint_special_title.chars);
    m[7] = (uint32_t)(uintptr_t)&s_fake_icon_a;
    m[8] = (uint32_t)(uintptr_t)&s_fake_icon_b;
    m[21] = (uint32_t)(uintptr_t)&s_fake_user_data;
}

static void tf_insert(const void *msg)
{
    (void)msg;
    TF.insert_calls++;
}

static void tf_remove_list(uint32_t lo, uint32_t hi)
{
    (void)lo; (void)hi;
    TF.remove_list_calls++;
}

static void tf_heap_free(void *ptr)
{
    TF.heap_free_calls++;
    if (ptr == &s_fake_user_data) TF.freed_user_data = 1;
}

static void test_focus_v2_all_modes_and_helpers(void)
{
    char date_buf[16];
    char utf8_buf[8];
    char owner_buf[32];
    uint8_t v8hdr[4];
    struct luminkit_focus_host_ops ops;
    struct luminkit_focus_hw_cfg cfg;
    struct luminkit_island_desc_v1 desc;
    struct luminkit_island_ext_v1 ext;
    struct luminkit_island_update_v1 upd;
    struct canopus_context_v1 ctx;

    /* Pure helpers */
    assert(luminkit_focus_parse_hex("c52436d") == (uintptr_t)0x0C52436Du);
    assert(luminkit_focus_parse_hex("c45dc69") == (uintptr_t)0x0C45DC69u);
    assert(luminkit_focus_parse_hex("bad!") == (uintptr_t)0u);
    assert(luminkit_focus_compose_uid("com.madan.schedule", 1u) !=
           luminkit_focus_compose_uid("com.madan.schedule", 2u));
    assert(luminkit_focus_key_to_uid_num("a") != luminkit_focus_key_to_uid_num("b"));

    /* 32-bit civil_from_days date formatting (UTC+8) */
    luminkit_focus_format_date(date_buf, 1798547400u, 8 * 3600);
    assert(strcmp(date_buf, "20261229T203000") == 0);
    luminkit_focus_format_date(date_buf, 0u, 8 * 3600);
    assert(strcmp(date_buf, LUMINKIT_FOCUS_FALLBACK_DATE) == 0);

    /* UTF-8 safe truncation: 3-byte Chinese chars must not split mid-codepoint */
    luminkit_focus_utf8_copy(utf8_buf, sizeof(utf8_buf), "环间日程测试");
    assert(strcmp(utf8_buf, "环间") == 0); /* 6 bytes + NUL <= 8 */

    /* Owner sanitization rejects path traversal */
    assert(luminkit_focus_sanitize_owner(owner_buf, sizeof(owner_buf), "com.example.app") == LUMINKIT_OK);
    assert(strcmp(owner_buf, "com_example_app") == 0);
    assert(luminkit_focus_sanitize_owner(owner_buf, sizeof(owner_buf), "com..evil") == LUMINKIT_ERR_ARGUMENT);
    assert(luminkit_focus_sanitize_owner(owner_buf, sizeof(owner_buf), "a/b") == LUMINKIT_ERR_ARGUMENT);

    /* LVGL v8 header for 96x96 must equal 0x0C018005 little-endian */
    luminkit_focus_encode_lvgl_v8_hdr(v8hdr, 96u, 96u);
    assert(v8hdr[0] == 0x05u && v8hdr[1] == 0x80u && v8hdr[2] == 0x01u && v8hdr[3] == 0x0Cu);

    /* Mode A: SINGLE_HANDLE (10 Pro / 11 .211) */
    memset(&TF, 0, sizeof(TF));
    memset(&ops, 0, sizeof(ops));
    ops.handle_fn = tf_handle;
    ops.remove_fn = tf_remove;
    ops.clock_gettime_fn = tf_clock;
    luminkit_focus_host_reset();
    luminkit_focus_host_set_ops(&ops);

    memset(&cfg, 0, sizeof(cfg));
    cfg.mode = LUMINKIT_FOCUS_MODE_SINGLE_HANDLE;
    cfg.scene = 2u;
    memset(&ctx, 0, sizeof(ctx));

    memset(&desc, 0, sizeof(desc));
    desc.struct_size = sizeof(desc);
    desc.owner_id = "com.example.sdk";
    desc.island_key = "delivery";
    desc.title = "Order Arriving";
    desc.subtitle = "200m away";
    desc.short_text = "2m";
    desc.template_kind = LUMINKIT_ISLAND_TPL_PROGRESS;
    desc.accent_rgb = 0x2A5BD7u;
    desc.progress_permille = 750u;

    memset(&ext, 0, sizeof(ext));
    ext.struct_size = sizeof(ext);
    ext.app_name = "SDK Demo";
    ext.hint_label = "ETA";
    ext.hint_value = "2m";

    /* Mode A: SINGLE_HANDLE (10 Pro scene=2): attach clears updatable=0, refresh sets 1 */
    assert(luminkit_focus_backend_attach(&cfg, &ctx, 10, &desc, &ext) == LUMINKIT_OK);
    assert(TF.remove_before_handle == 1);
    assert(TF.handle_calls == 1 && TF.last_scene == 2 && TF.last_has_v3 == 0u);
    assert(TF.last_has_updatable == 0u && TF.last_updatable == 0u);
    assert(TF.last_has_hint_info == 1u && TF.last_has_basic_content == 1u);
    assert(TF.last_progress == 75u && strcmp(TF.last_ticker, "2m") == 0);
    assert(TF.last_basic_sub_content == 0 && TF.last_hint_sub_content == 0);
    assert(luminkit_focus_owns_uid(luminkit_focus_compose_uid(
               "com.example.sdk", luminkit_focus_key_to_uid_num("delivery"))) == 1);
    assert(luminkit_focus_owns_uid(luminkit_focus_compose_uid(
               "com.other.app", luminkit_focus_key_to_uid_num("delivery"))) == 0);
    assert(luminkit_focus_sequence() >= 1u);

    memset(&upd, 0, sizeof(upd));
    upd.struct_size = sizeof(upd);
    upd.short_text = "1m";
    upd.progress_permille = 900u;
    upd.update_mask = LUMINKIT_ISLAND_UPD_PROGRESS;
    assert(luminkit_focus_backend_refresh(&cfg, &ctx, 10, &upd) == LUMINKIT_OK);
    assert(TF.handle_calls == 2 && TF.last_progress == 90u && strcmp(TF.last_ticker, "1m") == 0);
    assert(TF.last_has_updatable == 1u && TF.last_updatable == 1u);
    assert(luminkit_focus_backend_detach(&cfg, &ctx, 10) == LUMINKIT_OK);
    assert(TF.remove_calls == 3);
    assert(luminkit_focus_owns_uid(luminkit_focus_compose_uid(
               "com.example.sdk", luminkit_focus_key_to_uid_num("delivery"))) == 0);

    /* Mode A: SINGLE_HANDLE (Band 11 4.100.211 HyperOS 4, scene=1 adaptive taxi layout) */
    TF.clock_sec_set = 1;
    TF.clock_sec = 946684800LL; /* 2000-01-01 (Mirage default RTC) */
    assert(luminkit_focus_read_wall_sec(&cfg) == 946684800u);
    TF.clock_sec = 0LL;
    assert(luminkit_focus_read_wall_sec(&cfg) == 0u);
    TF.clock_sec = 12345LL; /* uptime seconds */
    assert(luminkit_focus_read_wall_sec(&cfg) == 0u);
    TF.clock_sec = 4102444800LL; /* 2100-01-01 upper bound */
    assert(luminkit_focus_read_wall_sec(&cfg) == 0u);
    TF.clock_sec_set = 0;

    cfg.scene = 1u;
    desc.subtitle = "Standup";
    desc.short_text = "09:30 Standup";
    desc.template_kind = LUMINKIT_ISLAND_TPL_PILL;
    desc.progress_permille = 0u;
    desc.accent_rgb = 0x2A5BD7u;
    ext.hint_label = "Reminder";
    ext.hint_value = "09:30";
    assert(luminkit_focus_backend_attach(&cfg, &ctx, 13, &desc, &ext) == LUMINKIT_OK);
    assert(TF.last_scene == 1 && TF.last_has_v3 == 0u);
    assert(TF.last_has_updatable == 0u && TF.last_updatable == 0u);
    assert(TF.last_has_hint_info == 0u);
    assert(TF.last_has_basic_sub_title == 1u && TF.last_has_basic_content == 1u);
    assert(strcmp(TF.last_basic_sub_title, "09:30 \xc2\xb7 Reminder") == 0);
    assert(TF.last_sub_has_color == 1u && TF.last_sub_rgb == 0x2A5BD7u);

    assert(luminkit_focus_backend_refresh(&cfg, &ctx, 13, &upd) == LUMINKIT_OK);
    assert(TF.last_has_updatable == 1u && TF.last_updatable == 1u);

    /* Default Band 11 highlight blue (#3773FF) when accent_rgb == 0 */
    desc.accent_rgb = 0u;
    assert(luminkit_focus_backend_attach(&cfg, &ctx, 13, &desc, &ext) == LUMINKIT_OK);
    assert(TF.last_sub_has_color == 1u && TF.last_sub_rgb == 0x3773FFu);

    /* Blank subtitle & empty hints clear has_basic_sub_title / has_basic_content */
    desc.subtitle = "   ";
    desc.short_text = "";
    ext.hint_label = "";
    ext.hint_value = "";
    assert(luminkit_focus_backend_attach(&cfg, &ctx, 13, &desc, &ext) == LUMINKIT_OK);
    assert(TF.last_has_basic_sub_title == 0u && TF.last_has_basic_content == 0u);
    assert(luminkit_focus_backend_detach(&cfg, &ctx, 13) == LUMINKIT_OK);

    /* Restore desc/ext for Mode B & Mode C checks */
    desc.subtitle = "200m away";
    desc.short_text = "2m";
    desc.template_kind = LUMINKIT_ISLAND_TPL_PROGRESS;
    desc.accent_rgb = 0x2A5BD7u;
    desc.progress_permille = 750u;
    ext.hint_label = "ETA";
    ext.hint_value = "2m";

    /* Mode B: ANALYZE_INSERT_V9 (Band 10 3.1.33) */
    memset(&TF, 0, sizeof(TF));
    memset(&ops, 0, sizeof(ops));
    ops.analyze_fn = tf_analyze;
    ops.insert_fn = tf_insert;
    ops.remove_fn = tf_remove;
    ops.clock_gettime_fn = tf_clock;
    luminkit_focus_host_reset();
    luminkit_focus_host_set_ops(&ops);
    cfg.mode = LUMINKIT_FOCUS_MODE_ANALYZE_INSERT_V9;
    cfg.scene = 2u;
    cfg.void_remove = 1u;
    assert(luminkit_focus_backend_attach(&cfg, &ctx, 11, &desc, &ext) == LUMINKIT_OK);
    assert(TF.remove_calls == 1 && TF.analyze_calls == 1 && TF.insert_calls == 1);
    assert(TF.last_has_updatable == 1u && TF.last_updatable == 1u);
    assert(TF.last_basic_sub_content != 0 && strcmp(TF.last_basic_sub_content, " ") == 0);
    assert(luminkit_focus_backend_detach(&cfg, &ctx, 11) == LUMINKIT_OK);
    assert(TF.remove_calls == 2);

    /* Mode C: ANALYZE_INSERT_V8_9P (Band 9 Pro 3.1.190): must NOT free msg[21],
     * attach clears updatable=0 (popup + stock alert), refresh sets updatable=1. */
    memset(&TF, 0, sizeof(TF));
    memset(&ops, 0, sizeof(ops));
    ops.analyze_fn = tf_analyze;
    ops.insert_fn = tf_insert;
    ops.remove_list_fn = tf_remove_list;
    ops.heap_free_fn = tf_heap_free;
    ops.clock_gettime_fn = tf_clock;
    luminkit_focus_host_reset();
    luminkit_focus_host_set_ops(&ops);
    cfg.mode = LUMINKIT_FOCUS_MODE_ANALYZE_INSERT_V8_9P;
    cfg.scene = 0u;
    cfg.is_lvgl_v8 = 1u;
    assert(luminkit_focus_backend_attach(&cfg, &ctx, 12, &desc, &ext) == LUMINKIT_OK);
    assert(TF.analyze_calls == 1 && TF.insert_calls == 1 && TF.remove_list_calls == 1);
    assert(TF.last_scene == 0);
    assert(TF.last_has_updatable == 0u && TF.last_updatable == 0u);
    assert(TF.heap_free_calls == 2 && TF.freed_user_data == 0);
    assert(luminkit_focus_backend_refresh(&cfg, &ctx, 12, &upd) == LUMINKIT_OK);
    assert(TF.analyze_calls == 2 && TF.last_has_updatable == 1u && TF.last_updatable == 1u);
    assert(luminkit_focus_backend_detach(&cfg, &ctx, 12) == LUMINKIT_OK);
    assert(TF.remove_list_calls == 3);
    luminkit_focus_host_reset();
}

static void test_scheduler_and_ipc_mailbox(void)
{
    struct canopus_context_v1 ctx;
    struct luminkit_client client;
    struct luminkit_sched_job_v1 job;
    char ack[512];
    int32_t ack_len;
    const char *req_caps = "{\"v\":1,\"appId\":\"com.test.app\",\"seq\":1,\"op\":\"caps\",\"payload\":{}}";
    const char *req_notify = "{\"v\":1,\"appId\":\"com.test.app\",\"seq\":2,\"op\":\"notify.post\",\"payload\":{\"tag\":\"n1\",\"title\":\"Hello\",\"body\":\"Normal\",\"vibrate\":true}}";
    const char *req_island = "{\"v\":1,\"appId\":\"com.test.app\",\"seq\":3,\"op\":\"island.publish\",\"payload\":{\"key\":\"i1\",\"title\":\"Focus\",\"subtitle\":\"Independent\",\"shortText\":\"LIVE\",\"hintLabel\":\"Time\",\"hintValue\":\"20:30\",\"accentColor\":\"#2A5BD7\",\"dryRun\":true}}";
    const char *req_bad = "{not json";

    fake_reset();
    luminkit_core_reset_for_test();
    luminkit_ipc_host_reset();
    ctx = make_ctx("host-test", 0);

    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    assert(luminkit_bus_start(&ctx) == LUMINKIT_OK);
    assert(luminkit_client_discover(&ctx, &client) == LUMINKIT_OK);

    /* Exact-timestamp scheduler: normal notify job fires only when due */
    memset(&job, 0, sizeof(job));
    job.struct_size = sizeof(job);
    job.owner_id = "com.test.sched";
    job.job_key = "j1";
    job.kind = LUMINKIT_SCHED_KIND_NOTIFY;
    job.trigger_epoch_sec = 2000u;
    job.title = "Exact Time";
    job.body = "No lead_min";
    job.flags = LUMINKIT_NOTIFY_FLAG_VIBRATE;
    assert(luminkit_sched_upsert(&client, &job) == LUMINKIT_OK);
    assert(luminkit_core_sched_count() == 1u);
    assert(luminkit_core_sched_tick(1999u) == 0);
    assert(F.notify_posts == 0 && F.notify_icon_posts == 0);
    assert(luminkit_core_sched_tick(2000u) == 1);
    assert(luminkit_core_sched_count() == 0u);
    assert((F.notify_posts + F.notify_icon_posts) == 1);
    assert(strcmp(F.last_notify_title, "Exact Time") == 0);

    /* Cancel removes pending job cleanly */
    job.job_key = "j2";
    job.trigger_epoch_sec = 3000u;
    assert(luminkit_sched_upsert(&client, &job) == LUMINKIT_OK);
    assert(luminkit_sched_cancel(&client, "com.test.sched", "j2") == LUMINKIT_OK);
    assert(luminkit_core_sched_count() == 0u);

    /* JSON mailbox IPC: caps, independent normal notify + dry-run island, malformed JSON */
    ack_len = luminkit_ipc_process_json(req_caps, (uint32_t)strlen(req_caps), ack, sizeof(ack));
    assert(ack_len > 0 && strstr(ack, "\"ok\":true") != 0 && strstr(ack, "\"abiMinor\":5") != 0);

    ack_len = luminkit_ipc_process_json(req_notify, (uint32_t)strlen(req_notify), ack, sizeof(ack));
    assert(ack_len > 0 && strstr(ack, "\"ok\":true") != 0);

    ack_len = luminkit_ipc_process_json(req_island, (uint32_t)strlen(req_island), ack, sizeof(ack));
    assert(ack_len > 0 && strstr(ack, "\"ok\":true") != 0);

    /* Malformed JSON returns structured error without crashing */
    ack_len = luminkit_ipc_process_json(req_bad, (uint32_t)strlen(req_bad), ack, sizeof(ack));
    assert(ack_len > 0 && strstr(ack, "\"ok\":false") != 0);

    luminkit_bus_stop(&ctx);
    assert(luminkit_core_deactivate(&ctx) == LUMINKIT_OK);
    luminkit_ipc_host_reset();
}

/* Fake in-memory FS for icon staging & mailbox poll dedup tests */
struct mem_file {
    int used;
    char path[128];
    uint8_t data[256];
    uint32_t len;
    uint32_t pos;
    uint32_t mtime;
};
static struct mem_file s_mfs[12];

static int32_t mfs_open(const struct canopus_context_v1 *ctx, const char *path, uint32_t flags)
{
    int i;
    (void)ctx;
    for (i = 0; i < 12; i++) {
        if (s_mfs[i].used && strcmp(s_mfs[i].path, path) == 0) {
            s_mfs[i].pos = 0u;
            if ((flags & CANOPUS_FS_TRUNC) != 0u ||
                ((flags & CANOPUS_FS_WRITE) != 0u && (flags & CANOPUS_FS_APPEND) == 0u)) {
                s_mfs[i].len = 0u;
                s_mfs[i].mtime++;
            }
            return i + 1;
        }
    }
    if ((flags & (CANOPUS_FS_WRITE | CANOPUS_FS_CREATE)) == 0u) return -2;
    for (i = 0; i < 12; i++) {
        if (!s_mfs[i].used) {
            memset(&s_mfs[i], 0, sizeof(s_mfs[i]));
            s_mfs[i].used = 1;
            strncpy(s_mfs[i].path, path, 127);
            s_mfs[i].mtime = 1u;
            return i + 1;
        }
    }
    return -12;
}
static int32_t mfs_read(const struct canopus_context_v1 *ctx, int32_t fd, void *buf, uint32_t sz)
{
    struct mem_file *f;
    uint32_t rem;
    uint32_t n;
    (void)ctx;
    if (fd <= 0 || fd > 12 || !s_mfs[fd - 1].used) return -2;
    f = &s_mfs[fd - 1];
    if (f->pos >= f->len) return 0;
    rem = f->len - f->pos;
    n = (sz < rem) ? sz : rem;
    memcpy(buf, f->data + f->pos, n);
    f->pos += n;
    return (int32_t)n;
}
static int32_t mfs_write(const struct canopus_context_v1 *ctx, int32_t fd, const void *buf, uint32_t sz)
{
    struct mem_file *f;
    (void)ctx;
    if (fd <= 0 || fd > 12 || !s_mfs[fd - 1].used) return -2;
    f = &s_mfs[fd - 1];
    if (f->len + sz > sizeof(f->data)) return -28;
    memcpy(f->data + f->len, buf, sz);
    f->len += sz;
    return (int32_t)sz;
}
static int32_t mfs_close(const struct canopus_context_v1 *ctx, int32_t fd)
{
    (void)ctx; (void)fd;
    return 0;
}
static int32_t mfs_stat(const struct canopus_context_v1 *ctx, const char *path, struct canopus_fs_stat *st)
{
    int i;
    (void)ctx;
    for (i = 0; i < 12; i++) {
        if (s_mfs[i].used && strcmp(s_mfs[i].path, path) == 0) {
            st->size = s_mfs[i].len;
            st->is_dir = 0u;
            st->mtime = s_mfs[i].mtime;
            return 0;
        }
    }
    return -2;
}
static int32_t mfs_mkdir(const struct canopus_context_v1 *ctx, const char *path)
{
    (void)ctx; (void)path;
    return 0;
}
struct mfs_dir_iter {
    char root[128];
    int idx;
    int emitted;
};
static struct mfs_dir_iter s_mfs_dir;
static void *mfs_opendir(const struct canopus_context_v1 *ctx, const char *path)
{
    (void)ctx;
    if (strcmp(path, "/data/quickapp/files") == 0) {
        memset(&s_mfs_dir, 0, sizeof(s_mfs_dir));
        strncpy(s_mfs_dir.root, path, 127);
        return &s_mfs_dir;
    }
    return 0;
}
static int32_t mfs_readdir(const struct canopus_context_v1 *ctx, void *dir,
                           struct canopus_fs_dirent *out)
{
    struct mfs_dir_iter *it = (struct mfs_dir_iter *)dir;
    (void)ctx;
    if (it == 0 || it->emitted != 0) return -1;
    it->emitted = 1;
    memset(out, 0, sizeof(*out));
    strncpy(out->name, "com.b9p.app", sizeof(out->name) - 1);
    out->is_dir = 1u;
    return 0;
}
static int32_t mfs_closedir(const struct canopus_context_v1 *ctx, void *dir)
{
    (void)ctx; (void)dir;
    return 0;
}
static struct mem_file *mfs_find(const char *path)
{
    int i;
    for (i = 0; i < 12; i++) {
        if (s_mfs[i].used && strcmp(s_mfs[i].path, path) == 0) return &s_mfs[i];
    }
    return 0;
}

static void test_icon_staging_and_mailbox_poll_dedup(void)
{
    struct canopus_context_v1 ctx;
    struct canopus_fs_obj mfs_obj;
    struct mem_file *dst;
    struct mem_file *ack;
    uint8_t v9_icon[16];
    const char *req_path = "/data/files/" LUMINKIT_IPC_REQ_FILENAME;
    const char *ack_path = "/data/files/" LUMINKIT_IPC_ACK_FILENAME;
    const char *req_json = "{\"v\":1,\"appId\":\"com.dedup.app\",\"seq\":7,\"op\":\"notify.post\",\"payload\":{\"tag\":\"d1\",\"title\":\"Once\",\"body\":\"Dedup\"}}";
    const char *b9p_req_path = "/data/quickapp/files/com.b9p.app/" LUMINKIT_IPC_REQ_FILENAME;
    const char *b9p_ack_path = "/data/quickapp/files/com.b9p.app/" LUMINKIT_IPC_ACK_FILENAME;
    const char *b9p_req_1 = "{\"v\":1,\"appId\":\"com.b9p.app\",\"seq\":8,\"op\":\"notify.post\",\"payload\":{\"tag\":\"b1\",\"title\":\"B9P1\",\"body\":\"Same\"}}";
    const char *b9p_req_2 = "{\"v\":1,\"appId\":\"com.b9p.app\",\"seq\":9,\"op\":\"notify.post\",\"payload\":{\"tag\":\"b2\",\"title\":\"B9P2\",\"body\":\"Same\"}}";
    struct mem_file *src;
    struct mem_file *b9p_src;
    struct mem_file *b9p_ack;

    fake_reset();
    memset(s_mfs, 0, sizeof(s_mfs));
    memset(&mfs_obj, 0, sizeof(mfs_obj));
    mfs_obj.open = mfs_open;
    mfs_obj.read = mfs_read;
    mfs_obj.write = mfs_write;
    mfs_obj.close = mfs_close;
    mfs_obj.stat = mfs_stat;
    mfs_obj.mkdir = mfs_mkdir;
    mfs_obj.opendir = mfs_opendir;
    mfs_obj.readdir = mfs_readdir;
    mfs_obj.closedir = mfs_closedir;

    luminkit_core_reset_for_test();
    luminkit_ipc_host_reset();
    ctx = make_ctx("host-test", 0);
    ctx.fs = &mfs_obj;

    /* Create fake LVGL v9 96x96 icon (12B header + 4B pixel) */
    memset(v9_icon, 0, sizeof(v9_icon));
    v9_icon[0] = 0x19u; v9_icon[1] = 0x10u;
    v9_icon[4] = 96u; v9_icon[6] = 96u;
    v9_icon[12] = 0xAAu; v9_icon[13] = 0xBBu; v9_icon[14] = 0xCCu; v9_icon[15] = 0xFFu;
    s_mfs[0].used = 1;
    strcpy(s_mfs[0].path, "/data/files/appicon.bin");
    memcpy(s_mfs[0].data, v9_icon, sizeof(v9_icon));
    s_mfs[0].len = sizeof(v9_icon);
    s_mfs[0].mtime = 10u;

    /* Stage icon with LVGL v8 conversion (Band 9 Pro path) */
    assert(luminkit_focus_stage_icon(&ctx, "com.my.app", "/data/files/appicon.bin", 0, 1u) == LUMINKIT_OK);
    dst = mfs_find("/data/app/notifications/icon/com_my_app.bin");
    assert(dst != 0 && dst->len == 8u);
    assert(dst->data[0] == 0x05u && dst->data[1] == 0x80u && dst->data[2] == 0x01u && dst->data[3] == 0x0Cu);
    assert(dst->data[4] == 0xAAu && dst->data[7] == 0xFFu);

    /* Mailbox poll + (appId, seq) deduplication + same-dir ACK */
    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    assert(luminkit_ipc_mailbox_start(&ctx) == LUMINKIT_OK);

    src = &s_mfs[5];
    memset(src, 0, sizeof(*src));
    src->used = 1;
    strcpy(src->path, req_path);
    src->len = (uint32_t)strlen(req_json);
    memcpy(src->data, req_json, src->len);
    src->mtime = 20u;

    luminkit_ipc_mailbox_poll(&ctx, 1000u, 0);
    assert((F.notify_posts + F.notify_icon_posts) == 1);
    ack = mfs_find(ack_path);
    assert(ack != 0 && strstr((const char *)ack->data, "\"seq\":7") != 0 && strstr((const char *)ack->data, "\"ok\":true") != 0);

    /* Bump mtime without changing seq -> MUST be deduplicated (no second post) */
    src->mtime = 21u;
    luminkit_ipc_mailbox_poll(&ctx, 1002u, 0);
    assert((F.notify_posts + F.notify_icon_posts) == 1);

    /* Band 9 Pro direct sandbox discovery + mtime==0 FNV-1a same-length update */
    assert(strlen(b9p_req_1) == strlen(b9p_req_2));
    b9p_src = &s_mfs[7];
    memset(b9p_src, 0, sizeof(*b9p_src));
    b9p_src->used = 1;
    strcpy(b9p_src->path, b9p_req_path);
    b9p_src->len = (uint32_t)strlen(b9p_req_1);
    memcpy(b9p_src->data, b9p_req_1, b9p_src->len);
    b9p_src->mtime = 0u;

    luminkit_ipc_mailbox_poll(&ctx, 1004u, 1);
    assert((F.notify_posts + F.notify_icon_posts) == 2);
    b9p_ack = mfs_find(b9p_ack_path);
    assert(b9p_ack != 0 && strstr((const char *)b9p_ack->data, "\"seq\":8") != 0 &&
           strstr((const char *)b9p_ack->data, "\"ok\":true") != 0);

    /* Polling unchanged mtime==0 file must NOT re-dispatch */
    luminkit_ipc_mailbox_poll(&ctx, 1006u, 0);
    assert((F.notify_posts + F.notify_icon_posts) == 2);

    /* Overwrite with same byte length and mtime==0 -> FNV-1a MUST detect change */
    memcpy(b9p_src->data, b9p_req_2, b9p_src->len);
    b9p_src->mtime = 0u;
    luminkit_ipc_mailbox_poll(&ctx, 1008u, 0);
    assert((F.notify_posts + F.notify_icon_posts) == 3);
    b9p_ack = mfs_find(b9p_ack_path);
    assert(b9p_ack != 0 && strstr((const char *)b9p_ack->data, "\"seq\":9") != 0 &&
           strstr((const char *)b9p_ack->data, "\"ok\":true") != 0);

    luminkit_ipc_mailbox_stop(&ctx);
    assert(luminkit_core_deactivate(&ctx) == LUMINKIT_OK);
    luminkit_ipc_host_reset();
}

/* Large static in-memory FS for full 96x96 (36,876 B) / 48x48 (9,220 B) icon tests */
#define BIG_MFS_SLOTS 12
#define BIG_MFS_CAP   40000u
struct big_mem_file {
    int used;
    char path[128];
    uint8_t data[BIG_MFS_CAP];
    uint32_t len;
    uint32_t pos;
    uint32_t mtime;
};
static struct big_mem_file s_bmfs[BIG_MFS_SLOTS];

static struct big_mem_file *bmfs_find(const char *path)
{
    int i;
    for (i = 0; i < BIG_MFS_SLOTS; i++) {
        if (s_bmfs[i].used && strcmp(s_bmfs[i].path, path) == 0) return &s_bmfs[i];
    }
    return 0;
}
static int32_t bmfs_get_data_path(const struct canopus_context_v1 *ctx, char *buf, uint32_t max_size)
{
    const char *p = "/data/canopus/m.luminkit";
    uint32_t n = (uint32_t)strlen(p);
    (void)ctx;
    if (buf == 0 || max_size <= n) return -22;
    memcpy(buf, p, n + 1u);
    return (int32_t)n;
}
static void bmfs_resolve(const char *path, char out[128])
{
    if (path[0] == '/') {
        strncpy(out, path, 127);
        out[127] = '\0';
    } else {
        snprintf(out, 128, "/data/canopus/m.luminkit/%s", path);
    }
}
static int32_t bmfs_open(const struct canopus_context_v1 *ctx, const char *path, uint32_t flags)
{
    char resolved[128];
    int i;
    (void)ctx;
    bmfs_resolve(path, resolved);
    for (i = 0; i < BIG_MFS_SLOTS; i++) {
        if (s_bmfs[i].used && strcmp(s_bmfs[i].path, resolved) == 0) {
            s_bmfs[i].pos = 0u;
            if ((flags & CANOPUS_FS_TRUNC) != 0u ||
                ((flags & CANOPUS_FS_WRITE) != 0u && (flags & CANOPUS_FS_APPEND) == 0u)) {
                s_bmfs[i].len = 0u;
                s_bmfs[i].mtime++;
            }
            return i + 1;
        }
    }
    if ((flags & (CANOPUS_FS_WRITE | CANOPUS_FS_CREATE)) == 0u) return -2;
    for (i = 0; i < BIG_MFS_SLOTS; i++) {
        if (!s_bmfs[i].used) {
            memset(&s_bmfs[i], 0, sizeof(s_bmfs[i]));
            s_bmfs[i].used = 1;
            strncpy(s_bmfs[i].path, resolved, 127);
            s_bmfs[i].mtime = 20u;
            return i + 1;
        }
    }
    return -12;
}
static int32_t bmfs_read(const struct canopus_context_v1 *ctx, int32_t fd, void *buf, uint32_t sz)
{
    struct big_mem_file *f;
    uint32_t rem;
    uint32_t n;
    (void)ctx;
    if (fd <= 0 || fd > BIG_MFS_SLOTS || !s_bmfs[fd - 1].used) return -2;
    f = &s_bmfs[fd - 1];
    if (f->pos >= f->len) return 0;
    rem = f->len - f->pos;
    n = (sz < rem) ? sz : rem;
    memcpy(buf, f->data + f->pos, n);
    f->pos += n;
    return (int32_t)n;
}
static int32_t bmfs_write(const struct canopus_context_v1 *ctx, int32_t fd, const void *buf, uint32_t sz)
{
    struct big_mem_file *f;
    (void)ctx;
    if (fd <= 0 || fd > BIG_MFS_SLOTS || !s_bmfs[fd - 1].used) return -2;
    f = &s_bmfs[fd - 1];
    if (f->pos + sz > BIG_MFS_CAP) return -28;
    memcpy(f->data + f->pos, buf, sz);
    f->pos += sz;
    if (f->pos > f->len) f->len = f->pos;
    return (int32_t)sz;
}
static int32_t bmfs_close(const struct canopus_context_v1 *ctx, int32_t fd)
{
    (void)ctx; (void)fd;
    return 0;
}
static int32_t bmfs_stat(const struct canopus_context_v1 *ctx, const char *path, struct canopus_fs_stat *st)
{
    char resolved[128];
    struct big_mem_file *f;
    (void)ctx;
    bmfs_resolve(path, resolved);
    f = bmfs_find(resolved);
    if (f == 0) return -2;
    st->size = f->len;
    st->is_dir = 0u;
    st->mtime = f->mtime;
    return 0;
}
static int32_t bmfs_mkdir(const struct canopus_context_v1 *ctx, const char *path)
{
    (void)ctx; (void)path;
    return 0;
}

static void fill_test_96_pixels(uint8_t *px)
{
    uint32_t y, x;
    for (y = 0u; y < 96u; y++) {
        for (x = 0u; x < 96u; x++) {
            uint32_t idx = (y * 96u + x) * 4u;
            /* Deterministic 2x2 blocks so box filter average is exact */
            if (y < 2u && x < 2u) {
                px[idx + 0] = 10u; px[idx + 1] = 20u; px[idx + 2] = 30u; px[idx + 3] = 255u;
                if (x == 1u && y == 1u) {
                    px[idx + 0] = 50u; px[idx + 1] = 60u; px[idx + 2] = 70u; px[idx + 3] = 255u;
                }
            } else {
                px[idx + 0] = (uint8_t)((x * 2u) & 0xFFu);
                px[idx + 1] = (uint8_t)((y * 2u) & 0xFFu);
                px[idx + 2] = (uint8_t)((x + y) & 0xFFu);
                px[idx + 3] = 0xFEu;
            }
        }
    }
}

static struct big_mem_file *bmfs_seed(const char *path, uint32_t mtime, uint32_t len)
{
    int i;
    for (i = 0; i < BIG_MFS_SLOTS; i++) {
        if (!s_bmfs[i].used) {
            memset(&s_bmfs[i], 0, sizeof(s_bmfs[i]));
            s_bmfs[i].used = 1;
            strncpy(s_bmfs[i].path, path, 127);
            s_bmfs[i].mtime = mtime;
            s_bmfs[i].len = len;
            return &s_bmfs[i];
        }
    }
    assert(0 && "BIG_MFS_SLOTS exhausted");
    return 0;
}

static void test_b9p_notify_icon_v8(void)
{
    struct canopus_context_v1 ctx;
    struct canopus_fs_obj bmfs_obj;
    struct big_mem_file *in_f;
    struct big_mem_file *out_f;
    char out_path[LUMINKIT_PATH_MAX];
    uint8_t v8hdr[4];
    uint32_t i;

    /* 48x48 LVGL v8 cf=5 header must equal 0x0600C005 little-endian */
    luminkit_focus_encode_lvgl_v8_hdr(v8hdr, 48u, 48u);
    assert(v8hdr[0] == 0x05u && v8hdr[1] == 0xC0u && v8hdr[2] == 0x00u && v8hdr[3] == 0x06u);

    fake_reset();
    memset(s_bmfs, 0, sizeof(s_bmfs));
    memset(&bmfs_obj, 0, sizeof(bmfs_obj));
    bmfs_obj.open = bmfs_open;
    bmfs_obj.read = bmfs_read;
    bmfs_obj.write = bmfs_write;
    bmfs_obj.close = bmfs_close;
    bmfs_obj.stat = bmfs_stat;
    bmfs_obj.mkdir = bmfs_mkdir;
    bmfs_obj.get_data_path = bmfs_get_data_path;

    ctx = make_ctx("host-test", 0);
    ctx.fs = &bmfs_obj;

    /* Case 1: Full 96x96 LVGL v9 (36,876 B) -> 48x48 LVGL v8 cf=5 (9,220 B) */
    in_f = bmfs_seed("/data/files/icon96_v9.bin", 10u, 12u + 96u * 96u * 4u);
    in_f->data[0] = 0x19u; in_f->data[1] = 0x10u;
    in_f->data[4] = 96u;   in_f->data[6] = 96u;
    fill_test_96_pixels(in_f->data + 12u);

    out_path[0] = '\0';
    assert(luminkit_focus_stage_notify_icon_v8(&ctx, "com.b9p.v9", "/data/files/icon96_v9.bin",
                                               out_path, sizeof(out_path)) == LUMINKIT_OK);
    assert(strcmp(out_path, "/data/canopus/m.luminkit/nicon_com_b9p_v9.bin") == 0);
    out_f = bmfs_find(out_path);
    assert(out_f != 0 && out_f->len == 4u + 48u * 48u * 4u);
    assert(out_f->data[0] == 0x05u && out_f->data[1] == 0xC0u &&
           out_f->data[2] == 0x00u && out_f->data[3] == 0x06u);
    /* (10+10+10+50+2)>>2 = 20, (20+20+20+60+2)>>2 = 30, (30+30+30+70+2)>>2 = 40, alpha=255 */
    assert(out_f->data[4] == 20u && out_f->data[5] == 30u &&
           out_f->data[6] == 40u && out_f->data[7] == 255u);

    /* Case 2: Full 96x96 LVGL v8 (36,868 B) -> 48x48 LVGL v8 cf=5 (9,220 B) */
    in_f = bmfs_seed("/data/files/icon96_v8.bin", 11u, 4u + 96u * 96u * 4u);
    luminkit_focus_encode_lvgl_v8_hdr(in_f->data, 96u, 96u);
    fill_test_96_pixels(in_f->data + 4u);

    out_path[0] = '\0';
    assert(luminkit_focus_stage_notify_icon_v8(&ctx, "com.b9p.v8", "/data/files/icon96_v8.bin",
                                               out_path, sizeof(out_path)) == LUMINKIT_OK);
    assert(strcmp(out_path, "/data/canopus/m.luminkit/nicon_com_b9p_v8.bin") == 0);
    out_f = bmfs_find(out_path);
    assert(out_f != 0 && out_f->len == 9220u);
    assert(out_f->data[0] == 0x05u && out_f->data[1] == 0xC0u &&
           out_f->data[2] == 0x00u && out_f->data[3] == 0x06u);
    assert(out_f->data[4] == 20u && out_f->data[5] == 30u &&
           out_f->data[6] == 40u && out_f->data[7] == 255u);

    /* Case 3: 48x48 LVGL v9 (9,228 B) -> header-only transcode to 9,220 B */
    in_f = bmfs_seed("/data/files/icon48_v9.bin", 12u, 12u + 48u * 48u * 4u);
    in_f->data[0] = 0x19u; in_f->data[1] = 0x10u;
    in_f->data[4] = 48u;   in_f->data[6] = 48u;
    for (i = 0u; i < 48u * 48u * 4u; i++) {
        in_f->data[12u + i] = (uint8_t)(i & 0xFFu);
    }

    out_path[0] = '\0';
    assert(luminkit_focus_stage_notify_icon_v8(&ctx, "com.b9p.v9s", "/data/files/icon48_v9.bin",
                                               out_path, sizeof(out_path)) == LUMINKIT_OK);
    assert(strcmp(out_path, "/data/canopus/m.luminkit/nicon_com_b9p_v9s.bin") == 0);
    out_f = bmfs_find(out_path);
    assert(out_f != 0 && out_f->len == 9220u);
    assert(out_f->data[0] == 0x05u && out_f->data[1] == 0xC0u &&
           out_f->data[2] == 0x00u && out_f->data[3] == 0x06u);
    assert(memcmp(out_f->data + 4u, in_f->data + 12u, 48u * 48u * 4u) == 0);

    /* Case 4: Already 48x48 LVGL v8 (9,220 B) -> zero-copy passthrough */
    in_f = bmfs_seed("/data/files/icon48_v8.bin", 13u, 9220u);
    luminkit_focus_encode_lvgl_v8_hdr(in_f->data, 48u, 48u);

    out_path[0] = '\0';
    assert(luminkit_focus_stage_notify_icon_v8(&ctx, "com.b9p.v8s", "/data/files/icon48_v8.bin",
                                               out_path, sizeof(out_path)) == LUMINKIT_OK);
    assert(strcmp(out_path, "/data/files/icon48_v8.bin") == 0);
    assert(bmfs_find("/data/canopus/m.luminkit/nicon_com_b9p_v8s.bin") == 0);

    /* Case 5: Focus V2 stage_icon with full 96x96 LVGL v9 & NULL small_icon_path on v8:
     * big icon stays 96x96 (36,868 B), small icon auto-downscales to 48x48 (9,220 B). */
    assert(luminkit_focus_stage_icon(&ctx, "com.b9p.focus", "/data/files/icon96_v9.bin", 0, 1u) == LUMINKIT_OK);
    out_f = bmfs_find("/data/app/notifications/icon/com_b9p_focus.bin");
    assert(out_f != 0 && out_f->len == 36868u);
    assert(out_f->data[0] == 0x05u && out_f->data[1] == 0x80u &&
           out_f->data[2] == 0x01u && out_f->data[3] == 0x0Cu);
    out_f = bmfs_find("/data/app/notifications/small/com_b9p_focus.bin");
    assert(out_f != 0 && out_f->len == 9220u);
    assert(out_f->data[0] == 0x05u && out_f->data[1] == 0xC0u &&
           out_f->data[2] == 0x00u && out_f->data[3] == 0x06u);
    assert(out_f->data[4] == 20u && out_f->data[5] == 30u &&
           out_f->data[6] == 40u && out_f->data[7] == 255u);
}

int main(void)
{
    test_lifecycle_and_target_guard();
    test_bus_discovery_and_cmd();
    test_four_domains_and_edge_cases();
    test_runtime_probing_and_native_notify_cleanup();
    test_manager_ui_kv_and_status_record();
    test_native_quick_tile_and_open_page();
    test_native_widget_dispatch();
    test_widget_layout_solver();
    test_widget_canvas_api_and_patch();
    test_widget_draw_rasterizer_and_presets();
    test_focus_v2_all_modes_and_helpers();
    test_scheduler_and_ipc_mailbox();
    test_icon_staging_and_mailbox_poll_dedup();
    test_b9p_notify_icon_v8();
    printf("PASS: all LuminKit host tests passed\n");
    return 0;
}
