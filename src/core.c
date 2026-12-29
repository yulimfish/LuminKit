/*
 * core.c — Portable LuminKit core runtime & 4-domain capability registries.
 *
 * Manages:
 *  - Lifecycle generation guard (stale consumer handles fail closed)
 *  - Manager config gates (widget / notification / super_island / quick_tile / quickapp)
 *  - Bounded slot tables for Widgets, Notifications, Super Island capsules, Quick Tiles
 *  - Clean delegation to exact-target adapter ops with rollback on backend failure
 *  - LMK1 binary status query record for Canopus Supervisor diagnostics
 */
#include "luminkit_core.h"
#include "luminkit_widget_layout.h"
#include "canopus_memory.h"

/* -------------------------------------------------------------------------- */
/* Freestanding Utilities                                                     */
/* -------------------------------------------------------------------------- */

uint32_t luminkit_str_len(const char *s, uint32_t max_len)
{
    uint32_t n = 0u;
    if (s == 0) return 0u;
    while (n < max_len && s[n] != '\0') n++;
    return n;
}

int luminkit_str_eq(const char *a, const char *b)
{
    if (a == 0 || b == 0) return 0;
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

int luminkit_str_copy(char *dst, uint32_t cap, const char *src)
{
    uint32_t i = 0u;
    if (dst == 0 || cap == 0u) return LUMINKIT_ERR_ARGUMENT;
    if (src == 0) {
        dst[0] = '\0';
        return LUMINKIT_OK;
    }
    while (src[i] != '\0') {
        if (i + 1u >= cap) {
            dst[0] = '\0';
            return LUMINKIT_ERR_ARGUMENT;
        }
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
    return LUMINKIT_OK;
}

void luminkit_u32_to_str(char *dst, uint32_t value)
{
    char digits[12];
    uint32_t n = 0u;
    uint32_t i;
    if (dst == 0) return;
    do {
        digits[n++] = (char)('0' + (value % 10u));
        value /= 10u;
    } while (value != 0u);
    for (i = 0u; i < n; i++) dst[i] = digits[n - 1u - i];
    dst[n] = '\0';
}

/* -------------------------------------------------------------------------- */
/* Internal Slot Tables                                                       */
/* -------------------------------------------------------------------------- */

struct lk_widget_slot {
    uint8_t used;
    uint8_t dry_run;
    int32_t id;
    char owner_id[LUMINKIT_OWNER_ID_MAX];
    char widget_key[LUMINKIT_KEY_MAX];
    char title[LUMINKIT_TITLE_MAX];
    char subtitle[LUMINKIT_SUBTITLE_MAX];
    char icon_path[LUMINKIT_PATH_MAX];
    uint32_t size_class;
    uint32_t layout_kind;
    uint32_t flags;
    uint32_t refresh_ms;
    uint8_t payload[LUMINKIT_PAYLOAD_MAX];
    uint32_t payload_len;
    uint8_t has_canvas;
    uint8_t canvas_pad[3];
    uint16_t node_start;
    uint16_t draw_start;
    struct luminkit_widget_canvas_v1 canvas;
    luminkit_widget_action_cb_t on_action;
    void *user_data;
};

struct lk_notify_slot {
    uint8_t used;
    uint8_t dry_run;
    uint8_t evictable;
    uint8_t pad;
    int32_t id;
    uint32_t seq;
    char owner_id[LUMINKIT_OWNER_ID_MAX];
    char tag[LUMINKIT_KEY_MAX];
    char title[LUMINKIT_TITLE_MAX];
    uint32_t priority;
    uint32_t flags;
    luminkit_notify_action_cb_t on_action;
    void *user_data;
};

struct lk_island_slot {
    uint8_t used;
    uint8_t dry_run;
    int32_t id;
    char owner_id[LUMINKIT_OWNER_ID_MAX];
    char island_key[LUMINKIT_KEY_MAX];
    char title[LUMINKIT_TITLE_MAX];
    char subtitle[LUMINKIT_SUBTITLE_MAX];
    char short_text[LUMINKIT_KEY_MAX];
    char icon_path[LUMINKIT_PATH_MAX];
    uint32_t template_kind;
    uint32_t accent_rgb;
    uint32_t progress_permille;
    uint32_t ttl_ms;
    uint32_t priority;
    uint32_t flags;
    luminkit_island_event_cb_t on_event;
    void *user_data;
};

struct lk_tile_slot {
    uint8_t used;
    uint8_t dry_run;
    int32_t id;
    char owner_id[LUMINKIT_OWNER_ID_MAX];
    char tile_key[LUMINKIT_KEY_MAX];
    char label[LUMINKIT_TITLE_MAX];
    char subtitle[LUMINKIT_SUBTITLE_MAX];
    char icon_active[LUMINKIT_PATH_MAX];
    char icon_inactive[LUMINKIT_PATH_MAX];
    uint32_t tile_kind;
    uint32_t state;
    uint32_t flags;
    luminkit_tile_click_cb_t on_click;
    luminkit_tile_click_cb_t on_long_press;
    void *user_data;
};

struct lk_sched_slot {
    uint8_t used;
    uint8_t kind; /* enum luminkit_sched_kind */
    uint8_t reserved[2];
    uint32_t trigger_epoch_sec;
    uint32_t accent_rgb;
    uint32_t priority;
    uint32_t flags;
    char owner_id[LUMINKIT_OWNER_ID_MAX];
    char job_key[LUMINKIT_KEY_MAX];
    char title[LUMINKIT_TITLE_MAX];
    char body[LUMINKIT_BODY_MAX];
    char short_text[LUMINKIT_KEY_MAX];
    char app_name[LUMINKIT_TITLE_MAX];
    char hint_label[LUMINKIT_KEY_MAX];
    char hint_value[LUMINKIT_KEY_MAX];
    char icon_path[LUMINKIT_PATH_MAX];
    char small_icon_path[LUMINKIT_PATH_MAX];
};

static struct {
    const struct canopus_context_v1 *ctx;
    const struct luminkit_target_adapter *adapter;
    struct luminkit_config cfg;
    uint32_t generation;
    uint32_t activations;
    uint32_t active;
    uint32_t bus_ready;
    uint32_t quickapp_bound;
    uint8_t notify_backend_runtime;
    uint8_t quickapp_backend_runtime;
    uint8_t pad[2];
    int32_t next_handle;
    int32_t last_error;
    uint32_t notify_posted_total;
    uint32_t notify_seq;
    uint16_t node_pool_used;
    uint16_t draw_pool_used;
    struct luminkit_widget_node_v1 node_pool[LUMINKIT_WIDGET_NODE_POOL_MAX];
    struct luminkit_draw_cmd_v1 draw_pool[LUMINKIT_WIDGET_DRAW_POOL_MAX];
    struct lk_widget_slot widgets[LUMINKIT_MAX_WIDGETS];
    struct lk_notify_slot notifs[LUMINKIT_MAX_NOTIFS];
    struct lk_island_slot islands[LUMINKIT_MAX_ISLANDS];
    struct lk_tile_slot tiles[LUMINKIT_MAX_TILES];
    struct lk_sched_slot sched_jobs[LUMINKIT_MAX_SCHED_JOBS];
} s_core;

static void widget_pool_free(struct lk_widget_slot *slot)
{
    uint16_t start;
    uint32_t cnt;
    uint16_t dstart;
    uint32_t dcnt;
    uint32_t i;
    if (slot == 0 || !slot->has_canvas) return;

    start = slot->node_start;
    cnt = slot->canvas.node_count;
    if (cnt > 0u && (uint32_t)start + cnt <= s_core.node_pool_used) {
        uint32_t tail_start = (uint32_t)start + cnt;
        uint32_t move_n = (uint32_t)s_core.node_pool_used - tail_start;
        for (i = 0u; i < move_n; i++) {
            s_core.node_pool[(uint32_t)start + i] = s_core.node_pool[tail_start + i];
        }
        if (move_n > 0u) {
            for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
                struct lk_widget_slot *w = &s_core.widgets[i];
                if (w != slot && w->used && w->has_canvas &&
                    w->canvas.node_count > 0u && w->node_start > start) {
                    w->node_start = (uint16_t)(w->node_start - (uint16_t)cnt);
                }
            }
        }
        s_core.node_pool_used = (uint16_t)(s_core.node_pool_used - (uint16_t)cnt);
        for (i = s_core.node_pool_used; i < LUMINKIT_WIDGET_NODE_POOL_MAX; i++) {
            canopus_memset(&s_core.node_pool[i], 0, sizeof(s_core.node_pool[i]));
        }
    }

    dstart = slot->draw_start;
    dcnt = slot->canvas.draw_cmd_count;
    if (dcnt > 0u && (uint32_t)dstart + dcnt <= s_core.draw_pool_used) {
        uint32_t dtail = (uint32_t)dstart + dcnt;
        uint32_t dmove = (uint32_t)s_core.draw_pool_used - dtail;
        for (i = 0u; i < dmove; i++) {
            s_core.draw_pool[(uint32_t)dstart + i] = s_core.draw_pool[dtail + i];
        }
        if (dmove > 0u) {
            for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
                struct lk_widget_slot *w = &s_core.widgets[i];
                if (w != slot && w->used && w->has_canvas &&
                    w->canvas.draw_cmd_count > 0u && w->draw_start > dstart) {
                    w->draw_start = (uint16_t)(w->draw_start - (uint16_t)dcnt);
                }
            }
        }
        s_core.draw_pool_used = (uint16_t)(s_core.draw_pool_used - (uint16_t)dcnt);
        for (i = s_core.draw_pool_used; i < LUMINKIT_WIDGET_DRAW_POOL_MAX; i++) {
            canopus_memset(&s_core.draw_pool[i], 0, sizeof(s_core.draw_pool[i]));
        }
    }

    slot->has_canvas = 0u;
    slot->node_start = 0u;
    slot->draw_start = 0u;
    canopus_memset(&slot->canvas, 0, sizeof(slot->canvas));
}

