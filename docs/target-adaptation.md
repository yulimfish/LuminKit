# Target Adaptation & Injection Implementation Guide (`docs/target-adaptation.md`)

## 1. Current Supported Targets

LuminKit targets the latest Canopus-supported firmware builds for `p67` and `q66`:

| Device Family | Canopus Target ID | Firmware Build | Pinned AP SHA-256 (prefix) | Loader Model |
|---|---|---|---|---|
| `p67` (Xiaomi Band 10 Pro) | `xiaomi-band-10-pro-3.101.043` | `CONBINE_LTALM078_T3.101.043_08041658` | `519307675665…` | Stock NuttX modlib + CMR1 |
| `q66` (Xiaomi Band 11 CN/NFC/TC) | `xiaomi-band-11-4.100.211` | `user-4.100.211-cn-202611301900` | `88b17bc5b6f7…` | Canopus staged custom ELF32 |
| `q66` (Xiaomi Band 11 q66ys) | `xiaomi-band-11-4.100.230` | `user-4.100.230-cn-202612072300` | `44388c5afac1…` | Canopus staged custom ELF32 |

---

## 2. How to Add a New Firmware Target

1. **Verify Canopus target pack exists** under `$CANOPUS_ROOT/targets/<target_id>/` with `target.toml` and `generated/`.
2. **Create `targets/<target_id>/adapter.c` and `targets/<target_id>/README.md`**:
   - Pin exact `target_id` and `firmware_sha256` from `$CANOPUS_ROOT/targets/<target_id>/target.toml`.
   - Declare honest `luminkit_backend_state` values for all 5 domains (`widget`, `notify`, `island`, `tile`, `quickapp`).
   - Wire `luminkit_target_baseline_notify_dispatch` for baseline notifications and `luminkit_stub_*` for any unimplemented domain.
3. **Register target macro**:
   - Add `<target_id>` to `TARGET_FLAGS` in `scripts/canopus-cc.py`.
   - Add `#elif defined(LUMINKIT_TARGET_...)` branch in `src/target_adapter.c`.
   - Add `<target_id>` to `[targets].include` in `Canopus.toml` and `demo/luminkit_demo/Canopus.toml`.
   - Pin `<target_id>: <firmware_sha256>` in `scripts/build.sh`.
4. **Verify**:
   - Run `sh scripts/package.sh --with-demo` (host tests + `-Werror` cross-compile + `canopus verify` + `canopus package verify`).
   - Download the exact OTA firmware into the external-drive Mirage library and run `scripts/test-mirage.py`.
   - Update `targets/<target_id>/README.md` and `HANDOFF.md`.

---

## 3. Implementing Real Firmware Injection Backends

When implementing actual firmware injection for one of the four domains (`widget`, `notification`, `super_island`, `quick_tile`) or the QuickApp Feature bridge:

1. **Follow the evidence ladder** (see `Agent.md`):
   - Extract `vela_ap.bin` on the external drive, verify its SHA-256 matches the pinned target pack, and document every recovered firmware symbol/offset in `targets/<target_id>/README.md`.
   - Ensure every firmware call address is either provided by the Canopus target pack (`canopus_target_config.h` / `canopus_band11_addresses.h`) or explicitly vetted and allowed by Canopus's ELF verifier (`canopus verify`).
2. **Replace only the target ops for the implemented domain** in `targets/<target_id>/adapter.c`:
   - Widget: `widget_attach`, `widget_refresh`, `widget_detach` -> promote `widget_backend` to `LUMINKIT_BACKEND_NATIVE`.
   - Notification (rich/cancel): `notify_dispatch`, `notify_revoke` -> promote `notify_backend` to `LUMINKIT_BACKEND_NATIVE`.
   - Super Island: `island_attach`, `island_refresh`, `island_detach` -> promote `island_backend` to `LUMINKIT_BACKEND_NATIVE`.
   - Quick Tile: `tile_attach`, `tile_refresh`, `tile_state_sync`, `tile_detach` -> promote `tile_backend` to `LUMINKIT_BACKEND_NATIVE`.
   - QuickApp Bridge: `quickapp_bind` (registering the exact ferry `FeatureDescription` via `ctx->quickapp->register_feature`) -> promote `quickapp_backend` to `LUMINKIT_BACKEND_NATIVE`.
3. **Never break rollback guarantees**: if a firmware hook fails partway through, clean up any partially allocated firmware objects and return a negative `LUMINKIT_ERR_*` code so `src/core.c` does not commit the slot.
4. **Verify on Mirage before merging**: extend `demo/luminkit_demo` (and `demo/quickapp-demo`) to exercise the real non-dry-run path and verify visually (via `miragectl screenshot`) and programmatically in Mirage.
