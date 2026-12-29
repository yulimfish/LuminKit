# LuminKit Collaboration Handoff Ledger (`HANDOFF.md`)

> Read [`Agent.md`](Agent.md) before starting work. Every collaborator / agent MUST update this file at the end of a session.

---

## Latest Handoff Entry

- **Date**: 2026-12-30 (ABI 1.5 Integration — Merged `origin/feat/notification-focus-sdk` into `master`)
- **Milestone**:
  1. Merged `origin/feat/notification-focus-sdk` (`258a870`) into `master` (`f4f4b56`) in strict compliance with LuminKit architecture rules (`flags = 0u` no native app, Manager-only UI via `ctx->ui->set_entry`, exact-target fail-closed separation, additive ABI versioning):
     - Resolved the ABI v1.4 numbering collision by unifying **ABI v1.5** (`LUMINKIT_ABI_MINOR = 5u`, 23 bus ops, preserving all ABI 1.4 96-slot Widget 2D Draw/Gradient & `q66` full-page `LUMINKIT_WMETRIC_FLAG_PAGE_PER_WIDGET` definitions alongside `island_publish_ext`, `LUMINKIT_ISLAND_FLAG_VIBRATE`, and `sched_upsert`/`sched_cancel`/`sched_clear_owner`).
     - Added shared Focus V2 backend (`include/luminkit_focus_backend.h`, `src/focus_backend.c`), layered QuickApp JSON mailbox bridge + exact-timestamp scheduler (`include/luminkit_ipc_mailbox.h`, `src/ipc_mailbox.c`), dual-transport JS SDK (`sdk/quickapp/luminkit-sdk.js`), and generic PNG→`.bin` icon converter (`scripts/make_notify_icon.py`).
     - Aligned all 6 targets (`xiaomi-band-10-pro-3.101.043`, `xiaomi-band-11-4.100.211`, `xiaomi-band-11-4.100.230`, `xiaomi-band-10-3.1.33`, `xiaomi-band-10-3.1.28`, `xiaomi-band-9-pro-3.1.190`) in both `Canopus.toml` and `demo/luminkit_demo/Canopus.toml`, fixed `draw_pool` teardown reset in `src/core.c`, and updated `demo/luminkit_demo` smoke check #2 to test live Focus V2 + scheduler on `NATIVE` targets (`043`, `211`) and fail-closed `STUB` on `230`.
  2. Verified host unit tests (`ASan/UBSan`, `-Werror`), 6-target ELF verification (`0 undefined` across all 12 ELFs) & 6-target `.canopus` packaging (`luminkit` `451584 B`, `luminkit_demo` `448000 B`), AND real Mirage emulator end-to-end runs across `p67 043`, `q66 211`, and `q66 230` (`PASS 8/8` + `LIVE_ISLAND id=1 sched=ok` on `043` & `211`, `PASS 8/8` + widgets + Control Center regression on all three).
- **Physical Device Status**: **NOT_PROBED** across all 6 targets (all verification below is host + Mirage emulator evidence only; `xiaomi-band-10-3.1.33`, `xiaomi-band-10-3.1.28`, and `xiaomi-band-9-pro-3.1.190` Mirage status is `NOT_PROBED`).

---

