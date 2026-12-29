# LuminKit Collaboration Handoff Ledger (`HANDOFF.md`)

> Read [`Agent.md`](Agent.md) before starting work. Every collaborator / agent MUST update this file at the end of a session.

---

## Latest Handoff Entry

- **Date**: 2026-12-29 (Verification & Hardening Pass — ABI 1.1)
- **Milestone**: Audited & hardened core runtime, bus lifecycle ordering, Manager UI route/i18n fidelity, host test realism (real `module.c` + real `Canopus/runtime/ui/canopus_ui.c`), and expanded real Mirage E2E across all 3 targets (`p67` `3.101.043`, `q66` `4.100.211`, `q66ys` `4.100.230`) including reverse activation order (`luminkit/ready`), `luminkit/cmd`, and interactive Canopus Manager UI walk on `q66ys` `4.100.230`.
- **Physical Device Status**: **NOT_PROBED** across all targets (all verification below is host + Mirage emulator evidence only).

### Hardening & Fixes Applied in ABI 1.1 Pass
1. **Baseline notification FIFO eviction (`src/core.c`)**: Fixed permanent `LUMINKIT_ERR_NOMEM` lockup after 16 baseline `ctx->notify` posts (non-revocable popups now FIFO-evict oldest baseline tracking slot when full; dry-run & future native revocable slots remain strictly bounded and call `notify_revoke` on `unregister_owner` / `deactivate`).
2. **Activation ordering (`src/module.c`, `src/bus_bridge.c`)**: Split `luminkit_bus_start()` (subscribe) from `luminkit_bus_announce_ready()` (publish `luminkit/ready`), announcing readiness only AFTER `quickapp_start`, `core_set_bridge_state`, and `manager_ui_register` so synchronous `luminkit/ready` consumers see accurate `LUMINKIT_CAP_BUS_DISCOVERY` and probed backend states.
3. **Runtime `ctx->notify` probing & validation (`src/core.c`)**: Downgrade `notify_backend` to `LUMINKIT_BACKEND_UNSUPPORTED` when `ctx->notify` is absent (headless Supervisor), reject empty string `""` overwrites on required `title`/`label` update fields, zero stale payload bytes on widget updates, and reject double `luminkit_core_activate()`.
4. **Full 15-op `luminkit/cmd` symmetry (`include/luminkit_abi.h`, `src/bus_bridge.c`)**: Bumped `LUMINKIT_ABI_MINOR` to `1` (`1.1`) and added `WIDGET_UPDATE`, `NOTIFY_CANCEL`, `NOTIFY_QUERY_QUOTA`, `ISLAND_UPDATE`, and `TILE_UPDATE`.
5. **Canopus `ctx->bus->publish` return value (`demo/luminkit_demo/src/luminkit_demo.c`, `tests/host/test_luminkit.c`)**: Real Canopus `svc_bus_dispatch` returns subscriber count `dispatched >= 0` (not `0`); fixed `luminkit_demo` and `fake_bus_publish` to match real Supervisor semantics.
6. **Manager UI route identity & Band 11 `212x520` i18n polish (`src/manager_ui.c`, `i18n/*.toml`)**: Assigned distinct root `NAVIGATION_PAGE` keys (`1u` main / `2u` details) per `canopus_ui.h` so scroll resets on route change; removed hardcoded `"Pending (q66)"`; added QuickApp row to Details; dynamically formatted ABI string; shortened switch/action labels so all rows fit cleanly without ellipsis truncation on `212x520` screens (verified visually on Mirage).
7. **Mirage harness robustness (`scripts/test-mirage.py`)**: Fixed multiline `demo_probe.txt` readback on `043` (using `fs get` after shutdown), matched BT port by short device ID on `q66`, and added `--reverse-order` and `--ui-walk` verification modes.

---

## 1. Completed Architecture & Deliverables

