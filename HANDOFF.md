# LuminKit Collaboration Handoff Ledger (`HANDOFF.md`)

> Read [`Agent.md`](Agent.md) before starting work. Every collaborator / agent MUST update this file at the end of a session.

---

## Latest Handoff Entry (Band 11 4.100.211 Focus V2 `scene=1`, `updatable=0`/`has_*` Layout & 64-bit `stock_timespec_t`)

- **Date**: 2027-01-01 (Author: Sha-ma / Antigravity)
- **Changes** (ABI remains `1.5`, zero embedded icons, zero business logic):
  1. **Binary-Exact 12B `focus_text` & Explicit `has_*` Presence Booleans (`include/luminkit_focus_backend.h`, `src/focus_backend.c`)**:
     - Refined `struct luminkit_focus_text` from `16B` to the exact `12B` layout and exposed all `has_basic_*` / `has_hint_*` presence flags in `struct luminkit_pb_focus_v2` (unchanged total sizes `0xC4` / `0x160`, enforced via `_Static_assert`).
  2. **Band 11 (`q66` / `xiaomi-band-11-4.100.211`) `scene=1` Adaptive Taxi Layout (`targets/xiaomi-band-11-4.100.211/adapter.c`, `src/focus_backend.c`)**:
     - Switched `s_q66_211_focus_cfg.scene` from `2u` to `1u` (`is_focus_resident @ 0x0C55B77A == 1`, `draw_focus_v2_item @ 0x0C562670`, `draw_focus_v2_taxi_detail @ 0x0C90FBE8`), eliminating left-edge clipping and ~260px empty white-card padding on the `212×520` display.
     - Added `scene == 1u` formatting branch combining `hint_value`/`hint_label` with `" · "` into `basic_sub_title` (caller accent or default `#3773FF`), toggling `has_basic_sub_title` / `has_basic_content` only when non-blank, clearing `has_hint_info` and all unused `has_*` flags, and keeping all text pointers in writable stack buffers. Preserved `p67` (`scene=2`) `put_opt_text_field(..., 0)` NULL optional pointers and `o66`/`n67` (`scene=0`) writable `blank_*` buffers.
  3. **Focus V2 `updatable=0` on Fresh `attach` for `MODE_SINGLE_HANDLE` (`src/focus_backend.c`)**:
     - Extended the `has_updatable = 0, updatable = 0` fresh-attach rule from `V8_9P` to `LUMINKIT_FOCUS_MODE_SINGLE_HANDLE` (`Band 11 4.100.211`: `is_focus_message_update @ 0x0C55CE34` -> `notifications_message_reminder_start @ 0x0C55D6AA`). Keeps `updatable = 1` on `refresh` and retains `CANOPUS_HAPTIC_ALERT` for `MODE_SINGLE_HANDLE`.
  4. **64-bit `stock_timespec_t` & Sanity Window (`include/luminkit_focus_backend.h`, `src/focus_backend.c`)**:
     - Enlarged `luminkit_focus_read_wall_sec()` buffer to an 8-byte-aligned 16-byte `{ int64_t tv_sec; int32_t tv_nsec; int32_t _pad; }` matching firmware `stock_timespec_t` (`clock_gettime @ 0x0C34D58D`), and added `LUMINKIT_FOCUS_CLOCK_MIN_SEC` (`788918400`, `1995-01-01`) .. `LUMINKIT_FOCUS_CLOCK_MAX_SEC` (`4102444800`, `2100-01-01`) bounds checking (64-bit comparisons only, no `__aeabi_uldivmod`).
  5. **Tests & Docs (`tests/host/test_luminkit.c`, `targets/xiaomi-band-11-4.100.211/README.md`, `README.md`)**:
     - Updated `tf_clock` to 16B `int64_t tv_sec` with `1995..2100` bounds assertions, updated Mode A `scene=2` `attach`/`refresh` `updatable` checks, and added Mode A `scene=1` Band 11 tests (combined subtitle, custom accent & default `#3773FF`, blank-content suppression, `refresh` `updatable=1`).
