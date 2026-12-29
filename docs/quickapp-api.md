# QuickApp Feature API Specification (`docs/quickapp-api.md`)

LuminKit exposes its capabilities to Vela QuickApps as a native QuickApp Feature imported via:

```javascript
const luminkit = $app_require$('@app-module/luminkit');
```

## 1. Transport Mechanism & Target Readiness

- **Primary mechanism**: Canopus **ADR-CAN-014 (`CANOPUS_SVC_QUICKAPP`, `ctx->quickapp->register_feature`)**.
  - On **`p67` (`xiaomi-band-10-pro-3.101.043`)**: Canopus Supervisor implements `CANOPUS_SVC_QUICKAPP`. LuminKit's `.043` adapter actively detects this service (`svc_present = 1`). Binding the exact ferry `FeatureDescription` binary table for `@app-module/luminkit` is tracked as the next milestone in [`HANDOFF.md`](../HANDOFF.md).
  - On **`q66` (`xiaomi-band-11-4.100.211` / `4.100.230`)**: Upstream Canopus ADR-CAN-014 is not yet implemented for Band 11. LuminKit's `q66` adapters report `LUMINKIT_BACKEND_UNSUPPORTED` honestly until `CANOPUS_SVC_QUICKAPP` (or an audited q66 Feature dispatcher) is available.
- **Lifecycle constraint**: Per ADR-CAN-014, QuickApps started *before* LuminKit registers its Feature do not see it; LuminKit uses `resident-after-activation` so it activates at boot before user QuickApps launch.
- **Owner ID isolation**: When invoked from a QuickApp, the Feature bridge automatically populates `owner_id` from the calling QuickApp's package name (never trusting an arbitrary spoofing string from JS).

---

## 2. JavaScript API Schema (v1.0)

### 2.1 Capability Introspection

```javascript
const caps = luminkit.getCapabilities();
/*
{
  abiMajor: 1,
  abiMinor: 0,
  targetId: "xiaomi-band-10-pro-3.101.043",
  deviceFamily: "p67",
  backends: {
    widget: "stub" | "baseline" | "native" | "unsupported",
    notification: "stub" | "baseline" | "native" | "unsupported",
    superIsland: "stub" | "baseline" | "native" | "unsupported",
    quickTile: "stub" | "baseline" | "native" | "unsupported"
  },
  gates: {
    widget: true,
    notification: true,
    superIsland: true,
    quickTile: true
  }
}
*/
```

### 2.2 Widgets (`luminkit.widget`)

```javascript
luminkit.widget.register({
  key: 'weather_card',
  title: 'Weather',
  subtitle: '24°C Sunny',
  iconPath: '/data/quickapp/files/com.example.app/icon.bin',
  size: 'medium',          // 'compact' | 'medium' | 'large'
  layout: 'card',          // 'card' | 'metric' | 'list' | 'custom'
  refreshMs: 60000,
  payload: '{"temp":24}',
  success(res) { /* { id: number } */ },
  fail(err, code) {}
});

luminkit.widget.update({
  id: 1,
  title: 'Weather',
  subtitle: '25°C Clear',
  payload: '{"temp":25}',
  success() {},
  fail(err, code) {}
});

luminkit.widget.unregister({ id: 1, success() {}, fail(err, code) {} });
```

### 2.3 Notifications (`luminkit.notification`)

```javascript
luminkit.notification.post({
  tag: 'sync_done',
  title: 'Sync Complete',
  body: '3 items updated',
  iconPath: '/data/quickapp/files/com.example.app/icon.bin',
  priority: 'default',     // 'low' | 'default' | 'high' | 'urgent'
  vibrate: true,
  replaceTag: true,
  success(res) { /* { id: number } */ },
  fail(err, code) {}
});

luminkit.notification.cancel({ id: 1, success() {}, fail(err, code) {} });
luminkit.notification.getQuota({ success(q) {}, fail(err, code) {} });
```

### 2.4 Super Island (`luminkit.superIsland`)

```javascript
luminkit.superIsland.publish({
  key: 'delivery',
  template: 'progress',    // 'pill' | 'progress' | 'timer' | 'media' | 'navigation' | 'custom'
  title: 'Order Arriving',
  subtitle: '200m away',
  shortText: '2m',
  accentColor: 0x22C55E,
  progress: 750,           // 0..1000
  ttlMs: 300000,
  expandable: true,
  success(res) { /* { id: number } */ },
  fail(err, code) {}
});

luminkit.superIsland.update({
  id: 1,
  shortText: '1m',
  progress: 900,
  success() {},
  fail(err, code) {}
});

luminkit.superIsland.dismiss({ id: 1, success() {}, fail(err, code) {} });
```

### 2.5 Control Center Quick Tiles (`luminkit.quickTile`)

```javascript
luminkit.quickTile.register({
  key: 'focus_toggle',
  label: 'Focus',
  subtitle: 'Off',
  kind: 'toggle',          // 'toggle' | 'action' | 'cycle' | 'status'
  initialState: 'inactive',// 'inactive' | 'active' | 'busy' | 'unavailable'
  iconActive: '/data/quickapp/files/com.example.app/on.bin',
  iconInactive: '/data/quickapp/files/com.example.app/off.bin',
  onClick(ev) { /* { id, state } */ },
  success(res) { /* { id: number } */ },
  fail(err, code) {}
});

luminkit.quickTile.setState({ id: 1, state: 'active', success() {}, fail(err, code) {} });
luminkit.quickTile.unregister({ id: 1, success() {}, fail(err, code) {} });
```

---

## 3. Error Code Mapping

Negative C error codes from `luminkit_abi.h` map directly to JS `fail(message, code)`:

| C Code | Numeric | Meaning |
|---|---:|---|
| `LUMINKIT_ERR_ARGUMENT` | `-22` | Invalid or oversized parameter |
| `LUMINKIT_ERR_DISABLED` | `-13` | Capability gate disabled in Canopus Manager |
| `LUMINKIT_ERR_UNSUPPORTED` | `-38` | Target firmware/Supervisor lacks capability |
| `LUMINKIT_ERR_NOT_IMPLEMENTED` | `-39` | Domain injection backend not yet implemented on target |
| `LUMINKIT_ERR_NOMEM` | `-12` | Domain slot table full |
| `LUMINKIT_ERR_EXIST` | `-17` | Duplicate `(owner, key)` |
| `LUMINKIT_ERR_NOTFOUND` | `-2` | Unknown handle ID |
| `LUMINKIT_ERR_STATE` | `-16` | LuminKit inactive or stale generation |
