# Consumer Module API Guide (`docs/module-api.md`)

Other Canopus ABI 2 modules (C or Rust) call LuminKit without linking against LuminKit symbols or hardcoding firmware addresses.

## 1. Headers

Include LuminKit's public headers from `LuminKit/include/`:

- `luminkit_abi.h` — binary ABI v1 types, constants, error codes, bus topics, and `struct luminkit_service_v1`.
- `luminkit_client.h` — header-only C helper for discovery, lifecycle event binding, and typed calls.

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

As of **ABI 1.2**, all 16 service operations are supported over `luminkit/cmd`:
`QUERY_CAPS` (1), `WIDGET_REG` (2), `WIDGET_UNREG` (3), `NOTIFY_POST` (4), `ISLAND_PUBLISH` (5), `ISLAND_DISMISS` (6), `TILE_REG` (7), `TILE_SET_STATE` (8), `TILE_UNREG` (9), `UNREG_OWNER` (10), `WIDGET_UPDATE` (11), `NOTIFY_CANCEL` (12), `NOTIFY_QUERY_QUOTA` (13), `ISLAND_UPDATE` (14), `TILE_UPDATE` (15), and `OPEN_PAGE` (16, with `struct luminkit_page_req_v1` in `in_data`).

> **Reentrancy reminder**: Never publish on `luminkit/cmd` from inside a `ctx->bus` callback (such as `luminkit/ready`) — Canopus rejects recursive bus publishes with `CANOPUS_SVC_ERR_BUSY`. Use the direct `struct luminkit_service_v1 *` pointer carried in `luminkit/ready` instead.

---

## 6. Reference Implementation

See [`demo/luminkit_demo/src/luminkit_demo.c`](../demo/luminkit_demo/src/luminkit_demo.c) for a complete, verified consumer module tested on Mirage for both `p67` and `q66`.