- **Verification**:
  - Host C test suite (`LLVM clang --target=x86_64-w64-windows-gnu --sysroot=..\mingw64 -fuse-ld=lld`, `-std=c11 -O1 -g -Wall -Wextra -Werror -DLUMINKIT_HOST_TEST=1`, `_canopus_upstream` headers): `CLANG EXIT=0`, `PASS: all LuminKit host tests passed`, `RUN EXIT=0`.
  - ARMv8-M freestanding cross-compile (`LLVM clang`, `thumbv8m.main-none-eabi`, `-mcpu=cortex-m33 -mfpu=none -mfloat-abi=soft -ffreestanding -std=c11 -O2 -Wall -Wextra -Werror -fno-function-sections -fno-data-sections`) for `focus_backend.c`, `ipc_mailbox.c`, `target_adapter.c`, `core.c`, `module.c` across `xiaomi-band-11-4.100.211`, `xiaomi-band-11-4.100.230`, `xiaomi-band-10-pro-3.101.043`, `xiaomi-band-10-3.1.33`, `xiaomi-band-9-pro-3.1.190`: `PASS` (0 warnings, 0 errors; `llvm-nm -u` confirmed zero undefined libc / `__aeabi_*` symbols in Band 11 `focus_backend.o` and `target_adapter.o`).
  - Mirage emulator re-run for `scene=1` / `updatable=0`: `PENDING` (Windows workstation without Mirage/external drive).
  - Physical Band 11 hardware: `NOT_PROBED` for LuminKit module binary (underlying `4.100.211` `vela_ap.bin` findings validated via disassembly & Unicorn ARMv8-M).
- **Next Steps**:
  1. Re-run `scripts/package.sh --with-demo` and `scripts/test-mirage.py 211` / `043` / `190` on macOS workstation and visually inspect the new `scene=1` Focus V2 white card & detail view on `q66 211`.
  2. Probe physical Band 11 `4.100.211` for Focus V2 popup, resident capsule, and `clock_gettime` wall-clock timestamps.

---

## Previous Handoff Entry (Band 9 Pro 3.1.190 Normal Notification `48×48` LVGL v8 Icon Auto-Downscale)

- **Date**: 2026-12-31 (Author: Sha-ma / Antigravity)
- **Changes** (ABI remains `1.5`, zero embedded icons, zero business logic):
  1. **LVGL v8 `48×48` Normal Notification Icon Staging & Downscaling (`include/luminkit_focus_backend.h`, `src/focus_backend.c`)**:
     - Added freestanding streaming 2×2 box-filter downscaler (`s_downscale_row0[384]`, `s_downscale_row1[384]`, `s_downscale_out[192]`, zero malloc, zero 64-bit division) reusing `luminkit_focus_encode_lvgl_v8_hdr(v8hdr, 48u, 48u)` (volatile byte writes, `0x0600C005` LE).
     - Added `luminkit_focus_stage_notify_icon_v8()`: downscales full `96×96` LVGL v9 (`36,876` B) / v8 (`36,868` B) icons to `48×48` LVGL v8 `cf=5` (`9,220` B, matching Band 9 Pro `3.1.190` `notifications.res` standard icon size), header-transcodes non-`96×96` LVGL v9 icons (e.g. `48×48` `9,228` B → `9,220` B), and passes through already-`48×48` LVGL v8 or unknown formats unchanged. Stages to `<data_path>/nicon_<safe_owner>.bin` (or `/data/app/notifications/small/<safe_owner>.bin` fallback) with `mtime`-aware cache reuse.
     - Updated `copy_icon_file()` / `luminkit_focus_stage_icon()` so when `is_lvgl_v8 != 0` and `small_icon_path` is omitted, a full `96×96` `icon_path` stays `96×96` (`36,868` B) for `icon/` and auto-downscales to `48×48` (`9,220` B) for `small/` (preserving small synthetic stub tests).
  2. **Band 9 Pro Adapter Wiring (`targets/xiaomi-band-9-pro-3.1.190/adapter.c`)**:
     - `b9p_190_notify_dispatch()` now passes `req->icon_path` through `luminkit_focus_stage_notify_icon_v8()` before calling `ctx->notify->post_with_icon()`, keeping existing `post_with_icon -> post` and `miwear_vibrator_run @ 0x0C45DC69` fallbacks intact.
  3. **Tests & Docs (`tests/host/test_luminkit.c`, `targets/xiaomi-band-9-pro-3.1.190/README.md`, `docs/quickapp-api.md`)**:
     - Added `test_b9p_notify_icon_v8()` verifying `48×48` v8 header encoding, full `96×96` v9→`48×48` v8 & v8→`48×48` v8 2×2 box averaging, `48×48` v9→v8 header-only transcode, `48×48` v8 passthrough, and `luminkit_focus_stage_icon()` split sizes (`36,868` B big / `9,220` B small).
