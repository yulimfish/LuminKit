# LuminKit Demo Module (`luminkit_demo`)

Companion Canopus ABI 2 module used to verify and debug `luminkit` end-to-end on Mirage and hardware.

## What It Tests

1. **Order-independent discovery**:
   - Attempts synchronous discovery (`luminkit_client_discover`) on `activate`.
   - Subscribes to `luminkit/ready` and `luminkit/stopping` on `ctx->bus` so it binds automatically even if activated before `luminkit`.
2. **Capability introspection**: calls `luminkit_query_caps()` and checks ABI version and `target_id`.
3. **Fail-closed stub enforcement**: verifies that calling `luminkit_widget_register()` without `DRY_RUN` returns `LUMINKIT_ERR_NOT_IMPLEMENTED` on stubbed targets.
4. **4-domain slot lifecycles (dry-run)**:
   - Widget: `register -> update -> unregister`
   - Notification: `post -> query_quota -> cancel`
   - Super Island: `publish -> update -> dismiss`
   - Quick Tile: `register -> set_state -> unregister`
5. **Diagnostics**:
   - Appends a result line (`PASS 6/6 target=<id> gen=<n>`) to `/data/canopus/m.luminkit_demo/demo_probe.txt`.
   - Publishes a 20-byte `DMK1` status record via `descriptor.query`.

## Build

```sh
sh scripts/build.sh xiaomi-band-10-pro-3.101.043 --with-demo
sh scripts/build.sh xiaomi-band-11-4.100.211 --with-demo
sh scripts/build.sh xiaomi-band-11-4.100.230 --with-demo
```
