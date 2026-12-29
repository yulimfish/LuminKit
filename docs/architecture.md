# LuminKit Architecture Specification

## 1. Purpose & Non-Goals

**LuminKit (`luminkit`)** is a foundational, headless **Canopus ABI 2** capability module for Xiaomi Vela wearable firmware. It provides a unified runtime registry, validation layer, lifecycle guard, and exact-target injection boundary for four system extension surfaces:

1. **Widgets (`widget`, 小组件)** — registering, updating, and removing system/launcher widgets.
2. **Notifications (`notification`, 通知)** — posting, updating/replacing, and canceling notifications (bridging Canopus `ctx->notify` as baseline, with extensible hooks for rich firmware notifications).
3. **Super Island Notifications (`super_island`, 超级岛通知)** — publishing, updating, and dismissing live pill/capsule notifications.
4. **Control Center Quick Tiles (`quick_tile`, 控制中心快捷按钮)** — registering, updating, syncing state, and handling clicks/long-presses for Control Center shortcut buttons.

### Architectural Non-Goals

- **No Native App Registration**: LuminKit MUST NOT register a launcher icon or standalone native application (`descriptor.flags = 0u`, never calls `ctx->launcher->register_app`).
- **No End-User UI**: LuminKit exposes ONLY a lightweight configuration & diagnostics page inside **Canopus Manager** (`ctx->ui->set_entry`). Debugging and feature testing are performed with companion consumers (`demo/luminkit_demo/` and `demo/quickapp-demo/`).
- **No Cross-Firmware Address Guessing**: Every exact firmware target has its own pinned adapter (`targets/<target_id>/adapter.c`). Unimplemented injection domains fail closed (`LUMINKIT_ERR_NOT_IMPLEMENTED` or `LUMINKIT_ERR_UNSUPPORTED`).

---

## 2. Layered Architecture

```text
+-----------------------------------------------------------------------------+
|                                 Consumers                                   |
|  +----------------------------------+  +---------------------------------+  |
|  | Other Canopus Modules (C / Rust) |  | Vela QuickApps (JS)             |  |
|  | luminkit_abi.h + luminkit_client |  | $app_require$("@app-module/     |  |
|  | (ctx->bus discovery + vtable)    |  |               luminkit")        |  |
|  +----------------+-----------------+  +----------------+----------------+  |
+-------------------|-------------------------------------|-------------------+
                    | ctx->bus                            | ADR-CAN-014
                    | luminkit/discover, ready, cmd       | ctx->quickapp
                    v                                     v
+-----------------------------------------------------------------------------+
|                       LuminKit Module (`luminkit`)                          |
|                                                                             |
|  +-----------------------+  +--------------------+  +--------------------+  |
|  | Bus Bridge            |  | QuickApp Bridge    |  | Manager Config UI  |  |
|  | src/bus_bridge.c      |  | src/quickapp_      |  | src/manager_ui.c   |  |
|  |                       |  | bridge.c           |  | (ctx->ui only!)    |  |
|  +-----------+-----------+  +---------+----------+  +---------+----------+  |
|              |                        |                       |             |
|              +------------+-----------+-----------------------+             |
|                           v                                                 |
|  +-----------------------------------------------------------------------+  |
|  | Portable Core Runtime (`src/core.c`, `src/config.c`)                  |  |
|  | - Generation Guard (invalidates stale consumer handles on stop/reload)|  |
|  | - Persistent Capability Gates (`ctx->kv`)                             |  |
|  | - Bounded Slot Registries:                                            |  |
|  |     widgets[16] | notifs[16] | islands[8] | tiles[16]                 |  |
|  | - Input Validation, Duplicate Detection, Rollback-on-Backend-Failure  |  |
|  | - Binary Status Record (`LMK1`, 40 B via descriptor.query)            |  |
|  +-----------------------------------+-----------------------------------+  |
|                                      | struct luminkit_target_ops           |
|                                      v                                      |
|  +-----------------------------------------------------------------------+  |
|  | Exact-Target Firmware Adapter (`targets/<target_id>/adapter.c`)       |  |
|  | - xiaomi-band-10-pro-3.101.043 (p67)                                  |  |
|  | - xiaomi-band-11-4.100.211     (q66 CN/NFC/TC)                        |  |
|  | - xiaomi-band-11-4.100.230     (q66ys)                                |  |
|  +-----------------------------------+-----------------------------------+  |
+--------------------------------------|--------------------------------------+
                                       v
                        Canopus Supervisor Services &
                        Exact-Target Vela Firmware Hooks
```

