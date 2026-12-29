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
| Widgets (`widget`) | `LUMINKIT_BACKEND_STUB` | Slot registry & ABI ready; firmware hook pending (`LUMINKIT_ERR_NOT_IMPLEMENTED`) |
| Notifications (`notification`) | `LUMINKIT_BACKEND_BASELINE` | Delegated to Canopus `ctx->notify` (`FW_NOTIFICATION_INSERT`); rich cancel stubbed |
| Super Island (`super_island`) | `LUMINKIT_BACKEND_STUB` | Slot registry & ABI ready; firmware hook pending (`LUMINKIT_ERR_NOT_IMPLEMENTED`) |
| Control Center Quick Tiles (`quick_tile`) | `LUMINKIT_BACKEND_STUB` | Slot registry & ABI ready; firmware hook pending (`LUMINKIT_ERR_NOT_IMPLEMENTED`) |
| QuickApp Bridge (`@app-module/luminkit`) | `LUMINKIT_BACKEND_UNSUPPORTED` | Upstream Canopus ADR-CAN-014 (`CANOPUS_SVC_QUICKAPP`) is not yet implemented for Band 11 (`q66`) |

## Build & Verify

```sh
CANOPUS_ROOT=/Volumes/Yulimfish/Projects/Canopus sh scripts/build.sh xiaomi-band-11-4.100.211 --with-demo
```

## Mirage Emulator Verification Record (Emulator-Level Evidence Only)

- **Firmware Imported**: `miwear.watch.q66nfc_v4.100.211_full_ccb3eabf` (external drive library `/Volumes/Yulimfish/tmp/luminkit-mirage-library`)
- **Command**: `python3 -u scripts/test-mirage.py 211`
- **Result**: **PASS**
  - `bootstrap-result.txt`: `target=xiaomi-band-11-4.100.211`, `result=0`, `exec_ok=true`
  - Delivered `luminkit-0.1.0.canopus` and `luminkit_demo-0.1.0.canopus` over real AstroBox encrypted CPC2 Layer 2 (`install kind=canopus`)
  - `slot0`: `luminkit` -> `state:13` (`BOOT_RESIDENT`), `class:1`, `ver:1`, `err:0`
  - `slot1`: `luminkit_demo` -> `state:9` (`ACTIVE`), `class:0`, `ver:1`, `err:0`
  - `demo_probe.txt`: `PASS 6/6 target=xiaomi-band-11-4.100.211 gen=1`
- **Boundary**: Verified Band 11 production installer bootstrap, encrypted CPC2 L2 package delivery, custom ELF32 loading within section budget, activation, inter-module `ctx->bus` discovery, capability query, fail-closed stubbing, and 4-domain dry-run lifecycles. Full Manager UI touch walk and physical device verification remain pending.
