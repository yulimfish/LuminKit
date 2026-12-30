/*
 * manager_ui.c — Canopus Manager-only configuration & diagnostics page.
 *
 * LuminKit does NOT register any launcher icon or standalone native app.
 * Users and developers configure capability gates and inspect backend
 * readiness exclusively inside Canopus Manager's module detail view.
 */
#include "luminkit_manager_ui.h"
#include "canopus_ui.h"
#include "luminkit_core.h"
#include "luminkit_quickapp.h"

#if defined(__has_include)
#if __has_include("canopus_strings.h")
#include "canopus_strings.h"
#define LUMINKIT_HAS_I18N_HEADER 1
#endif
#endif

#if defined(LUMINKIT_HAS_I18N_HEADER)
static const char *tr_or(const struct canopus_context_v1 *ctx,
                         uint32_t id,
                         const char *fallback)
{
    const char *s = canopus_i18n_tr(ctx, id);
    return (s != 0 && s[0] != '\0') ? s : fallback;
}
#define LK_TR(ctx, key, fb) tr_or((ctx), STR_##key, (fb))
#else
#define LK_TR(ctx, key, fb) ((void)(ctx), (fb))
#endif

enum {
    ROUTE_MAIN = 0,
    ROUTE_DETAILS = 1,
};

enum {
    EV_TOGGLE_WIDGET = 1,
    EV_TOGGLE_NOTIFY = 2,
    EV_TOGGLE_ISLAND = 3,
    EV_TOGGLE_TILE = 4,
    EV_TOGGLE_QUICKAPP = 5,
    EV_TOGGLE_PROBE = 6,
    EV_OPEN_DETAILS = 7,
    EV_RESET_DEFAULTS = 8,
    EV_BACK_MAIN = 9,
};

static uint32_t s_route = ROUTE_MAIN;
static uint8_t s_ui_open;
static uint32_t s_ui_render_gen;

static uint32_t str_len_ui(const char *s)
{
    uint32_t n = 0u;
    if (s == 0) return 0u;
    while (s[n] != '\0') n++;
    return n;
}

static const char *backend_label(const struct canopus_context_v1 *ctx, uint8_t state)
{
    switch (state) {
    case LUMINKIT_BACKEND_NATIVE:
        return LK_TR(ctx, VAL_READY, "Ready");
    case LUMINKIT_BACKEND_BASELINE:
        return LK_TR(ctx, VAL_BASELINE, "Baseline (Canopus)");
    case LUMINKIT_BACKEND_STUB:
        return LK_TR(ctx, VAL_STUB, "Stub (API only)");
    default:
        return LK_TR(ctx, VAL_UNSUPPORTED, "Unsupported");
    }
}

static int32_t add_status(const struct canopus_context_v1 *ctx,
                          struct canopus_ui_tree_v1 *tree,
                          uint32_t key,
                          const char *label,
                          const char *value)
{
    struct canopus_ui_status_row_props_v1 props = {
        sizeof(props), label, str_len_ui(label), value, str_len_ui(value),
    };
    return ctx->ui->status_row(tree, key, &props);
}

static int32_t add_switch(const struct canopus_context_v1 *ctx,
                          struct canopus_ui_tree_v1 *tree,
                          uint32_t key,
                          const char *label,
                          const char *hint,
                          uint32_t event_id,
                          uint32_t checked)
{
    struct canopus_ui_switch_row_props_v1 props = {
        sizeof(props), label, str_len_ui(label), hint, str_len_ui(hint),
        event_id, checked ? 1u : 0u, 1u,
    };
    return ctx->ui->switch_row(tree, key, &props);
}

static int32_t add_action(const struct canopus_context_v1 *ctx,
                          struct canopus_ui_tree_v1 *tree,
                          uint32_t key,
                          const char *label,
                          const char *detail,
                          uint32_t event_id)
{
    struct canopus_ui_action_row_props_v1 props = {
        sizeof(props), label, str_len_ui(label), detail, str_len_ui(detail),
        event_id, 1u,
    };
    return ctx->ui->action_row(tree, key, &props);
}

