# LuminKit Collaboration Handoff Ledger (`HANDOFF.md`)

> Read [`Agent.md`](Agent.md) before starting work. Every collaborator / agent MUST update this file at the end of a session.

---

## Latest Handoff Entry

- **Date**: 2026-12-30 (Branch `feat/notification-focus-sdk` — Band 9 Pro `3.1.190` Focus V2 `.rodata` In-Place Write Fix)
- **Root Cause**: Direct disassembly + Unicorn ARMv8-M emulation against real Band 9 Pro `3.1.190` `vela_ap.bin` (SHA-256 `3e264bc267431ec71843cc7c2e4acd928b9280ea39ee1cd888636adcebabf82f`) confirmed `title_string_deal` (`0x0C2AA6F4`) unconditionally writes `strb` in place (including trailing `'\0'` even without rich-text tags) on `basic_title` / `basic_content` / `basic_sub_title` / `basic_sub_content` / `basic_special_title`. Passing `.rodata` `" "` literals risks illegal writes on RO XIP/MPU mappings and mutates slot buffers across refreshes.
- **Changes**:
  - `src/focus_backend.c`: Copied `app_name`, `title`, `subtitle`, `ticker`, `hint_label`, `hint_value`, and all `" "` placeholder fields into writable stack buffers before invoking firmware Focus V2 entry points.
  - `tests/host/test_luminkit.c`: Added in-place `'\0'` write-back simulation (`tf_analyze_write_nul`) across all 10 `basic_*` / `hint_*` `focus_v2` text fields in `tf_analyze`.
  - Audited `src/manager_ui.c`: confirmed strictly native Canopus UI (`navigation_page`, `section`, `status_row`, `switch_row`, `action_row` only; compatible with Band 9 Pro `caps=0x00040013`).
- **Verification**:
  - Host C suite (`mingw64 gcc`, `-std=c11 -Wall -Wextra -Werror`, `_canopus_upstream` headers): `PASS: all LuminKit host tests passed`.
  - ARMv8-M freestanding cross-compile (`thumbv8m.main-none-eabi`, `-DLUMINKIT_TARGET_BAND9P_190=1`, `-O2 -Wall -Wextra -Werror`) for `focus_backend.c`, `target_adapter.c`, `manager_ui.c`, `ipc_mailbox.c`: PASS.
  - Physical Band 9 Pro hardware: `NOT_PROBED`.
  - Note: `dist/luminkit-0.1.0.canopus` is gitignored and was not regenerated in this commit; rebuild via `scripts/package.sh` on a toolchain with `canopus` CLI matching `_canopus_upstream` (`CANOPUS_SVC_QUICKAPP`).

---

## Previous Entry (2026-12-29 — Universal Notification & Focus V2 SDK, ABI 1.4)
- **Milestone**:
  1. Integrated shared native **Focus V2 / Super Island** backend (`include/luminkit_focus_backend.h`, `src/focus_backend.c`) with zero embedded icons, zero business restrictions (no `lead_min`, no normal-vs-focus mutual exclusion), pure 32-bit date formatting, runtime hex address parsing, and dynamic multi-app icon staging (with automatic LVGL v9 -> v8 4B header conversion on Band 9 Pro).
  2. Wired native Focus V2 into `xiaomi-band-10-pro-3.101.043` (Mode A, `scene=2`), `xiaomi-band-11-4.100.211` (Mode A, `scene=2`, OS4 `+0x140` zeroed), and added new targets `xiaomi-band-10-3.1.33` (Mode B, combined `memset(88B)->analyze->insert`), `xiaomi-band-10-3.1.28` (baseline notify only, fail-closed focus), and `xiaomi-band-9-pro-3.1.190` (Mode C, `scene=0`, `heap_free` on `msg[7..8]` only). Kept `xiaomi-band-11-4.100.230` `super_island` strictly fail-closed (`LUMINKIT_BACKEND_STUB`).
  3. Extended ABI backward-compatibly to **v1.4** (`LUMINKIT_ISLAND_FLAG_VIBRATE`, `luminkit_island_ext_v1`, `island_publish_ext`, optional exact-timestamp scheduler `sched_upsert` / `sched_cancel` / `sched_clear_owner`, bus ops `20..23`).
  4. Added layered lightweight **QuickApp JSON mailbox IPC bridge** (`include/luminkit_ipc_mailbox.h`, `src/ipc_mailbox.c`: 2s `stat`-gated fast poll + 30s directory discovery + `(appId, seq)` dedup + same-dir ACK), dual-transport JS SDK (`sdk/quickapp/luminkit-sdk.js`), updated `demo/quickapp-demo`, and added generic icon converter (`scripts/make_notify_icon.py`).