- **Verification**:
  - Host C unit tests (`LLVM clang`, `-std=c11 -O1 -g -Wall -Wextra -Werror`, `_canopus_upstream` headers, including `widget_draw.c` and `test_b9p_notify_icon_v8`): `PASS: all LuminKit host tests passed` (exit 0).
  - 6-target `canopus package --build` & `canopus package verify` (`CANOPUS_WERROR=1` against `_canopus_upstream`): all 6 ELFs `summary: PASS` (`19 sections, 0 undefined, 1 ctors, 0 dtors`); `package OK: luminkit v0.1.0 (6 artifact(s))`; `dist/luminkit-0.1.0.canopus` = `462,848` B (`452.00 KiB`, `< 1 MB`). Band 9 Pro `3.1.190` ELF SHA-256: `f96a55047ab16c9f4395c386f144d580c89598292190c6021795b40f21316946` (`123,898` resident B).
  - Mirage emulator re-run: `PENDING`.
  - Physical Band 9 Pro hardware: `NOT_PROBED`.

---

## Previous Handoff Entry (Band 9 Pro 3.1.190 Focus V2, Notify Fallback & Mailbox Fixes)

- **Date**: 2026-12-30 (Author: Sha-ma / Antigravity)
- **Changes** (ABI remains `1.5`, zero business logic / zero embedded icons):
  1. **Focus V2 Writable Stack Buffers & `updatable=0` on Attach (`src/focus_backend.c`)**:
     - Copied `app_name`, `title`, `subtitle`, `ticker`, `hint_label`, `hint_value`, and all `" "` placeholder slots into writable stack buffers before calling firmware Focus V2 entry points, preventing `.rodata` write faults from Band 9 Pro `3.1.190` `title_string_deal` (`0x0C2AA6F4`, unconditional in-place `'\0'` write-back). Preserved `master`'s `put_opt_text_field(..., 0)` NULL optional pointers for `LUMINKIT_FOCUS_MODE_SINGLE_HANDLE` (`p67` / `q66`).
     - On `LUMINKIT_FOCUS_MODE_ANALYZE_INSERT_V8_9P` fresh `attach` (`allow_vibrate != 0`), cleared `has_updatable=0, updatable=0` so `is_focus_message_update` (`0x0C2AF7A4`) / `run_custom_vibration` (`0x0C2AF80C`) trigger full popup, screen wake, and stock vibration; skipped duplicate `ctx->haptics->vibrate_preset` call on `V8_9P` to avoid double-vibration. `refresh` keeps `updatable=1`.
  2. **Notification Fallback & Band 9 Pro Stock Vibrator Fallback (`src/target_adapter.c`, `targets/xiaomi-band-9-pro-3.1.190/adapter.c`)**:
     - `luminkit_target_baseline_notify_dispatch()` now falls back from `ctx->notify->post_with_icon` to `ctx->notify->post` when `post_with_icon` returns `< 0`.
     - Added `b9p_190_notify_dispatch()` with `post_with_icon -> post` fallback and `b9p_190_vibrate_alert()` falling back from `CANOPUS_HAPTIC_ALERT` to `miwear_vibrator_run` (`"c45dc69"` parsed via `luminkit_focus_parse_hex`, 12B `{9, 0, 0}`, `EVID-VIB-9190-001`, `STATIC_RECOVERED`) when `CANOPUS_NOTIFY_HAPTIC_SKIPPED` or falling back to `post`.
  3. **QuickApp JSON Mailbox Direct Discovery & `mtime==0` FNV-1a (`src/ipc_mailbox.c`)**:
     - Added `last_hash` to `struct ipc_mailbox_slot` (decoupled from `last_seq`), added `"/data/quickapp/cache"` to `k_quickapp_roots`, probed both `<root>/<pkg>/luminkit_ipc_req.json` (Band 9 Pro `0x0C3D70F0..0x0C3D71D2`) and `<root>/<pkg>/files/luminkit_ipc_req.json`, and enabled FNV-1a content-hash change detection whenever `st.size == 0 || st.mtime == 0`.
  4. **Tests & Docs (`tests/host/test_luminkit.c`, `targets/xiaomi-band-9-pro-3.1.190/README.md`, `docs/quickapp-api.md`)**:
     - Added `post_with_icon -> post` fallback test, `tf_analyze_write_nul` writable-buffer check on all 10 `basic_*`/`hint_*` fields, Mode A/B/C `has_updatable`/`updatable` assertions, `luminkit_focus_parse_hex("c45dc69")` assertion, and Band 9 Pro direct sandbox discovery + `mtime==0` same-length FNV-1a update test.