static void format_abi_version(char *out)
{
    char a[12];
    char b[12];
    uint32_t i = 0u;
    uint32_t j = 0u;
    luminkit_u32_to_str(a, LUMINKIT_ABI_MAJOR);
    luminkit_u32_to_str(b, LUMINKIT_ABI_MINOR);
    while (a[j] != '\0') out[i++] = a[j++];
    out[i++] = '.';
    j = 0u;
    while (b[j] != '\0') out[i++] = b[j++];
    out[i] = '\0';
}

static void format_ratio(char *out, uint32_t count, uint32_t cap)
{
    char a[12];
    char b[12];
    uint32_t i = 0u;
    uint32_t j = 0u;
    luminkit_u32_to_str(a, count);
    luminkit_u32_to_str(b, cap);
    while (a[j] != '\0') out[i++] = a[j++];
    out[i++] = '/';
    j = 0u;
    while (b[j] != '\0') out[i++] = b[j++];
    out[i] = '\0';
}

static int32_t render_main(const struct canopus_context_v1 *ctx,
                           struct canopus_ui_tree_v1 *tree)
{
    struct luminkit_config cfg;
    struct luminkit_status_summary sum;
    struct luminkit_quickapp_status qa;
    const struct luminkit_target_adapter *adapter = luminkit_core_adapter();
    const char *sec_status = LK_TR(ctx, SEC_STATUS, "Runtime Status");
    const char *sec_gates = LK_TR(ctx, SEC_GATES, "Capability Gates");
    struct canopus_ui_section_props_v1 sec1 = {
        sizeof(sec1), sec_status, str_len_ui(sec_status),
    };
    struct canopus_ui_section_props_v1 sec2 = {
        sizeof(sec2), sec_gates, str_len_ui(sec_gates),
    };
    char abi_buf[24];
    int32_t rc;

    luminkit_core_get_config(&cfg);
    luminkit_core_get_summary(&sum);
    luminkit_quickapp_get_status(&qa);
    format_abi_version(abi_buf);

    rc = ctx->ui->section(tree, 10u, &sec1);
    if (rc == CANOPUS_UI_OK) {
        const char *target = (adapter != 0 && adapter->info.device_family != 0)
                                 ? adapter->info.device_family : "unknown";
        rc = add_status(ctx, tree, 11u, LK_TR(ctx, ROW_TARGET, "Target"), target);
    }
    if (rc == CANOPUS_UI_OK) {
        rc = add_status(ctx, tree, 12u, LK_TR(ctx, ROW_ABI, "LuminKit ABI"), abi_buf);
    }
    if (rc == CANOPUS_UI_OK) {
        const char *bus_val = sum.bus_ready ? LK_TR(ctx, VAL_READY, "Ready")
                                            : LK_TR(ctx, VAL_OFF, "Disabled");
        rc = add_status(ctx, tree, 13u, LK_TR(ctx, ROW_BUS, "Module Bus"), bus_val);
    }
    if (rc == CANOPUS_UI_OK) {
        const char *qa_val;
        if (!cfg.quickapp_enabled) {
            qa_val = LK_TR(ctx, VAL_OFF, "Disabled");
        } else if (qa.feature_bound) {
            qa_val = LK_TR(ctx, VAL_READY, "Ready");
        } else if (qa.svc_present) {
            qa_val = LK_TR(ctx, VAL_CANOPUS_SVC, "Canopus SVC");
        } else {
            qa_val = backend_label(ctx, qa.backend_state);
        }
        rc = add_status(ctx, tree, 14u, LK_TR(ctx, ROW_QUICKAPP, "QuickApp Bridge"), qa_val);
    }
    if (rc == CANOPUS_UI_OK) rc = ctx->ui->end(tree);

