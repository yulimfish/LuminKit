# Xiaomi Band 10 Pro (`p67`) — `xiaomi-band-10-pro-3.101.043`

## Target Metadata

- **Device**: Xiaomi Band 10 Pro (`p67`)
- **Canopus Target ID**: `xiaomi-band-10-pro-3.101.043`
- **Firmware Version**: `3.101.043` (`CONBINE_LTALM078_T3.101.043_08041658`)
- **Pinned AP SHA-256**: `519307675665e4866d722a8119a98589c397b614ac3294cb87bfc86de45756ec`
- **Loader Model**: Stock NuttX modlib + CMR1 registration (`canopus_identity_guard()` enforced before descriptor publication)
- **Physical Device Status**: `NOT_PROBED`

## Capability Readiness

| Domain | Backend State | Notes |
|---|---|---|
| Module Bus Discovery (`luminkit/discover`, `ready`, `cmd`) | `READY` | Verified on Mirage with `luminkit_demo` |
| Manager Config UI (`ctx->ui->set_entry`, no launcher app) | `READY` | Registered via `ctx->ui->set_entry`, persisted via `ctx->kv` (`flags = 0`) |
| Widgets (`widget`) | `LUMINKIT_BACKEND_STUB` | Slot registry & ABI ready; firmware hook pending (`LUMINKIT_ERR_NOT_IMPLEMENTED`) |
| Notifications (`notification`) | `LUMINKIT_BACKEND_BASELINE` | Delegated to Canopus `ctx->notify` (`FW_NOTIFICATION_INSERT`); rich cancel stubbed |
| Super Island (`super_island`) | `LUMINKIT_BACKEND_STUB` | Slot registry & ABI ready; firmware hook pending (`LUMINKIT_ERR_NOT_IMPLEMENTED`) |
| Control Center Quick Tiles (`quick_tile`) | `LUMINKIT_BACKEND_STUB` | Slot registry & ABI ready; firmware hook pending (`LUMINKIT_ERR_NOT_IMPLEMENTED`) |
| QuickApp Bridge (`@app-module/luminkit`) | `LUMINKIT_BACKEND_STUB` | `p67` `.043` Canopus Supervisor exposes `CANOPUS_SVC_QUICKAPP` (ADR-CAN-014); exact ferry `FeatureDescription` binding is next |

## Build & Verify

```sh
CANOPUS_ROOT=/Volumes/Yulimfish/Projects/Canopus sh scripts/build.sh xiaomi-band-10-pro-3.101.043 --with-demo
```

## Mirage Emulator Verification Record (Emulator-Level Evidence Only)

- **Firmware Imported**: `miwear.watch.p67tc_v3.101.043_full_a4ce8564` (external drive library `/Volumes/Yulimfish/tmp/luminkit-mirage-library`)
- **Command**: `python3 -u scripts/test-mirage.py 043`
- **Result**: **PASS**
  - `slot0`: `luminkit` -> `state:13` (`BOOT_RESIDENT`), `class:1`, `flags:0`, `act_err:0`
  - `slot1`: `luminkit_demo` -> `state:9` (`ACTIVE`), `class:0`, `flags:0`, `act_err:0`
  - `demo_probe.txt`: `PASS 6/6 target=xiaomi-band-10-pro-3.101.043 gen=1`
- **Boundary**: Headless Supervisor smoke verified ELF loading, CMR1 registration, reboot restore, inter-module `ctx->bus` discovery, capability introspection, fail-closed stubbing, and 4-domain dry-run lifecycles. Full Manager UI touch walk and physical device verification remain pending.
