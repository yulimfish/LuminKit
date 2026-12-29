# Xiaomi Band 10 Pro (`p67`) — `xiaomi-band-10-pro-3.101.043`

## Target Metadata

- **Device**: Xiaomi Band 10 Pro (`p67`)
- **Canopus Target ID**: `xiaomi-band-10-pro-3.101.043`
- **Firmware Version**: `3.101.043` (`CONBINE_LTALM078_T3.101.043_08041658`)
- **Pinned AP SHA-256**: `519307675665e4866d722a8119a98589c397b614ac3294cb87bfc86de45756ec`
- **Loader Model**: Stock NuttX modlib + CMR1 registration (`canopus_identity_guard()` enforced before descriptor publication)
- **Physical Device Status**: `NOT_PROBED`

## Capability Readiness

| Domain | Backend State | Notes |
|---|---|---|
| Module Bus Discovery (`luminkit/discover`, `ready`, `cmd`) | `READY` | Verified on Mirage with `luminkit_demo` |
| Manager Config UI (`ctx->ui->set_entry`, no launcher app) | `READY` | Registered via `ctx->ui->set_entry`, persisted via `ctx->kv` (`flags = 0`) |
| Widgets (`widget`) | `LUMINKIT_BACKEND_NATIVE` | Native Band 10 Pro Widget Deck (`s_widget_root @ 0x201100E0`, `s_widget_list @ 0x201100DC`, `deck_width = 326px`), supporting template cards (`COMPACT`/`MEDIUM`/`LARGE`) and **ABI 1.3 free-form declarative canvases** (`COLUMN`/`ROW`/`GRID`/`ABSOLUTE` layouts, `BOX`/`LABEL`/`IMAGE`/`BAR`/`BUTTON`, per-node actions, and live `luminkit_widget_patch_nodes()`) using allowlisted `FW_LVX_CONTENT_CREATE` objects |
| Notifications (`notification`) | `LUMINKIT_BACKEND_BASELINE` | Delegated to Canopus `ctx->notify` (`FW_NOTIFICATION_INSERT`); rich cancel stubbed |
| Super Island (`super_island`) | `LUMINKIT_BACKEND_NATIVE` | Native Focus V2 (`scene=2`, `handle_focus_msg_separately @ 0x0C52436D`, `lvx_notification_remove_message @ 0x0CA9ABBD`); host-tested, Mirage/hardware re-check pending |
| Control Center Quick Tiles (`quick_tile`) | `LUMINKIT_BACKEND_NATIVE` | Native Band 10 Pro Control Center injection (`s_cc_root @ 0x2010FE50`, `s_edit_mode @ 0x2010FE6C`), mounts 2-column `156x128` (`r=36`) grid preserving stock 9-tile Edit Mode invariant, supports toggle ON/OFF, long-press page entry, and single-click page entry (`FW_ACTIVITY_NAVIGATE`) |
| QuickApp Bridge (`@app-module/luminkit`) | `LUMINKIT_BACKEND_STUB` | `p67` `.043` Canopus Supervisor exposes `CANOPUS_SVC_QUICKAPP` (ADR-CAN-014); exact ferry `FeatureDescription` binding is next |

## Recovered Firmware Anchors (Pinned AP SHA-256 `51930767...`)

