# Xiaomi Band 9 Pro — `xiaomi-band-9-pro-3.1.190`

- **Device**: Xiaomi Band 9 Pro (`336x480`)
- **Canopus Target ID**: `xiaomi-band-9-pro-3.1.190`
- **Pinned AP SHA-256**: `3e264bc267431ec71843cc7c2e4acd928b9280ea39ee1cd888636adcebabf82f`
- **Mirage Status**: Verified on real Mirage emulator prior to 2026-12-30 Focus/notify/mailbox fixes (`miwear.watch.n67cn_v3.1.190_full_77174e6a`, `--protocol 0x0800`: `PASS 8/8`, `LIVE_ISLAND id=1 sched=ok`, `LIVE_NOTIFY`, `LIVE_FOCUS_STAY`, zero standalone launcher icon, and automatic LVGL v9 `36876 B` -> LVGL v8 `36868 B` header `0580010c` conversion). Mirage re-run pending for writable stack buffers, `updatable=0` attach, `miwear_vibrator_run` fallback, and direct mailbox discovery / `mtime==0` FNV-1a fixes.
- **Physical Hardware Status**: `NOT_PROBED` (underlying `3.1.190` firmware findings verified via disassembly / Unicorn / `EVID-VIB-9190-001`)

## Capability Readiness

| Domain | Backend State | Notes |
|---|---|---|
| Notifications (`notification`) | `LUMINKIT_BACKEND_BASELINE` | `b9p_190_notify_dispatch`: stages `req->icon_path` via `luminkit_focus_stage_notify_icon_v8()` (`notifications.res` standard icon size is `48×48` LVGL v8 `cf=5`, `9,220` B; auto-downscales full `96×96` v9/v8 icons via 2×2 box filter, header-transcodes `48×48` v9→v8, and passes through already-`48×48` v8 icons unchanged), calls `ctx->notify->post_with_icon`, falls back to `ctx->notify->post` on error, and falls back from `CANOPUS_HAPTIC_ALERT` to `miwear_vibrator_run @ 0x0C45DC69` (12B `{9, 0, 0}`, `EVID-VIB-9190-001`, `STATIC_RECOVERED`, parsed via `luminkit_focus_parse_hex`) when `CANOPUS_NOTIFY_HAPTIC_SKIPPED` or falling back to `post` |
| Super Island / Focus (`super_island`) | `LUMINKIT_BACKEND_NATIVE` | Generic Focus V2 card (`scene=0`, `analyze_notify_data @ 0x0C5008C1`, `lvx_notification_insert_message @ 0x0C4F1F29`, `lvx_notification_remove_message_list @ 0x0C4ED955`, `heap_free @ 0x0C0F0791` on `msg[7..8]` only, LVGL v8 4B icon header conversion; when `small_icon_path` is omitted and `icon_path` is a full `96×96` icon, `/data/app/notifications/small/<owner>.bin` is auto-downscaled to `48×48` `9,220` B while the large icon remains `96×96` `36,868` B). All Focus V2 text fields use writable stack buffers (`title_string_deal @ 0x0C2AA6F4` writes `'\0'` in place). Fresh `attach` clears `has_updatable=0, updatable=0` (`is_focus_message_update @ 0x0C2AF7A4`, `run_custom_vibration @ 0x0C2AF80C`) to trigger popup/wake/stock vibration without double-vibrating; `refresh` sets `updatable=1`. |
| Widgets (`widget`) | `LUMINKIT_BACKEND_UNSUPPORTED` | Fail-closed |
| Quick Tiles (`quick_tile`) | `LUMINKIT_BACKEND_UNSUPPORTED` | Fail-closed |
| QuickApp Native Feature (`@app-module/luminkit`) | `LUMINKIT_BACKEND_UNSUPPORTED` | QuickApps use the JSON mailbox fallback in `sdk/quickapp/luminkit-sdk.js`; discovery includes direct `/data/quickapp/{files,cache}/<pkg>/luminkit_ipc_req.json` (`0x0C3D70F0..0x0C3D71D2`) and uses FNV-1a content fingerprinting when `st.mtime == 0` |