static int32_t widget_pool_store(struct lk_widget_slot *slot,
                                 const struct luminkit_widget_canvas_v1 *canvas)
{
    uint32_t old_cnt;
    uint32_t avail;
    uint32_t old_dcnt;
    uint32_t davail;
    uint32_t i;

    if (slot == 0 || canvas == 0) return LUMINKIT_ERR_ARGUMENT;
    old_cnt = (slot->has_canvas) ? slot->canvas.node_count : 0u;
    avail = (uint32_t)LUMINKIT_WIDGET_NODE_POOL_MAX - (uint32_t)s_core.node_pool_used + old_cnt;
    if (canvas->node_count > avail) return LUMINKIT_ERR_NOMEM;

    old_dcnt = (slot->has_canvas) ? slot->canvas.draw_cmd_count : 0u;
    davail = (uint32_t)LUMINKIT_WIDGET_DRAW_POOL_MAX - (uint32_t)s_core.draw_pool_used + old_dcnt;
    if (canvas->draw_cmd_count > davail) return LUMINKIT_ERR_NOMEM;

    widget_pool_free(slot);
    slot->canvas = *canvas;
    slot->canvas.nodes = 0;
    slot->canvas.draw_cmds = 0;
    slot->has_canvas = 1u;
    slot->node_start = s_core.node_pool_used;
    for (i = 0u; i < canvas->node_count; i++) {
        s_core.node_pool[s_core.node_pool_used + i] = canvas->nodes[i];
    }
    s_core.node_pool_used = (uint16_t)(s_core.node_pool_used + (uint16_t)canvas->node_count);

    slot->draw_start = s_core.draw_pool_used;
    for (i = 0u; i < canvas->draw_cmd_count; i++) {
        s_core.draw_pool[s_core.draw_pool_used + i] = canvas->draw_cmds[i];
    }
    s_core.draw_pool_used = (uint16_t)(s_core.draw_pool_used + (uint16_t)canvas->draw_cmd_count);
    return LUMINKIT_OK;
}

static int32_t alloc_handle(void)
{
    if (s_core.next_handle <= 0 || s_core.next_handle >= 0x7FFFFFF0) {
        s_core.next_handle = 1;
    }
    return s_core.next_handle++;
}

static int valid_required_str(const char *s, uint32_t cap)
{
    uint32_t len;
    if (s == 0 || cap <= 1u) return 0;
    len = luminkit_str_len(s, cap);
    return len > 0u && len < cap;
}

static int valid_optional_str(const char *s, uint32_t cap)
{
    if (s == 0) return 1;
    if (cap <= 1u) return 0;
    return luminkit_str_len(s, cap) < cap;
}

static int valid_optional_nonempty_str(const char *s, uint32_t cap)
{
    uint32_t len;
    if (s == 0) return 1;
    if (cap <= 1u) return 0;
    len = luminkit_str_len(s, cap);
    return len > 0u && len < cap;
}

static uint8_t resolve_notify_backend(const struct canopus_context_v1 *ctx,
                                      const struct luminkit_target_adapter *adapter)
{
    uint8_t state = adapter->info.notify_backend;
    if (state == LUMINKIT_BACKEND_BASELINE) {
        if (ctx == 0 ||
            !canopus_services_has(ctx, CANOPUS_SVC_NOTIFY, 1) ||
            ctx->notify == 0 ||
            (ctx->notify->post == 0 && ctx->notify->post_with_icon == 0)) {
            return LUMINKIT_BACKEND_UNSUPPORTED;
        }
    }
    return state;
}

static int check_active_gen(uint32_t expected_gen)
{
    if (!s_core.active || s_core.adapter == 0 ||
        expected_gen == 0u || expected_gen != s_core.generation) {
        return LUMINKIT_ERR_STATE;
    }
    return LUMINKIT_OK;
}

static uint16_t count_widgets(void)
{
    uint32_t i;
    uint16_t n = 0u;
    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_core.widgets[i].used) n++;
    }
    return n;
}

static uint16_t count_notifs(void)
{
    uint32_t i;
    uint16_t n = 0u;
    for (i = 0u; i < LUMINKIT_MAX_NOTIFS; i++) {
        if (s_core.notifs[i].used) n++;
    }
    return n;
}

static uint16_t count_islands(void)
{
    uint32_t i;
    uint16_t n = 0u;
    for (i = 0u; i < LUMINKIT_MAX_ISLANDS; i++) {
        if (s_core.islands[i].used) n++;
    }
    return n;
}

static uint16_t count_tiles(void)
{
    uint32_t i;
    uint16_t n = 0u;
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_core.tiles[i].used) n++;
    }
    return n;
}

static uint32_t compute_supported_mask(void)
{
    uint32_t mask = 0u;
    if (s_core.bus_ready) mask |= LUMINKIT_CAP_BUS_DISCOVERY;
    if (s_core.adapter == 0) return mask;
    if (s_core.adapter->info.widget_backend >= LUMINKIT_BACKEND_BASELINE) {
        mask |= LUMINKIT_CAP_WIDGET;
    }
    if (s_core.notify_backend_runtime >= LUMINKIT_BACKEND_BASELINE) {
        mask |= LUMINKIT_CAP_NOTIFICATION;
    }
    if (s_core.adapter->info.island_backend >= LUMINKIT_BACKEND_BASELINE) {
        mask |= LUMINKIT_CAP_SUPER_ISLAND;
    }
    if (s_core.adapter->info.tile_backend >= LUMINKIT_BACKEND_BASELINE) {
        mask |= LUMINKIT_CAP_QUICK_TILE;
    }
    if (s_core.quickapp_backend_runtime >= LUMINKIT_BACKEND_BASELINE) {
        mask |= LUMINKIT_CAP_QUICKAPP_BRIDGE;
    }
    return mask;
}

/* -------------------------------------------------------------------------- */
/* Probe Logger                                                               */
/* -------------------------------------------------------------------------- */

void luminkit_probe_log(const struct canopus_context_v1 *ctx, const char *line)
{
    int32_t fd;
    uint32_t len;
    char nl = '\n';

    if (!s_core.cfg.probe_log_enabled) return;
    if (ctx == 0 || line == 0 ||
        !canopus_services_has(ctx, CANOPUS_SVC_FS, 1) ||
        ctx->fs == 0 || ctx->fs->open == 0 ||
        ctx->fs->write == 0 || ctx->fs->close == 0) {
        return;
    }

    len = luminkit_str_len(line, 192u);
    if (len == 0u) return;

    fd = ctx->fs->open(ctx, LUMINKIT_PROBE_LOG_FILE,
                       CANOPUS_FS_WRITE | CANOPUS_FS_APPEND | CANOPUS_FS_CREATE);
    if (fd < 0) return;
    (void)ctx->fs->write(ctx, fd, line, len);
    if (line[len - 1u] != '\n') {
        (void)ctx->fs->write(ctx, fd, &nl, 1u);
    }
    (void)ctx->fs->close(ctx, fd);
}

/* -------------------------------------------------------------------------- */
/* Service VTable Implementation                                              */
/* -------------------------------------------------------------------------- */

static int32_t svc_query_caps(uint32_t expected_gen,
                              struct luminkit_capabilities_v1 *out_caps)
{
    int32_t rc = check_active_gen(expected_gen);
    if (rc != LUMINKIT_OK) return rc;
    if (out_caps == 0 || out_caps->struct_size < sizeof(*out_caps)) {
        return LUMINKIT_ERR_ARGUMENT;
    }

    canopus_memset(out_caps, 0, sizeof(*out_caps));
    out_caps->struct_size = sizeof(*out_caps);
    out_caps->abi_major = LUMINKIT_ABI_MAJOR;
    out_caps->abi_minor = LUMINKIT_ABI_MINOR;
    out_caps->generation = s_core.generation;
    (void)luminkit_str_copy(out_caps->target_id, sizeof(out_caps->target_id),
                            s_core.adapter->info.target_id);
    (void)luminkit_str_copy(out_caps->device_family, sizeof(out_caps->device_family),
                            s_core.adapter->info.device_family);
    out_caps->supported_mask = compute_supported_mask();
    out_caps->enabled_mask = luminkit_config_enabled_mask(&s_core.cfg);
    out_caps->widget_backend = s_core.adapter->info.widget_backend;
    out_caps->notify_backend = s_core.notify_backend_runtime;
    out_caps->island_backend = s_core.adapter->info.island_backend;
    out_caps->tile_backend = s_core.adapter->info.tile_backend;
    out_caps->quickapp_backend = s_core.quickapp_backend_runtime;
    out_caps->widget_count = count_widgets();
    out_caps->widget_capacity = (uint16_t)LUMINKIT_MAX_WIDGETS;
    out_caps->island_count = count_islands();
    out_caps->island_capacity = (uint16_t)LUMINKIT_MAX_ISLANDS;
    out_caps->tile_count = count_tiles();
    out_caps->tile_capacity = (uint16_t)LUMINKIT_MAX_TILES;
    out_caps->notify_posted_total = s_core.notify_posted_total;
    return LUMINKIT_OK;
}

/* --- Domain 1: Widgets --- */

static int32_t svc_widget_register(uint32_t expected_gen,
                                   const struct luminkit_widget_desc_v1 *desc)
{
    uint32_t i;
    int32_t free_idx = -1;
    int32_t id;
    int32_t rc = check_active_gen(expected_gen);
    struct lk_widget_slot *slot;

    if (rc != LUMINKIT_OK) return rc;
    if (!s_core.cfg.widget_enabled) return LUMINKIT_ERR_DISABLED;
    if (desc == 0 || desc->struct_size < sizeof(*desc)) return LUMINKIT_ERR_ARGUMENT;
    if (!valid_required_str(desc->owner_id, LUMINKIT_OWNER_ID_MAX) ||
        !valid_required_str(desc->widget_key, LUMINKIT_KEY_MAX) ||
        !valid_required_str(desc->title, LUMINKIT_TITLE_MAX) ||
        !valid_optional_str(desc->subtitle, LUMINKIT_SUBTITLE_MAX) ||
        !valid_optional_str(desc->icon_path, LUMINKIT_PATH_MAX)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (desc->size_class < LUMINKIT_WIDGET_SIZE_COMPACT ||
        desc->size_class > LUMINKIT_WIDGET_SIZE_LARGE ||
        desc->layout_kind < LUMINKIT_WIDGET_LAYOUT_CARD ||
        desc->layout_kind > LUMINKIT_WIDGET_LAYOUT_CUSTOM) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (desc->payload_len > LUMINKIT_PAYLOAD_MAX ||
        (desc->payload_len > 0u && desc->payload == 0)) {
        return LUMINKIT_ERR_ARGUMENT;
    }

    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_core.widgets[i].used) {
            if (luminkit_str_eq(s_core.widgets[i].owner_id, desc->owner_id) &&
                luminkit_str_eq(s_core.widgets[i].widget_key, desc->widget_key)) {
                return LUMINKIT_ERR_EXIST;
            }
        } else if (free_idx < 0) {
            free_idx = (int32_t)i;
        }
    }
    if (free_idx < 0) return LUMINKIT_ERR_NOMEM;

    id = alloc_handle();
    {
        const struct luminkit_widget_canvas_v1 *init_canvas = 0;
        if (desc->payload != 0 && desc->payload_len == sizeof(struct luminkit_widget_canvas_v1)) {
            const struct luminkit_widget_canvas_v1 *cand =
                (const struct luminkit_widget_canvas_v1 *)desc->payload;
            if (cand->magic == LUMINKIT_MAGIC_WIDGET_CANVAS) {
                rc = luminkit_widget_canvas_validate(cand);
                if (rc != LUMINKIT_OK) return rc;
                if (cand->node_count >
                        (uint32_t)LUMINKIT_WIDGET_NODE_POOL_MAX - (uint32_t)s_core.node_pool_used ||
                    cand->draw_cmd_count >
                        (uint32_t)LUMINKIT_WIDGET_DRAW_POOL_MAX - (uint32_t)s_core.draw_pool_used) {
                    return LUMINKIT_ERR_NOMEM;
                }
                init_canvas = cand;
            }
        }

        slot = &s_core.widgets[free_idx];
        canopus_memset(slot, 0, sizeof(*slot));
        slot->used = 1u;
        slot->dry_run = (desc->flags & LUMINKIT_WIDGET_FLAG_DRY_RUN) ? 1u : 0u;
        slot->id = id;
        (void)luminkit_str_copy(slot->owner_id, sizeof(slot->owner_id), desc->owner_id);
        (void)luminkit_str_copy(slot->widget_key, sizeof(slot->widget_key), desc->widget_key);
        (void)luminkit_str_copy(slot->title, sizeof(slot->title), desc->title);
        (void)luminkit_str_copy(slot->subtitle, sizeof(slot->subtitle), desc->subtitle);
        (void)luminkit_str_copy(slot->icon_path, sizeof(slot->icon_path), desc->icon_path);
        slot->size_class = desc->size_class;
        slot->layout_kind = desc->layout_kind;
        slot->flags = desc->flags;
        slot->refresh_ms = desc->refresh_ms;
        if (init_canvas != 0) {
            rc = widget_pool_store(slot, init_canvas);
            if (rc != LUMINKIT_OK) {
                canopus_memset(slot, 0, sizeof(*slot));
                return rc;
            }
        } else {
            slot->payload_len = desc->payload_len;
            if (desc->payload_len > 0u) {
                canopus_memcpy(slot->payload, desc->payload, desc->payload_len);
            }
        }
        slot->on_action = desc->on_action;
        slot->user_data = desc->user_data;

        if ((desc->flags & LUMINKIT_WIDGET_FLAG_DRY_RUN) == 0u) {
            if (s_core.adapter->ops.widget_attach == 0) {
                widget_pool_free(slot);
                canopus_memset(slot, 0, sizeof(*slot));
                return LUMINKIT_ERR_NOT_IMPLEMENTED;
            }
            rc = s_core.adapter->ops.widget_attach(s_core.ctx, id, desc);
            if (rc != LUMINKIT_OK) {
                widget_pool_free(slot);
                canopus_memset(slot, 0, sizeof(*slot));
                s_core.last_error = rc;
                return rc;
            }
        }
    }
    return id;
}

