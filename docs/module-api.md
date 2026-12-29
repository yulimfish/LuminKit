# Consumer Module API Guide (`docs/module-api.md`)

Other Canopus ABI 2 modules (C or Rust) call LuminKit without linking against LuminKit symbols or hardcoding firmware addresses.

## 1. Headers

Include LuminKit's public headers from `LuminKit/include/`:

- `luminkit_abi.h` — binary ABI v1.5 types, constants, error codes, bus topics, gradient & 2D draw descriptors, Focus V2 ext/scheduler types, and `struct luminkit_service_v1`.
- `luminkit_client.h` — header-only C helper for discovery, lifecycle event binding, and typed calls.
- `luminkit_widget_dsl.h` — header-only C builder, gradient, 2D draw-command, and node-patch DSL for ABI 1.4 widgets.
- `luminkit_widget_presets.h` — parameterized replicator builders for all 25 `p67` / 23 `q66` built-in system widgets.

In your consumer module's `Canopus.toml`:

```toml
[build]
include_dirs = ["../LuminKit/include"]
```

---

## 2. Discovering & Binding LuminKit (Load-Order Independent)

Because Canopus module activation order is not fixed, consumers should support **both** synchronous discovery (when `luminkit` is already active) and asynchronous readiness (when `luminkit` activates later):

```c
#include "canopus_module_entry.h"
#include "luminkit_client.h"

static struct luminkit_client s_lk;
static int32_t s_ready_sub = -1;
static int32_t s_stop_sub = -1;

static void on_luminkit_ready(const struct canopus_context_v1 *ctx,
                              const char *topic,
                              const void *payload,
                              uint32_t len,
                              void *user_data)
{
    (void)ctx; (void)topic; (void)user_data;
    /* Safe inside bus callback: does NOT call ctx->bus->publish. */
    if (luminkit_client_bind_ready_event(payload, len, &s_lk) == LUMINKIT_OK) {
        /* Now safe to call luminkit_query_caps(&s_lk, ...), etc. */
    }
}

static void on_luminkit_stopping(const struct canopus_context_v1 *ctx,
                                 const char *topic,
                                 const void *payload,
                                 uint32_t len,
                                 void *user_data)
{
    (void)ctx; (void)topic; (void)payload; (void)len; (void)user_data;
    luminkit_client_reset(&s_lk);
}

static int32_t my_activate(const struct canopus_context_v1 *ctx)
{
    s_ready_sub = ctx->bus->subscribe(ctx, LUMINKIT_BUS_TOPIC_READY, on_luminkit_ready, 0);
    s_stop_sub = ctx->bus->subscribe(ctx, LUMINKIT_BUS_TOPIC_STOPPING, on_luminkit_stopping, 0);

    if (luminkit_client_discover(ctx, &s_lk) == LUMINKIT_OK) {
        /* LuminKit is already active and bound! */
    }
    return 0;
}

static int32_t my_deactivate(const struct canopus_context_v1 *ctx)
{
    if (luminkit_client_is_bound(&s_lk)) {
        (void)luminkit_unregister_owner(&s_lk, "my_module");
    }
    if (s_stop_sub >= 0) (void)ctx->bus->unsubscribe(ctx, s_stop_sub);
    if (s_ready_sub >= 0) (void)ctx->bus->unsubscribe(ctx, s_ready_sub);
    luminkit_client_reset(&s_lk);
    return 0;
}
```

---

## 3. Querying Capabilities

Always check `luminkit_query_caps()` before assuming a domain backend is native on the active firmware:

```c
struct luminkit_capabilities_v1 caps = {0};
caps.struct_size = sizeof(caps);
if (luminkit_query_caps(&s_lk, &caps) == LUMINKIT_OK) {
    /* Inspect caps.widget_backend, caps.notify_backend,
     * caps.island_backend, caps.tile_backend, caps.enabled_mask */
}
```

---

## 4. Domain Operations

### 4.1 Widgets (`widget_*`)

LuminKit supports both **classic template widgets** and **ABI 1.3 free-form declarative canvases**:

#### 4.1.1 Template Widgets

- `luminkit_widget_register(&s_lk, &desc)` -> positive `widget_id` or negative error
- `luminkit_widget_update(&s_lk, widget_id, &upd)` -> `LUMINKIT_OK` or negative error
- `luminkit_widget_unregister(&s_lk, widget_id)` -> `LUMINKIT_OK` or negative error

