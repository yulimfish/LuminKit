# LuminKit Collaboration Handoff Ledger (`HANDOFF.md`)

> Read [`Agent.md`](Agent.md) before starting work. Every collaborator / agent MUST update this file at the end of a session.

---

## Latest Handoff Entry

- **Date**: 2026-12-29 (Wave 2 Adaptation — Native Widgets (`widget`) on `p67` & `q66`, ABI 1.2)
- **Milestone**:
  1. Implemented **native Widget (`LUMINKIT_BACKEND_NATIVE`) injection** across all three pinned targets (`p67` `3.101.043`, `q66` `4.100.211`, and `q66ys` `4.100.230`) using ONLY Canopus target-pack allowlisted symbols and exact SRAM UI pointers (`0 undefined`, zero non-allowlisted flash addresses, zero upstream Canopus changes).
  2. Added `LUMINKIT_WIDGET_ACTION_CLICK` (`0u`) / `LUMINKIT_WIDGET_ACTION_LONG_PRESS` (`1u`) and `luminkit_core_dispatch_widget_action()` in `src/core.c` (guarded by module active flag, KV gate, slot bounds, `on_action` presence, and haptic feedback).
  3. Extended `luminkit_demo` (`LIVE_WIDGETS metric=11 card=12`, interactive `demo_metric` live refresh `42 -> 43` + long-press Flashlight, and `demo_card` click Flashlight), host C unit tests (`test_native_widget_dispatch`), and `scripts/test-mirage.py --widget-walk`.
  4. Verified `--widget-walk` AND `--tile-walk` end-to-end on real Mirage emulators across `043`, `211` (`--widget-walk`), and `230` (`--widget-walk` + `--tile-walk` regression), with visual inspection of all captured screenshots.
- **Physical Device Status**: **NOT_PROBED** across all targets (all verification below is host + Mirage emulator evidence only).

### Key Changes in Wave 2 (`widget`)
1. **Core Action Dispatch (`include/luminkit_abi.h`, `include/luminkit_core.h`, `src/core.c`, `tests/host/test_luminkit.c`)**:
   - Defined `LUMINKIT_WIDGET_ACTION_CLICK` (`0u`) and `LUMINKIT_WIDGET_ACTION_LONG_PRESS` (`1u`).
   - Added `luminkit_core_widget_enabled()` and `luminkit_core_dispatch_widget_action()`, invoking registered `on_action(widget_id, action_code, user_data)` callbacks on the UI thread with haptic feedback.
2. **Track A — `p67` `3.101.043` Native Widget Deck Backend (`targets/xiaomi-band-10-pro-3.101.043/adapter.c`)**:
   - Anchors: `s_widget_root @ 0x201100E0`, `s_widget_list @ 0x201100DC` (`336x437` vertical flex-column).
   - Appends a full-width transparent LuminKit deck (`s_lk_deck`) to `s_widget_list` with child 0 created via allowlisted `FW_LVX_CONTENT_CREATE` (`0x5c`-byte object >= `0x4c`, `+0x48` bit 0 cleared) so stock scroll/pause `app_widget_view_set_active` (`0x0CA9CA44`) stays in-bounds and skips safely without non-allowlisted flash addresses.
   - Renders stacked interactive `312px` cards (`COMPACT` `110px` / `MEDIUM` `140px` / `LARGE` `180px`) with left color accent strip, optional `.bin` icon, MiSans title/subtitle/value labels, and live `luminkit_widget_update()` visual sync.
3. **Track B — `q66` `4.100.211` & `4.100.230` Native Widget Page Backend (`targets/common/q66_widget.inc`, `targets/xiaomi-band-11-4.100.211/adapter.c`, `targets/xiaomi-band-11-4.100.230/adapter.c`)**:
   - Anchors: `s_home_tileview` SRAM slot (`0x200C61A4` on `211`, `0x200C5DFC` on `230`).
   - Inserts a `CANOPUS_SUP_HEAP_MALLOC`-allocated `struct q66_tv_page_desc` into `tv->pages[1]` (1 swipe left from Watchface while preserving `pages[0]` Watchface and `pages[page_count - 1]` Control Center) and rotates materialized `page_obj` view slots using ONLY allowlisted heap/LVGL entry points (`CANOPUS_SUP_HEAP_MALLOC`, `CANOPUS_SUP_HEAP_FREE`, `FW_LV_OBJECT_*`, `FW_LV_LABEL_*`, `FW_LVX_STYLE_APPLY`, `FW_UI_UPDATE_LAYOUT`).
   - Hides objects before `FW_LV_OBJECT_DELETE` and clears `page_desc` callbacks cleanly on deactivate.