- **Verification**:
  - Host C test suite (`LLVM clang --target=x86_64-w64-windows-gnu --sysroot=..\mingw64 -fuse-ld=lld`, `-std=c11 -O1 -g -Wall -Wextra -Werror -DLUMINKIT_HOST_TEST=1`, `_canopus_upstream` headers): `PASS: all LuminKit host tests passed` (exit 0). Note: MSYS2 `mingw64\bin\as.exe` fails on this workstation with `STATUS_DLL_NOT_FOUND` (`-1073741515`), so host compilation used LLVM `clang` + `lld` against `mingw64` sysroot.
  - ARMv8-M freestanding cross-compile (`LLVM clang`, `thumbv8m.main-none-eabi`, `-mcpu=cortex-m33 -mfpu=none -mfloat-abi=soft -ffreestanding -O2 -Wall -Wextra -Werror -fno-function-sections -fno-data-sections`) for `focus_backend.c`, `ipc_mailbox.c`, `target_adapter.c`, `core.c`, `module.c` across `xiaomi-band-9-pro-3.1.190`, `xiaomi-band-10-pro-3.101.043`, `xiaomi-band-11-4.100.211`, `xiaomi-band-10-3.1.33`: `PASS` (0 warnings, 0 errors; `llvm-nm -u` confirmed zero undefined libc / `__aeabi_*` symbols; `llvm-objdump -s` confirmed no raw `0x0C45DC69` literal pool entry in `target_adapter.o`).
  - Mirage emulator re-run for these new changes: `PENDING` (Windows workstation without Mirage/external drive).
  - Physical Band 9 Pro hardware: `NOT_PROBED` for LuminKit module binary (`EVID-VIB-9190-001` is `STATIC_RECOVERED`).
- **Next Steps**:
  1. Re-run `scripts/package.sh --with-demo` and `scripts/test-mirage.py` on macOS workstation for `xiaomi-band-9-pro-3.1.190`, `p67 043`, `q66 211`, and `o66 33`.
  2. Probe physical Band 9 Pro `3.1.190` for Focus V2 popup/wake/vibration, normal notify fallback vibration, and direct mailbox IPC round-trip.

---

## Previous Handoff Entry (o66 Focus V2 Overflow Fix + q66 211 Manager UI Centering + Refreshed Docs Screenshots)