Key rules:
- `(owner_id, widget_key)` must be unique (`LUMINKIT_ERR_EXIST` on duplicate).
- Capacity: `LUMINKIT_MAX_WIDGETS` (16).
- Size classes (`enum luminkit_widget_size`): `COMPACT` (1), `MEDIUM` (2), `LARGE` (3).
- Layouts (`enum luminkit_widget_layout`): `CARD` (1), `METRIC` (2), `LIST` (3), `CUSTOM` (4). For `METRIC`/`CARD` layouts, `payload` (`payload_len` UTF-8 bytes) renders as the primary value/summary text below `title` and `subtitle`, and can be refreshed live via `luminkit_widget_update()`.
- Interactive callbacks: set `LUMINKIT_WIDGET_FLAG_INTERACTIVE` and `on_action(widget_id, action_code, user_data)` to receive `LUMINKIT_WIDGET_ACTION_CLICK` (`0u`) and `LUMINKIT_WIDGET_ACTION_LONG_PRESS` (`1u`) on the LVGL UI thread (e.g., to update the widget live via `luminkit_widget_update()` or open a destination page via `luminkit_open_page()`).
- Set `LUMINKIT_WIDGET_FLAG_DRY_RUN` to test registration/update/unregistration against the in-memory slot registry without mounting a native widget card.

#### 4.1.2 Free-Form Declarative Widget Canvases, Gradients & 2D Draw (ABI 1.3 / 1.4)

Creators can query display geometry and construct fully custom multi-node widgets using [`include/luminkit_widget_dsl.h`](../include/luminkit_widget_dsl.h) (plus ready-made parameterized system replicators in [`include/luminkit_widget_presets.h`](../include/luminkit_widget_presets.h)):

- `luminkit_widget_query_metrics(&s_lk, &metrics)` -> inspect active target `screen_width`, `screen_height`, `deck_width` (`326` on `p67`, `212` on `q66`), `default_card_radius`, `flags` (`LUMINKIT_WMETRIC_FLAG_PAGE_PER_WIDGET` on `q66` where each widget owns an independent `212x520` page; `0` on `p67` scrollable deck), `max_nodes_per_widget` (`16`), and shared `node_pool_free` / `node_pool_capacity` (`96`).
- **Attaching a canvas** (either method works):
  - **Inline during registration/update**: pass `wdesc.layout_kind = LUMINKIT_WIDGET_LAYOUT_CUSTOM`, `wdesc.payload = &canvas`, `wdesc.payload_len = sizeof(canvas)` (with `canvas.magic == LUMINKIT_MAGIC_WIDGET_CANVAS`).
  - **Separate call**: `luminkit_widget_set_canvas(&s_lk, widget_id, &canvas)`.
- **Card container, native gradients & deck packing** (`struct luminkit_widget_canvas_v1`):
  - `width` / `height` accept pixels, `LUMINKIT_WCOORD_PCT(1..100)`, or `LUMINKIT_WCOORD_AUTO` (full `deck_width` / `size_class` default height).
  - Style & linear gradients: `bg_color`, `bg_opa`, `radius`, `luminkit_canvas_set_gradient(&canvas, grad_color, LUMINKIT_WGRAD_VER | LUMINKIT_WGRAD_HOR, main_stop, grad_stop)`, `border_color`, `border_width`, `border_opa`, `pad_*`, `margin_bottom`.
  - Flags: `LUMINKIT_WCANVAS_FLAG_INLINE` allows narrow cards (e.g. `LUMINKIT_WCOORD_PCT(48)`) to pack side-by-side on one row when they fit within `deck_width`; `LUMINKIT_WCANVAS_FLAG_NO_CLIP` disables corner clipping; `LUMINKIT_WCANVAS_FLAG_FULL_PAGE` requests full-screen `212x520` page presentation on `PAGE_PER_WIDGET` targets such as `q66`.