4. **Companion Demo & Mirage Harness (`demo/luminkit_demo/src/luminkit_demo.c`, `scripts/test-mirage.py`)**:
   - Switched stub test #2 in `luminkit_demo` from `widget` to `luminkit_island_publish` (still stubbed) and added `register_live_widgets()` (`demo_metric`, `demo_card`).
   - Added `--widget-walk` to `scripts/test-mirage.py` across `043`, `211`, and `230`.

---

## Previous Entry Summary (`quick_tile` Wave 1, ABI 1.2)
- Added ABI 1.2 `luminkit_open_page()` + `LUMINKIT_CMD_OPEN_PAGE` (`FW_ACTIVITY_NAVIGATE`) and native Control Center Quick Tiles across `p67` `3.101.043` (`s_cc_root @ 0x2010FE50`, `s_edit_mode @ 0x2010FE6C`) and `q66` `4.100.211` / `4.100.230` (`s_ctrl_ctx @ 0x200C5C2C` / `0x200C5684`).

---

## 1. Completed Architecture & Deliverables

### Core Module (`luminkit`)
- **Manifest**: [`Canopus.toml`](Canopus.toml) — `id = "luminkit"`, `kind = "target"`, `canopus_abi = "2"`, `lifecycle = "resident-after-activation"`, NO native app registration (`flags = 0u`).
- **Public ABI & Client SDK**:
  - [`include/luminkit_abi.h`](include/luminkit_abi.h) — ABI v1.2 error codes, capability readiness enum, descriptors/updates for **Widgets**, **Notifications**, **Super Island**, **Control Center Quick Tiles**, `luminkit_open_page()`, direct `struct luminkit_service_v1`, and `ctx->bus` discovery/event/command envelopes.
  - [`include/luminkit_client.h`](include/luminkit_client.h) — Header-only C client helper (`luminkit_client_discover`, `luminkit_client_bind_ready_event`, typed wrappers).
- **Portable Runtime & Bridges**:
  - [`src/core.c`](src/core.c) — Generation guard, 4 bounded slot tables (`widgets[16]`, `notifs[16]`, `islands[8]`, `tiles[16]`), validation, rollback-on-backend-failure, `unregister_owner`, and 40-byte `LMK1` query record.
  - [`src/config.c`](src/config.c) — Persistent per-domain capability gates via `ctx->kv`.
  - [`src/bus_bridge.c`](src/bus_bridge.c) — Non-reentrant `ctx->bus` discovery (`luminkit/discover`), command dispatch (`luminkit/cmd`), and lifecycle events (`luminkit/ready`, `luminkit/stopping`).
  - [`src/quickapp_bridge.c`](src/quickapp_bridge.c) — ADR-CAN-014 (`CANOPUS_SVC_QUICKAPP`) probe & target hook coordinator.
  - [`src/manager_ui.c`](src/manager_ui.c) + [`i18n/en-US.toml`](i18n/en-US.toml) + [`i18n/zh-CN.toml`](i18n/zh-CN.toml) — Canopus Manager-only configuration & status UI (`ctx->ui->set_entry`, never calls `ctx->launcher->register_app`).
  - [`src/module.c`](src/module.c) + [`src/target_adapter.c`](src/target_adapter.c) — Module entry & target adapter dispatch.

### Target Adapters (Latest Canopus-Supported `p67` & `q66` Firmwares)
- [`targets/xiaomi-band-10-pro-3.101.043/adapter.c`](targets/xiaomi-band-10-pro-3.101.043/adapter.c) (`p67`, AP SHA `519307675665…`)
- [`targets/xiaomi-band-11-4.100.211/adapter.c`](targets/xiaomi-band-11-4.100.211/adapter.c) (`q66` CN/NFC/TC, AP SHA `88b17bc5b6f7…`)
- [`targets/xiaomi-band-11-4.100.230/adapter.c`](targets/xiaomi-band-11-4.100.230/adapter.c) (`q66ys`, AP SHA `44388c5afac1…`)

