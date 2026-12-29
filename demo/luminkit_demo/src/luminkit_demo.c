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
#include "luminkit_widget_presets.h"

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
static int32_t s_sc_pager_id = 0;
static int32_t s_sc_wids[6];
static uint32_t s_sc_cnt = 0u;
static uint32_t s_sc_suite = 0u;
static uint16_t s_sc_deck_w = 326u;
static struct luminkit_widget_node_v1 s_sc_nodes[LUMINKIT_WIDGET_MAX_NODES];
static struct luminkit_draw_cmd_v1 s_sc_draws[LUMINKIT_WIDGET_MAX_DRAW_CMDS];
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

static int read_showcase_mode(const struct canopus_context_v1 *ctx, uint32_t *out_suite)
{
    int32_t fd;
    char ch = '1';
    int32_t n;
    if (out_suite != 0) *out_suite = 1u;
    if (ctx == 0 || !canopus_services_has(ctx, CANOPUS_SVC_FS, 1) ||
        ctx->fs == 0 || ctx->fs->open == 0 ||
        ctx->fs->read == 0 || ctx->fs->close == 0) {
        return 0;
    }
    fd = ctx->fs->open(ctx, "showcase.mode", CANOPUS_FS_READ);
    if (fd < 0) return 0;
    n = ctx->fs->read(ctx, fd, &ch, 1u);
    (void)ctx->fs->close(ctx, fd);
    if (n >= 1 && ch >= '1' && ch <= '5' && out_suite != 0) {
        *out_suite = (uint32_t)(ch - '0');
    }
    return 1;
}

static char read_notify_focus_mode(const struct canopus_context_v1 *ctx)
{
    int32_t fd;
    char ch = '\0';
    int32_t n;
    if (ctx == 0 || !canopus_services_has(ctx, CANOPUS_SVC_FS, 1) ||
        ctx->fs == 0 || ctx->fs->open == 0 ||
        ctx->fs->read == 0 || ctx->fs->close == 0) {
        return '\0';
    }
    fd = ctx->fs->open(ctx, "notify_focus.mode", CANOPUS_FS_READ);
    if (fd < 0) return '\0';
    n = ctx->fs->read(ctx, fd, &ch, 1u);
    (void)ctx->fs->close(ctx, fd);
    if (n >= 1 && (ch == 'N' || ch == 'F' || ch == 'B')) return ch;
    return '\0';
}

static const char *probe_existing_file(const struct canopus_context_v1 *ctx, const char *path)
{
    int32_t fd;
    if (ctx == 0 || !canopus_services_has(ctx, CANOPUS_SVC_FS, 1) ||
        ctx->fs == 0 || ctx->fs->open == 0 || ctx->fs->close == 0) {
        return 0;
    }
    fd = ctx->fs->open(ctx, path, CANOPUS_FS_READ);
    if (fd < 0) return 0;
    (void)ctx->fs->close(ctx, fd);
    return path;
}

