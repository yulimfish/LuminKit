/*
 * luminkit_demo.c — Companion Canopus consumer module for LuminKit debugging.
 *
 * Demonstrates how another Canopus module discovers LuminKit over ctx->bus
 * (both synchronously via luminkit_client_discover and asynchronously via
 * luminkit/ready), queries target capabilities, exercises all four capability
 * domains (Widget, Notification, Super Island, Quick Tile), and writes a
 * machine-readable probe log (`demo_probe.txt`) for Mirage verification.
 */
#include "canopus_module_entry.h"
#include "canopus_memory.h"
#include "luminkit_client.h"
#include "luminkit_widget_dsl.h"

#define DEMO_MODULE_ID "luminkit_demo"
#define DEMO_MAGIC     UINT32_C(0x314B4D44) /* "DMK1" */

#ifndef CANOPUS_TARGET_ID
#define CANOPUS_TARGET_ID "host-test"
#endif

static struct luminkit_client s_client;
static const struct canopus_context_v1 *s_ctx = 0;
static int32_t s_ready_sub = -1;
static int32_t s_stop_sub = -1;
static int32_t s_toggle_tile_id = 0;
static int32_t s_action_tile_id = 0;
static int32_t s_metric_widget_id = 0;
static int32_t s_card_widget_id = 0;
static int32_t s_custom_widget_id = 0;
static uint32_t s_metric_clicks = 0u;
static uint32_t s_custom_pct = 60u;
static uint32_t s_runs = 0u;
static uint32_t s_passed_checks = 0u;
static uint32_t s_total_checks = 0u;
static int32_t s_last_rc = 0;

/* Stock com.xiaomi.miwear.flashlight app_id=0x1A, page_id=0 (verified identical
 * across p67 3.101.043, q66 4.100.211, and q66 4.100.230). */
#define DEMO_TARGET_PAGE_APP_ID  UINT32_C(0x001A)
#define DEMO_TARGET_PAGE_PAGE_ID UINT32_C(0x0000)

static void append_str(char *buf, uint32_t *pos, uint32_t cap, const char *s)
{
    uint32_t i = 0u;
    if (s == 0) return;
    while (s[i] != '\0' && *pos + 1u < cap) {
        buf[(*pos)++] = s[i++];
    }
    buf[*pos] = '\0';
}

static void append_u32(char *buf, uint32_t *pos, uint32_t cap, uint32_t v)
{
    char digits[12];
    uint32_t n = 0u;
    uint32_t i;
    do {
        digits[n++] = (char)('0' + (v % 10u));
        v /= 10u;
    } while (v != 0u);
    for (i = 0u; i < n && *pos + 1u < cap; i++) {
        buf[(*pos)++] = digits[n - 1u - i];
    }
    buf[*pos] = '\0';
}

static void write_probe(const struct canopus_context_v1 *ctx, const char *line)
{
    int32_t fd;
    uint32_t len = 0u;
    if (ctx == 0 || !canopus_services_has(ctx, CANOPUS_SVC_FS, 1) ||
        ctx->fs == 0 || ctx->fs->open == 0 ||
        ctx->fs->write == 0 || ctx->fs->close == 0) {
        return;
    }
    while (line[len] != '\0' && len < 220u) len++;
    fd = ctx->fs->open(ctx, "demo_probe.txt",
                       CANOPUS_FS_WRITE | CANOPUS_FS_APPEND | CANOPUS_FS_CREATE);
    if (fd < 0) return;
    (void)ctx->fs->write(ctx, fd, line, len);
    (void)ctx->fs->close(ctx, fd);
}

static void on_demo_toggle_click(int32_t tile_id, uint32_t current_state, void *user_data)
{
    struct luminkit_tile_update_v1 upd;
    uint32_t next_state = (current_state == LUMINKIT_TILE_STATE_ACTIVE)
        ? LUMINKIT_TILE_STATE_INACTIVE
        : LUMINKIT_TILE_STATE_ACTIVE;
    int32_t rc;
    char line[128];
    uint32_t pos = 0u;
    (void)user_data;

    canopus_memset(&upd, 0, sizeof(upd));
    upd.struct_size = sizeof(upd);
    upd.label = (next_state == LUMINKIT_TILE_STATE_ACTIVE) ? "LK ON" : "LK OFF";
    upd.subtitle = (next_state == LUMINKIT_TILE_STATE_ACTIVE) ? "Active" : "Hold:Page";
    upd.state = next_state;
    upd.has_state = 1u;
    rc = luminkit_tile_update(&s_client, tile_id, &upd);

    line[0] = '\0';
    append_str(line, &pos, sizeof(line), "TILE_CLICK key=demo_toggle state=");
    append_u32(line, &pos, sizeof(line), next_state);
    append_str(line, &pos, sizeof(line), " rc=");
    append_u32(line, &pos, sizeof(line), rc == 0 ? 0u : 1u);
    append_str(line, &pos, sizeof(line), "\n");
    write_probe(s_ctx, line);
}