### Core Module (`luminkit`)
- **Manifest**: [`Canopus.toml`](Canopus.toml) — `id = "luminkit"`, `kind = "target"`, `canopus_abi = "2"`, `lifecycle = "resident-after-activation"`, NO native app registration (`flags = 0u`).
- **Public ABI & Client SDK**:
  - [`include/luminkit_abi.h`](include/luminkit_abi.h) — ABI v1.0 error codes, capability readiness enum, descriptors/updates for **Widgets**, **Notifications**, **Super Island**, **Control Center Quick Tiles**, direct `struct luminkit_service_v1`, and `ctx->bus` discovery/event/command envelopes.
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
| Host C Tests (`ASan/UBSan`, `-Werror`) | Real `module.c`, real `Canopus/runtime/ui/canopus_ui.c`, Core, Bus (15 ops), KV, QuickApp probe, FIFO notify eviction, headless probing, 4 domains | **PASS** | `sh scripts/test-host.sh` |
| ELF Cross-Compile & `canopus verify` | `p67` `3.101.043` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `42151` / `4660` resident B |
| ELF Cross-Compile & `canopus verify` | `q66` `4.100.211` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `41915` / `4424` resident B |
| ELF Cross-Compile & `canopus verify` | `q66ys` `4.100.230` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `41923` / `4424` resident B |
| Package Build & `canopus package verify` | `luminkit-0.1.0.canopus` & `luminkit_demo-0.1.0.canopus` | **PASS** | 3 targets + `i18n.bin` verified |
| **Mirage Real Emulator E2E (Forward)** | `xiaomi-band-10-pro-3.101.043` (`p67tc`) | **PASS** | `PASS 8/8 mode=discover target=xiaomi-band-10-pro-3.101.043 gen=1` (`/Volumes/Yulimfish/tmp/luminkit-emu/043-20261229-155123/run.json`) |
| **Mirage Real Emulator E2E (Reverse)** | `xiaomi-band-10-pro-3.101.043` (`p67tc`) | **PASS** | `WAITING_FOR_LUMINKIT` -> `PASS 8/8 mode=ready target=xiaomi-band-10-pro-3.101.043 gen=1` (`/Volumes/Yulimfish/tmp/luminkit-emu/043-20261229-153141/run.json`) |
| **Mirage Real Emulator E2E (Reverse)** | `xiaomi-band-11-4.100.211` (`q66nfc`) | **PASS** | `bootstrap result=0`, encrypted CPC2 L2, `WAITING_FOR_LUMINKIT` -> `PASS 8/8 mode=ready target=xiaomi-band-11-4.100.211 gen=1` (`/Volumes/Yulimfish/tmp/luminkit-emu/211-20261229-154811/run.json`) |
| **Mirage Real Emulator E2E + Manager UI Walk** | `xiaomi-band-11-4.100.230` (`q66ys`) | **PASS** | `bootstrap result=0`, encrypted CPC2 L2, `PASS 8/8 mode=discover`, 11 visually verified Manager UI PNGs (zero label truncation, switch toggle ON, Details route scroll reset, back to Main) (`/Volumes/Yulimfish/tmp/luminkit-emu/230-20261229-154337/run.json`) |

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
| Control Center Quick Tiles (`quick_tile`) | `STUB` | `STUB` | `STUB` |
| QuickApp Bridge (`@app-module/luminkit`) | `STUB` (`CANOPUS_SVC_QUICKAPP` present on `.043`) | `UNSUPPORTED` (needs Canopus q66 ADR-CAN-014) | `UNSUPPORTED` (needs Canopus q66 ADR-CAN-014) |

---

## 4. Known Gaps & Unverified Areas

1. **Interactive Manager UI walk on `p67` (`3.101.043`)**: `q66ys` `4.100.230` Manager UI was visually walked and verified end-to-end on Mirage (`--ui-walk`); `p67` `043` Mirage runs currently use headless Supervisor (`-DCANOPUS_SUP_HEADLESS=1`).
2. **Real `ctx->notify` delivery not triggered by `luminkit_demo`**: `demo/luminkit_demo` uses `LUMINKIT_NOTIFY_FLAG_DRY_RUN` in its automated smoke so popup notifications don't cover touch targets during automated Mirage runs. Live `ctx->notify` popup rendering on Mirage should be verified with a dedicated notification test step.
3. **QuickApp Feature binary binding not yet implemented**: `p67` `.043` exposes `CANOPUS_SVC_QUICKAPP` (`ADR-CAN-014`), but the exact ferry `FeatureDescription` C struct layout + JS-task-to-UI-task marshaling still need to be authored and tested with `demo/quickapp-demo` on Mirage.
4. **Native firmware injection backends not yet implemented** (explicitly deferred for Phase 2): Widgets, rich Notifications/cancel, Super Island capsules, and Control Center Quick Tiles.
5. **Physical hardware**: `NOT_PROBED` on all targets.

---

## 5. Priority Next Steps for Next Collaborator

1. **Interactive `p67` (`043`) Manager UI walk & live `ctx->notify` Mirage test**:
   - Run the production Band 10 Pro installer watchface on Mirage `043` (following `Canopus/scripts/emu/ui_pages.py`) to visually verify `LuminKit Settings` on `336x480`, and add a dedicated non-dry-run `luminkit_notify_post` check.
2. **Implement QuickApp Feature Bridge on `p67` `3.101.043` (`ADR-CAN-014`)**:
   - Reverse/reference the exact ferry `FeatureDescription` layout used by Canopus `EVID-QUICKAPP-1043-001`, implement `p67_043_quickapp_bind()` in `targets/xiaomi-band-10-pro-3.101.043/adapter.c`, marshal JS calls safely to the UI owner task, and test with a packaged `demo/quickapp-demo` `.rpk` in Mirage.
3. **Begin firmware injection research domain by domain** (recommend order: rich Notification/cancel -> Control Center Quick Tile -> Super Island -> Widget):
   - Extract `vela_ap.bin` from `/Volumes/Yulimfish/tmp/luminkit-mirage-library/Firmwares/...` on the external drive, document every recovered symbol in `targets/<target_id>/README.md`, and add real Mirage screenshot assertions per domain.