    if (rc == CANOPUS_UI_OK) rc = ctx->ui->section(tree, 20u, &sec2);
    if (rc == CANOPUS_UI_OK) {
        rc = add_switch(ctx, tree, 21u,
                        LK_TR(ctx, ROW_WIDGET, "Widgets"),
                        LK_TR(ctx, ROW_WIDGET_HINT, "Allow widget registration"),
                        EV_TOGGLE_WIDGET, cfg.widget_enabled);
    }
    if (rc == CANOPUS_UI_OK) {
        rc = add_switch(ctx, tree, 22u,
                        LK_TR(ctx, ROW_NOTIFY, "Notifications"),
                        LK_TR(ctx, ROW_NOTIFY_HINT, "Allow notification bridge"),
                        EV_TOGGLE_NOTIFY, cfg.notify_enabled);
    }
    if (rc == CANOPUS_UI_OK) {
        rc = add_switch(ctx, tree, 23u,
                        LK_TR(ctx, ROW_ISLAND, "Super Island"),
                        LK_TR(ctx, ROW_ISLAND_HINT, "Allow Super Island capsules"),
                        EV_TOGGLE_ISLAND, cfg.island_enabled);
    }
    if (rc == CANOPUS_UI_OK) {
        rc = add_switch(ctx, tree, 24u,
                        LK_TR(ctx, ROW_TILE, "Quick Tiles"),
                        LK_TR(ctx, ROW_TILE_HINT, "Allow Control Center tiles"),
                        EV_TOGGLE_TILE, cfg.tile_enabled);
    }
    if (rc == CANOPUS_UI_OK) {
        rc = add_switch(ctx, tree, 25u,
                        LK_TR(ctx, ROW_QA_GATE, "QuickApp Feature"),
                        LK_TR(ctx, ROW_QA_HINT, "Expose @app-module/luminkit"),
                        EV_TOGGLE_QUICKAPP, cfg.quickapp_enabled);
    }
    if (rc == CANOPUS_UI_OK) {
        rc = add_switch(ctx, tree, 26u,
                        LK_TR(ctx, ROW_PROBE, "Diagnostic Probe"),
                        LK_TR(ctx, ROW_PROBE_HINT, "Write probe log to data dir"),
                        EV_TOGGLE_PROBE, cfg.probe_log_enabled);
    }
    if (rc == CANOPUS_UI_OK) {
        rc = add_action(ctx, tree, 27u,
                        LK_TR(ctx, ROW_DETAILS, "Target & Slots"),
                        LK_TR(ctx, ROW_DETAILS_HINT, "View adapter readiness and counts"),
                        EV_OPEN_DETAILS);
    }
    if (rc == CANOPUS_UI_OK) rc = ctx->ui->end(tree);
    return rc;
}

static int32_t render_details(const struct canopus_context_v1 *ctx,
                              struct canopus_ui_tree_v1 *tree)
{
    struct luminkit_status_summary sum;
    const struct luminkit_target_adapter *adapter = luminkit_core_adapter();
    const char *sec_target = LK_TR(ctx, SEC_TARGET, "Target Adaptation");
    const char *sec_slots = LK_TR(ctx, SEC_SLOTS, "Registered Slots");
    struct canopus_ui_section_props_v1 sec1 = {
        sizeof(sec1), sec_target, str_len_ui(sec_target),
    };
    struct canopus_ui_section_props_v1 sec2 = {
        sizeof(sec2), sec_slots, str_len_ui(sec_slots),
    };
    char buf[28];
    int32_t rc;

    luminkit_core_get_summary(&sum);

    rc = ctx->ui->section(tree, 30u, &sec1);
    if (rc == CANOPUS_UI_OK && adapter != 0) {
        rc = add_status(ctx, tree, 31u, LK_TR(ctx, ROW_TARGET, "Target"),
                        adapter->info.target_id);
        if (rc == CANOPUS_UI_OK) {
            rc = add_status(ctx, tree, 32u, LK_TR(ctx, ROW_WIDGET, "Widgets"),
                            backend_label(ctx, adapter->info.widget_backend));
        }
        if (rc == CANOPUS_UI_OK) {
            rc = add_status(ctx, tree, 33u, LK_TR(ctx, ROW_NOTIFY, "Notifications"),
                            backend_label(ctx, sum.notify_backend));
        }
        if (rc == CANOPUS_UI_OK) {
            rc = add_status(ctx, tree, 34u, LK_TR(ctx, ROW_ISLAND, "Super Island"),
                            backend_label(ctx, adapter->info.island_backend));
        }
        if (rc == CANOPUS_UI_OK) {
            rc = add_status(ctx, tree, 35u, LK_TR(ctx, ROW_TILE, "Quick Tiles"),
                            backend_label(ctx, adapter->info.tile_backend));
        }
        if (rc == CANOPUS_UI_OK) {
            rc = add_status(ctx, tree, 36u, LK_TR(ctx, ROW_QUICKAPP, "QuickApp Bridge"),
                            backend_label(ctx, sum.quickapp_backend));
        }
    }
    if (rc == CANOPUS_UI_OK) rc = ctx->ui->end(tree);

