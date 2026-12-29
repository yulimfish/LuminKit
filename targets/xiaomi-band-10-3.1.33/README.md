# Xiaomi Band 10 — `xiaomi-band-10-3.1.33`

- **Device**: Xiaomi Band 10 (`212x520`)
- **Canopus Target ID**: `xiaomi-band-10-3.1.33`
- **Pinned AP SHA-256**: `f8d5e314c6297e43d24078c5dc1f3b7205612d9a49f8d29d2ec45a2f959b9df7`
- **Mirage Status**: Verified on real Mirage emulator (`miwear.watch.o66cn_v3.1.33_full_1426746f`: `PASS 8/8`, `LIVE_ISLAND id=1 sched=ok`, `LIVE_NOTIFY`, `LIVE_FOCUS_STAY` with live normal notification + Focus V2 3-zone card coexistence)
- **Physical Hardware Status**: `NOT_PROBED`

## Capability Readiness

| Domain | Backend State | Notes |
|---|---|---|
| Notifications (`notification`) | `LUMINKIT_BACKEND_BASELINE` | Delegated to Canopus `ctx->notify` |
| Super Island / Focus (`super_island`) | `LUMINKIT_BACKEND_NATIVE` | Combined Focus V2 path (`memset(88B) -> analyze_notify_data @ 0x0C53F029 -> lvx_notification_insert_message @ 0x0C52F1B9`, void `lvx_notification_remove_message @ 0x0C52A779`, `scene=2`) |
| Widgets (`widget`) | `LUMINKIT_BACKEND_UNSUPPORTED` | Fail-closed |
| Quick Tiles (`quick_tile`) | `LUMINKIT_BACKEND_UNSUPPORTED` | Fail-closed |
| QuickApp Native Feature (`@app-module/luminkit`) | `LUMINKIT_BACKEND_UNSUPPORTED` | QuickApps use the JSON mailbox fallback in `sdk/quickapp/luminkit-sdk.js` |
