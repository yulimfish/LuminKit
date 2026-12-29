# LuminKit Collaboration Handoff Ledger (`HANDOFF.md`)

> Read [`Agent.md`](Agent.md) before starting work. Every collaborator / agent MUST update this file at the end of a session.

---

## Latest Handoff Entry

- **Date**: 2026-12-29 (Wave 1 Adaptation — Native Control Center Quick Tiles on `p67` & `q66`, ABI 1.2)
- **Milestone**:
  1. Removed the `参考项目` section from `README.md`.
  2. Reverse-engineered `com.xiaomi.miwear.control_center` across all three pinned `vela_ap.bin` images (`p67` `3.101.043`, `q66nfc` `4.100.211`, `q66ys` `4.100.230`) and implemented **native Control Center Quick Tile injection (`LUMINKIT_BACKEND_NATIVE`)** on both `p67` and `q66` using ONLY Canopus target-pack symbols + exact SRAM Control Center pointers (`0 undefined`, zero upstream Canopus modifications).
  3. Added strictly additive **ABI 1.2** `luminkit_open_page(app_id, page_id)` + `LUMINKIT_CMD_OPEN_PAGE` (backed by `FW_ACTIVITY_NAVIGATE`) and core LVGL event dispatch (`luminkit_core_dispatch_tile_click` / `luminkit_core_dispatch_tile_long_press`), enabling all three quick-tile patterns:
     - **Single-click toggle ON/OFF** (immediate `#222222` <-> `#277AF7` state/label/badge update on UI thread),
     - **Long-press to enter a page** (`on_long_press` -> `luminkit_open_page`),
     - **Single-click to enter a page** (`LUMINKIT_TILE_KIND_ACTION` + `on_click` -> `luminkit_open_page`).
  4. Verified all three targets (`043`, `211`, `230`) end-to-end on real Mirage emulators with `--tile-walk` (including real touch/long-press/screenshot pixel checks and `p67` Edit Mode enter/exit safety).
- **Physical Device Status**: **NOT_PROBED** across all targets (all verification below is host + Mirage emulator evidence only).

### Key Changes in Wave 1 (`quick_tile`)
1. **ABI 1.2 & Core Event Dispatch (`include/luminkit_abi.h`, `include/luminkit_client.h`, `include/luminkit_core.h`, `include/luminkit_target.h`, `src/core.c`, `src/bus_bridge.c`, `src/target_adapter.c`)**:
   - Appended `open_page(expected_gen, app_id, page_id)` to `struct luminkit_service_v1` (backwards compatible with ABI 1.0/1.1) and `LUMINKIT_CMD_OPEN_PAGE` (`16u`) to `luminkit/cmd`.
   - Added `luminkit_core_tile_enabled()`, `luminkit_core_dispatch_tile_click()`, and `luminkit_core_dispatch_tile_long_press()` with active/config-gate/unavailable guards, haptic tap feedback, and auto-toggle fallback when `on_click == NULL` on `LUMINKIT_TILE_KIND_TOGGLE`.
2. **Track A — `p67` `3.101.043` Native Quick Tile Backend (`targets/xiaomi-band-10-pro-3.101.043/adapter.c`)**:
   - Anchors: `s_cc_root @ 0x2010FE50`, `s_edit_mode @ 0x2010FE6C`.
   - Mounts a dedicated 2-column `156x128` (`r=36`) grid (`s_lk_grid`) as a direct child of `s_cc_root` using `lvx_label_create` boxes (avoiding nested `xwin` overhead) instead of mutating `active_grid_cont` (`0x2010FE5C`), preserving stock Edit Mode's 9-tile sort invariant (`0x0C504896: cmp r0, #9`) and auto-hiding `s_lk_grid` whenever `s_edit_mode != 0`.
   - Runs UI sync on `ctx->time->timer_create` with `FW_LV_TIMER_CREATE` fallback for headless Supervisor test builds.
3. **Track B — `q66` `4.100.211` & `4.100.230` Native Quick Tile Backend (`targets/common/q66_quick_tile.inc`, `targets/xiaomi-band-11-4.100.211/adapter.c`, `targets/xiaomi-band-11-4.100.230/adapter.c`)**:
   - Anchors: `s_ctrl_ctx @ 0x200C5C2C` (`211`) / `0x200C5684` (`230`) -> `tile_btns[0]` (`+0x54`) -> `tiles_cont` (`lv_obj_t->parent` at `+0x04`).
   - Appends a transparent `196px` group inside `tiles_cont` rendering stock-proportioned `100x100` (`r=50`) circular tiles with centered state badge / optional `.bin` icon + `196px` MiSans Medium 24 label below, hiding objects before `FW_LV_OBJECT_DELETE` per Band 11 invalidation rules.