- **Date**: 2026-12-30 (Visual Polish Verified on Real Mirage Emulators `o66 133` & `q66 211`)
- **Changes**:
  1. **Band 10 (`o66` / `xiaomi-band-10-3.1.33`) Focus V2 Left-Edge Clipping Fix**:
     - `targets/xiaomi-band-10-3.1.33/adapter.c`: switched `s_b10_33_focus_cfg.scene` from `2u` to `0u` (single-column template) because `draw_focus_v2_item` (`scene == 2`) lays out `hint_content`/`hint_title` at `x_ofs = -92` with `width = 184`, clipping `STATUS` / `ACTIVE` off the left edge of the `212×520` card.
     - Verified on real Mirage `133` (`verify_all_features.py 133`, `PASS 8/8`, `LIVE_NOTIFY id=9 rc=0`, `LIVE_FOCUS_STAY id=10 rc=0`); high-res inspection of `03-notif-center-top.png` confirms zero clipping (`[icon] LuminKit / LuminKit Focus / ACTIVE`).
  2. **Band 11 (`q66` / `xiaomi-band-11-4.100.211`) Manager Configuration Page Centering**:
     - `include/luminkit_manager_ui.h` & `src/manager_ui.c`: added `luminkit_manager_ui_is_open()` and `luminkit_manager_ui_render_gen()` state/generation accessors (also cleared in `luminkit_manager_ui_unregister()`).
     - `targets/xiaomi-band-11-4.100.211/adapter.c`: added `q66_211_module_ui_root()` (`FW_APP_LOOKUP(0x00CA)` -> `page_registry` -> `CANOPUS_TARGET_PAGE_MODULE_UI` -> `root_object`) and `q66_211_center_manager_ui_tick()` inside `q66_211_focus_center_tick()`. Walks the Manager UI subtree when open to center leaf section headings (`运行状态`) and `status_row` `lvx_list_item` children (`trailing @ +0x54 == NULL`, setting `FW_LV_OBJECT_WIDTH(secondary, w)` + `Q66_TEXT_ALIGN_CENTER` on `primary`/`secondary`), leaving `switch_row`/`action_row` untouched.
     - Verified on real Mirage `211` (`verify_all_features.py 211`, `PASS 8/8`, `LIVE_FOCUS_STAY id=15 rc=0`); high-res inspection and pixel center check of `10-manager-settings.png` and `01-e2e-done.png` confirm `运行状态`, `当前目标/q66`, `接口版本/1.5`, `模块总线/就绪`, `快应用桥接/当前固件不支持`, and Focus V2 full-screen text are all horizontally centered.
  3. **Refreshed README / Report Screenshots**:
     - Updated `docs/images/o66-n67-features.png`, `docs/images/q66-211-features.png`, and `docs/images/p67-features.png` (showing `09-manager-detail.png` on `p67` panel 2 instead of the Disable prompt).
  4. **Verification**:
     - `CANOPUS_ROOT=/Volumes/Yulimfish/Projects/Canopus sh scripts/test-host.sh` PASS (`ASan/UBSan`).
     - `CANOPUS_ROOT=/Volumes/Yulimfish/Projects/Canopus sh scripts/package.sh --with-demo` PASS (all 12 ELFs link cleanly with 0 undefined symbols; `dist/luminkit-0.1.0.canopus` `461312 B`, `demo/luminkit_demo/dist/luminkit_demo-0.1.0.canopus` `457216 B`).

---

## Previous Handoff Entry (Focus V2 Full-Screen Centering + p67 Edit Mode + Localized Docs & README Showcase)