static void on_demo_toggle_long_press(int32_t tile_id, uint32_t current_state, void *user_data)
{
    int32_t rc;
    char line[128];
    uint32_t pos = 0u;
    (void)tile_id;
    (void)user_data;

    rc = luminkit_open_page(&s_client, DEMO_TARGET_PAGE_APP_ID, DEMO_TARGET_PAGE_PAGE_ID);

    line[0] = '\0';
    append_str(line, &pos, sizeof(line), "TILE_LONG_PRESS key=demo_toggle state=");
    append_u32(line, &pos, sizeof(line), current_state);
    append_str(line, &pos, sizeof(line), " open_rc=");
    append_u32(line, &pos, sizeof(line), rc == 0 ? 0u : 1u);
    append_str(line, &pos, sizeof(line), "\n");
    write_probe(s_ctx, line);
}

static void on_demo_action_click(int32_t tile_id, uint32_t current_state, void *user_data)
{
    int32_t rc;
    char line[128];
    uint32_t pos = 0u;
    (void)tile_id;
    (void)current_state;
    (void)user_data;

    rc = luminkit_open_page(&s_client, DEMO_TARGET_PAGE_APP_ID, DEMO_TARGET_PAGE_PAGE_ID);

    line[0] = '\0';
    append_str(line, &pos, sizeof(line), "TILE_ACTION_CLICK key=demo_page open_rc=");
    append_u32(line, &pos, sizeof(line), rc == 0 ? 0u : 1u);
    append_str(line, &pos, sizeof(line), "\n");
    write_probe(s_ctx, line);
}

static void register_live_tiles(const struct canopus_context_v1 *ctx,
                                const struct luminkit_capabilities_v1 *caps)
{
    struct luminkit_tile_desc_v1 tdesc;
    char line[128];
    uint32_t pos = 0u;

    if (caps == 0 || caps->tile_backend != LUMINKIT_BACKEND_NATIVE) {
        return;
    }

    canopus_memset(&tdesc, 0, sizeof(tdesc));
    tdesc.struct_size = sizeof(tdesc);
    tdesc.owner_id = DEMO_MODULE_ID;
    tdesc.tile_key = "demo_toggle";
    tdesc.label = "LK OFF";
    tdesc.subtitle = "Hold:Page";
    tdesc.tile_kind = LUMINKIT_TILE_KIND_TOGGLE;
    tdesc.initial_state = LUMINKIT_TILE_STATE_INACTIVE;
    tdesc.flags = LUMINKIT_TILE_FLAG_LONG_PRESS;
    tdesc.on_click = on_demo_toggle_click;
    tdesc.on_long_press = on_demo_toggle_long_press;
    s_toggle_tile_id = luminkit_tile_register(&s_client, &tdesc);

    canopus_memset(&tdesc, 0, sizeof(tdesc));
    tdesc.struct_size = sizeof(tdesc);
    tdesc.owner_id = DEMO_MODULE_ID;
    tdesc.tile_key = "demo_page";
    tdesc.label = "LK Page";
    tdesc.subtitle = "Tap:Open";
    tdesc.tile_kind = LUMINKIT_TILE_KIND_ACTION;
    tdesc.initial_state = LUMINKIT_TILE_STATE_INACTIVE;
    tdesc.flags = 0u;
    tdesc.on_click = on_demo_action_click;
    s_action_tile_id = luminkit_tile_register(&s_client, &tdesc);

    line[0] = '\0';
    append_str(line, &pos, sizeof(line), "LIVE_TILES toggle=");
    append_u32(line, &pos, sizeof(line), s_toggle_tile_id > 0 ? (uint32_t)s_toggle_tile_id : 0u);
    append_str(line, &pos, sizeof(line), " action=");
    append_u32(line, &pos, sizeof(line), s_action_tile_id > 0 ? (uint32_t)s_action_tile_id : 0u);
    append_str(line, &pos, sizeof(line), "\n");
    write_probe(ctx, line);
}