- **Verification Status**: Host unit tests and target cross-compilation verified; Mirage emulator and physical hardware checks for the new Focus V2 & mailbox IPC paths remain `NOT_PROBED`.

---

## Previous Entry (Wave 2B — Free-Form Declarative Widget Canvas & Node Layout Engine, ABI 1.3)
- **Milestone**:
  1. Upgraded LuminKit ABI to **v1.3** (`include/luminkit_abi.h`, `include/luminkit_client.h`, [`include/luminkit_widget_dsl.h`](include/luminkit_widget_dsl.h)), giving creators full freedom to construct custom widget cards (custom width/height in px/`%`/`AUTO`, radius, border, background, padding, inline 2-up deck packing) and arbitrarily compose child nodes via nested `BOX` containers (`ABSOLUTE` 9-point anchors, `COLUMN`, `ROW`, `GRID` 1..6 cols), 5 primitives (`BOX`, `LABEL`, `IMAGE`, `BAR`, `BUTTON`), per-node `click_action` / `long_press_action` dispatch, live `luminkit_widget_patch_nodes()` updates, and `luminkit_widget_query_metrics()`.
  2. Implemented [`include/luminkit_widget_layout.h`](include/luminkit_widget_layout.h) and [`src/widget_layout.c`](src/widget_layout.c) + 48-node compact-on-free shared pool in `src/core.c` and bus ops `17`–`19` in `src/bus_bridge.c`.
  3. Rendered native multi-node custom widgets using only Canopus target-pack allowlisted LVGL APIs across `p67` `3.101.043` (`326px` deck width, `FW_LVX_CONTENT_CREATE` cards/boxes/buttons + 2-layer `BOX` bars) and `q66` `4.100.211` / `4.100.230` (`196px` deck width, `FW_LV_OBJECT_*` / `FW_LV_BAR_*` / `FW_LV_LABEL_*` + `pages[1]` Tileview injection).
  4. Extended `luminkit_demo` (`demo_custom`), host tests (`test_widget_layout_solver`, `test_widget_canvas_api_and_patch`), and `scripts/test-mirage.py --widget-walk`, passing across `043`, `211`, and `230` with visual screenshot verification.
- **Physical Device Status**: **NOT_PROBED** across all targets (all verification below is host + Mirage emulator evidence only).

### Key Changes in Wave 2B (ABI 1.3)
1. **Declarative Canvas ABI & C Creator DSL (`include/luminkit_abi.h`, `include/luminkit_client.h`, `include/luminkit_widget_dsl.h`)**:
   - Bumped `LUMINKIT_ABI_MINOR` to `3u`, added `luminkit_widget_canvas_v1`, `luminkit_widget_node_v1` (up to `16` per widget across a shared `48`-node pool), `luminkit_widget_patch_v1`, `luminkit_widget_metrics_v1`, and `LUMINKIT_WCOORD_PCT` (using upper-16-bit mask `0x40000000` so negative offsets stay distinct).
   - Appended `widget_set_canvas`, `widget_patch_nodes`, `widget_query_metrics` to `struct luminkit_service_v1` (`luminkit/cmd` ops `17`, `18`, `19`) and allowed inline canvas payloads in `luminkit_widget_register()` / `update()`.
2. **Portable Layout Solver & Node Pool (`src/widget_layout.c`, `src/core.c`)**:
   - Validates node DAG ordering (`-1 <= parent_index < idx` pointing to `BOX`), resolves `ABSOLUTE` / `COLUMN` / `ROW` / `GRID` geometry, and packs inline/full-width cards in `luminkit_widget_deck_pack()`.
3. **Target Renderers (`targets/xiaomi-band-10-pro-3.101.043/adapter.c`, `targets/common/q66_widget.inc`, `targets/xiaomi-band-11-4.100.{211,230}/adapter.c`)**:
   - Added display metrics (`336x480` / `deck_width = 326` on `p67`; `212x520` / `deck_width = 196` on `q66`) and per-node tap/long-press event routing (`((slot_idx + 1) << 8) | (node_idx + 1)`) + live node patching.

---

## Previous Entries Summary
- **Wave 2 (`widget`, ABI 1.2)**: Native template Widgets (`CARD`/`METRIC`/`LIST`/`CUSTOM`) and `luminkit_core_dispatch_widget_action()` on `p67` `3.101.043` (`s_widget_root @ 0x201100E0`, `s_widget_list @ 0x201100DC`) and `q66` `4.100.211` / `4.100.230` (`s_home_tileview @ 0x200C61A4` / `0x200C5DFC`).
- **Wave 1 (`quick_tile`, ABI 1.2)**: `luminkit_open_page()` (`FW_ACTIVITY_NAVIGATE`) and native Control Center Quick Tiles across `p67` `3.101.043` (`s_cc_root @ 0x2010FE50`, `s_edit_mode @ 0x2010FE6C`) and `q66` `4.100.211` / `4.100.230` (`s_ctrl_ctx @ 0x200C5C2C` / `0x200C5684`).