    if (rc == CANOPUS_UI_OK) rc = ctx->ui->section(tree, 40u, &sec2);
    if (rc == CANOPUS_UI_OK) {
        format_ratio(buf, sum.widget_count, LUMINKIT_MAX_WIDGETS);
        rc = add_status(ctx, tree, 41u, LK_TR(ctx, ROW_WIDGET, "Widgets"), buf);
    }
    if (rc == CANOPUS_UI_OK) {
        format_ratio(buf, sum.island_count, LUMINKIT_MAX_ISLANDS);
        rc = add_status(ctx, tree, 42u, LK_TR(ctx, ROW_ISLAND, "Super Island"), buf);
    }
    if (rc == CANOPUS_UI_OK) {
        format_ratio(buf, sum.tile_count, LUMINKIT_MAX_TILES);
        rc = add_status(ctx, tree, 43u, LK_TR(ctx, ROW_TILE, "Quick Tiles"), buf);
    }
    if (rc == CANOPUS_UI_OK) {
        luminkit_u32_to_str(buf, sum.notify_total);
        rc = add_status(ctx, tree, 44u, LK_TR(ctx, ROW_NOTIFY, "Notifications"), buf);
    }
    if (rc == CANOPUS_UI_OK) {
        rc = add_action(ctx, tree, 45u,
                        LK_TR(ctx, ROW_RESET, "Reset Defaults"),
                        LK_TR(ctx, ROW_RESET_HINT, "Restore default capability gates"),
                        EV_RESET_DEFAULTS);
    }
    if (rc == CANOPUS_UI_OK) {
        rc = add_action(ctx, tree, 46u,
                        LK_TR(ctx, ROW_BACK, "Back"),
                        LK_TR(ctx, ROW_BACK_HINT, "Return to LuminKit status"),
                        EV_BACK_MAIN);
    }
    if (rc == CANOPUS_UI_OK) rc = ctx->ui->end(tree);
    return rc;
}

static int32_t render_page(const struct canopus_context_v1 *ctx,
                           struct canopus_ui_context_v1 *ui)
{
    struct canopus_ui_tree_v1 *tree = 0;
    const char *title = LK_TR(ctx, PAGE_TITLE, "LuminKit");
    struct canopus_ui_navigation_page_props_v1 page = {
        sizeof(page), title, str_len_ui(title),
    };
    uint32_t page_key = (s_route == ROUTE_MAIN) ? 1u : 2u;
    int32_t rc;

    if (ctx == 0 || ctx->ui == 0 || ui == 0) return CANOPUS_UI_ERR_ARGUMENT;
    rc = ctx->ui->tree_begin(ui, &tree);
    if (rc != CANOPUS_UI_OK) return rc;

    rc = ctx->ui->navigation_page(tree, page_key, &page);
    if (rc == CANOPUS_UI_OK) {
        rc = (s_route == ROUTE_MAIN) ? render_main(ctx, tree)
                                     : render_details(ctx, tree);
    }
    if (rc == CANOPUS_UI_OK) rc = ctx->ui->end(tree);
    if (rc == CANOPUS_UI_OK) {
        rc = ctx->ui->tree_commit(tree);
        if (rc == CANOPUS_UI_OK) s_ui_render_gen++;
        return rc;
    }
    ctx->ui->tree_abort(tree);
    return rc;
}

static int32_t ui_on_open(const struct canopus_context_v1 *ctx,
                          struct canopus_ui_context_v1 *ui,
                          void *user_data)
{
    (void)user_data;
    s_route = ROUTE_MAIN;
    s_ui_open = 1u;
    luminkit_probe_log(ctx, "ui_open");
    return render_page(ctx, ui);
}