- **Hierarchical layout & positioning**:
  - `nodes[]` holds up to `LUMINKIT_WIDGET_MAX_NODES` (`16`) nodes, sharing `LUMINKIT_WIDGET_NODE_POOL_MAX` (`96`) slots across active custom widgets. Every `parent_index` must satisfy `-1 <= parent_index < current_index` and reference a `LUMINKIT_WNODE_BOX`.
  - Container `layout_mode` (on canvas root or any `BOX`): `LUMINKIT_WLAYOUT_ABSOLUTE` (9-point anchors `LUMINKIT_WALIGN_*` + signed `x`/`y`), `COLUMN`, `ROW`, or `GRID` (`grid_cols` 1..6, `gap`, `row_gap`, `cross_align` `START`/`CENTER`/`END`).
- **Node types, gradients & 2D vector drawing (`LUMINKIT_WNODE_DRAW`)**:
  - `LUMINKIT_WNODE_BOX` (nested container + gradient), `LABEL` (`WFONT_SMALL`/`MEDIUM`/`LARGE`, `WTALIGN_LEFT`/`CENTER`/`RIGHT`), `IMAGE` (LVGL asset path + `scale_x`/`scale_y` where `256 = 1.0x`), `BAR` (`value_min`/`value_max`/`value_cur`, track & gradient indicator), `BUTTON` (clickable gradient pill with centered label), and `LUMINKIT_WNODE_DRAW` (anti-aliased vector canvas rendered in fixed-point ARGB8888 via [`src/widget_draw.c`](../src/widget_draw.c)).
  - Attach `struct luminkit_draw_cmd_v1 draws[LUMINKIT_WIDGET_MAX_DRAW_CMDS]` via `luminkit_canvas_set_draw_storage(&canvas, draws)` and compose up to `16` draw commands per widget (`GRAD_RECT`, `RADIAL_GLOW`, `LINE` with optional dash/gradient, `POLYLINE` with `AREA_FILL`/`DOTS`/`NORM_1000`, `ARC` with gradient/track/round caps, `BARS` with `BAR_RANGE`/`STAGE_PALETTE`, and `CIRCLE`).
  - Set `click_action` / `long_press_action` (e.g. `10u`, `11u`) via `luminkit_canvas_add_button()` or `luminkit_node_set_actions()`; taps dispatch directly to `wdesc.on_action(widget_id, action_code, user_data)` on the UI thread.
- **Live partial updates**:
  - `luminkit_widget_patch_nodes(&s_lk, widget_id, &patch)` updates specific nodes by non-zero `node_id` without rebuilding the LVGL tree (`LUMINKIT_WPATCH_TEXT`, `BAR_VALUE`, `BAR_RANGE`, `BG_COLOR`, `FG_COLOR`, `BORDER`, `OPA`, `HIDDEN`, `GEOMETRY`, `SCALE`).
- **Built-in System Presets (`luminkit_widget_presets.h`)**:
  - Parameterized builders for all 25 built-in `p67` / 23 `q66` widgets (`activities`, `heartrate`, `sleep`, `spo2`, `stress`, `weather`, `breath`, `sport`, `sport_record`, `sport_course`, `calendar`, `alarm`, `stopwatch`, `timer`, `worldclock`, `music`, `compass`, `womenhealth`, `per_calendar`, `aivs`, `alipay`, `wxpay`, `nfccard`, plus `p67`-exclusive `battery` & `mijia`).

Example using `luminkit_widget_dsl.h`:

