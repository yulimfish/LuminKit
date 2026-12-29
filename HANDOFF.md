# LuminKit Collaboration Handoff Ledger (`HANDOFF.md`)

> Read [`Agent.md`](Agent.md) before starting work. Every collaborator / agent MUST update this file at the end of a session.

---

## Latest Handoff Entry

- **Date**: 2026-12-29
- **Milestone**: Initial repo bootstrap (`Yulimfish/LuminKit`, AGPL-3.0), core ABI 2 architecture, documentation, companion demo module, and latest Canopus `p67` + `q66` target adaptation verified on real Mirage emulators.
- **Physical Device Status**: **NOT_PROBED** across all targets (all verification below is host + Mirage emulator evidence only).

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
| Host C Tests (`ASan/UBSan`, `-Werror`) | Core, Bus, KV, UI, QuickApp probe, 4 domains | **PASS** | `sh scripts/test-host.sh` |
| ELF Cross-Compile & `canopus verify` | `p67` `3.101.043` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `41167` / `3960` resident B |
| ELF Cross-Compile & `canopus verify` | `q66` `4.100.211` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `40931` / `3720` resident B |
| ELF Cross-Compile & `canopus verify` | `q66ys` `4.100.230` (`luminkit` + `luminkit_demo`) | **PASS** | `0 undefined`, `19` / `17` sections, `40939` / `3720` resident B |
| Package Build & `canopus package verify` | `luminkit-0.1.0.canopus` & `luminkit_demo-0.1.0.canopus` | **PASS** | 3 targets + `i18n.bin` verified |
| **Mirage Real Emulator E2E** | `xiaomi-band-10-pro-3.101.043` (`p67tc`) | **PASS** | `PASS 6/6 target=xiaomi-band-10-pro-3.101.043 gen=1`, `slot0=state:13`, `slot1=state:9` |
| **Mirage Real Emulator E2E** | `xiaomi-band-11-4.100.211` (`q66nfc`) | **PASS** | `bootstrap result=0`, encrypted CPC2 L2 install, `PASS 6/6 target=xiaomi-band-11-4.100.211 gen=1` |
| **Mirage Real Emulator E2E** | `xiaomi-band-11-4.100.230` (`q66ys`) | **PASS** | `bootstrap result=0`, encrypted CPC2 L2 install, `PASS 6/6 target=xiaomi-band-11-4.100.230 gen=1` |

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
| Manager Config UI (`ctx->ui`) | Host Verified (UI touch walk pending) | Host Verified (UI touch walk pending) | Host Verified (UI touch walk pending) |
| Widgets (`widget`) | `STUB` (`LUMINKIT_ERR_NOT_IMPLEMENTED`) | `STUB` | `STUB` |
| Notifications (`notification`) | `BASELINE` (`ctx->notify` post; cancel stubbed) | `BASELINE` | `BASELINE` |
| Super Island (`super_island`) | `STUB` | `STUB` | `STUB` |
| Control Center Quick Tiles (`quick_tile`) | `STUB` | `STUB` | `STUB` |
| QuickApp Bridge (`@app-module/luminkit`) | `STUB` (`CANOPUS_SVC_QUICKAPP` present on `.043`) | `UNSUPPORTED` (needs Canopus q66 ADR-CAN-014) | `UNSUPPORTED` (needs Canopus q66 ADR-CAN-014) |

---

## 4. Known Gaps & Unverified Areas

1. **Manager UI interactive Mirage walk not yet automated**: `scripts/test-mirage.py` verifies headless Supervisor / Lua-driver activation and multi-module bus interop; it does not yet tap through Canopus Manager -> `luminkit` -> "LuminKit Settings" on screen to visually verify the Manager configuration UI (`src/manager_ui.c`).
2. **Real `ctx->notify` delivery not triggered by `luminkit_demo`**: `demo/luminkit_demo` uses `LUMINKIT_NOTIFY_FLAG_DRY_RUN` in its automated smoke so popup notifications don't cover touch targets during automated Mirage runs. Live `ctx->notify` delivery on Mirage should be verified with a dedicated notification test step.
3. **QuickApp Feature binary binding not yet implemented**: `p67` `.043` exposes `CANOPUS_SVC_QUICKAPP` (`ADR-CAN-014`), but the exact ferry `FeatureDescription` C struct layout + JS-task-to-UI-task marshaling still need to be authored and tested with `demo/quickapp-demo` on Mirage.
4. **Native firmware injection backends not yet implemented** (explicitly deferred for Phase 2): Widgets, rich Notifications/cancel, Super Island capsules, and Control Center Quick Tiles.
5. **Physical hardware**: `NOT_PROBED` on all targets.

---

## 5. Priority Next Steps for Next Collaborator

1. **Automate Manager UI touch walk in Mirage (`p67` `043` & `q66` `230`)**:
   - Open Canopus Manager -> `luminkit` -> "LuminKit Settings", toggle a capability gate, verify `ctx->kv` persistence and `luminkit_demo` seeing `LUMINKIT_ERR_DISABLED` for the disabled gate.
2. **Implement QuickApp Feature Bridge on `p67` `3.101.043` (`ADR-CAN-014`)**:
   - Reverse/reference the exact ferry `FeatureDescription` layout used by Canopus `EVID-QUICKAPP-1043-001`, implement `p67_043_quickapp_bind()` in `targets/xiaomi-band-10-pro-3.101.043/adapter.c`, marshal JS calls safely to the UI owner task, and test with a packaged `demo/quickapp-demo` `.rpk` in Mirage.
3. **Begin firmware injection research domain by domain** (recommend order: rich Notification/cancel -> Control Center Quick Tile -> Super Island -> Widget):
   - Extract `vela_ap.bin` from `/Volumes/Yulimfish/tmp/luminkit-mirage-library/Firmwares/...` on the external drive, document every recovered symbol in `targets/<target_id>/README.md`, and add real Mirage screenshot assertions per domain.