---

## 3. Threading & Reentrancy Model

1. **Serialized Module/UI Owner Task**:
   - All `luminkit_service_v1` calls, `ctx->bus` callbacks, `ctx->kv` persistence, and Manager UI callbacks execute on Canopus's serialized module/UI owner task.
2. **Canopus Bus Reentrancy Rule**:
   - Canopus's `svc_bus_publish` forbids recursive `publish()` or `subscribe()` inside a bus callback (returning `CANOPUS_SVC_ERR_BUSY`).
   - LuminKit enforces this by design:
     - `luminkit/discover` writes directly to `req->reply` without publishing.
     - `luminkit/cmd` executes the operation synchronously and writes to `msg->reply` without publishing.
     - `luminkit/ready` carries `const struct luminkit_service_v1 *service` and `generation` directly in its payload so consumers can bind immediately and call the direct C vtable inside `on_ready` without calling `ctx->bus->publish`.
3. **QuickApp JS Task Isolation**:
   - Per Canopus ADR-CAN-014, QuickApp Feature callbacks execute on each QuickApp's own JS task. When exact-target QuickApp Feature handlers are implemented, any firmware UI or Supervisor state mutation MUST be marshaled onto the serialized UI/module owner task (e.g., via `ctx->ui->post` or a bounded queue).

---

## 4. Lifecycle & Failure Safety

- **Lifecycle class**: `resident-after-activation`. Required by Canopus ADR-CAN-014 (`ctx->quickapp->register_feature` refuses removable modules with `ACCESS`) and to ensure consumer handles remain safe across boots.
- **Generation guard**: Every `activate()` and `deactivate()` increments `generation`. Consumer modules pass their captured `expected_gen` on every vtable call; any stale handle fails closed with `LUMINKIT_ERR_STATE`.
- **Target identity guard**:
  - `prepare()` and `activate()` verify `ctx->target_id` matches the compiled adapter's `target_id`.
  - On `p67` (stock modlib), `CANOPUS_MODULE_ENTRY` additionally runs `canopus_identity_guard()` before CMR1 registration.
- **Transactional slot commit**: When a target backend hook returns an error (such as `LUMINKIT_ERR_NOT_IMPLEMENTED`), LuminKit rolls back and never commits a partial slot.
- **Dry-run verification flag**: Each domain descriptor supports a `*_FLAG_DRY_RUN` bit that exercises validation, gate checks, slot allocation, updates, and cleanup in memory without invoking unimplemented firmware hooks. Dry-run slots are explicitly tagged so `deactivate()` never calls firmware detach hooks on them.

---

## 5. Backend Readiness Levels

LuminKit never conflates an API stub with a verified firmware hook. Every domain reports one of four honest readiness states in `luminkit_capabilities_v1`:

| State | Value | Meaning |
|---|---:|---|
| `LUMINKIT_BACKEND_UNSUPPORTED` | `0` | Target firmware or Supervisor lacks the prerequisite mechanism. |
| `LUMINKIT_BACKEND_STUB` | `1` | LuminKit ABI, validation, slot management, and adapter hook exist; exact firmware injection is not yet implemented (fails closed with `LUMINKIT_ERR_NOT_IMPLEMENTED`). |
| `LUMINKIT_BACKEND_BASELINE` | `2` | Backed by a standard Canopus Supervisor service (e.g. `ctx->notify` for baseline notifications). |
| `LUMINKIT_BACKEND_NATIVE` | `3` | Exact-target firmware injection implemented and verified. |