static void on_demo_widget_action(int32_t widget_id, uint32_t action_code, void *user_data)
{
    uint32_t widget_tag = (uint32_t)(uintptr_t)user_data;
    char line[160];
    uint32_t pos = 0u;

    if (widget_tag == 1u && action_code == LUMINKIT_WIDGET_ACTION_CLICK) {
        struct luminkit_widget_update_v1 wupd;
        char val_buf[24];
        uint32_t vpos = 0u;
        int32_t rc;

        s_metric_clicks++;
        val_buf[0] = '\0';
        append_u32(val_buf, &vpos, sizeof(val_buf), 42u + s_metric_clicks);

        canopus_memset(&wupd, 0, sizeof(wupd));
        wupd.struct_size = sizeof(wupd);
        wupd.subtitle = "Updated";
        wupd.payload = val_buf;
        wupd.payload_len = vpos;
        rc = luminkit_widget_update(&s_client, widget_id, &wupd);

        line[0] = '\0';
        append_str(line, &pos, sizeof(line), "WIDGET_ACTION key=demo_metric code=0 count=");
        append_u32(line, &pos, sizeof(line), s_metric_clicks);
        append_str(line, &pos, sizeof(line), " rc=");
        append_u32(line, &pos, sizeof(line), rc == 0 ? 0u : 1u);
        append_str(line, &pos, sizeof(line), "\n");
        write_probe(s_ctx, line);
        return;
    }

    if (widget_tag == 1u && action_code == LUMINKIT_WIDGET_ACTION_LONG_PRESS) {
        int32_t rc = luminkit_open_page(&s_client, DEMO_TARGET_PAGE_APP_ID, DEMO_TARGET_PAGE_PAGE_ID);
        line[0] = '\0';
        append_str(line, &pos, sizeof(line), "WIDGET_ACTION key=demo_metric code=1 open_rc=");
        append_u32(line, &pos, sizeof(line), rc == 0 ? 0u : 1u);
        append_str(line, &pos, sizeof(line), "\n");
        write_probe(s_ctx, line);
        return;
    }

    if (widget_tag == 2u) {
        if (action_code == 10u) {
            struct luminkit_widget_patch_v1 patch;
            struct luminkit_widget_node_patch_v1 pnodes[2];
            char pct_buf[16];
            uint32_t ppos = 0u;
            int32_t rc;

            s_custom_pct = (s_custom_pct >= 100u) ? 20u : (s_custom_pct + 20u);
            pct_buf[0] = '\0';
            append_u32(pct_buf, &ppos, sizeof(pct_buf), s_custom_pct);
            append_str(pct_buf, &ppos, sizeof(pct_buf), "%");

            luminkit_patch_init(&patch, pnodes);
            (void)luminkit_patch_add_text(&patch, 1u, pct_buf);
            (void)luminkit_patch_add_bar(&patch, 2u, (int32_t)s_custom_pct);
            rc = luminkit_widget_patch_nodes(&s_client, widget_id, &patch);

            line[0] = '\0';
            append_str(line, &pos, sizeof(line), "WIDGET_ACTION key=demo_custom code=10 val=");
            append_u32(line, &pos, sizeof(line), s_custom_pct);
            append_str(line, &pos, sizeof(line), " rc=");
            append_u32(line, &pos, sizeof(line), rc == 0 ? 0u : 1u);
            append_str(line, &pos, sizeof(line), "\n");
            write_probe(s_ctx, line);
            return;
        }
        if (action_code == 11u) {
            int32_t rc = luminkit_open_page(&s_client, DEMO_TARGET_PAGE_APP_ID, DEMO_TARGET_PAGE_PAGE_ID);
            line[0] = '\0';
            append_str(line, &pos, sizeof(line), "WIDGET_ACTION key=demo_custom code=11 open_rc=");
            append_u32(line, &pos, sizeof(line), rc == 0 ? 0u : 1u);
            append_str(line, &pos, sizeof(line), "\n");
            write_probe(s_ctx, line);
            return;
        }
        return;
    }

    if (widget_tag == 0u && action_code == LUMINKIT_WIDGET_ACTION_CLICK) {
        int32_t rc = luminkit_open_page(&s_client, DEMO_TARGET_PAGE_APP_ID, DEMO_TARGET_PAGE_PAGE_ID);
        line[0] = '\0';
        append_str(line, &pos, sizeof(line), "WIDGET_ACTION key=demo_card code=0 open_rc=");
        append_u32(line, &pos, sizeof(line), rc == 0 ? 0u : 1u);
        append_str(line, &pos, sizeof(line), "\n");
        write_probe(s_ctx, line);
    }
}

