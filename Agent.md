# LuminKit Agent & Multi-Collaborator Rules (`Agent.md`)

This repository is collaboratively developed by multiple human engineers and AI coding agents.
Every contributor (human or AI) **MUST** follow the rules below before making changes, running tests, or handing off work.

---

## 1. Core Architectural Identity (Do Not Violate)

- **LuminKit (`luminkit`) is a foundational Canopus ABI 2 capability module** (`kind = "target"`, `lifecycle = "resident-after-activation"`).
- **NO native app registration**:
  - LuminKit MUST NOT register a launcher icon or standalone native application (`descriptor.flags` MUST NOT include `CANOPUS_FLAG_HAS_NATIVE_APP` or `CANOPUS_FLAG_REGISTERS_LAUNCHER_ENTRY`; MUST NOT call `ctx->launcher->register_app`).
  - Configuration and diagnostics live **exclusively** inside Canopus Manager via `ctx->ui->set_entry` / `canopus_ui_set_localized_entry` and `ctx->kv`.
- **Headless provider for modules & QuickApps**:
  - Other Canopus modules call LuminKit via `include/luminkit_abi.h` + `include/luminkit_client.h` (`ctx->bus` synchronous service discovery `luminkit/discover`, lifecycle event `luminkit/ready`, and typed C service table `struct luminkit_service_v1`).
  - QuickApps call LuminKit via the QuickApp Native Feature bridge (`@app-module/luminkit`, built on Canopus ADR-CAN-014 `ctx->quickapp->register_feature` where supported).
  - Because LuminKit has no direct end-user UI, end-to-end debugging uses companion demos (`demo/luminkit_demo/` and `demo/quickapp-demo/`).
- **Four Capability Domains**:
  1. `widget` — Home/system widget registration & updates
  2. `notification` — Standard & extended notification posting/updates/cancellation
  3. `super_island` — Super Island (超级岛) live capsule publishing/updates/dismissal
  4. `quick_tile` — Control Center shortcut button (控制中心快捷按钮) registration & state/action handling

---

## 2. External Drive Only Policy (Hard Local Environment Rule)

On the maintainer's workstation (and any external-drive dev setup):
- **ALL project operations, git clones, Cargo caches/targets, firmware downloads, Mirage libraries, temporary build dirs, and emulator evidence MUST stay on the external drive (`/Volumes/Yulimfish/...`).**
- **NEVER** download firmwares, create Mirage libraries, store large build outputs, or write temp caches onto the internal macOS disk (`~/Library/Application Support/Mirage`, `/tmp`, `~/Downloads`, etc.).
- Recommended external-drive paths:
  - Project repo: `/Volumes/Yulimfish/Projects/LuminKit`
  - Canopus SDK: `/Volumes/Yulimfish/Projects/Canopus`
  - Mirage repo: `/Volumes/Yulimfish/Mirage`
  - Dedicated Mirage test library: `/Volumes/Yulimfish/tmp/luminkit-mirage-library` (set `MIRAGE_LIBRARY=/Volumes/Yulimfish/tmp/luminkit-mirage-library`)
  - Scratch / test evidence: `/Volumes/Yulimfish/tmp/luminkit-emu/`

---

## 3. Real Mirage Emulator Testing Policy

- **All device-level verification MUST run on the actual Mirage simulator** (`/Volumes/Yulimfish/Mirage`), never solely on mocked Python scripts or host-only stubs.
- Host C tests (`scripts/test-host.sh`) verify core logic, slot management, ABI contracts, validation, and memory safety (ASan/UBSan). They are **required**, not sufficient for target adaptation sign-off.
- Real Mirage runs (`scripts/test-mirage.py`) are required to claim **emulator-verified** status for any firmware target (`q66`, `p67`, etc.).
- **Evidence Discipline (aligned with Canopus)**:
  - Evidence ladder: `Hypothesis -> Static Evidence -> ABI Review -> Host Test -> Mirage Emulator Verified -> Physical Device Verified`.
  - Mirage emulator results are **emulator-level evidence only** — NEVER represent Mirage results as physical-device verified (`NOT_PROBED` until tested on real hardware).
  - Never commit firmware binaries (`*.bin` OTA packages, `vela_ap.bin`, `fwbins/`, Mirage device disk images) to Git.
  - Never invent or guess unverified firmware addresses. Stubbed target backends MUST fail closed with `LUMINKIT_ERR_NOT_IMPLEMENTED` or `LUMINKIT_ERR_UNSUPPORTED` rather than faking success or jumping to unverified addresses.

---

## 4. Target & Firmware Pinning Rules

- Each exact firmware target lives under `targets/<target_id>/` with:
  - `adapter.c` — exact firmware identity (`target_id`, pinned `firmware_sha256`, target capability flags, backend ops vtable)
  - `README.md` — firmware provenance, adaptation scope, capability readiness table, and Mirage verification record
- Initial supported targets (latest Canopus-supported `p67` and `q66` firmwares):
  - `xiaomi-band-10-pro-3.101.043` (`p67`)
  - `xiaomi-band-11-4.100.211` (`q66` standard / CN / NFC / TC)
  - `xiaomi-band-11-4.100.230` (`q66ys`)
- `scripts/build.sh` verifies that the Canopus target pack's `target_id` and `firmware_sha256` match LuminKit's pinned target metadata before compiling, and runs `canopus verify` on every output ELF (`0 undefined`).
- Target builds for Band 11 (`q66`) MUST respect the custom loader's section budget (compiled with `-fno-function-sections -fno-data-sections` and linked via Canopus's `canopus_supervisor_sections.ld`).

---

## 5. Multi-Person Collaboration & Mandatory Handoff Protocol

Because multiple collaborators and agents work asynchronously across architecture, reverse engineering, target porting, and Mirage testing:

1. **Read `HANDOFF.md` first** before starting any work session.
2. **Update `HANDOFF.md` before finishing any session / PR / commit series**. Every handoff update MUST record:
   - **Timestamp & Author/Agent**
   - **Completed Changes** (exact files, commits, ABI changes)
   - **Verification Matrix** (exact commands run: host tests, `canopus verify`, `canopus package verify`, Mirage runs with target IDs, firmware IDs, and pass/fail/skipped status)
   - **Current Capability Readiness Table** (exact status of `widget`, `notification`, `super_island`, `quick_tile`, `quickapp_bridge` per target — never overstate)
   - **Known Issues, Blockers & Unverified Areas**
   - **Concrete Next Steps** for the next collaborator (ordered by priority, with exact commands and file pointers)
3. **Never silently change public ABI (`include/luminkit_abi.h`)** without bumping `LUMINKIT_ABI_MINOR` (additive) or `LUMINKIT_ABI_MAJOR` (breaking), updating `docs/module-api.md` and `docs/quickapp-api.md`, and re-verifying `demo/luminkit_demo/`.
4. **Keep diffs focused**: do not refactor unrelated subsystems while porting a target or implementing one injection domain.
5. **Never weaken or skip failing tests** to make CI pass.
