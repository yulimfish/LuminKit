# Xiaomi Band 11 (`q66ys`) — `xiaomi-band-11-4.100.230`

## Target Metadata

- **Device**: Xiaomi Band 11 (`q66ys`)
- **Canopus Target ID**: `xiaomi-band-11-4.100.230`
- **Firmware Version**: `4.100.230` (`user-4.100.230-cn-202612072300`)
- **Pinned AP SHA-256**: `44388c5afac1381767abd2c5e72605cb78b3697d9a812233d8f89369953c5f7c`
- **Loader Model**: Canopus staged custom ELF32 loader (`CANOPUS_SUP_CUSTOM_LOADER = 1`, section-merged via `canopus_supervisor_sections.ld`)
- **Physical Device Status**: `NOT_PROBED`

## Capability Readiness

| Domain | Backend State | Notes |
|---|---|---|
| Module Bus Discovery (`luminkit/discover`, `ready`, `cmd`) | `READY` | Verified on Mirage with `luminkit_demo` over encrypted CPC2 L2 install |
| Manager Config UI (`ctx->ui->set_entry`, no launcher app) | `READY` | Registered via `ctx->ui->set_entry`, persisted via `ctx->kv` (`flags = 0`) |
| Widgets (`widget`) | `LUMINKIT_BACKEND_NATIVE` | Native Band 11 Home Tileview widget page (`s_home_tileview @ 0x200C5DFC`, `deck_width = 196px`) inserted at `pages[1]` (1 swipe left from Watchface), supporting template cards (`COMPACT`/`MEDIUM`/`LARGE`) and **ABI 1.3 free-form declarative canvases** (`COLUMN`/`ROW`/`GRID`/`ABSOLUTE`, `BOX`/`LABEL`/`IMAGE`/`BAR`/`BUTTON`, per-node actions, live `luminkit_widget_patch_nodes()`) |
| Notifications (`notification`) | `LUMINKIT_BACKEND_BASELINE` | Delegated to Canopus `ctx->notify` (`FW_NOTIFICATION_INSERT`); rich cancel stubbed |
| Super Island (`super_island`) | `LUMINKIT_BACKEND_STUB` | Slot registry & ABI ready; firmware hook pending (`LUMINKIT_ERR_NOT_IMPLEMENTED`) |
| Control Center Quick Tiles (`quick_tile`) | `LUMINKIT_BACKEND_NATIVE` | Native Band 11 Control Center injection (`s_ctrl_ctx @ 0x200C5684` -> `tile_btns[0] + 0x54` -> `parent + 0x04`), supports toggle ON/OFF, long-press page entry, and single-click page entry (`FW_ACTIVITY_NAVIGATE`) |
| QuickApp Bridge (`@app-module/luminkit`) | `LUMINKIT_BACKEND_UNSUPPORTED` | Upstream Canopus ADR-CAN-014 (`CANOPUS_SVC_QUICKAPP`) is not yet implemented for Band 11 (`q66`) |

## Recovered Firmware Anchors (Pinned AP SHA-256 `44388c5a...`)

- `s_home_tileview` SRAM slot: `0x200C5DFC` (`lvx_tileview_t *`: `+0x64 active_idx`, `+0x68 pages`, `+0x70 page_count`, `+0x78 view_cnt`, `+0x8d flags`)
- `control_center_create`: `0x0C54A494` (Thumb)
- `s_ctrl_ctx` SRAM slot: `0x200C5684` (`struct ctrl_ctx *`, `0x88` bytes)
  - `+0x54`: `lv_obj_t *tile_btns[0]` (`100x100` circular quick tile)
  - `*(void **)(tile_btns[0] + 0x04)`: `lv_obj_t *tiles_cont` (`212px` flex-column container)
- LVGL & Activity entry points: sourced exclusively from Canopus target pack `canopus_band11_addresses.h`.

## Build & Verify

```sh
CANOPUS_ROOT=/Volumes/Yulimfish/Projects/Canopus sh scripts/build.sh xiaomi-band-11-4.100.230 --with-demo
```

## Mirage Emulator Verification Record (Emulator-Level Evidence Only)

- **Firmware Imported**: `miwear.watch.q66ys_v4.100.230_full_8935222e` (external drive library `/Volumes/Yulimfish/tmp/luminkit-mirage-library`)
- **Commands**:
  - `python3 -u scripts/test-mirage.py 230 --ui-walk`
  - `python3 -u scripts/test-mirage.py 230 --tile-walk`
  - `python3 -u scripts/test-mirage.py 230 --widget-walk`
- **Result**: **PASS**
  - `bootstrap-result.txt`: `target=xiaomi-band-11-4.100.230`, `result=0`, `exec_ok=true`
  - Delivered `luminkit-0.1.0.canopus` and `luminkit_demo-0.1.0.canopus` over real AstroBox encrypted CPC2 Layer 2 (`install kind=canopus`)
  - `demo_probe.txt`: `PASS 8/8 mode=discover target=xiaomi-band-11-4.100.230 gen=1` (verifies `luminkit/discover`, `luminkit/cmd`, 4-domain lifecycles, and `unregister_owner`)
  - **Manager UI Interactive Walk (`--ui-walk`)**: Opened Launcher -> Canopus Manager -> Modules -> `luminkit` -> `打开界面 (LuminKit 配置)`, verified crisp Chinese `i18n.bin` rendering with zero label truncation on `212x520`, toggled `探针日志` switch ON via real LVGL touch, opened `适配详情` (`ROUTE_DETAILS` with distinct page key `2u` resetting scroll to top), and returned via title back to `ROUTE_MAIN`.
  - **Control Center Quick Tile Walk (`--tile-walk`)**: Verified native rendering of `LK OFF` (`demo_toggle`) and `LK Page` (`demo_page`) below stock `设置`, single-click toggle `OFF -> ON (#277AF7 blue, centered ON badge) -> OFF`, long-press page entry (`TILE_LONG_PRESS key=demo_toggle state=1 open_rc=0`), and single-click action page entry (`TILE_ACTION_CLICK key=demo_page open_rc=0`). Re-verified in Wave 2 (`/Volumes/Yulimfish/tmp/luminkit-emu/wave2-230-tile/run.json`).
  - **Widget Page Walk (`--widget-walk`)**: Swiped left from Watchface to injected `LuminKit` Widget Page (`pages[1]`), verified `LK Metric`, `LK Card`, and **ABI 1.3 custom canvas `demo_custom`** (`Custom` / `60%` / bar / `+20%` & `Open` buttons), single-tap live metric refresh (`42 -> 43`), long-press & `LK Card` Flashlight launches, **`+20%` live node patch (`WIDGET_ACTION key=demo_custom code=10 val=80 rc=0`, visual `80%` & bar expansion)**, **`Open` button Flashlight launch (`WIDGET_ACTION key=demo_custom code=11 open_rc=0`)**, and Control Center remaining intact (`widget-08-cc-intact.png`). Evidence: `/Volumes/Yulimfish/tmp/luminkit-emu/wave2b-230-r4/run.json`.
- **Boundary**: Emulator-level evidence only; live non-dry-run `ctx->notify` popup rendering and physical device verification remain `NOT_PROBED`.