static int32_t apply_widget_patch_locked(struct lk_widget_slot *slot,
                                         const struct luminkit_widget_patch_v1 *patch)
{
    uint32_t i;
    int32_t rc;
    struct luminkit_widget_node_v1 *nodes;

    if (slot == 0 || !slot->has_canvas) return LUMINKIT_ERR_STATE;
    rc = luminkit_widget_patch_validate(patch);
    if (rc != LUMINKIT_OK) return rc;

    nodes = &s_core.node_pool[slot->node_start];
    for (i = 0u; i < patch->patch_count; i++) {
        uint16_t target_id = patch->patches[i].node_id;
        uint32_t j;
        int found = 0;
        for (j = 0u; j < slot->canvas.node_count; j++) {
            if (nodes[j].node_id == target_id) {
                found = 1;
                break;
            }
        }
        if (!found) return LUMINKIT_ERR_NOTFOUND;
    }

    for (i = 0u; i < patch->patch_count; i++) {
        const struct luminkit_widget_node_patch_v1 *p = &patch->patches[i];
        uint32_t j;
        for (j = 0u; j < slot->canvas.node_count; j++) {
            struct luminkit_widget_node_v1 *n = &nodes[j];
            if (n->node_id != p->node_id) continue;
            if ((p->mask & LUMINKIT_WPATCH_TEXT) != 0u) {
                (void)luminkit_str_copy(n->text, sizeof(n->text), p->text);
            }
            if ((p->mask & LUMINKIT_WPATCH_BAR_RANGE) != 0u) {
                n->value_min = p->value_min;
                n->value_max = p->value_max;
            }
            if ((p->mask & LUMINKIT_WPATCH_BAR_VALUE) != 0u) {
                n->value_cur = p->value_cur;
            }
            if ((p->mask & LUMINKIT_WPATCH_BG_COLOR) != 0u) {
                n->bg_color = p->bg_color;
                n->bg_opa = p->bg_opa;
            }
            if ((p->mask & LUMINKIT_WPATCH_FG_COLOR) != 0u) {
                n->fg_color = p->fg_color;
                n->fg_opa = p->fg_opa;
            }
            if ((p->mask & LUMINKIT_WPATCH_BORDER) != 0u) {
                n->border_color = p->border_color;
                n->border_width = p->border_width;
                n->border_opa = p->border_opa;
            }
            if ((p->mask & LUMINKIT_WPATCH_OPA) != 0u) {
                n->opa = p->opa;
            }
            if ((p->mask & LUMINKIT_WPATCH_HIDDEN) != 0u) {
                if (p->hidden_val != 0u) {
                    n->flags |= LUMINKIT_WNODE_FLAG_HIDDEN;
                } else {
                    n->flags &= (uint16_t)~LUMINKIT_WNODE_FLAG_HIDDEN;
                }
            }
            if ((p->mask & LUMINKIT_WPATCH_GEOMETRY) != 0u) {
                if (p->align != 0u) n->align = p->align;
                n->x = p->x;
                n->y = p->y;
                n->w = p->w;
                n->h = p->h;
            }
            if ((p->mask & LUMINKIT_WPATCH_SCALE) != 0u) {
                n->scale_x = p->scale_x;
                n->scale_y = p->scale_y;
            }
        }
    }

    if (!slot->dry_run && s_core.adapter->ops.widget_canvas_sync != 0) {
        rc = s_core.adapter->ops.widget_canvas_sync(s_core.ctx, slot->id, 0u);
        if (rc != LUMINKIT_OK) {
            s_core.last_error = rc;
            return rc;
        }
    }
    return LUMINKIT_OK;
}

static int32_t svc_widget_set_canvas(uint32_t expected_gen,
                                     int32_t widget_id,
                                     const struct luminkit_widget_canvas_v1 *canvas)
{
    uint32_t i;
    int32_t rc = check_active_gen(expected_gen);
    struct lk_widget_slot *slot = 0;

    if (rc != LUMINKIT_OK) return rc;
    if (!s_core.cfg.widget_enabled) return LUMINKIT_ERR_DISABLED;
    if (widget_id <= 0) return LUMINKIT_ERR_ARGUMENT;

    rc = luminkit_widget_canvas_validate(canvas);
    if (rc != LUMINKIT_OK) return rc;

    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_core.widgets[i].used && s_core.widgets[i].id == widget_id) {
            slot = &s_core.widgets[i];
            break;
        }
    }
    if (slot == 0) return LUMINKIT_ERR_NOTFOUND;
    if (!slot->dry_run && s_core.adapter->ops.widget_canvas_sync == 0 &&
        s_core.adapter->ops.widget_attach == 0) {
        return LUMINKIT_ERR_NOT_IMPLEMENTED;
    }

    rc = widget_pool_store(slot, canvas);
    if (rc != LUMINKIT_OK) return rc;

    if (!slot->dry_run && s_core.adapter->ops.widget_canvas_sync != 0) {
        rc = s_core.adapter->ops.widget_canvas_sync(s_core.ctx, widget_id, 1u);
        if (rc != LUMINKIT_OK) {
            s_core.last_error = rc;
            return rc;
        }
    }
    return LUMINKIT_OK;
}

static int32_t svc_widget_patch_nodes(uint32_t expected_gen,
                                      int32_t widget_id,
                                      const struct luminkit_widget_patch_v1 *patch)
{
    uint32_t i;
    int32_t rc = check_active_gen(expected_gen);
    struct lk_widget_slot *slot = 0;

    if (rc != LUMINKIT_OK) return rc;
    if (!s_core.cfg.widget_enabled) return LUMINKIT_ERR_DISABLED;
    if (widget_id <= 0) return LUMINKIT_ERR_ARGUMENT;

    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_core.widgets[i].used && s_core.widgets[i].id == widget_id) {
            slot = &s_core.widgets[i];
            break;
        }
    }
    if (slot == 0) return LUMINKIT_ERR_NOTFOUND;
    if (!slot->dry_run && s_core.adapter->ops.widget_canvas_sync == 0 &&
        s_core.adapter->ops.widget_attach == 0) {
        return LUMINKIT_ERR_NOT_IMPLEMENTED;
    }
    return apply_widget_patch_locked(slot, patch);
}

static int32_t svc_widget_query_metrics(uint32_t expected_gen,
                                        struct luminkit_widget_metrics_v1 *out_metrics)
{
    int32_t rc = check_active_gen(expected_gen);
    if (rc != LUMINKIT_OK) return rc;
    if (out_metrics == 0 || out_metrics->struct_size < sizeof(*out_metrics)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    out_metrics->screen_width = s_core.adapter->info.screen_width;
    out_metrics->screen_height = s_core.adapter->info.screen_height;
    out_metrics->deck_width = s_core.adapter->info.widget_deck_width;
    out_metrics->default_card_radius = s_core.adapter->info.widget_default_radius;
    out_metrics->max_nodes_per_widget = (uint16_t)LUMINKIT_WIDGET_MAX_NODES;
    out_metrics->node_pool_free =
        (uint16_t)(LUMINKIT_WIDGET_NODE_POOL_MAX - s_core.node_pool_used);
    out_metrics->node_pool_capacity = (uint16_t)LUMINKIT_WIDGET_NODE_POOL_MAX;
    out_metrics->flags = (uint16_t)s_core.adapter->info.widget_metric_flags;
    return LUMINKIT_OK;
}

static int32_t svc_widget_update(uint32_t expected_gen,
                                 int32_t widget_id,
                                 const struct luminkit_widget_update_v1 *upd)
{
    uint32_t i;
    int32_t rc = check_active_gen(expected_gen);
    struct lk_widget_slot *slot = 0;

    if (rc != LUMINKIT_OK) return rc;
    if (!s_core.cfg.widget_enabled) return LUMINKIT_ERR_DISABLED;
    if (widget_id <= 0 || upd == 0 || upd->struct_size < sizeof(*upd)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (!valid_optional_nonempty_str(upd->title, LUMINKIT_TITLE_MAX) ||
        !valid_optional_str(upd->subtitle, LUMINKIT_SUBTITLE_MAX) ||
        !valid_optional_str(upd->icon_path, LUMINKIT_PATH_MAX) ||
        upd->payload_len > LUMINKIT_PAYLOAD_MAX ||
        (upd->payload_len > 0u && upd->payload == 0)) {
        return LUMINKIT_ERR_ARGUMENT;
    }

    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_core.widgets[i].used && s_core.widgets[i].id == widget_id) {
            slot = &s_core.widgets[i];
            break;
        }
    }
    if (slot == 0) return LUMINKIT_ERR_NOTFOUND;