static void register_live_notify_focus(const struct canopus_context_v1 *ctx,
                                       const struct luminkit_capabilities_v1 *caps,
                                       char mode)
{
    const char *big_icon = probe_existing_file(ctx, "/data/files/lk_demo_icon.bin");
    const char *small_icon = probe_existing_file(ctx, "/data/files/lk_demo_icon_small.bin");
    char line[128];
    uint32_t pos = 0u;

    if (mode == 'N' || mode == 'B') {
        struct luminkit_notification_req_v1 nreq;
        int32_t nid;
        canopus_memset(&nreq, 0, sizeof(nreq));
        nreq.struct_size = sizeof(nreq);
        nreq.owner_id = DEMO_MODULE_ID;
        nreq.tag = "demo_live_notify";
        nreq.title = "LuminKit Notify";
        nreq.body = "Live Notification OK";
        nreq.icon_path = big_icon;
        nreq.priority = LUMINKIT_NOTIFY_PRIORITY_HIGH;
        nreq.flags = LUMINKIT_NOTIFY_FLAG_VIBRATE | LUMINKIT_NOTIFY_FLAG_REPLACE_TAG;
        nid = luminkit_notify_post(&s_client, &nreq);
        pos = 0u;
        line[0] = '\0';
        append_str(line, &pos, sizeof(line), "LIVE_NOTIFY id=");
        append_u32(line, &pos, sizeof(line), nid > 0 ? (uint32_t)nid : 0u);
        append_str(line, &pos, sizeof(line), " rc=");
        append_u32(line, &pos, sizeof(line), nid > 0 ? 0u : 1u);
        append_str(line, &pos, sizeof(line), "\n");
        write_probe(ctx, line);
    }

    if ((mode == 'F' || mode == 'B') && caps != 0 &&
        caps->island_backend == LUMINKIT_BACKEND_NATIVE) {
        struct luminkit_island_desc_v1 idesc;
        struct luminkit_island_ext_v1 iext;
        int32_t iid;
        canopus_memset(&idesc, 0, sizeof(idesc));
        idesc.struct_size = sizeof(idesc);
        idesc.owner_id = DEMO_MODULE_ID;
        idesc.island_key = "demo_focus_stay";
        idesc.title = "LuminKit Focus";
        idesc.subtitle = "ABI 1.5 Super Island";
        idesc.short_text = "LIVE 75%";
        idesc.icon_path = big_icon;
        idesc.template_kind = LUMINKIT_ISLAND_TPL_PROGRESS;
        idesc.accent_rgb = 0x2A5BD7u;
        idesc.progress_permille = 750u;
        idesc.flags = LUMINKIT_ISLAND_FLAG_EXPANDABLE |
                      LUMINKIT_ISLAND_FLAG_PINNED |
                      LUMINKIT_ISLAND_FLAG_VIBRATE;

        canopus_memset(&iext, 0, sizeof(iext));
        iext.struct_size = sizeof(iext);
        iext.app_name = "LuminKit";
        iext.hint_label = "STATUS";
        iext.hint_value = "ACTIVE";
        iext.small_icon_path = small_icon;

        iid = luminkit_island_publish_ext(&s_client, &idesc, &iext);
        pos = 0u;
        line[0] = '\0';
        append_str(line, &pos, sizeof(line), "LIVE_FOCUS_STAY id=");
        append_u32(line, &pos, sizeof(line), iid > 0 ? (uint32_t)iid : 0u);
        append_str(line, &pos, sizeof(line), " rc=");
        append_u32(line, &pos, sizeof(line), iid > 0 ? 0u : 1u);
        append_str(line, &pos, sizeof(line), "\n");
        write_probe(ctx, line);
    }
}

static void on_showcase_action(int32_t widget_id, uint32_t action_code, void *user_data);

static void showcase_reg_preset(uint32_t slot,
                                const char *key,
                                const char *title,
                                const struct luminkit_widget_canvas_v1 *cv)
{
    struct luminkit_widget_desc_v1 wdesc;
    int32_t wid;
    canopus_memset(&wdesc, 0, sizeof(wdesc));
    wdesc.struct_size = sizeof(wdesc);
    wdesc.owner_id = DEMO_MODULE_ID;
    wdesc.widget_key = key;
    wdesc.title = title;
    wdesc.size_class = LUMINKIT_WIDGET_SIZE_MEDIUM;
    wdesc.layout_kind = LUMINKIT_WIDGET_LAYOUT_CUSTOM;
    wdesc.flags = LUMINKIT_WIDGET_FLAG_INTERACTIVE;
    wdesc.payload = cv;
    wdesc.payload_len = (uint32_t)sizeof(*cv);
    wdesc.on_action = on_showcase_action;
    wdesc.user_data = (void *)(uintptr_t)slot;
    wid = luminkit_widget_register(&s_client, &wdesc);
    if (wid > 0 && s_sc_cnt < 6u) {
        s_sc_wids[s_sc_cnt++] = wid;
    }
}

