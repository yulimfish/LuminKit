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
#include "luminkit_manager_ui.h"
#include "luminkit_quickapp.h"
#include "luminkit_target.h"

extern void luminkit_host_set_target_adapter(const struct luminkit_target_adapter *a);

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
    char last_notify_title[64];
    char last_notify_body[256];
    char last_notify_icon[128];
    int last_notify_vibrate;
    struct canopus_ui_entry_v1 ui_entry;
    int ui_entry_set;
    int ui_tree_open;
    int ui_tree_depth;
    int ui_tree_commits;
    int ui_tree_aborts;
    int ui_node_count;
    int launcher_register_calls;
    int quickapp_register_calls;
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
    if (F.bus_dispatching) return CANOPUS_SVC_ERR_BUSY;
    if (!topic || strlen(topic) == 0 || strlen(topic) >= 32) {
        return CANOPUS_SVC_ERR_ARGUMENT;
    }
    F.bus_dispatching = 1;
    for (i = 0; i < 16; i++) {
        if (F.subs[i].used &&
            (strcmp(F.subs[i].topic, "*") == 0 || strcmp(F.subs[i].topic, topic) == 0)) {
            F.subs[i].cb(ctx, topic, payload, len, F.subs[i].user_data);
        }
    }
    F.bus_dispatching = 0;
    return 0;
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
    return F.notify_return_code;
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

static int32_t fake_ui_tree_begin(struct canopus_ui_context_v1 *ui, struct canopus_ui_tree_v1 **out)
{
    (void)ui;
    assert(!F.ui_tree_open);
    F.ui_tree_open = 1;
    F.ui_tree_depth = 0;
    F.ui_node_count = 0;
    *out = (struct canopus_ui_tree_v1 *)(uintptr_t)0x1234u;
    return CANOPUS_UI_OK;
}

static int32_t fake_ui_tree_commit(struct canopus_ui_tree_v1 *tree)
{
    (void)tree;
    assert(F.ui_tree_open);
    assert(F.ui_tree_depth == 0);
    F.ui_tree_open = 0;
    F.ui_tree_commits++;
    return CANOPUS_UI_OK;
}

static void fake_ui_tree_abort(struct canopus_ui_tree_v1 *tree)
{
    (void)tree;
    F.ui_tree_open = 0;
    F.ui_tree_aborts++;
}

static int32_t fake_ui_end(struct canopus_ui_tree_v1 *tree)
{
    (void)tree;
    assert(F.ui_tree_depth > 0);
    F.ui_tree_depth--;
    return CANOPUS_UI_OK;
}

static int32_t fake_ui_nav_page(struct canopus_ui_tree_v1 *tree, uint32_t key,
                                const struct canopus_ui_navigation_page_props_v1 *props)
{
    (void)tree; (void)key; assert(props != NULL);
    F.ui_tree_depth++;
    F.ui_node_count++;
    return CANOPUS_UI_OK;
}

static int32_t fake_ui_section(struct canopus_ui_tree_v1 *tree, uint32_t key,
                               const struct canopus_ui_section_props_v1 *props)
{
    (void)tree; (void)key; assert(props != NULL);
    F.ui_tree_depth++;
    F.ui_node_count++;
    return CANOPUS_UI_OK;
}

static int32_t fake_ui_status_row(struct canopus_ui_tree_v1 *tree, uint32_t key,
                                  const struct canopus_ui_status_row_props_v1 *props)
{
    (void)tree; (void)key; assert(props != NULL);
    F.ui_node_count++;
    return CANOPUS_UI_OK;
}

static int32_t fake_ui_switch_row(struct canopus_ui_tree_v1 *tree, uint32_t key,
                                  const struct canopus_ui_switch_row_props_v1 *props)
{
    (void)tree; (void)key; assert(props != NULL);
    F.ui_node_count++;
    return CANOPUS_UI_OK;
}