- **Date**: 2026-12-30 (UX Polish Verified on Real Mirage Emulators `p67 043` & `q66 211`)
- **Changes**:
  1. **Focus V2 Full-Screen Notification Centering (`p67 3.101.043` & `q66 4.100.211`)**:
     - `include/luminkit_focus_backend.h` & `src/focus_backend.c`: added `luminkit_focus_owns_uid()` / `luminkit_focus_sequence()`, and set unused optional sub-fields (`basic_sub_title`, `basic_sub_content`, `basic_special_title`, `hint_sub_*`, `hint_special_title`) to NULL for `LUMINKIT_FOCUS_MODE_SINGLE_HANDLE` so `p67` no longer renders a stray trailing `" | "`.
     - `targets/xiaomi-band-10-pro-3.101.043/adapter.c`: 2-slot Focus centering watcher covering reminder popup (`0x20110F38`, `0x20110F88`) and Notification Center detail (`0x20110F30`, `0x20110F4C`).
     - `targets/xiaomi-band-11-4.100.211/adapter.c` (+ `Q66_EXTRA_UI_TICK()` hook in `targets/common/q66_quick_tile.inc`): disassembly + runtime telemetry proved capsule-tap detail page `0x00140004` places its actual LVGL container root at `*(void **)(node + 4)` inside activity linked lists `0x2009616C` / `0x2008833C` (not `disp->act_scr`), and single-msg reminders skip `0x200C6310` so `0x200C62F8` is needed with `q66_211_tree_sig()` child-tree hash change detection. Fixed to walk `0x200C62F8`, `0x200C6310`, `0x200C6570`, and `q66_211_page_root(0x00140004)` whenever owned by a tracked LuminKit island UID (`luminkit_focus_owns_uid`), applying `TEXT_ALIGN_CENTER` + `FW_UI_UPDATE_LAYOUT` across all child labels (including multi-line `basic_content`).
  2. **Native Control Center Placement & Edit Mode Integration on `p67` (`3.101.043`)**:
     - `targets/xiaomi-band-10-pro-3.101.043/adapter.c`: mounted LuminKit Quick Tiles directly into `active_grid_cont` (`0x2010FE5C`, alongside stock tiles directly above the `编辑` button) and `inactive_grid_cont` (`0x2010FE88`, below `divider_line` `0x2010FE8C`) with stock `/resource/app/control_center/icon/{delete,add}.bin` badges and bottom labels in Edit Mode, KV persistence (`lk_p67_th_<tile_key>`), and safe `edit_btn` (`0x2010FE84`) `SHORT_CLICKED`/`RELEASED` temporary parking into a hidden `park_obj` so stock's `cmp r0, #9` layout-save invariant stays intact.
  3. **Localized Docs, Embedded Screenshots & Usage Guide**:
     - Translated all guides in `docs/` (`module-api.md`, `quickapp-api.md`, `target-adaptation.md`, `architecture.md`, `mirage-testing.md`) into Simplified Chinese and aligned them with ABI v1.5 and all 6 pinned targets.
     - Copied verified Mirage contact sheets into `docs/images/` (`p67-features.png`, `q66-211-features.png`, `p67-all-25-widgets.png`, `q66-all-23-widgets.png`, `o66-n67-features.png`) and updated `README.md` with **实机模拟器效果展示** and **使用指南（开发者接入导航）**.
  4. **Host Tests & Mirage Verification**:
     - `tests/host/test_luminkit.c`: `sh scripts/test-host.sh` PASS (`ASan/UBSan`).
     - `sh scripts/package.sh --with-demo`: all 12 ELFs pass `canopus verify` (`0 undefined`); `dist/luminkit-0.1.0.canopus` (`457728 B`), `demo/luminkit_demo/dist/luminkit_demo-0.1.0.canopus` (`457216 B`).
     - Mirage `full-verify-{043,211}` PASS: high-res visual inspection of `full-verify-043/shots/01-e2e-done.png` and `full-verify-211/shots/01-e2e-done.png` confirms every line (including multi-line `ABI 1.5 / Super / Island` on `q66 211`) is horizontally centered and free of stray `" | "`.
     - Mirage `scripts/test-mirage.py 043 --tile-walk` PASS (`/Volumes/Yulimfish/tmp/luminkit-emu/p67-tile-edit-043/run.json`): visually confirmed tiles flush beside stock gamepad above `编辑`, toggle OFF/ON, long-press/action page navigation, Edit Mode red `-` badges, moving removed tile below divider with green `+` badge, hidden state after `完成`, and full restoration above `编辑`.

---

## Previous Entry (All 6 Targets Mirage Visual Verification Audit)