### Companion Demos & Tooling
- [`demo/luminkit_demo/`](demo/luminkit_demo/) — Real Canopus ABI 2 consumer module verifying discovery, capability query, fail-closed stubs, and 4-domain dry-run lifecycles.
- [`demo/quickapp-demo/`](demo/quickapp-demo/) — Reference QuickApp consumer skeleton (`@app-module/luminkit`).
- [`tests/host/test_luminkit.c`](tests/host/test_luminkit.c) — ASan/UBSan host C unit & integration tests.
- [`scripts/test-host.sh`](scripts/test-host.sh), [`scripts/build.sh`](scripts/build.sh), [`scripts/package.sh`](scripts/package.sh), [`scripts/test-mirage.py`](scripts/test-mirage.py).

---

## 2. Verification Matrix (All Executed on External Drive `/Volumes/Yulimfish`)

| Check | Target / Scope | Result | Evidence |
|---|---|---|---|
| Host C Tests (`ASan/UBSan`, `-Werror`) | Real `module.c`, real `Canopus/runtime/ui/canopus_ui.c`, Core, Bus (16 ops), KV, QuickApp probe, FIFO notify eviction, native Quick Tile + Widget click/long-press/gate dispatch, `open_page` | **PASS** | `sh scripts/test-host.sh` |
| ELF Cross-Compile & `canopus verify` | `p67` `3.101.043` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `64006` / `7861` resident B |
| ELF Cross-Compile & `canopus verify` | `q66` `4.100.211` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `64614` / `7621` resident B |
| ELF Cross-Compile & `canopus verify` | `q66ys` `4.100.230` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `64622` / `7621` resident B |
| Package Build & `canopus package verify` | `luminkit-0.1.0.canopus` & `luminkit_demo-0.1.0.canopus` | **PASS** | 3 targets + `i18n.bin` verified |
| **Mirage Real Emulator E2E + Widget Walk (`--widget-walk`)** | `xiaomi-band-10-pro-3.101.043` (`p67tc`) | **PASS** | `PASS 8/8`, `LIVE_WIDGETS metric=11 card=12`, `LK Metric` tap live refresh `42 -> 43` (`WIDGET_ACTION key=demo_metric code=0 count=1 rc=0`), long-press Flashlight (`code=1 open_rc=0`), `LK Card` tap Flashlight (`code=0 open_rc=0`) (`/Volumes/Yulimfish/tmp/luminkit-emu/wave2-043-widget-r2/run.json`) |
| **Mirage Real Emulator E2E + Widget Walk (`--widget-walk`)** | `xiaomi-band-11-4.100.211` (`q66nfc`) | **PASS** | `PASS 8/8`, `LIVE_WIDGETS metric=11 card=12`, swipe left to `LuminKit` Widget Page (`pages[1]`), tap refresh `42 -> 43`, long-press Flashlight, card tap Flashlight (`/Volumes/Yulimfish/tmp/luminkit-emu/wave2-211-widget/run.json`) |
| **Mirage Real Emulator E2E + Widget Walk (`--widget-walk`)** | `xiaomi-band-11-4.100.230` (`q66ys`) | **PASS** | `PASS 8/8`, `LIVE_WIDGETS metric=11 card=12`, swipe left to `LuminKit` Widget Page (`pages[1]`), tap refresh `42 -> 43`, long-press Flashlight, card tap Flashlight (`/Volumes/Yulimfish/tmp/luminkit-emu/wave2-230-widget/run.json`) |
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

| Domain | `p67` `3.101.043` | `q66` `4.100.211` | `q66ys` `4.100.230` |
|---|---|---|---|
| Inter-module Bus (`ctx->bus`) | Emulator Verified | Emulator Verified | Emulator Verified |
| Manager Config UI (`ctx->ui`) | Host Verified (real `canopus_ui.c`; `p67` UI walk pending) | Host Verified (real `canopus_ui.c`) | **Mirage Visually Verified** (switch toggle, Details route, back nav, i18n) |
| Widgets (`widget`) | **NATIVE (Mirage Verified)** | **NATIVE (Mirage Verified)** | **NATIVE (Mirage Verified)** |
| Notifications (`notification`) | `BASELINE` (`ctx->notify` post; cancel stubbed) | `BASELINE` | `BASELINE` |
| Super Island (`super_island`) | `STUB` | `STUB` | `STUB` |
| Control Center Quick Tiles (`quick_tile`) | **NATIVE (Mirage Verified)** | **NATIVE (Mirage Verified)** | **NATIVE (Mirage Verified)** |
| QuickApp Bridge (`@app-module/luminkit`) | `STUB` (`CANOPUS_SVC_QUICKAPP` present on `.043`) | `UNSUPPORTED` (needs Canopus q66 ADR-CAN-014) | `UNSUPPORTED` (needs Canopus q66 ADR-CAN-014) |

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