static int32_t fake_ui_action_row(struct canopus_ui_tree_v1 *tree, uint32_t key,
                                  const struct canopus_ui_action_row_props_v1 *props)
{
    (void)tree; (void)key; assert(props != NULL);
    F.ui_node_count++;
    return CANOPUS_UI_OK;
}

static int32_t fake_ui_set_entry(const struct canopus_context_v1 *ctx,
                                 const struct canopus_ui_entry_v1 *entry)
{
    (void)ctx;
    if (entry == 0) {
        F.ui_entry_set = 0;
        memset(&F.ui_entry, 0, sizeof(F.ui_entry));
    } else {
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

    s_ui_obj.tree_begin = fake_ui_tree_begin;
    s_ui_obj.tree_commit = fake_ui_tree_commit;
    s_ui_obj.tree_abort = fake_ui_tree_abort;
    s_ui_obj.end = fake_ui_end;
    s_ui_obj.navigation_page = fake_ui_nav_page;
    s_ui_obj.section = fake_ui_section;
    s_ui_obj.status_row = fake_ui_status_row;
    s_ui_obj.switch_row = fake_ui_switch_row;
    s_ui_obj.action_row = fake_ui_action_row;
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
    /* Direct vtable call inside ready callback must succeed without bus reentrancy! */
    assert(luminkit_query_caps(&s_async_client, &caps) == LUMINKIT_OK);
    assert(caps.abi_major == LUMINKIT_ABI_MAJOR);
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

    /* Correct target succeeds */
    ctx = make_ctx("host-test", 0);
    assert(luminkit_core_prepare(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_OK);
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

    /* Activate LuminKit + Bus */
    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    assert(luminkit_bus_start(&ctx) == LUMINKIT_OK);
    luminkit_core_set_bridge_state(1u, 0u, LUMINKIT_BACKEND_STUB);
    assert(s_ready_event_seen == 1);
    assert(luminkit_client_is_bound(&s_async_client));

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
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_DISCOVER, &bad_req, sizeof(bad_req)) == 0);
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
    assert(ctx.bus->publish(&ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg)) == 0);
    assert(cmd_reply.result == LUMINKIT_OK);
    assert(strcmp(caps.target_id, "host-test") == 0);
    assert((caps.supported_mask & LUMINKIT_CAP_BUS_DISCOVERY) != 0u);

    /* Teardown publishes stopping event and invalidates stale client */
    luminkit_bus_stop(&ctx);
    assert(s_stop_event_seen == 1);
    assert(luminkit_core_deactivate(&ctx) == LUMINKIT_OK);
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
    F.notify_return_code = 0;

    memset(&nquota, 0, sizeof(nquota));
    nquota.struct_size = sizeof(nquota);
    assert(luminkit_notify_query_quota(&client, &nquota) == LUMINKIT_OK);
    assert(nquota.posted_total == 2u);
    assert(nquota.active_tracked == 1u);
    /* Non-dry-run cancel hits stub */
    assert(luminkit_notify_cancel(&client, n1) == LUMINKIT_ERR_NOT_IMPLEMENTED);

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
    tupd.label = "Focus On";
    tupd.has_state = 1u;
    tupd.state = LUMINKIT_TILE_STATE_BUSY;
    assert(luminkit_tile_update(&client, tid, &tupd) == LUMINKIT_OK);

    /* Bulk cleanup removes only mod_a resources and keeps mod_b's tile */
    int32_t removed = luminkit_unregister_owner(&client, "mod_a");
    assert(removed == (int32_t)(LUMINKIT_MAX_WIDGETS + 2u)); /* 16 widgets + 1 island + 1 notif */
    assert(luminkit_tile_set_state(&client, tid, LUMINKIT_TILE_STATE_INACTIVE) == LUMINKIT_OK);
    assert(luminkit_tile_unregister(&client, tid) == LUMINKIT_OK);

    luminkit_bus_stop(&ctx);
    assert(luminkit_core_deactivate(&ctx) == LUMINKIT_OK);
}