- **Date**: 2026-12-30 (All 6 Targets Real Mirage Full-Feature Audit + Visual Report)
- **Milestone**:
  1. Provisioned all remaining official firmwares onto external Mirage library (`/Volumes/Yulimfish/tmp/luminkit-mirage-library`: `p67tc 3.101.043`, `q66nfc 4.100.211`, `q66ys 4.100.230`, `o66cn 3.1.33`, `o66tc 3.1.28`, `n67cn 3.1.190` — unpacked `ZZ~`, SHA-256 matched 100%) and ran full production installer + `luminkit_demo` end-to-end visual verification (`full-verify-{043,211,230,133,128,190}`):
     - **`p67 3.101.043`**: Launcher zero-standalone-app, Canopus Manager `LuminKit` settings (`1.5`), live non-dry-run normal notification + 3-zone Focus V2 card & top pill coexistence (`PASS 8/8`, `LIVE_ISLAND`, `LIVE_TILES`, `LIVE_WIDGETS`, `LIVE_NOTIFY`, `LIVE_FOCUS_STAY`).
     - **`q66nfc 4.100.211`**: Manager `LuminKit` settings (`1.5`), live Focus V2 full-screen modal + top watchface pill (`PASS 8/8`, `LIVE_ISLAND`, `LIVE_TILES`, `LIVE_WIDGETS`, `LIVE_NOTIFY`, `LIVE_FOCUS_STAY`).
     - **`q66ys 4.100.230`**: Live normal notification (`LIVE_NOTIFY id=14 rc=0`) + real device nand QuickApp mailbox ACK (`{"v":1,"appId":"com.verify.quickapp","seq":1,"ok":false,"code":-39,"id":0}` fail-closed `UNSUPPORTED` on `island.publish`).
     - **`o66cn 3.1.33` (Band 10)**: First Mirage run (`PASS 8/8`, `LIVE_ISLAND id=1 sched=ok`, `LIVE_NOTIFY`, `LIVE_FOCUS_STAY`), visually confirming live normal notification + Mode B `scene=2` 3-zone Focus V2 card coexistence.
     - **`o66tc 3.1.28` (Band 10)**: First Mirage run (`PASS 8/8`, `LIVE_NOTIFY id=9 rc=0`), visually confirming live normal notification and fail-closed `UNSUPPORTED` on Focus/Widget/QuickTile.
     - **`n67cn 3.1.190` (Band 9 Pro, LVGL v8)**: First Mirage run using `--protocol 0x0800` for installer/e2e watchface packaging (`PASS 8/8`, `LIVE_ISLAND id=1 sched=ok`, `LIVE_NOTIFY`, `LIVE_FOCUS_STAY`), visually confirming Mode C (`scene=0`) Focus V2 + normal notification coexistence, launcher zero-app-icon, and automatic LVGL v9 `36876 B` -> v8 `36868 B` icon conversion (`0580010c` at `/app/notifications/icon/luminkit_demo.bin`).
  2. Added test/runtime improvements:
     - `demo/luminkit_demo/src/luminkit_demo.c`: gated `/data/canopus/m.luminkit_demo/notify_focus.mode` (`'N'`/`'F'`/`'B'`) + `/data/files/lk_demo_icon.bin` for automated live Notify/Focus verification (no-op when absent).
     - `src/ipc_mailbox.c`: added immediate initial poll in `luminkit_ipc_mailbox_start` and zero-size-stat `ipc_fnv1a32` read fallback for targets lacking `CANOPUS_SUP_NUTTX_STAT`/`LSEEK`.
- **Open Audit Gaps & Investigation Items**:
  - `notify_cancel` remains `STUB` (`LUMINKIT_ERR_NOT_IMPLEMENTED`); `p67` native `ADR-CAN-014` `FeatureDescription` binary table binding remains `STUB`; JSON Mailbox IPC exposes 9 ops (`caps`/`notify.*`/`island.*`/`sched.*`) and does not yet expose `widget.*`/`quickTile.*`; investigate why `op="caps"` did not emit `luminkit_ipc_ack.json` within the 10s snapshot window on `043`/`211`/`133`/`128`/`190` while `op="island.publish"` succeeded on `230`; Band 10/9 Pro `widget` & `quick_tile` remain `UNSUPPORTED`; physical hardware remains `NOT_PROBED` across all 6 targets.

---

## Previous Entry (ABI 1.5 Integration — Merged `origin/feat/notification-focus-sdk` into `master`)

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
