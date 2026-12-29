# LuminKit QuickApp Demo (`demo/quickapp-demo`)

Minimal Vela QuickApp example demonstrating the universal dual-transport SDK ([`sdk/quickapp/luminkit-sdk.js`](../../sdk/quickapp/luminkit-sdk.js)):

- Automatically uses `@app-module/luminkit` (Canopus ADR-CAN-014) when available.
- Automatically falls back to the fixed single-file JSON mailbox (`internal://files/luminkit_ipc_req.json` + `luminkit_ipc_ack.json`) on firmwares without native QuickApp Feature dispatch (Band 9 Pro, Band 10, Band 11).
- Calls `notification.post()` and `superIsland.publish()` independently with no mutual exclusion or business restrictions.