static void register_live_widgets(const struct canopus_context_v1 *ctx,
                                  const struct luminkit_capabilities_v1 *caps)
{
    struct luminkit_widget_desc_v1 wdesc;
    struct luminkit_widget_canvas_v1 canvas;
    struct luminkit_widget_node_v1 nodes[LUMINKIT_WIDGET_MAX_NODES];
    int32_t hdr_row;
    int32_t act_row;
    int32_t idx;
    char line[160];
    uint32_t pos = 0u;

    if (caps == 0 || caps->widget_backend != LUMINKIT_BACKEND_NATIVE) {
        return;
    }

    s_custom_pct = 60u;

    canopus_memset(&wdesc, 0, sizeof(wdesc));
    wdesc.struct_size = sizeof(wdesc);
    wdesc.owner_id = DEMO_MODULE_ID;
    wdesc.widget_key = "demo_metric";
    wdesc.title = "LK Metric";
    wdesc.subtitle = "Tap:Refresh";
    wdesc.size_class = LUMINKIT_WIDGET_SIZE_MEDIUM;
    wdesc.layout_kind = LUMINKIT_WIDGET_LAYOUT_METRIC;
    wdesc.flags = LUMINKIT_WIDGET_FLAG_INTERACTIVE;
    wdesc.payload = "42";
    wdesc.payload_len = 2u;
    wdesc.on_action = on_demo_widget_action;
    wdesc.user_data = (void *)(uintptr_t)1u;
    s_metric_widget_id = luminkit_widget_register(&s_client, &wdesc);

    canopus_memset(&wdesc, 0, sizeof(wdesc));
    wdesc.struct_size = sizeof(wdesc);
    wdesc.owner_id = DEMO_MODULE_ID;
    wdesc.widget_key = "demo_card";
    wdesc.title = "LK Card";
    wdesc.subtitle = "Tap:Open";
    wdesc.size_class = LUMINKIT_WIDGET_SIZE_COMPACT;
    wdesc.layout_kind = LUMINKIT_WIDGET_LAYOUT_CARD;
    wdesc.flags = LUMINKIT_WIDGET_FLAG_INTERACTIVE;
    wdesc.payload = "Ready";
    wdesc.payload_len = 5u;
    wdesc.on_action = on_demo_widget_action;
    wdesc.user_data = 0;
    s_card_widget_id = luminkit_widget_register(&s_client, &wdesc);

    /* 3. Free-form declarative custom widget built via luminkit_widget_dsl.h */
    luminkit_canvas_init(&canvas, nodes, LUMINKIT_WCOORD_AUTO, 148);
    luminkit_canvas_set_style(&canvas, UINT32_C(0x00141E30), 255u, 28u);
    luminkit_canvas_set_border(&canvas, UINT32_C(0x002E5AAC), 2u, 255u);
    luminkit_canvas_set_padding(&canvas, 14u, 12u, 14u, 12u);
    luminkit_canvas_set_layout(&canvas, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_START, 10u, 0u, 0u);

    hdr_row = luminkit_canvas_add_box(&canvas, -1, 0u, LUMINKIT_WCOORD_AUTO, 32, 0u, 0u, 0u);
    luminkit_node_set_box_layout(&canvas, hdr_row, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 6u, 0u, 0u);
    idx = luminkit_canvas_add_label(&canvas, (int8_t)hdr_row, 0u, "Custom",
                                    UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
    luminkit_node_set_size(&canvas, idx, LUMINKIT_WCOORD_PCT(60), 30);
    idx = luminkit_canvas_add_label(&canvas, (int8_t)hdr_row, 1u, "60%",
                                    UINT32_C(0x0018B87A), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_RIGHT);
    luminkit_node_set_size(&canvas, idx, LUMINKIT_WCOORD_AUTO, 30);

    (void)luminkit_canvas_add_bar(&canvas, -1, 2u, LUMINKIT_WCOORD_AUTO, 16,
                                  0, 100, 60, UINT32_C(0x0022304A), UINT32_C(0x0018B87A), 8u);

    act_row = luminkit_canvas_add_box(&canvas, -1, 0u, LUMINKIT_WCOORD_AUTO, 42, 0u, 0u, 0u);
    luminkit_node_set_box_layout(&canvas, act_row, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 10u, 0u, 0u);
    (void)luminkit_canvas_add_button(&canvas, (int8_t)act_row, 3u, "+20%",
                                     LUMINKIT_WCOORD_PCT(48), 40,
                                     UINT32_C(0x00277AF7), UINT32_C(0x00FFFFFF),
                                     LUMINKIT_WFONT_SMALL, 18u, 10u);
    (void)luminkit_canvas_add_button(&canvas, (int8_t)act_row, 4u, "Open",
                                     LUMINKIT_WCOORD_PCT(48), 40,
                                     UINT32_C(0x00E68A00), UINT32_C(0x00FFFFFF),
                                     LUMINKIT_WFONT_SMALL, 18u, 11u);

    canopus_memset(&wdesc, 0, sizeof(wdesc));
    wdesc.struct_size = sizeof(wdesc);
    wdesc.owner_id = DEMO_MODULE_ID;
    wdesc.widget_key = "demo_custom";
    wdesc.title = "LK Custom";
    wdesc.size_class = LUMINKIT_WIDGET_SIZE_MEDIUM;
    wdesc.layout_kind = LUMINKIT_WIDGET_LAYOUT_CUSTOM;
    wdesc.flags = LUMINKIT_WIDGET_FLAG_INTERACTIVE;
    wdesc.payload = &canvas;
    wdesc.payload_len = (uint32_t)sizeof(canvas);
    wdesc.on_action = on_demo_widget_action;
    wdesc.user_data = (void *)(uintptr_t)2u;
    s_custom_widget_id = luminkit_widget_register(&s_client, &wdesc);

    line[0] = '\0';
    append_str(line, &pos, sizeof(line), "LIVE_WIDGETS metric=");
    append_u32(line, &pos, sizeof(line), s_metric_widget_id > 0 ? (uint32_t)s_metric_widget_id : 0u);
    append_str(line, &pos, sizeof(line), " card=");
    append_u32(line, &pos, sizeof(line), s_card_widget_id > 0 ? (uint32_t)s_card_widget_id : 0u);
    append_str(line, &pos, sizeof(line), " custom=");
    append_u32(line, &pos, sizeof(line), s_custom_widget_id > 0 ? (uint32_t)s_custom_widget_id : 0u);
    append_str(line, &pos, sizeof(line), "\n");
    write_probe(ctx, line);
}

static void run_smoke_suite(const struct canopus_context_v1 *ctx, int allow_bus_publish)
{
    struct luminkit_capabilities_v1 caps;
    struct luminkit_widget_desc_v1 wdesc;
    struct luminkit_widget_update_v1 wupd;
    struct luminkit_notification_req_v1 nreq;
    struct luminkit_notification_quota_v1 nquota;
    struct luminkit_island_desc_v1 idesc;
    struct luminkit_island_update_v1 iupd;
    struct luminkit_tile_desc_v1 tdesc;
    struct luminkit_tile_update_v1 tupd;
    struct luminkit_cmd_reply_v1 cmd_reply;
    struct luminkit_cmd_msg_v1 cmd_msg;
    int32_t rc;
    int32_t wid = 0;
    int32_t nid = 0;
    int32_t iid = 0;
    int32_t tid = 0;
    uint32_t pass = 0u;
    uint32_t total = 0u;
    char report[224];
    uint32_t pos = 0u;

    s_runs++;
    if (!luminkit_client_is_bound(&s_client)) {
        s_last_rc = LUMINKIT_ERR_STATE;
        write_probe(ctx, "DISCOVER_WAIT\n");
        return;
    }

    /* 1. Capability query (must report BUS_DISCOVERY even inside luminkit/ready!) */
    total++;
    canopus_memset(&caps, 0, sizeof(caps));
    caps.struct_size = sizeof(caps);
    rc = luminkit_query_caps(&s_client, &caps);
    if (rc == LUMINKIT_OK && caps.abi_major == LUMINKIT_ABI_MAJOR &&
        caps.target_id[0] != '\0' &&
        (caps.supported_mask & LUMINKIT_CAP_BUS_DISCOVERY) != 0u) {
        pass++;
    } else {
        s_last_rc = rc != LUMINKIT_OK ? rc : LUMINKIT_ERR_STATE;
    }

    /* 2. Fail-closed stub check on unimplemented Super Island backend */
    total++;
    canopus_memset(&idesc, 0, sizeof(idesc));
    idesc.struct_size = sizeof(idesc);
    idesc.owner_id = DEMO_MODULE_ID;
    idesc.island_key = "demo_stub_check";
    idesc.title = "Demo Stub";
    idesc.template_kind = LUMINKIT_ISLAND_TPL_PILL;
    idesc.flags = 0u;
    rc = luminkit_island_publish(&s_client, &idesc);
    if (rc == LUMINKIT_ERR_NOT_IMPLEMENTED) {
        pass++;
    } else {
        s_last_rc = rc;
    }

    /* 3. Widget dry-run full lifecycle: register -> update -> unregister */
    total++;
    canopus_memset(&wdesc, 0, sizeof(wdesc));
    wdesc.struct_size = sizeof(wdesc);
    wdesc.owner_id = DEMO_MODULE_ID;
    wdesc.widget_key = "demo_widget";
    wdesc.title = "Heart Rate Card";
    wdesc.size_class = LUMINKIT_WIDGET_SIZE_MEDIUM;
    wdesc.layout_kind = LUMINKIT_WIDGET_LAYOUT_CARD;
    wdesc.flags = LUMINKIT_WIDGET_FLAG_DRY_RUN;
    wid = luminkit_widget_register(&s_client, &wdesc);
    if (wid > 0) {
        canopus_memset(&wupd, 0, sizeof(wupd));
        wupd.struct_size = sizeof(wupd);
        wupd.title = "Heart Rate 72";
        if (luminkit_widget_update(&s_client, wid, &wupd) == LUMINKIT_OK &&
            luminkit_widget_unregister(&s_client, wid) == LUMINKIT_OK) {
            pass++;
        }
    }

    /* 4. Notification dry-run post + quota query + cancel */
    total++;
    canopus_memset(&nreq, 0, sizeof(nreq));
    nreq.struct_size = sizeof(nreq);
    nreq.owner_id = DEMO_MODULE_ID;
    nreq.tag = "demo_tag";
    nreq.title = "LuminKit Demo";
    nreq.body = "Dry-run notification contract check";
    nreq.priority = LUMINKIT_NOTIFY_PRIORITY_DEFAULT;
    nreq.flags = LUMINKIT_NOTIFY_FLAG_DRY_RUN | LUMINKIT_NOTIFY_FLAG_REPLACE_TAG;
    nid = luminkit_notify_post(&s_client, &nreq);
    canopus_memset(&nquota, 0, sizeof(nquota));
    nquota.struct_size = sizeof(nquota);
    if (nid > 0 &&
        luminkit_notify_query_quota(&s_client, &nquota) == LUMINKIT_OK &&
        nquota.posted_total >= 1u &&
        luminkit_notify_cancel(&s_client, nid) == LUMINKIT_OK) {
        pass++;
    }

    /* 5. Super Island dry-run lifecycle: publish -> update -> dismiss */
    total++;
    canopus_memset(&idesc, 0, sizeof(idesc));
    idesc.struct_size = sizeof(idesc);
    idesc.owner_id = DEMO_MODULE_ID;
    idesc.island_key = "demo_timer";
    idesc.title = "Timer";
    idesc.short_text = "02:00";
    idesc.template_kind = LUMINKIT_ISLAND_TPL_TIMER;
    idesc.progress_permille = 250u;
    idesc.flags = LUMINKIT_ISLAND_FLAG_DRY_RUN | LUMINKIT_ISLAND_FLAG_EXPANDABLE;
    iid = luminkit_island_publish(&s_client, &idesc);
    if (iid > 0) {
        canopus_memset(&iupd, 0, sizeof(iupd));
        iupd.struct_size = sizeof(iupd);
        iupd.short_text = "01:30";
        iupd.progress_permille = 500u;
        iupd.update_mask = LUMINKIT_ISLAND_UPD_PROGRESS;
        if (luminkit_island_update(&s_client, iid, &iupd) == LUMINKIT_OK &&
            luminkit_island_dismiss(&s_client, iid) == LUMINKIT_OK) {
            pass++;
        }
    }

    /* 6. Quick Tile dry-run lifecycle: register -> set_state -> unregister */
    total++;
    canopus_memset(&tdesc, 0, sizeof(tdesc));
    tdesc.struct_size = sizeof(tdesc);
    tdesc.owner_id = DEMO_MODULE_ID;
    tdesc.tile_key = "demo_flashlight";
    tdesc.label = "Demo Tile";
    tdesc.tile_kind = LUMINKIT_TILE_KIND_TOGGLE;
    tdesc.initial_state = LUMINKIT_TILE_STATE_INACTIVE;
    tdesc.flags = LUMINKIT_TILE_FLAG_DRY_RUN;
    tid = luminkit_tile_register(&s_client, &tdesc);
    if (tid > 0 &&
        luminkit_tile_set_state(&s_client, tid, LUMINKIT_TILE_STATE_ACTIVE) == LUMINKIT_OK &&
        luminkit_tile_unregister(&s_client, tid) == LUMINKIT_OK) {
        pass++;
    }

    /* 7. Bus command envelope (forward activation) or non-reentrancy check (in ready cb) */
    total++;
    canopus_memset(&cmd_reply, 0, sizeof(cmd_reply));
    cmd_reply.struct_size = sizeof(cmd_reply);
    canopus_memset(&cmd_msg, 0, sizeof(cmd_msg));
    cmd_msg.magic = LUMINKIT_MAGIC_CMD;
    cmd_msg.struct_size = sizeof(cmd_msg);
    cmd_msg.abi_major = LUMINKIT_ABI_MAJOR;
    cmd_msg.abi_minor = LUMINKIT_ABI_MINOR;
    if (allow_bus_publish) {
        int32_t cmd_tid;
        cmd_msg.op = LUMINKIT_CMD_TILE_REG;
        cmd_msg.in_data = &tdesc;
        cmd_msg.reply = &cmd_reply;
        rc = ctx->bus->publish(ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg));
        cmd_tid = cmd_reply.result;
        if (rc >= 0 && cmd_tid > 0) {
            canopus_memset(&tupd, 0, sizeof(tupd));
            tupd.struct_size = sizeof(tupd);
            tupd.label = "Cmd Tile";
            tupd.has_state = 1u;
            tupd.state = LUMINKIT_TILE_STATE_BUSY;
            cmd_msg.op = LUMINKIT_CMD_TILE_UPDATE;
            cmd_msg.handle_id = cmd_tid;
            cmd_msg.in_data = &tupd;
            rc = ctx->bus->publish(ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg));
            if (rc >= 0 && cmd_reply.result == LUMINKIT_OK) {
                cmd_msg.op = LUMINKIT_CMD_TILE_UNREG;
                cmd_msg.in_data = 0;
                rc = ctx->bus->publish(ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg));
                if (rc >= 0 && cmd_reply.result == LUMINKIT_OK) {
                    pass++;
                }
            }
        }
    } else {
        /* Inside luminkit/ready callback: Canopus bus forbids recursive publish (BUSY),
         * proving direct vtable delivery works where bus publish cannot. */
        cmd_msg.op = LUMINKIT_CMD_QUERY_CAPS;
        cmd_msg.out_data = &caps;
        cmd_msg.reply = &cmd_reply;
        rc = ctx->bus->publish(ctx, LUMINKIT_BUS_TOPIC_CMD, &cmd_msg, sizeof(cmd_msg));
        if (rc == CANOPUS_SVC_ERR_BUSY) {
            pass++;
        }
    }

    /* 8. Owner bulk cleanup across multiple domains */
    total++;
    wid = luminkit_widget_register(&s_client, &wdesc);
    iid = luminkit_island_publish(&s_client, &idesc);
    if (wid > 0 && iid > 0 &&
        luminkit_unregister_owner(&s_client, DEMO_MODULE_ID) == 2 &&
        luminkit_widget_unregister(&s_client, wid) == LUMINKIT_ERR_NOTFOUND &&
        luminkit_island_dismiss(&s_client, iid) == LUMINKIT_ERR_NOTFOUND) {
        pass++;
    }

    s_passed_checks = pass;
    s_total_checks = total;
    if (pass == total) s_last_rc = LUMINKIT_OK;

    report[0] = '\0';
    append_str(report, &pos, sizeof(report), "PASS ");
    append_u32(report, &pos, sizeof(report), pass);
    append_str(report, &pos, sizeof(report), "/");
    append_u32(report, &pos, sizeof(report), total);
    append_str(report, &pos, sizeof(report), " mode=");
    append_str(report, &pos, sizeof(report), allow_bus_publish ? "discover" : "ready");
    append_str(report, &pos, sizeof(report), " target=");
    append_str(report, &pos, sizeof(report), caps.target_id);
    append_str(report, &pos, sizeof(report), " gen=");
    append_u32(report, &pos, sizeof(report), caps.generation);
    append_str(report, &pos, sizeof(report), "\n");
    write_probe(ctx, report);

    register_live_tiles(ctx, &caps);
    register_live_widgets(ctx, &caps);
}