static int32_t ui_on_event(const struct canopus_context_v1 *ctx,
                           struct canopus_ui_context_v1 *ui,
                           const struct canopus_ui_event_v1 *event,
                           void *user_data)
{
    struct luminkit_config cfg;
    (void)user_data;

    if (event == 0) return CANOPUS_UI_ERR_ARGUMENT;
    if (event->type != CANOPUS_UI_EVENT_ACTIVATE &&
        event->type != CANOPUS_UI_EVENT_VALUE_CHANGED) {
        return CANOPUS_UI_OK;
    }

    luminkit_core_get_config(&cfg);
    switch (event->event_id) {
    case EV_TOGGLE_WIDGET:
        cfg.widget_enabled = cfg.widget_enabled ? 0u : 1u;
        (void)luminkit_core_update_config(&cfg);
        break;
    case EV_TOGGLE_NOTIFY:
        cfg.notify_enabled = cfg.notify_enabled ? 0u : 1u;
        (void)luminkit_core_update_config(&cfg);
        break;
    case EV_TOGGLE_ISLAND:
        cfg.island_enabled = cfg.island_enabled ? 0u : 1u;
        (void)luminkit_core_update_config(&cfg);
        break;
    case EV_TOGGLE_TILE:
        cfg.tile_enabled = cfg.tile_enabled ? 0u : 1u;
        (void)luminkit_core_update_config(&cfg);
        break;
    case EV_TOGGLE_QUICKAPP:
        cfg.quickapp_enabled = cfg.quickapp_enabled ? 0u : 1u;
        (void)luminkit_core_update_config(&cfg);
        break;
    case EV_TOGGLE_PROBE:
        cfg.probe_log_enabled = cfg.probe_log_enabled ? 0u : 1u;
        (void)luminkit_core_update_config(&cfg);
        break;
    case EV_OPEN_DETAILS:
        s_route = ROUTE_DETAILS;
        break;
    case EV_RESET_DEFAULTS:
        luminkit_config_defaults(&cfg);
        (void)luminkit_core_update_config(&cfg);
        break;
    case EV_BACK_MAIN:
        s_route = ROUTE_MAIN;
        break;
    default:
        return CANOPUS_UI_ERR_ARGUMENT;
    }
    return render_page(ctx, ui);
}

static int32_t ui_on_back(const struct canopus_context_v1 *ctx,
                          struct canopus_ui_context_v1 *ui,
                          void *user_data)
{
    (void)user_data;
    if (s_route == ROUTE_MAIN) return 1;
    s_route = ROUTE_MAIN;
    return render_page(ctx, ui) == CANOPUS_UI_OK ? 0 : 1;
}

static void ui_on_close(const struct canopus_context_v1 *ctx, void *user_data)
{
    (void)user_data;
    s_ui_open = 0u;
    luminkit_probe_log(ctx, "ui_close");
}

uint8_t luminkit_manager_ui_is_open(void)
{
    return s_ui_open;
}

uint32_t luminkit_manager_ui_render_gen(void)
{
    return s_ui_render_gen;
}

int32_t luminkit_manager_ui_register(const struct canopus_context_v1 *ctx)
{
    struct canopus_ui_entry_v1 entry = {
        sizeof(entry),
        "LuminKit Settings",
        ui_on_open,
        ui_on_event,
        ui_on_back,
        ui_on_close,
        0,
        0u,
        0,
        0,
    };

    s_ui_open = 0u;
    s_ui_render_gen = 0u;

    if (ctx == 0 || ctx->ui == 0 || ctx->ui->set_entry == 0) {
        /* Headless Supervisor builds (e.g. automated NSH smoke) omit ctx->ui. */
        return LUMINKIT_OK;
    }
#if defined(LUMINKIT_HAS_I18N_HEADER)
    return canopus_ui_set_localized_entry(ctx, &entry, STR_ENTRY_LABEL);
#else
    return ctx->ui->set_entry(ctx, &entry);
#endif
}

void luminkit_manager_ui_unregister(const struct canopus_context_v1 *ctx)
{
    s_ui_open = 0u;
    s_ui_render_gen = 0u;
    if (ctx != 0 && ctx->ui != 0 && ctx->ui->set_entry != 0) {
        (void)ctx->ui->set_entry(ctx, 0);
    }
}