## Previous Entry (Wave 2C — ABI 1.4 2D Vector Draw & Gradients + Full 25/23 Built-In System Widget Presets)
- **Milestone**:
  1. Upgraded LuminKit ABI to **v1.4** (`include/luminkit_abi.h`, `include/luminkit_widget_dsl.h`, `src/widget_draw.c`, `src/core.c`): added native LVGL 9 linear gradients (`BG_GRAD_DIR = 32`, `BG_MAIN_STOP = 33`, `BG_GRAD_STOP = 34`, `BG_GRAD_COLOR = 35`), fixed `TEXT_COLOR` (`76 -> 88`) on both `p67` and `q66`, expanded node/draw shared pools to `96` slots, and added `LUMINKIT_WNODE_DRAW` backed by a zero-`libm` fixed-point ARGB8888 2D anti-aliased rasterizer (`GRAD_RECT`, `RADIAL_GLOW`, `LINE`, `POLYLINE+AREA_FILL+DOTS`, `ARC`, `BARS+BAR_RANGE+STAGE_PALETTE`, `CIRCLE`) with rotating 128-slot LVGL image descriptors (`0x00001019`) to avoid LVGL image-cache aliasing.
  2. Created parameterized built-in system widget preset header [`include/luminkit_widget_presets.h`](include/luminkit_widget_presets.h) replicating **all 25 `p67` (`326px` scrollable deck cards) and all 23 `q66` (`212x520` full-screen one-widget-per-page via `LUMINKIT_WMETRIC_FLAG_PAGE_PER_WIDGET` & `LUMINKIT_WCANVAS_FLAG_FULL_PAGE`) system widgets**, synced QuickApp schema (`docs/quickapp-api.md`, `demo/quickapp-demo/src/app.ux`), and added Showcase Mode (`--showcase-walk`) + host draw/preset tests.
  3. Verified on real Mirage emulators with `--showcase-walk` (`043`: 25/25 vertical deck cards; `211`: 23/23 independent full-screen `212x520` pages across `s_home_tileview` with safe slot-recycling teardown) AND `--widget-walk` regression (`043`, `230`), visually inspecting both stitched contact-sheet collages (`p67-all-25-widgets.png`, `q66-all-23-widgets.png`).
- **Physical Device Status**: **NOT_PROBED** across all targets (all verification below is host + Mirage emulator evidence only).

---

## Previous Entries Summary
- **Wave 2B (`widget`, ABI 1.3)**: Free-form declarative widget canvas (`BOX`/`LABEL`/`IMAGE`/`BAR`/`BUTTON`, `ABSOLUTE`/`COLUMN`/`ROW`/`GRID`, per-node actions, `luminkit_widget_patch_nodes`, `luminkit_widget_query_metrics`) across `p67` `3.101.043` and `q66` `4.100.211`/`4.100.230`.
- **Wave 2 (`widget`, ABI 1.2)**: Native template Widgets (`CARD`/`METRIC`/`LIST`/`CUSTOM`) and `luminkit_core_dispatch_widget_action()` on `p67` `3.101.043` (`s_widget_root @ 0x201100E0`, `s_widget_list @ 0x201100DC`) and `q66` `4.100.211` / `4.100.230` (`s_home_tileview @ 0x200C61A4` / `0x200C5DFC`).
- **Wave 1 (`quick_tile`, ABI 1.2)**: `luminkit_open_page()` (`FW_ACTIVITY_NAVIGATE`) and native Control Center Quick Tiles across `p67` `3.101.043` (`s_cc_root @ 0x2010FE50`, `s_edit_mode @ 0x2010FE6C`) and `q66` `4.100.211` / `4.100.230` (`s_ctrl_ctx @ 0x200C5C2C` / `0x200C5684`).

---

## 1. Completed Architecture & Deliverables

### Core Module (`luminkit`)
- **Manifest**: [`Canopus.toml`](Canopus.toml) — `id = "luminkit"`, `kind = "target"`, `canopus_abi = "2"`, `lifecycle = "resident-after-activation"`, NO native app registration (`flags = 0u`).
- **Public ABI & Client SDK**:
  - [`include/luminkit_abi.h`](include/luminkit_abi.h) — ABI v1.4 error codes, capability readiness enum, descriptors/updates for **Widgets** (including free-form canvas, gradients, `LUMINKIT_WNODE_DRAW` & node patching), **Notifications**, **Super Island**, **Control Center Quick Tiles**, `luminkit_open_page()`, direct `struct luminkit_service_v1`, and `ctx->bus` discovery/event/command envelopes.
  - [`include/luminkit_client.h`](include/luminkit_client.h), [`include/luminkit_widget_dsl.h`](include/luminkit_widget_dsl.h) & [`include/luminkit_widget_presets.h`](include/luminkit_widget_presets.h) — Header-only C client helper, widget canvas/draw/patch DSL, and 25/23 parameterized system widget presets.