4. **Companion Demo & Mirage Harness (`demo/luminkit_demo/src/luminkit_demo.c`, `scripts/test-mirage.py`, `tests/host/test_luminkit.c`)**:
   - `luminkit_demo` registers 2 live Quick Tiles (`demo_toggle` + `demo_page`) whenever `caps.tile_backend == LUMINKIT_BACKEND_NATIVE` and logs `LIVE_TILES`, `TILE_CLICK`, `TILE_LONG_PRESS`, and `TILE_ACTION_CLICK`.
   - Added `--tile-walk` to `scripts/test-mirage.py` for `043`, `211`, and `230` verifying pixel colors, page navigation, and probe logs.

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
| Host C Tests (`ASan/UBSan`, `-Werror`) | Real `module.c`, real `Canopus/runtime/ui/canopus_ui.c`, Core, Bus (16 ops), KV, QuickApp probe, FIFO notify eviction, native Quick Tile click/long-press/gate dispatch, `open_page` | **PASS** | `sh scripts/test-host.sh` |
| ELF Cross-Compile & `canopus verify` | `p67` `3.101.043` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `52190` / `6418` resident B |
| ELF Cross-Compile & `canopus verify` | `q66` `4.100.211` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `51910` / `6178` resident B |
| ELF Cross-Compile & `canopus verify` | `q66ys` `4.100.230` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `51922` / `6178` resident B |
| Package Build & `canopus package verify` | `luminkit-0.1.0.canopus` & `luminkit_demo-0.1.0.canopus` | **PASS** | 3 targets + `i18n.bin` verified |
| **Mirage Real Emulator E2E + Quick Tile Walk (`--tile-walk`)** | `xiaomi-band-10-pro-3.101.043` (`p67tc`) | **PASS** | `PASS 8/8`, `LIVE_TILES toggle=9 action=10`, toggle `OFF([34,34,34])->ON([39,122,247])->OFF`, long-press Flashlight (`[255,255,255]`), action-click Flashlight (`[255,255,255]`), Edit Mode enter/exit + scroll-down restore (`[39,122,247]`) (`/Volumes/Yulimfish/tmp/luminkit-emu/wave1-043-final/run.json`) |
| **Mirage Real Emulator E2E + Quick Tile Walk (`--tile-walk`)** | `xiaomi-band-11-4.100.211` (`q66nfc`) | **PASS** | `bootstrap result=0`, encrypted CPC2 L2, `PASS 8/8`, `LIVE_TILES`, toggle `OFF->ON(blue)->OFF`, long-press Flashlight, action-click Flashlight (`/Volumes/Yulimfish/tmp/luminkit-emu/wave1-211-final/run.json`) |
| **Mirage Real Emulator E2E + Quick Tile Walk (`--tile-walk`)** | `xiaomi-band-11-4.100.230` (`q66ys`) | **PASS** | `bootstrap result=0`, encrypted CPC2 L2, `PASS 8/8`, `LIVE_TILES`, toggle `OFF->ON(blue)->OFF`, long-press Flashlight, action-click Flashlight (`/Volumes/Yulimfish/tmp/luminkit-emu/wave1-230-final/run.json`) |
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
| Widgets (`widget`) | `STUB` (`LUMINKIT_ERR_NOT_IMPLEMENTED`) | `STUB` | `STUB` |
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
5. **Remaining stubbed domains**: Widgets (`widget`), rich Notifications/cancel & Super Island (other collaborators integrating their prior research).
6. **Physical hardware**: `NOT_PROBED` on all targets.

---

## 5. Priority Next Steps for Next Collaborator

> Control Center Quick Tiles (`quick_tile`) are now natively implemented and Mirage-verified across `p67` (`3.101.043`) and `q66` (`4.100.211`, `4.100.230`). Notification and Super Island backends will be integrated by collaborators bringing their prior firmware research.

1. **Interactive `p67` (`043`) Manager UI walk, custom `.bin` icon & runtime gate Mirage tests, and live `ctx->notify` check**:
   - Run the production Band 10 Pro installer watchface on Mirage `043` (following `Canopus/scripts/emu/ui_pages.py`) to exercise the primary `ctx->time->timer_create` UI-thread path and visually verify `LuminKit Settings` on `336x480`.
   - Add Mirage tests for custom `.bin` icon tiles, runtime Manager `tile_enabled` OFF->ON toggle, and non-dry-run `luminkit_notify_post`.
2. **Implement QuickApp Feature Bridge on `p67` `3.101.043` (`ADR-CAN-014`)**:
   - Reverse/reference the exact ferry `FeatureDescription` layout used by Canopus `EVID-QUICKAPP-1043-001`, implement `p67_043_quickapp_bind()` in `targets/xiaomi-band-10-pro-3.101.043/adapter.c`, marshal JS calls safely to the UI owner task, and test with a packaged `demo/quickapp-demo` `.rpk` in Mirage.
3. **Widget (`widget`) injection adaptation + collaborator Notification / Super Island integration**:
   - Integrate collaborator Notification & Super Island native backends into `targets/<target_id>/adapter.c` (`notify_dispatch` / `notify_revoke`, `island_attach` / `refresh` / `detach`).
   - Extract `vela_ap.bin` from `/Volumes/Yulimfish/tmp/luminkit-mirage-library/Firmwares/...` on the external drive to research `widget` mounting, document every recovered symbol in `targets/<target_id>/README.md`, and add real Mirage screenshot assertions.