static void test_manager_ui_kv_and_status_record(void)
{
    struct canopus_context_v1 ctx = make_ctx("host-test", 1);
    struct canopus_ui_context_v1 *fake_ui = (struct canopus_ui_context_v1 *)(uintptr_t)0x5678u;
    struct canopus_ui_event_v1 evt;
    struct luminkit_config cfg;
    struct luminkit_quickapp_status qa;
    struct canopus_status_writer_v1 writer;
    uint8_t status_buf[CANOPUS_STATUS_RECORD_MAX];

    fake_reset();
    luminkit_core_reset_for_test();
    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    assert(luminkit_bus_start(&ctx) == LUMINKIT_OK);
    assert(luminkit_quickapp_start(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    luminkit_quickapp_get_status(&qa);
    assert(qa.svc_present == 1u);
    luminkit_core_set_bridge_state(1u, qa.feature_bound, qa.backend_state);

    /* Register Manager UI entry and walk open -> toggle -> details -> back -> close */
    assert(luminkit_manager_ui_register(&ctx) == LUMINKIT_OK);
    assert(F.ui_entry_set == 1);
    assert(F.launcher_register_calls == 0);

    assert(F.ui_entry.on_open(&ctx, fake_ui, F.ui_entry.user_data) == CANOPUS_UI_OK);
    assert(F.ui_tree_commits == 1);

    /* Toggle Widgets OFF (event_id = 1) and Probe ON (event_id = 6) */
    memset(&evt, 0, sizeof(evt));
    evt.type = CANOPUS_UI_EVENT_VALUE_CHANGED;
    evt.event_id = 1u;
    assert(F.ui_entry.on_event(&ctx, fake_ui, &evt, F.ui_entry.user_data) == CANOPUS_UI_OK);
    evt.event_id = 6u;
    assert(F.ui_entry.on_event(&ctx, fake_ui, &evt, F.ui_entry.user_data) == CANOPUS_UI_OK);

    /* Navigate to Details (event_id = 7), then on_back pops to Main (returns 0),
     * then second on_back closes page (returns 1) */
    evt.type = CANOPUS_UI_EVENT_ACTIVATE;
    evt.event_id = 7u;
    assert(F.ui_entry.on_event(&ctx, fake_ui, &evt, F.ui_entry.user_data) == CANOPUS_UI_OK);
    assert(F.ui_entry.on_back(&ctx, fake_ui, F.ui_entry.user_data) == 0);
    assert(F.ui_entry.on_back(&ctx, fake_ui, F.ui_entry.user_data) == 1);
    F.ui_entry.on_close(&ctx, F.ui_entry.user_data);
    assert(strstr(F.probe_buf, "ui_close") != NULL);

    /* Verify LMK1 status record */
    assert(canopus_status_writer_init(&writer, status_buf, sizeof(status_buf)) == 0);
    assert(luminkit_core_query_status_record(&writer) == 0);
    assert(canopus_status_writer_publish(&writer) == 0);
    assert(writer.used == 40u);
    assert(status_buf[0] == 'L' && status_buf[1] == 'M' &&
           status_buf[2] == 'K' && status_buf[3] == '1');

    /* Reactivate and confirm KV config persisted (widget=0, probe=1) */
    luminkit_manager_ui_unregister(&ctx);
    luminkit_bus_stop(&ctx);
    assert(luminkit_core_deactivate(&ctx) == LUMINKIT_OK);
    assert(luminkit_core_activate(&ctx, luminkit_target_get()) == LUMINKIT_OK);
    luminkit_core_get_config(&cfg);
    assert(cfg.widget_enabled == 0u);
    assert(cfg.probe_log_enabled == 1u);
}

int main(void)
{
    test_lifecycle_and_target_guard();
    test_bus_discovery_and_cmd();
    test_four_domains_and_edge_cases();
    test_manager_ui_kv_and_status_record();
    printf("PASS: all LuminKit host tests passed\n");
    return 0;
}