- **Portable Runtime & Bridges**:
  - [`src/core.c`](src/core.c), [`src/widget_layout.c`](src/widget_layout.c) & [`src/widget_draw.c`](src/widget_draw.c) — Generation guard, 4 bounded slot tables (`widgets[16]`, `notifs[16]`, `islands[8]`, `tiles[16]`), 96-slot shared node & draw pools, hierarchical layout solver (`ABSOLUTE`/`COLUMN`/`ROW`/`GRID`), fixed-point ARGB8888 2D vector rasterizer, rollback-on-backend-failure, `unregister_owner`, and 40-byte `LMK1` query record.
  - [`src/config.c`](src/config.c) — Persistent per-domain capability gates via `ctx->kv`.
  - [`src/bus_bridge.c`](src/bus_bridge.c) — Non-reentrant `ctx->bus` discovery (`luminkit/discover`), command dispatch (`luminkit/cmd`), and lifecycle events (`luminkit/ready`, `luminkit/stopping`).
  - [`src/quickapp_bridge.c`](src/quickapp_bridge.c) — ADR-CAN-014 (`CANOPUS_SVC_QUICKAPP`) probe & target hook coordinator.
  - [`src/manager_ui.c`](src/manager_ui.c) + [`i18n/en-US.toml`](i18n/en-US.toml) + [`i18n/zh-CN.toml`](i18n/zh-CN.toml) — Canopus Manager-only configuration & status UI (`ctx->ui->set_entry`, never calls `ctx->launcher->register_app`).
  - [`src/module.c`](src/module.c) + [`src/target_adapter.c`](src/target_adapter.c) — Module entry & target adapter dispatch.

### Target Adapters (6 Pinned Firmware Targets)
- [`targets/xiaomi-band-10-pro-3.101.043/adapter.c`](targets/xiaomi-band-10-pro-3.101.043/adapter.c) (`p67`, AP SHA `519307675665…`) — Widget + Quick Tile + Focus V2 (`scene=2`)
- [`targets/xiaomi-band-11-4.100.211/adapter.c`](targets/xiaomi-band-11-4.100.211/adapter.c) (`q66` CN/NFC/TC, AP SHA `88b17bc5b6f7…`) — Full-Page Widget + Quick Tile + Focus V2 (`scene=2`, OS4 safe)
- [`targets/xiaomi-band-11-4.100.230/adapter.c`](targets/xiaomi-band-11-4.100.230/adapter.c) (`q66ys`, AP SHA `44388c5afac1…`) — Full-Page Widget + Quick Tile (`super_island` fail-closed `STUB`)
- [`targets/xiaomi-band-10-3.1.33/adapter.c`](targets/xiaomi-band-10-3.1.33/adapter.c) (Band 10 `3.1.33`, AP SHA `f8d5e314c629…`) — Notification + Focus V2 (`analyze->insert`)
- [`targets/xiaomi-band-10-3.1.28/adapter.c`](targets/xiaomi-band-10-3.1.28/adapter.c) (Band 10 `3.1.28`, AP SHA `fb726472416e…`) — Notification (`super_island` fail-closed `UNSUPPORTED`)
- [`targets/xiaomi-band-9-pro-3.1.190/adapter.c`](targets/xiaomi-band-9-pro-3.1.190/adapter.c) (Band 9 Pro `3.1.190`, AP SHA `3e264bc26743…`) — Notification + Focus V2 (`scene=0` + LVGL v8 icon)

### Companion Demos & Tooling
- [`demo/luminkit_demo/`](demo/luminkit_demo/) — Real Canopus ABI 2 consumer module verifying discovery, capability query, fail-closed stubs, and 4-domain dry-run lifecycles.
- [`demo/quickapp-demo/`](demo/quickapp-demo/) — Reference QuickApp consumer skeleton (`@app-module/luminkit`).
- [`tests/host/test_luminkit.c`](tests/host/test_luminkit.c) — ASan/UBSan host C unit & integration tests.
- [`scripts/test-host.sh`](scripts/test-host.sh), [`scripts/build.sh`](scripts/build.sh), [`scripts/package.sh`](scripts/package.sh), [`scripts/test-mirage.py`](scripts/test-mirage.py).

---

## 2. Verification Matrix (All Executed on External Drive `/Volumes/Yulimfish`)

