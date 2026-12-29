# Xiaomi Band 11 (`q66` CN / NFC / TC) — `xiaomi-band-11-4.100.211`

## Target Metadata

- **Device**: Xiaomi Band 11 (`q66` standard / CN / NFC / TC)
- **Canopus Target ID**: `xiaomi-band-11-4.100.211`
- **Firmware Version**: `4.100.211` (`user-4.100.211-cn-202611301900`)
- **Pinned AP SHA-256**: `88b17bc5b6f7942985b59421ff0521ca37d14d51b388f0d8ad1ec2932e61126b`
- **Loader Model**: Canopus staged custom ELF32 loader (`CANOPUS_SUP_CUSTOM_LOADER = 1`, section-merged via `canopus_supervisor_sections.ld`)
- **Physical Device Status**: `NOT_PROBED`

## Capability Readiness

| Domain | Backend State | Notes |
|---|---|---|
| Module Bus Discovery (`luminkit/discover`, `ready`, `cmd`) | `READY` | Verified on Mirage with `luminkit_demo` over encrypted CPC2 L2 install |
| Manager Config UI (`ctx->ui->set_entry`, no launcher app) | `READY` | Registered via `ctx->ui->set_entry`, persisted via `ctx->kv` (`flags = 0`) |
| Widgets (`widget`) | `LUMINKIT_BACKEND_NATIVE` | Native Band 11 Home Tileview widget page (`s_home_tileview @ 0x200C61A4`, `deck_width = 196px`) inserted at `pages[1]` (1 swipe left from Watchface), supporting template cards (`COMPACT`/`MEDIUM`/`LARGE`) and **ABI 1.3 free-form declarative canvases** (`COLUMN`/`ROW`/`GRID`/`ABSOLUTE`, `BOX`/`LABEL`/`IMAGE`/`BAR`/`BUTTON`, per-node actions, live `luminkit_widget_patch_nodes()`) |
| Notifications (`notification`) | `LUMINKIT_BACKEND_BASELINE` | Delegated to Canopus `ctx->notify` (`FW_NOTIFICATION_INSERT`); rich cancel stubbed |
| Super Island (`super_island`) | `LUMINKIT_BACKEND_NATIVE` | Native Focus V2 (`scene=2`, `handle_focus_msg_separately @ 0x0C5594C5`, `lvx_notification_remove_message @ 0x0C8FBC61`, OS 4 `+0x140` zeroed); host-tested, Mirage/hardware re-check pending |
| Control Center Quick Tiles (`quick_tile`) | `LUMINKIT_BACKEND_NATIVE` | Native Band 11 Control Center injection (`s_ctrl_ctx @ 0x200C5C2C` -> `tile_btns[0] + 0x54` -> `parent + 0x04`), supports toggle ON/OFF, long-press page entry, and single-click page entry (`FW_ACTIVITY_NAVIGATE`) |
| QuickApp Bridge (`@app-module/luminkit`) | `LUMINKIT_BACKEND_UNSUPPORTED` | Upstream Canopus ADR-CAN-014 (`CANOPUS_SVC_QUICKAPP`) is not yet implemented for Band 11 (`q66`) |

## Recovered Firmware Anchors (Pinned AP SHA-256 `88b17bc5...`)

- `s_home_tileview` SRAM slot: `0x200C61A4` (`lvx_tileview_t *`: `+0x64 active_idx`, `+0x68 pages`, `+0x70 page_count`, `+0x78 view_cnt`, `+0x8d flags`)
- `control_center_create`: `0x0C54EE7C` (Thumb)
- `s_ctrl_ctx` SRAM slot: `0x200C5C2C` (`struct ctrl_ctx *`, `0x88` bytes)
  - `+0x54`: `lv_obj_t *tile_btns[0]` (`100x100` circular quick tile)
  - `*(void **)(tile_btns[0] + 0x04)`: `lv_obj_t *tiles_cont` (`212px` flex-column container)