static void on_luminkit_ready(const struct canopus_context_v1 *ctx,
                              const char *topic,
                              const void *payload,
                              uint32_t len,
                              void *user_data)
{
    (void)topic;
    (void)user_data;
    if (luminkit_client_bind_ready_event(payload, len, &s_client) == LUMINKIT_OK) {
        run_smoke_suite(ctx, 0);
    }
}

static void on_luminkit_stopping(const struct canopus_context_v1 *ctx,
                                 const char *topic,
                                 const void *payload,
                                 uint32_t len,
                                 void *user_data)
{
    (void)ctx;
    (void)topic;
    (void)payload;
    (void)len;
    (void)user_data;
    luminkit_client_reset(&s_client);
}

static int32_t demo_prepare(const struct canopus_context_v1 *ctx)
{
    (void)ctx;
    return 0;
}

static int32_t demo_activate(const struct canopus_context_v1 *ctx)
{
    s_ctx = ctx;
    s_toggle_tile_id = 0;
    s_action_tile_id = 0;
    s_metric_widget_id = 0;
    s_card_widget_id = 0;
    s_metric_clicks = 0u;
    luminkit_client_reset(&s_client);
    s_passed_checks = 0u;
    s_total_checks = 0u;
    s_last_rc = 0;

    if (canopus_services_has(ctx, CANOPUS_SVC_BUS, 1) &&
        ctx->bus != 0 && ctx->bus->subscribe != 0) {
        s_ready_sub = ctx->bus->subscribe(ctx, LUMINKIT_BUS_TOPIC_READY,
                                          on_luminkit_ready, 0);
        s_stop_sub = ctx->bus->subscribe(ctx, LUMINKIT_BUS_TOPIC_STOPPING,
                                         on_luminkit_stopping, 0);
    }

    if (luminkit_client_discover(ctx, &s_client) == LUMINKIT_OK) {
        run_smoke_suite(ctx, 1);
    } else {
        write_probe(ctx, "WAITING_FOR_LUMINKIT\n");
    }
    return 0;
}

