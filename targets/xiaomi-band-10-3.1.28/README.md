# Xiaomi Band 10 — `xiaomi-band-10-3.1.28`

- **Device**: Xiaomi Band 10 (`212x520`)
- **Canopus Target ID**: `xiaomi-band-10-3.1.28`
- **Pinned AP SHA-256**: `fb726472416e99ba11d1c20ce8f0d4f0831a6e9a673d63bb5918e2c3921d8845`
- **Mirage / Hardware Status**: `NOT_PROBED`

## Capability Readiness

| Domain | Backend State | Notes |
|---|---|---|
| Notifications (`notification`) | `LUMINKIT_BACKEND_BASELINE` | Delegated to Canopus `ctx->notify` |
| Super Island / Focus (`super_island`) | `LUMINKIT_BACKEND_UNSUPPORTED` | No verified Focus V2 hook on `3.1.28` (fail-closed) |
| Widgets (`widget`) | `LUMINKIT_BACKEND_UNSUPPORTED` | Fail-closed |
| Quick Tiles (`quick_tile`) | `LUMINKIT_BACKEND_UNSUPPORTED` | Fail-closed |
| QuickApp Native Feature (`@app-module/luminkit`) | `LUMINKIT_BACKEND_UNSUPPORTED` | QuickApps use the JSON mailbox fallback in `sdk/quickapp/luminkit-sdk.js` |