    if (!slot->dry_run) {
        if (s_core.adapter->ops.widget_refresh == 0) return LUMINKIT_ERR_NOT_IMPLEMENTED;
        rc = s_core.adapter->ops.widget_refresh(s_core.ctx, widget_id, upd);
        if (rc != LUMINKIT_OK) {
            s_core.last_error = rc;
            return rc;
        }
    }

    if (upd->title != 0) {
        (void)luminkit_str_copy(slot->title, sizeof(slot->title), upd->title);
    }
    if (upd->subtitle != 0) {
        (void)luminkit_str_copy(slot->subtitle, sizeof(slot->subtitle), upd->subtitle);
    }
    if (upd->icon_path != 0) {
        (void)luminkit_str_copy(slot->icon_path, sizeof(slot->icon_path), upd->icon_path);
    }
    if (upd->payload != 0) {
        if (upd->payload_len == sizeof(struct luminkit_widget_canvas_v1) &&
            ((const struct luminkit_widget_canvas_v1 *)upd->payload)->magic ==
                LUMINKIT_MAGIC_WIDGET_CANVAS) {
            rc = svc_widget_set_canvas(
                expected_gen, widget_id,
                (const struct luminkit_widget_canvas_v1 *)upd->payload);
            if (rc != LUMINKIT_OK) return rc;
        } else if (upd->payload_len == sizeof(struct luminkit_widget_patch_v1) &&
                   ((const struct luminkit_widget_patch_v1 *)upd->payload)->magic ==
                       LUMINKIT_MAGIC_WIDGET_PATCH) {
            rc = svc_widget_patch_nodes(
                expected_gen, widget_id,
                (const struct luminkit_widget_patch_v1 *)upd->payload);
            if (rc != LUMINKIT_OK) return rc;
        } else {
            canopus_memset(slot->payload, 0, sizeof(slot->payload));
            slot->payload_len = upd->payload_len;
            if (upd->payload_len > 0u) {
                canopus_memcpy(slot->payload, upd->payload, upd->payload_len);
            }
        }
    }
    return LUMINKIT_OK;
}