```c
#include "luminkit_client.h"
#include "luminkit_widget_dsl.h"

struct luminkit_widget_canvas_v1 canvas;
struct luminkit_widget_node_v1 nodes[LUMINKIT_WIDGET_MAX_NODES];
int32_t hdr, row, lbl;

luminkit_canvas_init(&canvas, nodes, LUMINKIT_WCOORD_AUTO, 148);
luminkit_canvas_set_style(&canvas, 0x00141E30, 255u, 28u);
luminkit_canvas_set_border(&canvas, 0x002E5AAC, 2u, 255u);
luminkit_canvas_set_padding(&canvas, 14u, 12u, 14u, 12u);
luminkit_canvas_set_layout(&canvas, LUMINKIT_WLAYOUT_COLUMN, LUMINKIT_WCROSS_START, 10u, 0u, 0u);

hdr = luminkit_canvas_add_box(&canvas, -1, 0u, LUMINKIT_WCOORD_AUTO, 32, 0u, 0u, 0u);
luminkit_node_set_box_layout(&canvas, hdr, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 6u, 0u, 0u);
lbl = luminkit_canvas_add_label(&canvas, (int8_t)hdr, 0u, "Custom", 0x00FFFFFF, LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_LEFT);
luminkit_node_set_size(&canvas, lbl, LUMINKIT_WCOORD_PCT(60), 30);
lbl = luminkit_canvas_add_label(&canvas, (int8_t)hdr, 1u, "60%", 0x0018B87A, LUMINKIT_WFONT_SMALL, LUMINKIT_WTALIGN_RIGHT);
luminkit_node_set_size(&canvas, lbl, LUMINKIT_WCOORD_AUTO, 30);

(void)luminkit_canvas_add_bar(&canvas, -1, 2u, LUMINKIT_WCOORD_AUTO, 16, 0, 100, 60, 0x0022304A, 0x0018B87A, 8u);

row = luminkit_canvas_add_box(&canvas, -1, 0u, LUMINKIT_WCOORD_AUTO, 42, 0u, 0u, 0u);
luminkit_node_set_box_layout(&canvas, row, LUMINKIT_WLAYOUT_ROW, LUMINKIT_WCROSS_CENTER, 10u, 0u, 0u);
(void)luminkit_canvas_add_button(&canvas, (int8_t)row, 3u, "+20%", LUMINKIT_WCOORD_PCT(48), 40,
                                 0x00277AF7, 0x00FFFFFF, LUMINKIT_WFONT_SMALL, 18u, 10u);
(void)luminkit_canvas_add_button(&canvas, (int8_t)row, 4u, "Open", LUMINKIT_WCOORD_PCT(48), 40,
                                 0x00E68A00, 0x00FFFFFF, LUMINKIT_WFONT_SMALL, 18u, 11u);
```

### 4.2 Notifications (`notify_*`)

- `luminkit_notify_post(&s_lk, &req)` -> positive `notify_id` or negative error
- `luminkit_notify_cancel(&s_lk, notify_id)` -> `LUMINKIT_OK` or negative error
- `luminkit_notify_query_quota(&s_lk, &out_quota)` -> `LUMINKIT_OK` or negative error

Key rules:
- Baseline backend delegates to Canopus `ctx->notify->post` / `post_with_icon`.
- `LUMINKIT_NOTIFY_FLAG_REPLACE_TAG` reuses the tracked slot for `(owner_id, tag)`.
- Because baseline `ctx->notify` notifications are fire-and-forget (not revocable), when all 16 tracking slots are occupied by baseline entries, LuminKit FIFO-evicts the oldest baseline entry instead of permanently returning `LUMINKIT_ERR_NOMEM`. Dry-run and future native revocable notification slots remain strictly bounded at `LUMINKIT_MAX_NOTIFS` (16).
- `CANOPUS_NOTIFY_HAPTIC_SKIPPED` from Canopus is treated as success.
- If the active Supervisor omits `CANOPUS_SVC_NOTIFY` (e.g. headless test builds), LuminKit probes this at activation and reports `LUMINKIT_BACKEND_UNSUPPORTED` rather than falsely claiming `BASELINE`.

### 4.3 Super Island (`island_*`)

- `luminkit_island_publish(&s_lk, &desc)` -> positive `island_id` or negative error
- `luminkit_island_update(&s_lk, island_id, &upd)` -> `LUMINKIT_OK` or negative error
- `luminkit_island_dismiss(&s_lk, island_id)` -> `LUMINKIT_OK` or negative error

Key rules:
- `progress_permille` MUST be in `0..1000`.
- `update_mask` selects numeric fields (`LUMINKIT_ISLAND_UPD_ACCENT`, `LUMINKIT_ISLAND_UPD_PROGRESS`, `LUMINKIT_ISLAND_UPD_TTL`).
- Capacity: `LUMINKIT_MAX_ISLANDS` (8).

### 4.4 Control Center Quick Tiles (`tile_*`) & Page Navigation (`open_page`)

- `luminkit_tile_register(&s_lk, &desc)` -> positive `tile_id` or negative error
- `luminkit_tile_update(&s_lk, tile_id, &upd)` -> `LUMINKIT_OK` or negative error
- `luminkit_tile_set_state(&s_lk, tile_id, new_state)` -> `LUMINKIT_OK` or negative error
- `luminkit_tile_unregister(&s_lk, tile_id)` -> `LUMINKIT_OK` or negative error
- `luminkit_open_page(&s_lk, app_id, page_id)` *(ABI 1.2)* -> `LUMINKIT_OK` or negative error