static void showcase_mount_suite(const struct canopus_context_v1 *ctx, uint32_t suite)
{
    uint32_t i;
    char line[96];
    uint32_t pos = 0u;

    for (i = 0u; i < s_sc_cnt; i++) {
        if (s_sc_wids[i] > 0) {
            (void)luminkit_widget_unregister(&s_client, s_sc_wids[i]);
            s_sc_wids[i] = 0;
        }
    }
    s_sc_cnt = 0u;
    s_sc_suite = suite;

    if (suite == 1u) {
        struct luminkit_preset_activities_params p1 = { "6840步", "320千卡", "10小时", 235, 275, 300 };
        struct luminkit_preset_heartrate_params p2 = { "心率", "76次/分", "最低58  最高112", {0} };
        struct luminkit_preset_sleep_params p3 = { "7h42m", "深睡2h10 REM1h35", {0} };
        struct luminkit_preset_spo2_params p4 = { "98%", "最低94%  正常", {0} };
        struct luminkit_preset_stress_params p5 = { "38 轻松", "状态平稳", {0} };
        struct luminkit_widget_canvas_v1 cv;

        luminkit_preset_activities(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p1);
        showcase_reg_preset(1u, "sc_activities", "活力指标", &cv);
        luminkit_preset_heartrate(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p2);
        showcase_reg_preset(2u, "sc_heartrate", "心率", &cv);
        luminkit_preset_sleep(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p3);
        showcase_reg_preset(3u, "sc_sleep", "睡眠", &cv);
        luminkit_preset_spo2(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p4);
        showcase_reg_preset(4u, "sc_spo2", "血氧", &cv);
        luminkit_preset_stress(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p5);
        showcase_reg_preset(5u, "sc_stress", "压力", &cv);
    } else if (suite == 2u) {
        struct luminkit_preset_weather_params p1 = { "北京", "24°", "晴 16°~26°", {0} };
        struct luminkit_preset_breath_params p2 = { "4-7-8呼吸", "开始1分钟", 210u };
        struct luminkit_preset_sport_params p3 = { {"户外跑", "健走", "骑行", "泳池"}, {211u, 212u, 213u, 214u} };
        struct luminkit_preset_sport_record_params p4 = { "户外跑", "5.2km", "配速 5'18\"  27分钟" };
        struct luminkit_preset_sport_course_params p5 = { "燃脂跑", "第3节/共5节 · 20分", 68, 215u };
        struct luminkit_widget_canvas_v1 cv;

        luminkit_preset_weather(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p1);
        showcase_reg_preset(1u, "sc_weather", "天气", &cv);
        luminkit_preset_breath(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p2);
        showcase_reg_preset(2u, "sc_breath", "呼吸", &cv);
        luminkit_preset_sport(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p3);
        showcase_reg_preset(3u, "sc_sport", "运动", &cv);
        luminkit_preset_sport_record(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p4);
        showcase_reg_preset(4u, "sc_record", "运动记录", &cv);
        luminkit_preset_sport_course(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p5);
        showcase_reg_preset(5u, "sc_course", "跑步课程", &cv);
    } else if (suite == 3u) {
        struct luminkit_preset_calendar_params p1 = { "29", "14:00 项目评审", 0 };
        struct luminkit_preset_alarm_params p2 = { "07:30", "工作日", 1u, 220u };
        struct luminkit_preset_stopwatch_params p3 = { "00:12.4", 215, 221u, 222u };
        struct luminkit_preset_timer_params p4 = { "05:00", 250, {223u, 224u, 225u} };
        struct luminkit_preset_worldclock_params p5 = { "东京 +1h", "10:10", "+1h", 10u, 10u };
        struct luminkit_widget_canvas_v1 cv;

        luminkit_preset_calendar(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p1);
        showcase_reg_preset(1u, "sc_calendar", "日程", &cv);
        luminkit_preset_alarm(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p2);
        showcase_reg_preset(2u, "sc_alarm", "闹钟", &cv);
        luminkit_preset_stopwatch(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p3);
        showcase_reg_preset(3u, "sc_stopwatch", "秒表", &cv);
        luminkit_preset_timer(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p4);
        showcase_reg_preset(4u, "sc_timer", "倒计时", &cv);
        luminkit_preset_worldclock(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p5);
        showcase_reg_preset(5u, "sc_worldclock", "世界时钟", &cv);
    } else if (suite == 4u) {
        struct luminkit_preset_music_params p1 = { "夜曲", "音乐", 45, 230u, 231u, 232u };
        struct luminkit_preset_compass_params p2 = { "北 018°", "48m" };
        struct luminkit_preset_womenhealth_params p3 = { "易孕期", "第12天", {0} };
        struct luminkit_preset_per_calendar_params p4 = { "冬月廿九", "万年历", "宜 出行 会友" };
        struct luminkit_preset_aivs_params p5 = { "小爱同学", 235u };
        struct luminkit_widget_canvas_v1 cv;

        luminkit_preset_music(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p1);
        showcase_reg_preset(1u, "sc_music", "音乐", &cv);
        luminkit_preset_compass(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p2);
        showcase_reg_preset(2u, "sc_compass", "指南针", &cv);
        luminkit_preset_womenhealth(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p3);
        showcase_reg_preset(3u, "sc_women", "女性健康", &cv);
        luminkit_preset_per_calendar(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p4);
        showcase_reg_preset(4u, "sc_percal", "万年历", &cv);
        luminkit_preset_aivs(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p5);
        showcase_reg_preset(5u, "sc_aivs", "小爱同学", &cv);
    } else {
        struct luminkit_preset_pay_params p1 = { "支付宝", "点击付款码", 240u };
        struct luminkit_preset_pay_params p2 = { "微信支付", "点击付款码", 241u };
        struct luminkit_preset_nfccard_params p3 = { "京津冀卡", "余额 36.5元" };
        struct luminkit_widget_canvas_v1 cv;

        luminkit_preset_alipay(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p1);
        showcase_reg_preset(1u, "sc_alipay", "支付宝", &cv);
        luminkit_preset_wxpay(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p2);
        showcase_reg_preset(2u, "sc_wxpay", "微信支付", &cv);
        luminkit_preset_nfccard(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p3);
        showcase_reg_preset(3u, "sc_nfccard", "卡包", &cv);
        if (!luminkit_preset_is_compact(s_sc_deck_w)) {
            struct luminkit_preset_battery_params p4 = { "电量 82%", "预计续航 11天", 295 };
            struct luminkit_preset_mijia_params p5 = { "米家", "3台在线", 242u, 243u };
            luminkit_preset_battery(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p4);
            showcase_reg_preset(4u, "sc_battery", "电量", &cv);
            luminkit_preset_mijia(&cv, s_sc_nodes, s_sc_draws, s_sc_deck_w, &p5);
            showcase_reg_preset(5u, "sc_mijia", "米家", &cv);
        }
    }

    line[0] = '\0';
    append_str(line, &pos, sizeof(line), "SHOWCASE_SUITE=");
    append_u32(line, &pos, sizeof(line), suite);
    append_str(line, &pos, sizeof(line), " count=");
    append_u32(line, &pos, sizeof(line), s_sc_cnt);
    append_str(line, &pos, sizeof(line), "\n");
    write_probe(ctx, line);
}