static int32_t demo_deactivate(const struct canopus_context_v1 *ctx)
{
    if (luminkit_client_is_bound(&s_client)) {
        (void)luminkit_unregister_owner(&s_client, DEMO_MODULE_ID);
    }
    if (canopus_services_has(ctx, CANOPUS_SVC_BUS, 1) &&
        ctx->bus != 0 && ctx->bus->unsubscribe != 0) {
        if (s_stop_sub >= 0) (void)ctx->bus->unsubscribe(ctx, s_stop_sub);
        if (s_ready_sub >= 0) (void)ctx->bus->unsubscribe(ctx, s_ready_sub);
    }
    s_stop_sub = -1;
    s_ready_sub = -1;
    s_toggle_tile_id = 0;
    s_action_tile_id = 0;
    s_metric_widget_id = 0;
    s_card_widget_id = 0;
    s_ctx = 0;
    luminkit_client_reset(&s_client);
    return 0;
}

static int32_t demo_stop(const struct canopus_context_v1 *ctx)
{
    return demo_deactivate(ctx);
}

static int32_t demo_query(struct canopus_status_writer_v1 *writer)
{
    if (writer == 0) return -1;
    if (canopus_status_put_u32(writer, DEMO_MAGIC) != 0) return -1;
    if (canopus_status_put_u32(writer, s_runs) != 0) return -1;
    if (canopus_status_put_u32(writer, s_passed_checks) != 0) return -1;
    if (canopus_status_put_u32(writer, s_total_checks) != 0) return -1;
    if (canopus_status_put_u32(writer, (uint32_t)s_last_rc) != 0) return -1;
    return 0;
}

static const struct canopus_module_descriptor_v1 s_descriptor = {
    sizeof(struct canopus_module_descriptor_v1),
    CANOPUS_ABI_MAJOR,
    CANOPUS_ABI_MINOR,
    0u,
    DEMO_MODULE_ID,
    "0.1.0",
    "luminkit-demo-v1",
    CANOPUS_TARGET_ID,
    demo_prepare,
    demo_activate,
    demo_deactivate,
    demo_stop,
    demo_query,
    0,
    0,
};

CANOPUS_MODULE_ENTRY(s_descriptor)