| Check | Target / Scope | Result | Evidence |
|---|---|---|---|
| Host C Tests (`ASan/UBSan`, `-Werror`) | Real `module.c`, real `Canopus/runtime/ui/canopus_ui.c`, Core, Bus (23 ops), KV, QuickApp probe, FIFO notify eviction, Quick Tile + Widget action dispatch, ABI 1.4 2D draw & 25/23 presets, ABI 1.5 Focus V2 modes + Scheduler + IPC mailbox & icon staging | **PASS** | `sh scripts/test-host.sh` |
| ELF Cross-Compile & `canopus verify` | `p67` `3.101.043` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `160062` / `56486` resident B |
| ELF Cross-Compile & `canopus verify` | `q66` `4.100.211` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `155702` / `56246` resident B |
| ELF Cross-Compile & `canopus verify` | `q66ys` `4.100.230` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `155402` / `56246` resident B |
| ELF Cross-Compile & `canopus verify` | `xiaomi-band-10-3.1.33` / `3.1.28` / `band-9-pro-3.1.190` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections (`121774`/`121582`/`121794` + `56246` resident B) |
| Package Build & `canopus package verify` | `luminkit-0.1.0.canopus` & `luminkit_demo-0.1.0.canopus` | **PASS** | 6 targets + `i18n.bin` verified (`451584` B / `448000` B) |
| **Mirage E2E: ABI 1.5 Live Focus V2 + Scheduler + Widget Walk (`--widget-walk`)** | `xiaomi-band-10-pro-3.101.043` (`p67tc`) | **PASS** | `PASS 8/8`, **`LIVE_ISLAND id=1 sched=ok`**, `LIVE_TILES`, `LIVE_WIDGETS`, all 5 widget actions: `/Volumes/Yulimfish/tmp/luminkit-emu/abi15-merge-043/run.json` |
| **Mirage E2E: ABI 1.5 Live Focus V2 + Scheduler + Full-Page Widget Walk (`--widget-walk`)** | `xiaomi-band-11-4.100.211` (`q66nfc`) | **PASS** | `PASS 8/8`, **`LIVE_ISLAND id=1 sched=ok`**, `LIVE_TILES`, `LIVE_WIDGETS`, all 5 widget actions: `/Volumes/Yulimfish/tmp/luminkit-emu/abi15-merge-211/run.json` |
| **Mirage E2E: ABI 1.5 Fail-Closed Stub + Full-Page Widget Walk (`--widget-walk`)** | `xiaomi-band-11-4.100.230` (`q66ys`) | **PASS** | `PASS 8/8`, `LIVE_TILES`, `LIVE_WIDGETS`, all 5 widget actions: `/Volumes/Yulimfish/tmp/luminkit-emu/abi15-merge-230/run.json` |
| **Mirage Real Emulator E2E + Full 25-Widget Showcase (`--showcase-walk`)** | `xiaomi-band-10-pro-3.101.043` (`p67tc`) | **PASS** | `PASS 8/8`, **`SHOWCASE_SUITE=1..5 count=5`** (25 built-in system widget presets + gradients + 2D vector draw visually verified via `p67-all-25-widgets.png`): `/Volumes/Yulimfish/tmp/luminkit-emu/abi14-showcase-043-r2/run.json` |
| **Mirage Real Emulator E2E + Full 23-Widget Showcase (`--showcase-walk`)** | `xiaomi-band-11-4.100.211` (`q66nfc`) | **PASS** | `PASS 8/8`, **`SHOWCASE_SUITE=1..4 count=5`, `SHOWCASE_SUITE=5 count=3`** (23 independent full-screen `212x520` widget pages stitched into `q66-all-23-widgets.png`): `/Volumes/Yulimfish/tmp/luminkit-emu/abi14-q66-fullpage-211-r3/run.json` |
| **Mirage Real Emulator E2E + Widget Walk (`--widget-walk`)** | `xiaomi-band-10-pro-3.101.043` (`p67tc`) | **PASS** | ABI 1.4 regression: `PASS 8/8`, `demo_metric` `42 -> 43`, long-press & `demo_card`, `demo_custom` gradient + `+20%` patch (`60% -> 80%`) + `Open` Flashlight (`/Volumes/Yulimfish/tmp/luminkit-emu/abi14-p67-reg-043/run.json`) |
| **Mirage Real Emulator E2E + Widget Walk (`--widget-walk`)** | `xiaomi-band-11-4.100.211` (`q66nfc`) | **PASS** | Wave 2B (`PASS 8/8`, `demo_metric`/`demo_card`/`demo_custom` + Control Center intact): `/Volumes/Yulimfish/tmp/luminkit-emu/wave2b-211-r4/run.json` |
| **Mirage Real Emulator E2E + Widget Walk (`--widget-walk`)** | `xiaomi-band-11-4.100.230` (`q66ys`) | **PASS** | One-widget-per-page `pages[1..3]` (`demo_metric` + `demo_card` + `demo_custom` gradient + `60% -> 80%` + `Open` Flashlight + Control Center intact): `/Volumes/Yulimfish/tmp/luminkit-emu/abi14-q66-widget-230-r3/run.json` |
| **Mirage Real Emulator E2E + Quick Tile Walk (`--tile-walk`)** | `xiaomi-band-10-pro-3.101.043` (`p67tc`) | **PASS** | Wave 2 regression pass (`PASS 8/8`, `LIVE_TILES toggle=9 action=10`, toggle/long-press/action click, Edit Mode safety): `/Volumes/Yulimfish/tmp/luminkit-emu/wave2-043-tile/run.json` |
| **Mirage Real Emulator E2E + Quick Tile Walk (`--tile-walk`)** | `xiaomi-band-11-4.100.211` (`q66nfc`) | **PASS** | Wave 1 pass (`PASS 8/8`, `LIVE_TILES`, toggle/long-press/action click): `/Volumes/Yulimfish/tmp/luminkit-emu/wave1-211-final/run.json` |
| **Mirage Real Emulator E2E + Quick Tile Walk (`--tile-walk`)** | `xiaomi-band-11-4.100.230` (`q66ys`) | **PASS** | Wave 2 regression pass (`PASS 8/8`, `LIVE_TILES`, toggle/long-press/action click): `/Volumes/Yulimfish/tmp/luminkit-emu/wave2-230-tile/run.json` |
| **Mirage Real Emulator E2E + Manager UI Walk (`--ui-walk`)** | `xiaomi-band-11-4.100.230` (`q66ys`) | **PASS** | Prior ABI 1.1 run: 11 visually verified Manager UI PNGs (`/Volumes/Yulimfish/tmp/luminkit-emu/230-20261229-154337/run.json`) |