- LVGL & Activity entry points: sourced exclusively from Canopus target pack `canopus_band11_addresses.h` (`FW_LV_OBJECT_CREATE`, `FW_LV_OBJECT_REMOVE_STYLES`, `FW_LV_OBJECT_SET_SIZE`, `FW_LV_ALIGN_TO`, `FW_LV_OBJECT_ADD_FLAG`, `FW_LV_OBJECT_CLEAR_FLAG`, `FW_LV_OBJECT_DELETE`, `FW_UI_STYLE_SET`, `FW_LV_EVENT_ADD`, `FW_LV_LABEL_CREATE`, `FW_LV_LABEL_SET_TEXT`, `FW_LV_LABEL_LONG_MODE`, `FW_LVX_STYLE_APPLY`, `FW_STYLE_MISANS_MEDIUM_24`, `FW_LV_IMAGE_CREATE`, `FW_LV_IMAGE_SET_SRC`, `FW_UI_UPDATE_LAYOUT`, `FW_ACTIVITY_NAVIGATE`).

## Build & Verify

```sh
CANOPUS_ROOT=/Volumes/Yulimfish/Projects/Canopus sh scripts/build.sh xiaomi-band-11-4.100.211 --with-demo
```

## Mirage Emulator Verification Record (Emulator-Level Evidence Only)

- **Firmware Imported**: `miwear.watch.q66nfc_v4.100.211_full_ccb3eabf` (external drive library `/Volumes/Yulimfish/tmp/luminkit-mirage-library`)
- **Commands**:
  - `python3 -u scripts/test-mirage.py 211 --reverse-order`
  - `python3 -u scripts/test-mirage.py 211 --tile-walk`
  - `python3 -u scripts/test-mirage.py 211 --widget-walk`
- **Result**: **PASS**
  - `bootstrap-result.txt`: `target=xiaomi-band-11-4.100.211`, `result=0`, `exec_ok=true`
  - Delivered `luminkit-0.1.0.canopus` and `luminkit_demo-0.1.0.canopus` over real AstroBox encrypted CPC2 Layer 2 (`install kind=canopus`)
  - Reverse-order run: `WAITING_FOR_LUMINKIT` -> `PASS 8/8 mode=ready target=xiaomi-band-11-4.100.211 gen=1`
  - **Control Center Quick Tile Walk (`--tile-walk`)**: Verified native rendering of `LK OFF` (`demo_toggle`) and `LK Page` (`demo_page`) directly below stock `设置` in Band 11 Control Center, single-click toggle `OFF -> ON (#277AF7 blue, centered ON badge) -> OFF`, long-press page entry (`TILE_LONG_PRESS key=demo_toggle state=1 open_rc=0`, Flashlight page opened), and single-click action page entry (`TILE_ACTION_CLICK key=demo_page open_rc=0`, Flashlight page opened). Evidence: `/Volumes/Yulimfish/tmp/luminkit-emu/wave1-211-final/run.json`.
  - **Widget Page Walk (`--widget-walk`)**: Swiped left from Watchface to injected `LuminKit` Widget Page (`pages[1]`), verified `LK Metric`, `LK Card`, and **ABI 1.3 custom canvas `demo_custom`** (`Custom` / `60%` / bar / `+20%` & `Open` buttons), single-tap live metric refresh (`42 -> 43`), long-press & `LK Card` Flashlight launches, **`+20%` live node patch (`WIDGET_ACTION key=demo_custom code=10 val=80 rc=0`, visual `80%` & bar expansion)**, **`Open` button Flashlight launch (`WIDGET_ACTION key=demo_custom code=11 open_rc=0`)**, and Control Center remaining intact (`widget-08-cc-intact.png`). Evidence: `/Volumes/Yulimfish/tmp/luminkit-emu/wave2b-211-r4/run.json`.
- **Boundary**: Emulator-level evidence only; physical device verification remains `NOT_PROBED`.
