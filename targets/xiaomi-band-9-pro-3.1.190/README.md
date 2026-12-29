# Xiaomi Band 9 Pro — `xiaomi-band-9-pro-3.1.190`

- **Device**: Xiaomi Band 9 Pro (`336x480`)
- **Canopus Target ID**: `xiaomi-band-9-pro-3.1.190`
- **Pinned AP SHA-256**: `3e264bc267431ec71843cc7c2e4acd928b9280ea39ee1cd888636adcebabf82f`
- **Mirage / Hardware Status**: `NOT_PROBED` (host unit tested + target ELF built/verified only)

## Capability Readiness

| Domain | Backend State | Notes |
|---|---|---|
| Notifications (`notification`) | `LUMINKIT_BACKEND_BASELINE` | Delegated to Canopus `ctx->notify` |
| Super Island / Focus (`super_island`) | `LUMINKIT_BACKEND_NATIVE` | Generic Focus V2 card (`scene=0`, `analyze_notify_data @ 0x0C5008C1`, `lvx_notification_insert_message @ 0x0C4F1F29`, `lvx_notification_remove_message_list @ 0x0C4ED955`, `heap_free @ 0x0C0F0791` on `msg[7..8]` only, LVGL v8 4B icon header conversion) |
| Widgets (`widget`) | `LUMINKIT_BACKEND_UNSUPPORTED` | Fail-closed |
| Quick Tiles (`quick_tile`) | `LUMINKIT_BACKEND_UNSUPPORTED` | Fail-closed |
| QuickApp Native Feature (`@app-module/luminkit`) | `LUMINKIT_BACKEND_UNSUPPORTED` | QuickApps use the JSON mailbox fallback in `sdk/quickapp/luminkit-sdk.js` |