static int32_t svc_widget_unregister(uint32_t expected_gen, int32_t widget_id)
{
    uint32_t i;
    int32_t rc = check_active_gen(expected_gen);
    if (rc != LUMINKIT_OK) return rc;
    if (widget_id <= 0) return LUMINKIT_ERR_ARGUMENT;

    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_core.widgets[i].used && s_core.widgets[i].id == widget_id) {
            if (!s_core.widgets[i].dry_run && s_core.adapter->ops.widget_detach != 0) {
                (void)s_core.adapter->ops.widget_detach(s_core.ctx, widget_id);
            }
            widget_pool_free(&s_core.widgets[i]);
            canopus_memset(&s_core.widgets[i], 0, sizeof(s_core.widgets[i]));
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

/* --- Domain 2: Notifications --- */

static int32_t svc_notify_post(uint32_t expected_gen,
                               const struct luminkit_notification_req_v1 *req)
{
    uint32_t i;
    int32_t slot_idx = -1;
    int replaced_existing = 0;
    int32_t id;
    int32_t rc = check_active_gen(expected_gen);
    struct lk_notify_slot *slot;

    if (rc != LUMINKIT_OK) return rc;
    if (!s_core.cfg.notify_enabled) return LUMINKIT_ERR_DISABLED;
    if (req == 0 || req->struct_size < sizeof(*req)) return LUMINKIT_ERR_ARGUMENT;
    if (!valid_required_str(req->owner_id, LUMINKIT_OWNER_ID_MAX) ||
        !valid_optional_str(req->tag, LUMINKIT_KEY_MAX) ||
        !valid_required_str(req->title, LUMINKIT_TITLE_MAX) ||
        !valid_required_str(req->body, LUMINKIT_BODY_MAX) ||
        !valid_optional_str(req->icon_path, LUMINKIT_PATH_MAX) ||
        !valid_optional_str(req->action_label, LUMINKIT_KEY_MAX)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (req->priority > LUMINKIT_NOTIFY_PRIORITY_URGENT) {
        return LUMINKIT_ERR_ARGUMENT;
    }

    if ((req->flags & LUMINKIT_NOTIFY_FLAG_REPLACE_TAG) != 0u &&
        req->tag != 0 && req->tag[0] != '\0') {
        for (i = 0u; i < LUMINKIT_MAX_NOTIFS; i++) {
            if (s_core.notifs[i].used &&
                luminkit_str_eq(s_core.notifs[i].owner_id, req->owner_id) &&
                luminkit_str_eq(s_core.notifs[i].tag, req->tag)) {
                slot_idx = (int32_t)i;
                replaced_existing = 1;
                break;
            }
        }
    }
    if (slot_idx < 0) {
        for (i = 0u; i < LUMINKIT_MAX_NOTIFS; i++) {
            if (!s_core.notifs[i].used) {
                slot_idx = (int32_t)i;
                break;
            }
        }
    }
    /* Baseline ctx->notify popups are fire-and-forget (cannot be revoked).
     * When all tracking slots are occupied, FIFO-evict the oldest evictable
     * baseline slot so long-lived consumers never permanently hit NOMEM.
     * Dry-run and native revocable slots remain strictly bounded. */
    if (slot_idx < 0) {
        uint32_t oldest_seq = 0u;
        for (i = 0u; i < LUMINKIT_MAX_NOTIFS; i++) {
            if (s_core.notifs[i].used && s_core.notifs[i].evictable) {
                if (slot_idx < 0 ||
                    (int32_t)(s_core.notifs[i].seq - oldest_seq) < 0) {
                    slot_idx = (int32_t)i;
                    oldest_seq = s_core.notifs[i].seq;
                }
            }
        }
    }
    if (slot_idx < 0) return LUMINKIT_ERR_NOMEM;

    id = replaced_existing ? s_core.notifs[slot_idx].id : alloc_handle();
    if ((req->flags & LUMINKIT_NOTIFY_FLAG_DRY_RUN) == 0u) {
        if (s_core.adapter->ops.notify_dispatch == 0) {
            return LUMINKIT_ERR_NOT_IMPLEMENTED;
        }
        rc = s_core.adapter->ops.notify_dispatch(s_core.ctx, id, req);
        if (rc < 0) {
            s_core.last_error = rc;
            return rc;
        }
    }

    slot = &s_core.notifs[slot_idx];
    canopus_memset(slot, 0, sizeof(*slot));
    slot->used = 1u;
    slot->dry_run = (req->flags & LUMINKIT_NOTIFY_FLAG_DRY_RUN) ? 1u : 0u;
    slot->evictable = (!slot->dry_run &&
                       s_core.notify_backend_runtime == LUMINKIT_BACKEND_BASELINE) ? 1u : 0u;
    slot->id = id;
    slot->seq = ++s_core.notify_seq;
    (void)luminkit_str_copy(slot->owner_id, sizeof(slot->owner_id), req->owner_id);
    (void)luminkit_str_copy(slot->tag, sizeof(slot->tag), req->tag);
    (void)luminkit_str_copy(slot->title, sizeof(slot->title), req->title);
    slot->priority = req->priority;
    slot->flags = req->flags;
    slot->on_action = req->on_action;
    slot->user_data = req->user_data;
    s_core.notify_posted_total++;
    return id;
}

static int32_t svc_notify_cancel(uint32_t expected_gen, int32_t notify_id)
{
    uint32_t i;
    int32_t rc = check_active_gen(expected_gen);
    if (rc != LUMINKIT_OK) return rc;
    if (notify_id <= 0) return LUMINKIT_ERR_ARGUMENT;

    for (i = 0u; i < LUMINKIT_MAX_NOTIFS; i++) {
        if (s_core.notifs[i].used && s_core.notifs[i].id == notify_id) {
            if (!s_core.notifs[i].dry_run && s_core.adapter->ops.notify_revoke != 0) {
                rc = s_core.adapter->ops.notify_revoke(s_core.ctx, notify_id);
                if (rc != LUMINKIT_OK) {
                    s_core.last_error = rc;
                    return rc;
                }
            }
            canopus_memset(&s_core.notifs[i], 0, sizeof(s_core.notifs[i]));
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t svc_notify_query_quota(uint32_t expected_gen,
                                      struct luminkit_notification_quota_v1 *out_quota)
{
    int32_t rc = check_active_gen(expected_gen);
    if (rc != LUMINKIT_OK) return rc;
    if (out_quota == 0 || out_quota->struct_size < sizeof(*out_quota)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    canopus_memset(out_quota, 0, sizeof(*out_quota));
    out_quota->struct_size = sizeof(*out_quota);
    out_quota->posted_total = s_core.notify_posted_total;
    out_quota->active_tracked = count_notifs();
    out_quota->max_tracked = LUMINKIT_MAX_NOTIFS;
    out_quota->backend_state = s_core.notify_backend_runtime;
    return LUMINKIT_OK;
}

/* --- Domain 3: Super Island --- */

static int32_t island_publish_internal(uint32_t expected_gen,
                                       const struct luminkit_island_desc_v1 *desc,
                                       const struct luminkit_island_ext_v1 *ext)
{
    uint32_t i;
    int32_t free_idx = -1;
    int32_t id;
    int32_t rc = check_active_gen(expected_gen);
    struct lk_island_slot *slot;

    if (rc != LUMINKIT_OK) return rc;
    if (!s_core.cfg.island_enabled) return LUMINKIT_ERR_DISABLED;
    if (desc == 0 || desc->struct_size < sizeof(*desc)) return LUMINKIT_ERR_ARGUMENT;
    if (!valid_required_str(desc->owner_id, LUMINKIT_OWNER_ID_MAX) ||
        !valid_required_str(desc->island_key, LUMINKIT_KEY_MAX) ||
        !valid_required_str(desc->title, LUMINKIT_TITLE_MAX) ||
        !valid_optional_str(desc->subtitle, LUMINKIT_SUBTITLE_MAX) ||
        !valid_optional_str(desc->short_text, LUMINKIT_KEY_MAX) ||
        !valid_optional_str(desc->icon_path, LUMINKIT_PATH_MAX)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (ext != 0) {
        if (ext->struct_size < sizeof(*ext)) return LUMINKIT_ERR_ARGUMENT;
        if (!valid_optional_str(ext->app_name, LUMINKIT_TITLE_MAX) ||
            !valid_optional_str(ext->hint_label, LUMINKIT_KEY_MAX) ||
            !valid_optional_str(ext->hint_value, LUMINKIT_KEY_MAX) ||
            !valid_optional_str(ext->small_icon_path, LUMINKIT_PATH_MAX)) {
            return LUMINKIT_ERR_ARGUMENT;
        }
    }
    if (desc->template_kind < LUMINKIT_ISLAND_TPL_PILL ||
        desc->template_kind > LUMINKIT_ISLAND_TPL_CUSTOM ||
        desc->progress_permille > 1000u) {
        return LUMINKIT_ERR_ARGUMENT;
    }

    for (i = 0u; i < LUMINKIT_MAX_ISLANDS; i++) {
        if (s_core.islands[i].used) {
            if (luminkit_str_eq(s_core.islands[i].owner_id, desc->owner_id) &&
                luminkit_str_eq(s_core.islands[i].island_key, desc->island_key)) {
                return LUMINKIT_ERR_EXIST;
            }
        } else if (free_idx < 0) {
            free_idx = (int32_t)i;
        }
    }
    if (free_idx < 0) return LUMINKIT_ERR_NOMEM;

    id = alloc_handle();
    if ((desc->flags & LUMINKIT_ISLAND_FLAG_DRY_RUN) == 0u) {
        if (s_core.adapter->ops.island_attach_ext != 0) {
            rc = s_core.adapter->ops.island_attach_ext(s_core.ctx, id, desc, ext);
        } else if (s_core.adapter->ops.island_attach != 0) {
            rc = s_core.adapter->ops.island_attach(s_core.ctx, id, desc);
        } else {
            return LUMINKIT_ERR_NOT_IMPLEMENTED;
        }
        if (rc != LUMINKIT_OK) {
            s_core.last_error = rc;
            return rc;
        }
    }

    slot = &s_core.islands[free_idx];
    canopus_memset(slot, 0, sizeof(*slot));
    slot->used = 1u;
    slot->dry_run = (desc->flags & LUMINKIT_ISLAND_FLAG_DRY_RUN) ? 1u : 0u;
    slot->id = id;
    (void)luminkit_str_copy(slot->owner_id, sizeof(slot->owner_id), desc->owner_id);
    (void)luminkit_str_copy(slot->island_key, sizeof(slot->island_key), desc->island_key);
    (void)luminkit_str_copy(slot->title, sizeof(slot->title), desc->title);
    (void)luminkit_str_copy(slot->subtitle, sizeof(slot->subtitle), desc->subtitle);
    (void)luminkit_str_copy(slot->short_text, sizeof(slot->short_text), desc->short_text);
    (void)luminkit_str_copy(slot->icon_path, sizeof(slot->icon_path), desc->icon_path);
    slot->template_kind = desc->template_kind;
    slot->accent_rgb = desc->accent_rgb;
    slot->progress_permille = desc->progress_permille;
    slot->ttl_ms = desc->ttl_ms;
    slot->priority = desc->priority;
    slot->flags = desc->flags;
    slot->on_event = desc->on_event;
    slot->user_data = desc->user_data;
    return id;
}

static int32_t svc_island_publish(uint32_t expected_gen,
                                  const struct luminkit_island_desc_v1 *desc)
{
    return island_publish_internal(expected_gen, desc, 0);
}

static int32_t svc_island_publish_ext(uint32_t expected_gen,
                                      const struct luminkit_island_desc_v1 *desc,
                                      const struct luminkit_island_ext_v1 *ext)
{
    return island_publish_internal(expected_gen, desc, ext);
}

static int32_t svc_island_update(uint32_t expected_gen,
                                 int32_t island_id,
                                 const struct luminkit_island_update_v1 *upd)
{
    uint32_t i;
    int32_t rc = check_active_gen(expected_gen);
    struct lk_island_slot *slot = 0;

    if (rc != LUMINKIT_OK) return rc;
    if (!s_core.cfg.island_enabled) return LUMINKIT_ERR_DISABLED;
    if (island_id <= 0 || upd == 0 || upd->struct_size < sizeof(*upd)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (!valid_optional_nonempty_str(upd->title, LUMINKIT_TITLE_MAX) ||
        !valid_optional_str(upd->subtitle, LUMINKIT_SUBTITLE_MAX) ||
        !valid_optional_str(upd->short_text, LUMINKIT_KEY_MAX) ||
        !valid_optional_str(upd->icon_path, LUMINKIT_PATH_MAX)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if ((upd->update_mask & LUMINKIT_ISLAND_UPD_PROGRESS) != 0u &&
        upd->progress_permille > 1000u) {
        return LUMINKIT_ERR_ARGUMENT;
    }

    for (i = 0u; i < LUMINKIT_MAX_ISLANDS; i++) {
        if (s_core.islands[i].used && s_core.islands[i].id == island_id) {
            slot = &s_core.islands[i];
            break;
        }
    }
    if (slot == 0) return LUMINKIT_ERR_NOTFOUND;

    if (!slot->dry_run) {
        if (s_core.adapter->ops.island_refresh == 0) return LUMINKIT_ERR_NOT_IMPLEMENTED;
        rc = s_core.adapter->ops.island_refresh(s_core.ctx, island_id, upd);
        if (rc != LUMINKIT_OK) {
            s_core.last_error = rc;
            return rc;
        }
    }

    if (upd->title != 0) (void)luminkit_str_copy(slot->title, sizeof(slot->title), upd->title);
    if (upd->subtitle != 0) (void)luminkit_str_copy(slot->subtitle, sizeof(slot->subtitle), upd->subtitle);
    if (upd->short_text != 0) (void)luminkit_str_copy(slot->short_text, sizeof(slot->short_text), upd->short_text);
    if (upd->icon_path != 0) (void)luminkit_str_copy(slot->icon_path, sizeof(slot->icon_path), upd->icon_path);
    if ((upd->update_mask & LUMINKIT_ISLAND_UPD_ACCENT) != 0u) slot->accent_rgb = upd->accent_rgb;
    if ((upd->update_mask & LUMINKIT_ISLAND_UPD_PROGRESS) != 0u) slot->progress_permille = upd->progress_permille;
    if ((upd->update_mask & LUMINKIT_ISLAND_UPD_TTL) != 0u) slot->ttl_ms = upd->ttl_ms;
    return LUMINKIT_OK;
}

static int32_t svc_island_dismiss(uint32_t expected_gen, int32_t island_id)
{
    uint32_t i;
    int32_t rc = check_active_gen(expected_gen);
    if (rc != LUMINKIT_OK) return rc;
    if (island_id <= 0) return LUMINKIT_ERR_ARGUMENT;

    for (i = 0u; i < LUMINKIT_MAX_ISLANDS; i++) {
        if (s_core.islands[i].used && s_core.islands[i].id == island_id) {
            if (!s_core.islands[i].dry_run && s_core.adapter->ops.island_detach != 0) {
                (void)s_core.adapter->ops.island_detach(s_core.ctx, island_id);
            }
            canopus_memset(&s_core.islands[i], 0, sizeof(s_core.islands[i]));
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

/* --- Domain 4: Control Center Quick Tiles --- */

static int32_t svc_tile_register(uint32_t expected_gen,
                                 const struct luminkit_tile_desc_v1 *desc)
{
    uint32_t i;
    int32_t free_idx = -1;
    int32_t id;
    int32_t rc = check_active_gen(expected_gen);
    struct lk_tile_slot *slot;

    if (rc != LUMINKIT_OK) return rc;
    if (!s_core.cfg.tile_enabled) return LUMINKIT_ERR_DISABLED;
    if (desc == 0 || desc->struct_size < sizeof(*desc)) return LUMINKIT_ERR_ARGUMENT;
    if (!valid_required_str(desc->owner_id, LUMINKIT_OWNER_ID_MAX) ||
        !valid_required_str(desc->tile_key, LUMINKIT_KEY_MAX) ||
        !valid_required_str(desc->label, LUMINKIT_TITLE_MAX) ||
        !valid_optional_str(desc->subtitle, LUMINKIT_SUBTITLE_MAX) ||
        !valid_optional_str(desc->icon_active_path, LUMINKIT_PATH_MAX) ||
        !valid_optional_str(desc->icon_inactive_path, LUMINKIT_PATH_MAX)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (desc->tile_kind < LUMINKIT_TILE_KIND_TOGGLE ||
        desc->tile_kind > LUMINKIT_TILE_KIND_STATUS ||
        desc->initial_state > LUMINKIT_TILE_STATE_UNAVAILABLE) {
        return LUMINKIT_ERR_ARGUMENT;
    }

    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_core.tiles[i].used) {
            if (luminkit_str_eq(s_core.tiles[i].owner_id, desc->owner_id) &&
                luminkit_str_eq(s_core.tiles[i].tile_key, desc->tile_key)) {
                return LUMINKIT_ERR_EXIST;
            }
        } else if (free_idx < 0) {
            free_idx = (int32_t)i;
        }
    }
    if (free_idx < 0) return LUMINKIT_ERR_NOMEM;

    id = alloc_handle();
    if ((desc->flags & LUMINKIT_TILE_FLAG_DRY_RUN) == 0u) {
        if (s_core.adapter->ops.tile_attach == 0) {
            return LUMINKIT_ERR_NOT_IMPLEMENTED;
        }
        rc = s_core.adapter->ops.tile_attach(s_core.ctx, id, desc);
        if (rc != LUMINKIT_OK) {
            s_core.last_error = rc;
            return rc;
        }
    }

    slot = &s_core.tiles[free_idx];
    canopus_memset(slot, 0, sizeof(*slot));
    slot->used = 1u;
    slot->dry_run = (desc->flags & LUMINKIT_TILE_FLAG_DRY_RUN) ? 1u : 0u;
    slot->id = id;
    (void)luminkit_str_copy(slot->owner_id, sizeof(slot->owner_id), desc->owner_id);
    (void)luminkit_str_copy(slot->tile_key, sizeof(slot->tile_key), desc->tile_key);
    (void)luminkit_str_copy(slot->label, sizeof(slot->label), desc->label);
    (void)luminkit_str_copy(slot->subtitle, sizeof(slot->subtitle), desc->subtitle);
    (void)luminkit_str_copy(slot->icon_active, sizeof(slot->icon_active), desc->icon_active_path);
    (void)luminkit_str_copy(slot->icon_inactive, sizeof(slot->icon_inactive), desc->icon_inactive_path);
    slot->tile_kind = desc->tile_kind;
    slot->state = desc->initial_state;
    slot->flags = desc->flags;
    slot->on_click = desc->on_click;
    slot->on_long_press = desc->on_long_press;
    slot->user_data = desc->user_data;
    return id;
}

static int32_t svc_tile_update(uint32_t expected_gen,
                               int32_t tile_id,
                               const struct luminkit_tile_update_v1 *upd)
{
    uint32_t i;
    int32_t rc = check_active_gen(expected_gen);
    struct lk_tile_slot *slot = 0;

    if (rc != LUMINKIT_OK) return rc;
    if (!s_core.cfg.tile_enabled) return LUMINKIT_ERR_DISABLED;
    if (tile_id <= 0 || upd == 0 || upd->struct_size < sizeof(*upd)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (!valid_optional_nonempty_str(upd->label, LUMINKIT_TITLE_MAX) ||
        !valid_optional_str(upd->subtitle, LUMINKIT_SUBTITLE_MAX) ||
        !valid_optional_str(upd->icon_active_path, LUMINKIT_PATH_MAX) ||
        !valid_optional_str(upd->icon_inactive_path, LUMINKIT_PATH_MAX)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (upd->has_state && upd->state > LUMINKIT_TILE_STATE_UNAVAILABLE) {
        return LUMINKIT_ERR_ARGUMENT;
    }

    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_core.tiles[i].used && s_core.tiles[i].id == tile_id) {
            slot = &s_core.tiles[i];
            break;
        }
    }
    if (slot == 0) return LUMINKIT_ERR_NOTFOUND;

    if (!slot->dry_run) {
        if (s_core.adapter->ops.tile_refresh == 0) return LUMINKIT_ERR_NOT_IMPLEMENTED;
        rc = s_core.adapter->ops.tile_refresh(s_core.ctx, tile_id, upd);
        if (rc != LUMINKIT_OK) {
            s_core.last_error = rc;
            return rc;
        }
    }

    if (upd->label != 0) (void)luminkit_str_copy(slot->label, sizeof(slot->label), upd->label);
    if (upd->subtitle != 0) (void)luminkit_str_copy(slot->subtitle, sizeof(slot->subtitle), upd->subtitle);
    if (upd->icon_active_path != 0) (void)luminkit_str_copy(slot->icon_active, sizeof(slot->icon_active), upd->icon_active_path);
    if (upd->icon_inactive_path != 0) (void)luminkit_str_copy(slot->icon_inactive, sizeof(slot->icon_inactive), upd->icon_inactive_path);
    if (upd->has_state) slot->state = upd->state;
    return LUMINKIT_OK;
}

static int32_t svc_tile_set_state(uint32_t expected_gen,
                                  int32_t tile_id,
                                  uint32_t new_state)
{
    uint32_t i;
    int32_t rc = check_active_gen(expected_gen);
    struct lk_tile_slot *slot = 0;

    if (rc != LUMINKIT_OK) return rc;
    if (!s_core.cfg.tile_enabled) return LUMINKIT_ERR_DISABLED;
    if (tile_id <= 0 || new_state > LUMINKIT_TILE_STATE_UNAVAILABLE) {
        return LUMINKIT_ERR_ARGUMENT;
    }

    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_core.tiles[i].used && s_core.tiles[i].id == tile_id) {
            slot = &s_core.tiles[i];
            break;
        }
    }
    if (slot == 0) return LUMINKIT_ERR_NOTFOUND;

    if (!slot->dry_run) {
        if (s_core.adapter->ops.tile_state_sync == 0) return LUMINKIT_ERR_NOT_IMPLEMENTED;
        rc = s_core.adapter->ops.tile_state_sync(s_core.ctx, tile_id, new_state);
        if (rc != LUMINKIT_OK) {
            s_core.last_error = rc;
            return rc;
        }
    }
    slot->state = new_state;
    return LUMINKIT_OK;
}

static int32_t svc_tile_unregister(uint32_t expected_gen, int32_t tile_id)
{
    uint32_t i;
    int32_t rc = check_active_gen(expected_gen);
    if (rc != LUMINKIT_OK) return rc;
    if (tile_id <= 0) return LUMINKIT_ERR_ARGUMENT;

    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_core.tiles[i].used && s_core.tiles[i].id == tile_id) {
            if (!s_core.tiles[i].dry_run && s_core.adapter->ops.tile_detach != 0) {
                (void)s_core.adapter->ops.tile_detach(s_core.ctx, tile_id);
            }
            canopus_memset(&s_core.tiles[i], 0, sizeof(s_core.tiles[i]));
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t svc_unregister_owner(uint32_t expected_gen, const char *owner_id)
{
    uint32_t i;
    int32_t removed = 0;
    int32_t rc = check_active_gen(expected_gen);
    if (rc != LUMINKIT_OK) return rc;
    if (!valid_required_str(owner_id, LUMINKIT_OWNER_ID_MAX)) {
        return LUMINKIT_ERR_ARGUMENT;
    }

    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_core.widgets[i].used && luminkit_str_eq(s_core.widgets[i].owner_id, owner_id)) {
            if (!s_core.widgets[i].dry_run && s_core.adapter->ops.widget_detach != 0) {
                (void)s_core.adapter->ops.widget_detach(s_core.ctx, s_core.widgets[i].id);
            }
            widget_pool_free(&s_core.widgets[i]);
            canopus_memset(&s_core.widgets[i], 0, sizeof(s_core.widgets[i]));
            removed++;
        }
    }
    for (i = 0u; i < LUMINKIT_MAX_ISLANDS; i++) {
        if (s_core.islands[i].used && luminkit_str_eq(s_core.islands[i].owner_id, owner_id)) {
            if (!s_core.islands[i].dry_run && s_core.adapter->ops.island_detach != 0) {
                (void)s_core.adapter->ops.island_detach(s_core.ctx, s_core.islands[i].id);
            }
            canopus_memset(&s_core.islands[i], 0, sizeof(s_core.islands[i]));
            removed++;
        }
    }
    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_core.tiles[i].used && luminkit_str_eq(s_core.tiles[i].owner_id, owner_id)) {
            if (!s_core.tiles[i].dry_run && s_core.adapter->ops.tile_detach != 0) {
                (void)s_core.adapter->ops.tile_detach(s_core.ctx, s_core.tiles[i].id);
            }
            canopus_memset(&s_core.tiles[i], 0, sizeof(s_core.tiles[i]));
            removed++;
        }
    }
    for (i = 0u; i < LUMINKIT_MAX_NOTIFS; i++) {
        if (s_core.notifs[i].used && luminkit_str_eq(s_core.notifs[i].owner_id, owner_id)) {
            if (!s_core.notifs[i].dry_run && !s_core.notifs[i].evictable &&
                s_core.adapter->ops.notify_revoke != 0) {
                (void)s_core.adapter->ops.notify_revoke(s_core.ctx, s_core.notifs[i].id);
            }
            canopus_memset(&s_core.notifs[i], 0, sizeof(s_core.notifs[i]));
            removed++;
        }
    }
    for (i = 0u; i < LUMINKIT_MAX_SCHED_JOBS; i++) {
        if (s_core.sched_jobs[i].used &&
            luminkit_str_eq(s_core.sched_jobs[i].owner_id, owner_id)) {
            canopus_memset(&s_core.sched_jobs[i], 0, sizeof(s_core.sched_jobs[i]));
            removed++;
        }
    }
    return removed;
}

/* --- ABI 1.4 Optional Exact-Timestamp Scheduler (zero business policy) --- */

static int32_t fire_sched_slot(const struct lk_sched_slot *j)
{
    if (j->kind == LUMINKIT_SCHED_KIND_NOTIFY) {
        struct luminkit_notification_req_v1 req;
        canopus_memset(&req, 0, sizeof(req));
        req.struct_size = sizeof(req);
        req.owner_id = j->owner_id;
        req.tag = j->job_key;
        req.title = j->title;
        req.body = (j->body[0] != '\0') ? j->body : " ";
        req.icon_path = (j->icon_path[0] != '\0') ? j->icon_path : 0;
        req.priority = j->priority;
        req.flags = j->flags;
        return svc_notify_post(s_core.generation, &req);
    }
    if (j->kind == LUMINKIT_SCHED_KIND_ISLAND) {
        struct luminkit_island_desc_v1 desc;
        struct luminkit_island_ext_v1 ext;
        uint32_t i;
        /* Replace any existing island with the same (owner_id, job_key). */
        for (i = 0u; i < LUMINKIT_MAX_ISLANDS; i++) {
            if (s_core.islands[i].used &&
                luminkit_str_eq(s_core.islands[i].owner_id, j->owner_id) &&
                luminkit_str_eq(s_core.islands[i].island_key, j->job_key)) {
                (void)svc_island_dismiss(s_core.generation, s_core.islands[i].id);
                break;
            }
        }
        canopus_memset(&desc, 0, sizeof(desc));
        desc.struct_size = sizeof(desc);
        desc.owner_id = j->owner_id;
        desc.island_key = j->job_key;
        desc.title = j->title;
        desc.subtitle = (j->body[0] != '\0') ? j->body : 0;
        desc.short_text = (j->short_text[0] != '\0') ? j->short_text : 0;
        desc.icon_path = (j->icon_path[0] != '\0') ? j->icon_path : 0;
        desc.template_kind = LUMINKIT_ISLAND_TPL_PILL;
        desc.accent_rgb = j->accent_rgb;
        desc.priority = j->priority;
        desc.flags = j->flags;

        canopus_memset(&ext, 0, sizeof(ext));
        ext.struct_size = sizeof(ext);
        ext.app_name = (j->app_name[0] != '\0') ? j->app_name : 0;
        ext.hint_label = (j->hint_label[0] != '\0') ? j->hint_label : 0;
        ext.hint_value = (j->hint_value[0] != '\0') ? j->hint_value : 0;
        ext.small_icon_path = (j->small_icon_path[0] != '\0') ? j->small_icon_path : 0;

        return island_publish_internal(s_core.generation, &desc, &ext);
    }
    return LUMINKIT_ERR_ARGUMENT;
}

static int32_t svc_sched_upsert(uint32_t expected_gen,
                                const struct luminkit_sched_job_v1 *job)
{
    uint32_t i;
    int32_t slot_idx = -1;
    int32_t rc = check_active_gen(expected_gen);
    struct lk_sched_slot *slot;

    if (rc != LUMINKIT_OK) return rc;
    if (job == 0 || job->struct_size < sizeof(*job)) return LUMINKIT_ERR_ARGUMENT;
    if (!valid_required_str(job->owner_id, LUMINKIT_OWNER_ID_MAX) ||
        !valid_required_str(job->job_key, LUMINKIT_KEY_MAX) ||
        !valid_required_str(job->title, LUMINKIT_TITLE_MAX) ||
        !valid_optional_str(job->body, LUMINKIT_BODY_MAX) ||
        !valid_optional_str(job->short_text, LUMINKIT_KEY_MAX) ||
        !valid_optional_str(job->app_name, LUMINKIT_TITLE_MAX) ||
        !valid_optional_str(job->hint_label, LUMINKIT_KEY_MAX) ||
        !valid_optional_str(job->hint_value, LUMINKIT_KEY_MAX) ||
        !valid_optional_str(job->icon_path, LUMINKIT_PATH_MAX) ||
        !valid_optional_str(job->small_icon_path, LUMINKIT_PATH_MAX)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (job->kind != LUMINKIT_SCHED_KIND_NOTIFY &&
        job->kind != LUMINKIT_SCHED_KIND_ISLAND) {
        return LUMINKIT_ERR_ARGUMENT;
    }

    for (i = 0u; i < LUMINKIT_MAX_SCHED_JOBS; i++) {
        if (s_core.sched_jobs[i].used) {
            if (luminkit_str_eq(s_core.sched_jobs[i].owner_id, job->owner_id) &&
                luminkit_str_eq(s_core.sched_jobs[i].job_key, job->job_key)) {
                slot_idx = (int32_t)i;
                break;
            }
        } else if (slot_idx < 0) {
            slot_idx = (int32_t)i;
        }
    }
    if (slot_idx < 0) return LUMINKIT_ERR_NOMEM;

    slot = &s_core.sched_jobs[slot_idx];
    canopus_memset(slot, 0, sizeof(*slot));
    slot->used = 1u;
    slot->kind = (uint8_t)job->kind;
    slot->trigger_epoch_sec = job->trigger_epoch_sec;
    slot->accent_rgb = job->accent_rgb;
    slot->priority = job->priority;
    slot->flags = job->flags;
    (void)luminkit_str_copy(slot->owner_id, sizeof(slot->owner_id), job->owner_id);
    (void)luminkit_str_copy(slot->job_key, sizeof(slot->job_key), job->job_key);
    (void)luminkit_str_copy(slot->title, sizeof(slot->title), job->title);
    (void)luminkit_str_copy(slot->body, sizeof(slot->body), job->body);
    (void)luminkit_str_copy(slot->short_text, sizeof(slot->short_text), job->short_text);
    (void)luminkit_str_copy(slot->app_name, sizeof(slot->app_name), job->app_name);
    (void)luminkit_str_copy(slot->hint_label, sizeof(slot->hint_label), job->hint_label);
    (void)luminkit_str_copy(slot->hint_value, sizeof(slot->hint_value), job->hint_value);
    (void)luminkit_str_copy(slot->icon_path, sizeof(slot->icon_path), job->icon_path);
    (void)luminkit_str_copy(slot->small_icon_path, sizeof(slot->small_icon_path),
                            job->small_icon_path);

    if (job->trigger_epoch_sec == 0u) {
        struct lk_sched_slot immediate = *slot;
        canopus_memset(slot, 0, sizeof(*slot));
        return fire_sched_slot(&immediate);
    }
    return LUMINKIT_OK;
}

static int32_t svc_sched_cancel(uint32_t expected_gen,
                                const char *owner_id,
                                const char *job_key)
{
    uint32_t i;
    int32_t rc = check_active_gen(expected_gen);
    if (rc != LUMINKIT_OK) return rc;
    if (!valid_required_str(owner_id, LUMINKIT_OWNER_ID_MAX) ||
        !valid_required_str(job_key, LUMINKIT_KEY_MAX)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    for (i = 0u; i < LUMINKIT_MAX_SCHED_JOBS; i++) {
        if (s_core.sched_jobs[i].used &&
            luminkit_str_eq(s_core.sched_jobs[i].owner_id, owner_id) &&
            luminkit_str_eq(s_core.sched_jobs[i].job_key, job_key)) {
            canopus_memset(&s_core.sched_jobs[i], 0, sizeof(s_core.sched_jobs[i]));
            return LUMINKIT_OK;
        }
    }
    return LUMINKIT_ERR_NOTFOUND;
}

static int32_t svc_sched_clear_owner(uint32_t expected_gen, const char *owner_id)
{
    uint32_t i;
    int32_t removed = 0;
    int32_t rc = check_active_gen(expected_gen);
    if (rc != LUMINKIT_OK) return rc;
    if (!valid_required_str(owner_id, LUMINKIT_OWNER_ID_MAX)) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    for (i = 0u; i < LUMINKIT_MAX_SCHED_JOBS; i++) {
        if (s_core.sched_jobs[i].used &&
            luminkit_str_eq(s_core.sched_jobs[i].owner_id, owner_id)) {
            canopus_memset(&s_core.sched_jobs[i], 0, sizeof(s_core.sched_jobs[i]));
            removed++;
        }
    }
    return removed;
}

static int32_t svc_open_page(uint32_t expected_gen,
                             uint32_t app_id,
                             uint32_t page_id)
{
    int32_t rc = check_active_gen(expected_gen);
    if (rc != LUMINKIT_OK) return rc;
    if (app_id == 0u || app_id > 0xFFFFu || page_id > 0xFFFFu) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (s_core.adapter == 0 || s_core.adapter->ops.open_page == 0) {
        return LUMINKIT_ERR_NOT_IMPLEMENTED;
    }
    rc = s_core.adapter->ops.open_page(s_core.ctx, app_id, page_id);
    if (rc != LUMINKIT_OK) s_core.last_error = rc;
    return rc;
}

static struct luminkit_service_v1 s_service = {
    LUMINKIT_MAGIC_SERVICE,
    sizeof(struct luminkit_service_v1),
    LUMINKIT_ABI_MAJOR,
    LUMINKIT_ABI_MINOR,
    0u,
    svc_query_caps,
    svc_widget_register,
    svc_widget_update,
    svc_widget_unregister,
    svc_notify_post,
    svc_notify_cancel,
    svc_notify_query_quota,
    svc_island_publish,
    svc_island_update,
    svc_island_dismiss,
    svc_tile_register,
    svc_tile_update,
    svc_tile_set_state,
    svc_tile_unregister,
    svc_unregister_owner,
    svc_open_page,
    svc_widget_set_canvas,
    svc_widget_patch_nodes,
    svc_widget_query_metrics,
    svc_island_publish_ext,
    svc_sched_upsert,
    svc_sched_cancel,
    svc_sched_clear_owner,
};

/* -------------------------------------------------------------------------- */
/* Lifecycle & Accessors                                                      */
/* -------------------------------------------------------------------------- */

void luminkit_core_reset_for_test(void)
{
    canopus_memset(&s_core, 0, sizeof(s_core));
    luminkit_config_defaults(&s_core.cfg);
    s_service.generation = 0u;
}

int32_t luminkit_core_prepare(const struct canopus_context_v1 *ctx,
                              const struct luminkit_target_adapter *adapter)
{
    int32_t rc;
    if (ctx == 0 || adapter == 0 || adapter->info.target_id == 0) {
        return LUMINKIT_ERR_ARGUMENT;
    }
    if (ctx->target_id != 0 &&
        !luminkit_str_eq(ctx->target_id, adapter->info.target_id)) {
        return LUMINKIT_ERR_STATE;
    }
    if (adapter->ops.on_prepare != 0) {
        rc = adapter->ops.on_prepare(ctx);
        if (rc != LUMINKIT_OK) return rc;
    }
    s_core.ctx = ctx;
    s_core.adapter = adapter;
    s_core.notify_backend_runtime = resolve_notify_backend(ctx, adapter);
    s_core.quickapp_backend_runtime = adapter->info.quickapp_backend;
    (void)luminkit_config_load(ctx, &s_core.cfg);
    return LUMINKIT_OK;
}

int32_t luminkit_core_activate(const struct canopus_context_v1 *ctx,
                               const struct luminkit_target_adapter *adapter)
{
    int32_t rc;
    if (ctx == 0 || adapter == 0) return LUMINKIT_ERR_ARGUMENT;
    if (s_core.active != 0u) return LUMINKIT_ERR_STATE;
    if (ctx->target_id != 0 &&
        !luminkit_str_eq(ctx->target_id, adapter->info.target_id)) {
        return LUMINKIT_ERR_STATE;
    }

    s_core.ctx = ctx;
    s_core.adapter = adapter;
    s_core.notify_backend_runtime = resolve_notify_backend(ctx, adapter);
    s_core.quickapp_backend_runtime = adapter->info.quickapp_backend;
    (void)luminkit_config_load(ctx, &s_core.cfg);

    if (adapter->ops.on_activate != 0) {
        rc = adapter->ops.on_activate(ctx);
        if (rc != LUMINKIT_OK) {
            s_core.last_error = rc;
            return rc;
        }
    }

    s_core.generation++;
    if (s_core.generation == 0u) s_core.generation = 1u;
    s_service.generation = s_core.generation;
    s_core.activations++;
    s_core.active = 1u;
    s_core.last_error = LUMINKIT_OK;
    return LUMINKIT_OK;
}

int32_t luminkit_core_deactivate(const struct canopus_context_v1 *ctx)
{
    uint32_t i;
    if (s_core.active && s_core.adapter != 0) {
        for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
            if (s_core.widgets[i].used && !s_core.widgets[i].dry_run &&
                s_core.adapter->ops.widget_detach != 0) {
                (void)s_core.adapter->ops.widget_detach(ctx, s_core.widgets[i].id);
            }
        }
        for (i = 0u; i < LUMINKIT_MAX_ISLANDS; i++) {
            if (s_core.islands[i].used && !s_core.islands[i].dry_run &&
                s_core.adapter->ops.island_detach != 0) {
                (void)s_core.adapter->ops.island_detach(ctx, s_core.islands[i].id);
            }
        }
        for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
            if (s_core.tiles[i].used && !s_core.tiles[i].dry_run &&
                s_core.adapter->ops.tile_detach != 0) {
                (void)s_core.adapter->ops.tile_detach(ctx, s_core.tiles[i].id);
            }
        }
        for (i = 0u; i < LUMINKIT_MAX_NOTIFS; i++) {
            if (s_core.notifs[i].used && !s_core.notifs[i].dry_run &&
                !s_core.notifs[i].evictable &&
                s_core.adapter->ops.notify_revoke != 0) {
                (void)s_core.adapter->ops.notify_revoke(ctx, s_core.notifs[i].id);
            }
        }
        if (s_core.adapter->ops.on_deactivate != 0) {
            (void)s_core.adapter->ops.on_deactivate(ctx);
        }
    }

    canopus_memset(s_core.widgets, 0, sizeof(s_core.widgets));
    canopus_memset(s_core.node_pool, 0, sizeof(s_core.node_pool));
    s_core.node_pool_used = 0u;
    canopus_memset(s_core.draw_pool, 0, sizeof(s_core.draw_pool));
    s_core.draw_pool_used = 0u;
    canopus_memset(s_core.notifs, 0, sizeof(s_core.notifs));
    canopus_memset(s_core.islands, 0, sizeof(s_core.islands));
    canopus_memset(s_core.tiles, 0, sizeof(s_core.tiles));
    canopus_memset(s_core.sched_jobs, 0, sizeof(s_core.sched_jobs));
    s_core.active = 0u;
    s_core.bus_ready = 0u;
    s_core.quickapp_bound = 0u;
    s_core.generation++;
    if (s_core.generation == 0u) s_core.generation = 1u;
    s_service.generation = 0u;
    return LUMINKIT_OK;
}

int32_t luminkit_core_query_status_record(struct canopus_status_writer_v1 *writer)
{
    uint32_t flags = 0u;
    if (writer == 0) return -1;

    if (s_core.active) flags |= (1u << 0);
    if (s_core.bus_ready) flags |= (1u << 1);
    if (s_core.quickapp_bound) flags |= (1u << 2);

    /* Compact LMK1 status record (40 bytes, <= CANOPUS_STATUS_RECORD_MAX=128). */
    if (canopus_status_put_u32(writer, LUMINKIT_MAGIC_SERVICE) != 0) return -1;
    if (canopus_status_put_u16(writer, LUMINKIT_ABI_MAJOR) != 0) return -1;
    if (canopus_status_put_u16(writer, LUMINKIT_ABI_MINOR) != 0) return -1;
    if (canopus_status_put_u32(writer, s_core.generation) != 0) return -1;
    if (canopus_status_put_u32(writer, s_core.activations) != 0) return -1;
    if (canopus_status_put_u32(writer, flags) != 0) return -1;
    if (canopus_status_put_u32(writer, compute_supported_mask()) != 0) return -1;
    if (canopus_status_put_u32(writer, luminkit_config_enabled_mask(&s_core.cfg)) != 0) return -1;
    if (canopus_status_put_u16(writer, count_widgets()) != 0) return -1;
    if (canopus_status_put_u16(writer, count_islands()) != 0) return -1;
    if (canopus_status_put_u16(writer, count_tiles()) != 0) return -1;
    if (canopus_status_put_u16(writer, count_notifs()) != 0) return -1;
    if (canopus_status_put_u32(writer, (uint32_t)s_core.last_error) != 0) return -1;
    return 0;
}

const struct luminkit_service_v1 *luminkit_core_service(void)
{
    return &s_service;
}

const struct luminkit_target_adapter *luminkit_core_adapter(void)
{
    return s_core.adapter;
}

const struct canopus_context_v1 *luminkit_core_context(void)
{
    return s_core.ctx;
}

uint32_t luminkit_core_generation(void)
{
    return s_core.generation;
}

int luminkit_core_is_active(void)
{
    return s_core.active != 0u;
}

int luminkit_core_widget_enabled(void)
{
    return s_core.active != 0u && s_core.cfg.widget_enabled != 0u;
}

const struct luminkit_widget_canvas_v1 *luminkit_core_widget_get_canvas(
    int32_t widget_id,
    const struct luminkit_widget_node_v1 **out_nodes,
    uint32_t *out_count)
{
    uint32_t i;
    if (out_nodes != 0) *out_nodes = 0;
    if (out_count != 0) *out_count = 0u;
    if (widget_id <= 0) return 0;

    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        const struct lk_widget_slot *slot = &s_core.widgets[i];
        if (slot->used && slot->has_canvas && slot->id == widget_id) {
            if (out_nodes != 0) {
                *out_nodes = (slot->canvas.node_count > 0u)
                    ? &s_core.node_pool[slot->node_start]
                    : 0;
            }
            if (out_count != 0) *out_count = slot->canvas.node_count;
            return &slot->canvas;
        }
    }
    return 0;
}

const struct luminkit_draw_cmd_v1 *luminkit_core_widget_get_draw_cmds(
    int32_t widget_id,
    uint32_t *out_count)
{
    uint32_t i;
    if (out_count != 0) *out_count = 0u;
    if (widget_id <= 0) return 0;

    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        const struct lk_widget_slot *slot = &s_core.widgets[i];
        if (slot->used && slot->has_canvas && slot->id == widget_id) {
            if (out_count != 0) *out_count = slot->canvas.draw_cmd_count;
            return (slot->canvas.draw_cmd_count > 0u)
                ? &s_core.draw_pool[slot->draw_start]
                : 0;
        }
    }
    return 0;
}

int luminkit_core_tile_enabled(void)
{
    return s_core.active != 0u && s_core.cfg.tile_enabled != 0u;
}

static void core_haptic_tap(uint32_t duration_ms)
{
    if (s_core.ctx != 0 &&
        canopus_services_has(s_core.ctx, CANOPUS_SVC_HAPTICS, 1) &&
        s_core.ctx->haptics != 0 &&
        s_core.ctx->haptics->vibrate != 0) {
        (void)s_core.ctx->haptics->vibrate(s_core.ctx, duration_ms);
    }
}

int32_t luminkit_core_dispatch_widget_action(int32_t widget_id, uint32_t action_code)
{
    uint32_t i;
    luminkit_widget_action_cb_t cb = 0;
    void *user_data = 0;
    int found = 0;

    if (!s_core.active) return LUMINKIT_ERR_STATE;
    if (!s_core.cfg.widget_enabled) return LUMINKIT_ERR_DISABLED;
    if (widget_id <= 0) return LUMINKIT_ERR_ARGUMENT;

    for (i = 0u; i < LUMINKIT_MAX_WIDGETS; i++) {
        if (s_core.widgets[i].used && !s_core.widgets[i].dry_run &&
            s_core.widgets[i].id == widget_id) {
            cb = s_core.widgets[i].on_action;
            user_data = s_core.widgets[i].user_data;
            found = 1;
            break;
        }
    }
    if (!found) return LUMINKIT_ERR_NOTFOUND;
    if (cb == 0) return LUMINKIT_ERR_UNSUPPORTED;

    core_haptic_tap(action_code == LUMINKIT_WIDGET_ACTION_LONG_PRESS ? 35u : 20u);
    cb(widget_id, action_code, user_data);
    return LUMINKIT_OK;
}

int32_t luminkit_core_dispatch_tile_click(int32_t tile_id)
{
    uint32_t i;
    luminkit_tile_click_cb_t cb = 0;
    void *user_data = 0;
    uint32_t state = 0u;
    uint32_t kind = 0u;
    int found = 0;

    if (!s_core.active) return LUMINKIT_ERR_STATE;
    if (!s_core.cfg.tile_enabled) return LUMINKIT_ERR_DISABLED;
    if (tile_id <= 0) return LUMINKIT_ERR_ARGUMENT;

    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_core.tiles[i].used && !s_core.tiles[i].dry_run &&
            s_core.tiles[i].id == tile_id) {
            cb = s_core.tiles[i].on_click;
            user_data = s_core.tiles[i].user_data;
            state = s_core.tiles[i].state;
            kind = s_core.tiles[i].tile_kind;
            found = 1;
            break;
        }
    }
    if (!found) return LUMINKIT_ERR_NOTFOUND;
    if (state == LUMINKIT_TILE_STATE_UNAVAILABLE) return LUMINKIT_ERR_STATE;

    core_haptic_tap(20u);
    if (cb != 0) {
        cb(tile_id, state, user_data);
        return LUMINKIT_OK;
    }
    if (kind == LUMINKIT_TILE_KIND_TOGGLE) {
        uint32_t next_state = (state == LUMINKIT_TILE_STATE_ACTIVE)
            ? LUMINKIT_TILE_STATE_INACTIVE
            : LUMINKIT_TILE_STATE_ACTIVE;
        return svc_tile_set_state(s_core.generation, tile_id, next_state);
    }
    return LUMINKIT_OK;
}

int32_t luminkit_core_dispatch_tile_long_press(int32_t tile_id)
{
    uint32_t i;
    luminkit_tile_click_cb_t cb = 0;
    void *user_data = 0;
    uint32_t state = 0u;
    int found = 0;

    if (!s_core.active) return LUMINKIT_ERR_STATE;
    if (!s_core.cfg.tile_enabled) return LUMINKIT_ERR_DISABLED;
    if (tile_id <= 0) return LUMINKIT_ERR_ARGUMENT;

    for (i = 0u; i < LUMINKIT_MAX_TILES; i++) {
        if (s_core.tiles[i].used && !s_core.tiles[i].dry_run &&
            s_core.tiles[i].id == tile_id) {
            cb = s_core.tiles[i].on_long_press;
            user_data = s_core.tiles[i].user_data;
            state = s_core.tiles[i].state;
            found = 1;
            break;
        }
    }
    if (!found) return LUMINKIT_ERR_NOTFOUND;
    if (state == LUMINKIT_TILE_STATE_UNAVAILABLE) return LUMINKIT_ERR_STATE;
    if (cb == 0) return LUMINKIT_ERR_UNSUPPORTED;

    core_haptic_tap(35u);
    cb(tile_id, state, user_data);
    return LUMINKIT_OK;
}

void luminkit_core_get_config(struct luminkit_config *out_cfg)
{
    if (out_cfg == 0) return;
    *out_cfg = s_core.cfg;
}

int32_t luminkit_core_update_config(const struct luminkit_config *new_cfg)
{
    if (new_cfg == 0) return LUMINKIT_ERR_ARGUMENT;
    s_core.cfg = *new_cfg;
    if (s_core.ctx != 0) {
        (void)luminkit_config_save(s_core.ctx, &s_core.cfg);
    }
    return LUMINKIT_OK;
}

void luminkit_core_get_summary(struct luminkit_status_summary *out_summary)
{
    if (out_summary == 0) return;
    out_summary->generation = s_core.generation;
    out_summary->activations = s_core.activations;
    out_summary->active = s_core.active;
    out_summary->bus_ready = s_core.bus_ready;
    out_summary->quickapp_bound = s_core.quickapp_bound;
    out_summary->enabled_mask = luminkit_config_enabled_mask(&s_core.cfg);
    out_summary->supported_mask = compute_supported_mask();
    out_summary->notify_backend = s_core.notify_backend_runtime;
    out_summary->quickapp_backend = s_core.quickapp_backend_runtime;
    out_summary->reserved_pad[0] = 0u;
    out_summary->reserved_pad[1] = 0u;
    out_summary->widget_count = count_widgets();
    out_summary->island_count = count_islands();
    out_summary->tile_count = count_tiles();
    out_summary->notify_active = count_notifs();
    out_summary->notify_total = s_core.notify_posted_total;
    out_summary->last_error = s_core.last_error;
}

void luminkit_core_set_bridge_state(uint32_t bus_ready,
                                    uint32_t quickapp_bound,
                                    uint8_t quickapp_backend)
{
    s_core.bus_ready = bus_ready ? 1u : 0u;
    s_core.quickapp_bound = quickapp_bound ? 1u : 0u;
    s_core.quickapp_backend_runtime = quickapp_backend;
}

uint32_t luminkit_core_read_wall_sec(void)
{
    if (s_core.adapter != 0 && s_core.adapter->ops.read_wall_sec != 0) {
        return s_core.adapter->ops.read_wall_sec(s_core.ctx);
    }
    return 0u;
}

uint16_t luminkit_core_sched_count(void)
{
    uint32_t i;
    uint16_t n = 0u;
    for (i = 0u; i < LUMINKIT_MAX_SCHED_JOBS; i++) {
        if (s_core.sched_jobs[i].used) n++;
    }
    return n;
}

int32_t luminkit_core_sched_tick(uint32_t now_utc_sec)
{
    uint32_t i;
    int32_t fired = 0;
    if (!s_core.active || now_utc_sec == 0u) return 0;
    for (i = 0u; i < LUMINKIT_MAX_SCHED_JOBS; i++) {
        if (s_core.sched_jobs[i].used &&
            s_core.sched_jobs[i].trigger_epoch_sec <= now_utc_sec) {
            struct lk_sched_slot copy = s_core.sched_jobs[i];
            canopus_memset(&s_core.sched_jobs[i], 0, sizeof(s_core.sched_jobs[i]));
            if (fire_sched_slot(&copy) >= 0) fired++;
        }
    }
    return fired;
}