Key rules:
- States: `INACTIVE` (0), `ACTIVE` (1), `BUSY` (2), `UNAVAILABLE` (3).
- Capacity: `LUMINKIT_MAX_TILES` (16).
- Interaction patterns:
  - **Quick Toggle**: use `LUMINKIT_TILE_KIND_TOGGLE` with `on_click` calling `luminkit_tile_set_state` / `luminkit_tile_update` (if `on_click == NULL`, LuminKit auto-toggles `INACTIVE <-> ACTIVE`).
  - **Long Press to Enter Page**: set `LUMINKIT_TILE_FLAG_LONG_PRESS` and `on_long_press` calling `luminkit_open_page(&s_lk, app_id, page_id)` (where `app_id` can be a Canopus `ctx->launcher->register_app` module ID or a system app ID).
  - **Single Click to Enter Page**: use `LUMINKIT_TILE_KIND_ACTION` with `on_click` calling `luminkit_open_page(&s_lk, app_id, page_id)`.
- Callbacks execute on the LVGL UI thread; tiles in `LUMINKIT_TILE_STATE_UNAVAILABLE` ignore click and long-press events.

### 4.5 Owner Bulk Cleanup

- `luminkit_unregister_owner(&s_lk, owner_id)` removes all widgets, islands, tiles, and tracked notifications owned by `owner_id`, returning the count removed. Always call this in your consumer module's `deactivate()`.

---

## 5. Bus Command Envelope Fallback (`luminkit/cmd`)

Callers that prefer not to retain a C vtable pointer (such as Rust modules without a C FFI wrapper) can publish a `struct luminkit_cmd_msg_v1` directly on `LUMINKIT_BUS_TOPIC_CMD` (`"luminkit/cmd"`). LuminKit executes the operation synchronously and stores the return code in `msg.reply->result`.

As of **ABI 1.5**, all 23 service operations are supported over `luminkit/cmd`:
`QUERY_CAPS` (1), `WIDGET_REG` (2), `WIDGET_UNREG` (3), `NOTIFY_POST` (4), `ISLAND_PUBLISH` (5), `ISLAND_DISMISS` (6), `TILE_REG` (7), `TILE_SET_STATE` (8), `TILE_UNREG` (9), `UNREG_OWNER` (10), `WIDGET_UPDATE` (11), `NOTIFY_CANCEL` (12), `NOTIFY_QUERY_QUOTA` (13), `ISLAND_UPDATE` (14), `TILE_UPDATE` (15), `OPEN_PAGE` (16, with `struct luminkit_page_req_v1` in `in_data`), `WIDGET_SET_CANVAS` (17), `WIDGET_PATCH_NODES` (18), `WIDGET_METRICS` (19), `ISLAND_PUBLISH_EXT` (20, with `struct luminkit_island_ext_req_v1` in `in_data`), `SCHED_UPSERT` (21, with `struct luminkit_sched_job_v1`), `SCHED_CANCEL` (22, with `struct luminkit_sched_cancel_req_v1`), and `SCHED_CLEAR_OWNER` (23, with `owner_id` string).

New **ABI 1.5** C client helpers:
- `luminkit_island_publish_ext(&s_lk, &desc, &ext)` (adds optional `app_name`, `hint_label`, `hint_value`, `small_icon_path` and `LUMINKIT_ISLAND_FLAG_VIBRATE`)
- `luminkit_sched_upsert(&s_lk, &job)` / `luminkit_sched_cancel(&s_lk, owner_id, job_key)` / `luminkit_sched_clear_owner(&s_lk, owner_id)` (exact UTC epoch seconds, zero business policy)

> **Reentrancy reminder**: Never publish on `luminkit/cmd` from inside a `ctx->bus` callback (such as `luminkit/ready`) — Canopus rejects recursive bus publishes with `CANOPUS_SVC_ERR_BUSY`. Use the direct `struct luminkit_service_v1 *` pointer carried in `luminkit/ready` instead.

---

## 6. Reference Implementation

See [`demo/luminkit_demo/src/luminkit_demo.c`](../demo/luminkit_demo/src/luminkit_demo.c) for a complete, verified consumer module tested on Mirage for both `p67` and `q66`.
