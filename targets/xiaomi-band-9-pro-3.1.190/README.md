# Xiaomi Band 9 Pro — `xiaomi-band-9-pro-3.1.190`

- **Device**: Xiaomi Band 9 Pro (`336x480`)
- **Canopus Target ID**: `xiaomi-band-9-pro-3.1.190`
- **Pinned AP SHA-256**: `3e264bc267431ec71843cc7c2e4acd928b9280ea39ee1cd888636adcebabf82f`
- **Mirage Status**: Verified on real Mirage emulator (`miwear.watch.n67cn_v3.1.190_full_77174e6a`, `--protocol 0x0800`: `PASS 8/8`, `LIVE_ISLAND id=1 sched=ok`, `LIVE_NOTIFY`, `LIVE_FOCUS_STAY`, zero standalone launcher icon, and automatic LVGL v9 `36876 B` -> LVGL v8 `36868 B` header `0580010c` conversion)
- **Physical Hardware Status**: `NOT_PROBED`

## Capability Readiness

| Domain | Backend State | Notes |
|---|---|---|
| Notifications (`notification`) | `LUMINKIT_BACKEND_BASELINE` | Delegated to Canopus `ctx->notify` |
| Super Island / Focus (`super_island`) | `LUMINKIT_BACKEND_NATIVE` | Generic Focus V2 card (`scene=0`, `analyze_notify_data @ 0x0C5008C1`, `lvx_notification_insert_message @ 0x0C4F1F29`, `lvx_notification_remove_message_list @ 0x0C4ED955`, `heap_free @ 0x0C0F0791` on `msg[7..8]` only, LVGL v8 4B icon header conversion) |
| Widgets (`widget`) | `LUMINKIT_BACKEND_UNSUPPORTED` | Fail-closed |
| Quick Tiles (`quick_tile`) | `LUMINKIT_BACKEND_UNSUPPORTED` | Fail-closed |
| QuickApp Native Feature (`@app-module/luminkit`) | `LUMINKIT_BACKEND_UNSUPPORTED` | QuickApps use the JSON mailbox fallback in `sdk/quickapp/luminkit-sdk.js` |