### Local External-Drive Mirage Toolchain State (Already Provisioned)
- Mirage firmware library: `/Volumes/Yulimfish/tmp/luminkit-mirage-library` (contains `p67tc_v3.101.043`, `q66nfc_v4.100.211`, `q66ys_v4.100.230`)
- Canopus CLI: `/Volumes/Yulimfish/Projects/Canopus/target/debug/canopus`
- AstroBoxBridge smoke (with `InstallKind::Canopus`): `/Volumes/Yulimfish/tmp/luminkit-bridge/target/smoke`
- Facetory Lua watchface packager: `/Volumes/Yulimfish/tmp/facetory/rust/target/debug/examples/package_lua_watchface`

---

## 3. Capability Readiness Snapshot

| Domain | `p67` `3.101.043` | `q66` `4.100.211` | `q66ys` `4.100.230` | `Band 10` `3.1.33` | `Band 10` `3.1.28` | `Band 9 Pro` `3.1.190` |
|---|---|---|---|---|---|---|
| Inter-module Bus (`ctx->bus`) | Emulator Verified | Emulator Verified | Emulator Verified | ELF Verified | ELF Verified | ELF Verified |
| Manager Config UI (`ctx->ui`) | Host Verified (`p67` UI walk pending) | Host Verified | **Mirage Visually Verified** | Host Verified | Host Verified | Host Verified |
| Widgets (`widget`) | **NATIVE (Mirage Verified)** | **NATIVE (Mirage Verified)** | **NATIVE (Mirage Verified)** | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` |
| Notifications (`notification`) | `BASELINE` (`ctx->notify`) | `BASELINE` | `BASELINE` | `BASELINE` | `BASELINE` | `BASELINE` |
| Super Island (`super_island`) | **NATIVE Focus V2 (Mirage Verified)** | **NATIVE Focus V2 (Mirage Verified)** | `STUB` (fail-closed) | **NATIVE Focus V2** (ELF only) | `UNSUPPORTED` | **NATIVE Focus V2** (ELF only) |
| Control Center Quick Tiles (`quick_tile`) | **NATIVE (Mirage Verified)** | **NATIVE (Mirage Verified)** | **NATIVE (Mirage Verified)** | `UNSUPPORTED` | `UNSUPPORTED` | `UNSUPPORTED` |
| QuickApp Bridge | `STUB` (`ADR-CAN-014`) + Mailbox SDK | `UNSUPPORTED` + Mailbox SDK | `UNSUPPORTED` + Mailbox SDK | Mailbox SDK | Mailbox SDK | Mailbox SDK |

---

## 4. Known Gaps & Unverified Areas

1. **Interactive Manager UI walk on `p67` (`3.101.043`)**: `q66ys` `4.100.230` Manager UI was visually walked and verified end-to-end on Mirage (`--ui-walk`); `p67` `043` Mirage runs currently use headless Supervisor (`-DCANOPUS_SUP_HEADLESS=1`).
2. **Real `ctx->notify` delivery not triggered by `luminkit_demo`**: `demo/luminkit_demo` uses `LUMINKIT_NOTIFY_FLAG_DRY_RUN` in its automated smoke so popup notifications don't cover touch targets during automated Mirage runs. Live `ctx->notify` popup rendering on Mirage should be verified with a dedicated notification test step.
3. **QuickApp Feature binary binding not yet implemented**: `p67` `.043` exposes `CANOPUS_SVC_QUICKAPP` (`ADR-CAN-014`), but the exact ferry `FeatureDescription` C struct layout + JS-task-to-UI-task marshaling still need to be authored and tested with `demo/quickapp-demo` on Mirage.
4. **Untested Quick Tile edge cases**:
   - Custom LVGL `.bin` icon paths (`icon_active_path` / `icon_inactive_path`) on injected tiles have code paths wired (`FW_LVX_IMAGE_CREATE` / `FW_LV_IMAGE_CREATE`) but were only tested with text/badge tiles in `luminkit_demo`.
   - Runtime Manager switch toggle (`tile_enabled` OFF -> ON) hiding/restoring live mounted tiles and Control Center destroy/recreate remounting were designed into the UI sync timer, but not yet exercised in an automated Mirage test.
   - Non-headless `p67` `043` Supervisor (`ctx->time->timer_create` path) vs headless `043` (`FW_LV_TIMER_CREATE` fallback path): Mirage `043` currently exercises the headless fallback path.
5. **Remaining stubbed domains**: Rich Notifications/cancel & Super Island (other collaborators integrating their prior research).
6. **Physical hardware**: `NOT_PROBED` on all targets.

---

## 5. Priority Next Steps for Next Collaborator

> Control Center Quick Tiles (`quick_tile`) and Native Widgets (`widget`) are now natively implemented and Mirage-verified across `p67` (`3.101.043`) and `q66` (`4.100.211`, `4.100.230`). Notification and Super Island backends will be integrated by collaborators bringing their prior firmware research.

1. **Interactive `p67` (`043`) Manager UI walk, custom `.bin` icon & runtime gate Mirage tests, and live `ctx->notify` check**:
   - Run the production Band 10 Pro installer watchface on Mirage `043` (following `Canopus/scripts/emu/ui_pages.py`) to exercise the primary `ctx->time->timer_create` UI-thread path and visually verify `LuminKit Settings` on `336x480`.
   - Add Mirage tests for custom `.bin` icon widgets/tiles, runtime Manager `widget_enabled`/`tile_enabled` OFF->ON toggle, and non-dry-run `luminkit_notify_post`.
2. **Implement QuickApp Feature Bridge on `p67` `3.101.043` (`ADR-CAN-014`)**:
   - Reverse/reference the exact ferry `FeatureDescription` layout used by Canopus `EVID-QUICKAPP-1043-001`, implement `p67_043_quickapp_bind()` in `targets/xiaomi-band-10-pro-3.101.043/adapter.c`, marshal JS calls safely to the UI owner task, and test with a packaged `demo/quickapp-demo` `.rpk` in Mirage.
3. **Collaborator Notification / Super Island integration**:
   - Integrate collaborator Notification & Super Island native backends into `targets/<target_id>/adapter.c` (`notify_dispatch` / `notify_revoke`, `island_attach` / `refresh` / `detach`) and verify with real Mirage screenshot assertions.
