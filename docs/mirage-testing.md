# Mirage Emulator Testing Guide (`docs/mirage-testing.md`)

All target verification for LuminKit runs on the real **Mirage** emulator (`/Volumes/Yulimfish/Mirage`).

> **Hard Local Environment Rule**: All Mirage libraries, firmware downloads, build artifacts, and run outputs MUST reside on the external drive (`/Volumes/Yulimfish/...`). Never use `~/Library/Application Support/Mirage` or `/tmp`.

---

## 1. Prerequisites (External Drive)

1. **Mirage (`miragectl` + `qemu-system-arm` + `AstroBoxBridge`)**:
   - `miragectl`: `/Volumes/Yulimfish/Mirage/Packages/MirageKit/.build/debug/miragectl`
   - `qemu-system-arm`: `/Volumes/Yulimfish/Mirage/External/qemu-miwear/build/qemu-system-arm` (QEMU 11.1.2 with `p67` and `q66` boards)
   - AstroBox smoke bridge (`MAB_SMOKE`): `/Volumes/Yulimfish/tmp/luminkit-bridge/target/smoke` (built with `InstallKind::Canopus` against `AstroBox-NG`)
2. **Canopus CLI**:
   ```sh
   cd /Volumes/Yulimfish/Projects/Canopus
   CARGO_TARGET_DIR=/Volumes/Yulimfish/Projects/Canopus/target cargo build -p canopus-cli
   ```
3. **Facetory Lua Watchface Packager (`FACETORY_PACKAGER`, required for `q66` Band 11)**:
   - `/Volumes/Yulimfish/tmp/facetory/rust/target/debug/examples/package_lua_watchface`

---

## 2. Downloading & Importing Required Firmwares (External Drive)

Use a dedicated Mirage library on the external drive:

```sh
export MIRAGE_LIBRARY=/Volumes/Yulimfish/tmp/luminkit-mirage-library
export MIRAGECTL=/Volumes/Yulimfish/Mirage/Packages/MirageKit/.build/debug/miragectl
mkdir -p "$MIRAGE_LIBRARY/Downloads"
```

Download the exact full OTA packages from `AstralSightStudios/MiWearFirmwareArchives` (either via `miragectl firmware download` with a GitHub token, or `gh release download` + `miragectl firmware import`):

```sh
# p67 (Xiaomi Band 10 Pro 3.101.043)
gh release download firmware-miwear.watch.p67tc-v3.101.043-feeb89d7 \
  -R AstralSightStudios/MiWearFirmwareArchives \
  -p "miwear.watch.p67tc_v3.101.043_full_a4ce8564.bin" \
  -D "$MIRAGE_LIBRARY/Downloads"

# q66 (Xiaomi Band 11 NFC/CN/TC 4.100.211)
gh release download firmware-miwear.watch.q66nfc-v4.100.211-4ef26795 \
  -R AstralSightStudios/MiWearFirmwareArchives \
  -p "miwear.watch.q66nfc_v4.100.211_full_ccb3eabf.bin" \
  -D "$MIRAGE_LIBRARY/Downloads"

# q66ys (Xiaomi Band 11 4.100.230)
gh release download firmware-miwear.watch.q66ys-v4.100.230-2cf807df \
  -R AstralSightStudios/MiWearFirmwareArchives \
  -p "miwear.watch.q66ys_v4.100.230_full_8935222e.bin" \
  -D "$MIRAGE_LIBRARY/Downloads"

for f in "$MIRAGE_LIBRARY"/Downloads/*.bin; do
  MIRAGE_LIBRARY="$MIRAGE_LIBRARY" "$MIRAGECTL" firmware import "$f"
done
MIRAGE_LIBRARY="$MIRAGE_LIBRARY" "$MIRAGECTL" firmware list
```

---

## 3. Running End-to-End Mirage Verification

First build and verify both `luminkit` and `luminkit_demo` packages:

```sh
CANOPUS_ROOT=/Volumes/Yulimfish/Projects/Canopus sh scripts/package.sh --with-demo
```

Then run real Mirage verification per target:

```sh
# p67 (Xiaomi Band 10 Pro 3.101.043) — forward & reverse activation order
python3 -u scripts/test-mirage.py 043
python3 -u scripts/test-mirage.py 043 --reverse-order

# q66 (Xiaomi Band 11 4.100.211)
python3 -u scripts/test-mirage.py 211 --reverse-order

# q66ys (Xiaomi Band 11 4.100.230) — including Canopus Manager UI walk & screenshots
python3 -u scripts/test-mirage.py 230 --ui-walk
```

Each run creates a fresh isolated Mirage device, boots the exact firmware, loads Canopus Supervisor, installs and activates **both** `luminkit` and `luminkit_demo`, verifies inter-module bus discovery (or async `luminkit/ready` in `--reverse-order`) + capability query + `luminkit/cmd` + 4-domain contracts + owner bulk cleanup via `demo_probe.txt` (`PASS 8/8 mode=<discover|ready> target=<target_id>`), optionally walks Canopus Manager -> `luminkit` -> "LuminKit Settings" with `--ui-walk`, tears down the temporary device, and writes structured evidence to `/Volumes/Yulimfish/tmp/luminkit-emu/<target>-<timestamp>/run.json`.

---

## 4. Evidence Boundary

Mirage verification proves ELF loading, Supervisor registration, inter-module `ctx->bus` discovery, ABI dispatch, and filesystem/KV interactions on emulated firmware images. It is **emulator-level evidence only** (`NOT_PROBED` on physical hardware until verified on a real band).