static void on_showcase_action(int32_t widget_id, uint32_t action_code, void *user_data)
{
    uint32_t slot = (uint32_t)(uintptr_t)user_data;
    if (slot == 0u && action_code == 200u) {
        struct luminkit_widget_patch_v1 patch;
        struct luminkit_widget_node_patch_v1 pnodes[1];
        char lbl[24];
        uint32_t pos = 0u;
        uint32_t next_s = (s_sc_suite >= 5u) ? 1u : (s_sc_suite + 1u);

        lbl[0] = '\0';
        append_str(lbl, &pos, sizeof(lbl), "Suite ");
        append_u32(lbl, &pos, sizeof(lbl), next_s);
        append_str(lbl, &pos, sizeof(lbl), "/5");
        luminkit_patch_init(&patch, pnodes);
        (void)luminkit_patch_add_text(&patch, 1u, lbl);
        (void)luminkit_widget_patch_nodes(&s_client, s_sc_pager_id, &patch);
        showcase_mount_suite(s_ctx, next_s);
        return;
    }
    (void)widget_id;
    {
        char line[96];
        uint32_t pos = 0u;
        line[0] = '\0';
        append_str(line, &pos, sizeof(line), "SHOWCASE_ACTION slot=");
        append_u32(line, &pos, sizeof(line), slot);
        append_str(line, &pos, sizeof(line), " code=");
        append_u32(line, &pos, sizeof(line), action_code);
        append_str(line, &pos, sizeof(line), "\n");
        write_probe(s_ctx, line);
    }
}