- `s_widget_root` (`0x201100E0`) & `s_widget_list` (`0x201100DC`): native Widget Deck `336x437` vertical flex-column list; LuminKit appends a clickable deck container whose child 0 uses allowlisted `FW_LVX_CONTENT_CREATE` (`0x5c`-byte object >= `0x4c`, `+0x48` bit 0 cleared) so stock scroll/pause `app_widget_view_set_active` (`0x0CA9CA44`) stays in-bounds without non-allowlisted flash addresses.
- `page_main_create`: `0x0C504C20`, `page_main_destroy`: `0x0C504360`, Edit Mode handler: `0x0C504774` (`0x0C504896: cmp r0, #9` enforces stock 9-tile count across `active_grid_cont + hidden_grid_cont`)
- `s_cc_root` SRAM slot: `0x2010FE50` (`lv_obj_t *`, vertical flex-column `xwin` root; also stored at `[0x2010FE70 + 0x00]`)
- `s_edit_mode` SRAM flag: `0x2010FE6C` (`uint8_t`, `1` while Edit Mode is active; LuminKit hides its `s_lk_grid` child automatically while `1`)
- LVGL & Activity entry points: sourced exclusively from Canopus target pack `canopus_target_config.h` (`FW_LVX_LABEL_CREATE`, `FW_LVX_LABEL_SET_TEXT`, `FW_LVX_OBJECT_SET_SIZE`, `FW_LVX_OBJECT_ALIGN`, `FW_LVX_OBJECT_ADD_FLAG`, `FW_LVX_OBJECT_CLEAR_FLAG`, `FW_LVX_OBJECT_DELETE`, `FW_LV_OBJECT_SET_LOCAL_STYLE_PROP`, `FW_LVX_EVENT_ADD`, `FW_LVX_EVENT_GET_CODE`, `FW_LVX_EVENT_GET_USER_DATA`, `FW_LVX_STYLE_APPLY`, `FW_STYLE_MISANS_MEDIUM_24`, `FW_LVX_IMAGE_CREATE`, `FW_LVX_IMAGE_SET_SRC`, `FW_UI_UPDATE_LAYOUT`, `FW_LV_TIMER_CREATE`, `FW_LV_TIMER_DEL`, `FW_ACTIVITY_NAVIGATE`).

## Build & Verify

```sh
CANOPUS_ROOT=/Volumes/Yulimfish/Projects/Canopus sh scripts/build.sh xiaomi-band-10-pro-3.101.043 --with-demo
```

## Mirage Emulator Verification Record (Emulator-Level Evidence Only)

- **Firmware Imported**: `miwear.watch.p67tc_v3.101.043_full_a4ce8564` (external drive library `/Volumes/Yulimfish/tmp/luminkit-mirage-library`)
- **Commands**:
  - `python3 -u scripts/test-mirage.py 043`
  - `python3 -u scripts/test-mirage.py 043 --reverse-order`
  - `python3 -u scripts/test-mirage.py 043 --tile-walk`
  - `python3 -u scripts/test-mirage.py 043 --widget-walk`
- **Result**: **PASS**
  - Forward (`mode=discover`): `PASS 8/8 mode=discover target=xiaomi-band-10-pro-3.101.043 gen=1`
  - Reverse (`mode=ready`): `WAITING_FOR_LUMINKIT` -> `PASS 8/8 mode=ready target=xiaomi-band-10-pro-3.101.043 gen=1`
  - **Control Center Quick Tile Walk (`--tile-walk`)**: Verified native 2-column rendering of `LK OFF / Hold:Page` (`demo_toggle`) and `LK Page / Tap:Open` (`demo_page`) in Band 10 Pro Control Center (`156x128`, `r=36`), single-click toggle `OFF ([34,34,34]) -> ON ([39,122,247] blue, LK ON / Active) -> OFF`, long-press page entry (`TILE_LONG_PRESS key=demo_toggle state=1 open_rc=0`, Flashlight opened `[255,255,255]`), single-click action page entry (`TILE_ACTION_CLICK key=demo_page open_rc=0`, Flashlight opened `[255,255,255]`), and stock Edit Mode enter/exit safety (`s_lk_grid` hides cleanly in Edit Mode and restores active state `[39,122,247]` on scroll-down after exit). Re-verified in Wave 2 (`/Volumes/Yulimfish/tmp/luminkit-emu/wave2-043-tile/run.json`).
  - **Widget Deck Walk (`--widget-walk`)**: Verified native `LK Metric` (`Tap:Refresh` / `42`), `LK Card` (`Tap:Open` / `Ready`), and **ABI 1.3 custom canvas `demo_custom`** (`Custom` / `60%` / rounded green bar / `+20%` & `Open` buttons) in `s_widget_list`, including single-tap live metric refresh (`42 -> 43`), long-press & `LK Card` navigation, **`+20%` live node patch (`WIDGET_ACTION key=demo_custom code=10 val=80 rc=0`, visual `80%` & bar expansion)**, and **`Open` button navigation (`WIDGET_ACTION key=demo_custom code=11 open_rc=0`, white Flashlight page)**. Evidence: `/Volumes/Yulimfish/tmp/luminkit-emu/wave2b-043-r3/run.json`.
- **Boundary**: Emulator-level evidence only; interactive `p67` Canopus Manager UI touch walk (non-headless Supervisor) and physical device verification remain pending (`NOT_PROBED`).