---

## 1. Completed Architecture & Deliverables

### Core Module (`luminkit`)
- **Manifest**: [`Canopus.toml`](Canopus.toml) — `id = "luminkit"`, `kind = "target"`, `canopus_abi = "2"`, `lifecycle = "resident-after-activation"`, NO native app registration (`flags = 0u`).
- **Public ABI & Client SDK**:
  - [`include/luminkit_abi.h`](include/luminkit_abi.h) — ABI v1.3 error codes, capability readiness enum, descriptors/updates for **Widgets** (including free-form canvas & node patching), **Notifications**, **Super Island**, **Control Center Quick Tiles**, `luminkit_open_page()`, direct `struct luminkit_service_v1`, and `ctx->bus` discovery/event/command envelopes.
  - [`include/luminkit_client.h`](include/luminkit_client.h) & [`include/luminkit_widget_dsl.h`](include/luminkit_widget_dsl.h) — Header-only C client helper (`luminkit_client_discover`, `luminkit_client_bind_ready_event`, typed wrappers) and ergonomic widget canvas/patch DSL.
- **Portable Runtime & Bridges**:
  - [`src/core.c`](src/core.c) & [`src/widget_layout.c`](src/widget_layout.c) — Generation guard, 4 bounded slot tables (`widgets[16]`, `notifs[16]`, `islands[8]`, `tiles[16]`), 48-node shared canvas pool, hierarchical layout solver (`ABSOLUTE`/`COLUMN`/`ROW`/`GRID`) + 2-up deck packer, rollback-on-backend-failure, `unregister_owner`, and 40-byte `LMK1` query record.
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
| Host C Tests (`ASan/UBSan`, `-Werror`) | Real `module.c`, real `Canopus/runtime/ui/canopus_ui.c`, Core, Bus (19 ops), KV, QuickApp probe, FIFO notify eviction, native Quick Tile + Widget action dispatch, ABI 1.3 `widget_layout` solver & canvas/patch API, `open_page` | **PASS** | `sh scripts/test-host.sh` |
| ELF Cross-Compile & `canopus verify` | `p67` `3.101.043` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `82330` / `9851` resident B |
| ELF Cross-Compile & `canopus verify` | `q66` `4.100.211` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `82710` / `9611` resident B |
| ELF Cross-Compile & `canopus verify` | `q66ys` `4.100.230` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `82726` / `9611` resident B |
| Package Build & `canopus package verify` | `luminkit-0.1.0.canopus` & `luminkit_demo-0.1.0.canopus` | **PASS** | 3 targets + `i18n.bin` verified (`154112` B / `62464` B) |
| **Mirage Real Emulator E2E + Widget Walk (`--widget-walk`)** | `xiaomi-band-10-pro-3.101.043` (`p67tc`) | **PASS** | `PASS 8/8`, `LIVE_WIDGETS metric=11 card=12 custom=13`, `demo_metric` live refresh `42 -> 43` + long-press Flashlight, `demo_card` click Flashlight, **`demo_custom` inline `+20%` patch (`60% -> 80%` label & bar) + `Open` Flashlight** (`/Volumes/Yulimfish/tmp/luminkit-emu/wave2b-043-r3/run.json`) |
| **Mirage Real Emulator E2E + Widget Walk (`--widget-walk`)** | `xiaomi-band-11-4.100.211` (`q66nfc`) | **PASS** | `PASS 8/8`, `LIVE_WIDGETS metric=11 card=12 custom=13`, `pages[1]` Widget Page (`demo_metric` + `demo_card` + **`demo_custom` live patch `60% -> 80%` & bar + `Open` Flashlight**), Control Center intact verified (`/Volumes/Yulimfish/tmp/luminkit-emu/wave2b-211-r4/run.json`) |
| **Mirage Real Emulator E2E + Widget Walk (`--widget-walk`)** | `xiaomi-band-11-4.100.230` (`q66ys`) | **PASS** | `PASS 8/8`, `LIVE_WIDGETS metric=11 card=12 custom=13`, `pages[1]` Widget Page (`demo_metric` + `demo_card` + **`demo_custom` live patch `60% -> 80%` & bar + `Open` Flashlight**), Control Center intact verified (`/Volumes/Yulimfish/tmp/luminkit-emu/wave2b-230-r4/run.json`) |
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