static void register_showcase_widgets(const struct canopus_context_v1 *ctx,
                                      const struct luminkit_capabilities_v1 *caps,
                                      uint32_t init_suite)
{
    struct luminkit_widget_metrics_v1 m;
    struct luminkit_widget_canvas_v1 pager;
    struct luminkit_widget_desc_v1 wdesc;
    char lbl[24];
    uint32_t pos = 0u;
    int32_t idx;

    if (caps == 0 || caps->widget_backend != LUMINKIT_BACKEND_NATIVE) return;

    canopus_memset(&m, 0, sizeof(m));
    m.struct_size = sizeof(m);
    if (luminkit_widget_query_metrics(&s_client, &m) == LUMINKIT_OK && m.deck_width > 0u) {
        s_sc_deck_w = m.deck_width;
    } else {
        s_sc_deck_w = 326u;
    }

    lbl[0] = '\0';
    append_str(lbl, &pos, sizeof(lbl), "Suite ");
    append_u32(lbl, &pos, sizeof(lbl), init_suite);
    append_str(lbl, &pos, sizeof(lbl), "/5");

    luminkit_canvas_init(&pager, s_sc_nodes, LUMINKIT_WCOORD_AUTO, 54);
    if ((m.flags & LUMINKIT_WMETRIC_FLAG_PAGE_PER_WIDGET) != 0u ||
        luminkit_preset_is_compact(s_sc_deck_w)) {
        pager.width = 212;
        pager.height = 520;
        pager.flags |= LUMINKIT_WCANVAS_FLAG_FULL_PAGE;
        luminkit_canvas_set_style(&pager, UINT32_C(0x00111827), 255u, 0u);
        luminkit_canvas_set_gradient(&pager, UINT32_C(0x00070B12), LUMINKIT_WGRAD_VER, 0u, 255u);
        luminkit_canvas_set_padding(&pager, 118u, 14u, 48u, 14u);
        luminkit_canvas_set_layout(&pager, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_CENTER, 20u, 0u, 0u);
        idx = luminkit_canvas_add_label(&pager, -1, 3u, "LuminKit Showcase",
                                        UINT32_C(0x008FA3BF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(&pager, idx, LUMINKIT_WCOORD_AUTO, 30);
        idx = luminkit_canvas_add_label(&pager, -1, 1u, lbl,
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_MEDIUM, LUMINKIT_WTALIGN_CENTER);
        luminkit_node_set_size(&pager, idx, LUMINKIT_WCOORD_AUTO, 38);
        (void)luminkit_canvas_add_button(&pager, -1, 2u, "Next >",
                                         168, 52,
                                         UINT32_C(0x00E68A00), UINT32_C(0x00FFFFFF),
                                         LUMINKIT_WFONT_MEDIUM, 26u, 200u);
    } else {
        luminkit_canvas_set_style(&pager, UINT32_C(0x00111827), 255u, 18u);
        luminkit_canvas_set_border(&pager, UINT32_C(0x00374151), 1u, 200u);
        luminkit_canvas_set_padding(&pager, 8u, 10u, 8u, 10u);
        luminkit_canvas_set_layout(&pager, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 6u, 0u, 0u);
        idx = luminkit_canvas_add_label(&pager, -1, 1u, lbl,
                                        UINT32_C(0x00FFFFFF), LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
        luminkit_node_set_size(&pager, idx, LUMINKIT_WCOORD_PCT(46), 30);
        (void)luminkit_canvas_add_button(&pager, -1, 2u, "Next >",
                                         LUMINKIT_WCOORD_AUTO, 36,
                                         UINT32_C(0x00E68A00), UINT32_C(0x00FFFFFF),
                                         LUMINKIT_WFONT_SMALL, 18u, 200u);
    }

    canopus_memset(&wdesc, 0, sizeof(wdesc));
    wdesc.struct_size = sizeof(wdesc);
    wdesc.owner_id = DEMO_MODULE_ID;
    wdesc.widget_key = "sc_pager";
    wdesc.title = "Showcase Pager";
    wdesc.size_class = LUMINKIT_WIDGET_SIZE_COMPACT;
    wdesc.layout_kind = LUMINKIT_WIDGET_LAYOUT_CUSTOM;
    wdesc.flags = LUMINKIT_WIDGET_FLAG_INTERACTIVE;
    wdesc.payload = &pager;
    wdesc.payload_len = (uint32_t)sizeof(pager);
    wdesc.on_action = on_showcase_action;
    wdesc.user_data = 0;
    s_sc_pager_id = luminkit_widget_register(&s_client, &wdesc);

    showcase_mount_suite(ctx, init_suite);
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
    luminkit_canvas_set_gradient(&canvas, UINT32_C(0x000D131F), LUMINKIT_WGRAD_VER, 0u, 255u);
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

    /* 2. Super Island check: live Focus V2 + scheduler when native, fail-closed stub otherwise */
    total++;
    if (caps.island_backend == LUMINKIT_BACKEND_NATIVE) {
        struct luminkit_island_ext_v1 iext;
        struct luminkit_sched_job_v1 sjob;
        int sched_ok = 0;

        canopus_memset(&idesc, 0, sizeof(idesc));
        idesc.struct_size = sizeof(idesc);
        idesc.owner_id = DEMO_MODULE_ID;
        idesc.island_key = "demo_live_focus";
        idesc.title = "LuminKit Focus";
        idesc.subtitle = "ABI 1.5 Native";
        idesc.short_text = "LIVE";
        idesc.template_kind = LUMINKIT_ISLAND_TPL_PROGRESS;
        idesc.accent_rgb = 0x2A5BD7u;
        idesc.progress_permille = 500u;
        idesc.flags = LUMINKIT_ISLAND_FLAG_EXPANDABLE;

        canopus_memset(&iext, 0, sizeof(iext));
        iext.struct_size = sizeof(iext);
        iext.app_name = "LuminKit";
        iext.hint_label = "ABI";
        iext.hint_value = "1.5";

        iid = luminkit_island_publish_ext(&s_client, &idesc, &iext);
        if (iid > 0) {
            int32_t upd_rc;
            int32_t dis_rc;
            canopus_memset(&iupd, 0, sizeof(iupd));
            iupd.struct_size = sizeof(iupd);
            iupd.short_text = "DONE";
            iupd.progress_permille = 900u;
            iupd.update_mask = LUMINKIT_ISLAND_UPD_PROGRESS;
            upd_rc = luminkit_island_update(&s_client, iid, &iupd);
            dis_rc = luminkit_island_dismiss(&s_client, iid);

            canopus_memset(&sjob, 0, sizeof(sjob));
            sjob.struct_size = sizeof(sjob);
            sjob.owner_id = DEMO_MODULE_ID;
            sjob.job_key = "demo_sched";
            sjob.kind = LUMINKIT_SCHED_KIND_NOTIFY;
            sjob.trigger_epoch_sec = UINT32_C(0x7FFFFFFF);
            sjob.title = "Scheduled Check";
            sjob.body = "Pending exact UTC";
            if (luminkit_sched_upsert(&s_client, &sjob) == LUMINKIT_OK &&
                luminkit_sched_cancel(&s_client, DEMO_MODULE_ID, "demo_sched") == LUMINKIT_OK) {
                sched_ok = 1;
            }

            if (upd_rc == LUMINKIT_OK && dis_rc == LUMINKIT_OK && sched_ok) {
                char iline[64];
                uint32_t ipos = 0u;
                iline[0] = '\0';
                append_str(iline, &ipos, sizeof(iline), "LIVE_ISLAND id=");
                append_u32(iline, &ipos, sizeof(iline), (uint32_t)iid);
                append_str(iline, &ipos, sizeof(iline), " sched=ok\n");
                write_probe(ctx, iline);
                pass++;
            } else {
                s_last_rc = (upd_rc != LUMINKIT_OK) ? upd_rc :
                            (dis_rc != LUMINKIT_OK) ? dis_rc : LUMINKIT_ERR_STATE;
            }
        } else {
            s_last_rc = iid;
        }
    } else {
        canopus_memset(&idesc, 0, sizeof(idesc));
        idesc.struct_size = sizeof(idesc);
        idesc.owner_id = DEMO_MODULE_ID;
        idesc.island_key = "demo_stub_check";
        idesc.title = "Demo Stub";
        idesc.template_kind = LUMINKIT_ISLAND_TPL_PILL;
        idesc.flags = 0u;
        rc = luminkit_island_publish(&s_client, &idesc);
        if (rc == LUMINKIT_ERR_NOT_IMPLEMENTED || rc == LUMINKIT_ERR_UNSUPPORTED) {
            pass++;
        } else {
            s_last_rc = rc;
        }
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
    {
        uint32_t sc_suite = 1u;
        if (read_showcase_mode(ctx, &sc_suite)) {
            register_showcase_widgets(ctx, &caps, sc_suite);
        } else {
            register_live_widgets(ctx, &caps);
        }
    }
    {
        char nf_mode = read_notify_focus_mode(ctx);
        if (nf_mode != '\0') {
            register_live_notify_focus(ctx, &caps, nf_mode);
        }
    }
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
