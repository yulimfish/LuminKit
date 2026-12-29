#!/usr/bin/env python3
"""Real Mirage emulator end-to-end verification for LuminKit + luminkit_demo.

Supports:
  - 043 (p67, Xiaomi Band 10 Pro 3.101.043): NSH + headless Supervisor + CPC2
  - 211 (q66, Xiaomi Band 11 NFC/CN/TC 4.100.211): AstroBox bridge + Band 11 installer + encrypted CPC2 L2
  - 230 (q66ys, Xiaomi Band 11 4.100.230): AstroBox bridge + Band 11 installer + encrypted CPC2 L2

All Mirage libraries, work directories, and firmware files must stay on the
external drive (never ~/Library/Application Support/Mirage or /tmp).
Emulator runs produce emulator-level evidence only (NOT physical-device proof).
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import time
import uuid
import zlib

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_CANOPUS = Path(os.environ.get("CANOPUS_ROOT", ROOT.parent / "Canopus"))
DEFAULT_MIRAGE = Path(os.environ.get("MIRAGE_ROOT", "/Volumes/Yulimfish/Mirage"))
DEFAULT_LIBRARY = Path(os.environ.get("MIRAGE_LIBRARY", "/Volumes/Yulimfish/tmp/luminkit-mirage-library"))
DEFAULT_WORK_ROOT = Path(os.environ.get("LUMINKIT_EMU_WORK_ROOT", "/Volumes/Yulimfish/tmp/luminkit-emu"))

TARGETS = {
    "043": {
        "target_id": "xiaomi-band-10-pro-3.101.043",
        "firmware": "miwear.watch.p67tc_v3.101.043_full_a4ce8564",
        "family": "p67",
    },
    "211": {
        "target_id": "xiaomi-band-11-4.100.211",
        "firmware": "miwear.watch.q66nfc_v4.100.211_full_ccb3eabf",
        "family": "q66",
    },
    "230": {
        "target_id": "xiaomi-band-11-4.100.230",
        "firmware": "miwear.watch.q66ys_v4.100.230_full_8935222e",
        "family": "q66",
    },
}

E2E_LUMINKIT_LUA = r"""
local control_open
if type(debug) == "table" and type(debug.getupvalue) == "function" then
    local _, original = debug.getupvalue(io.open, 1)
    if type(original) == "function" then control_open = original end
end
local lvgl = require("lvgl")
local root = lvgl.Object(nil, { w = lvgl.HOR_RES(), h = lvgl.VER_RES(), bg_color = 0x07111F, bg_opa = lvgl.OPA(100), border_width = 0 })
local label = lvgl.Label(root, { text = "LuminKit e2e", text_color = 0xFFFFFF, align = { type = lvgl.ALIGN.CENTER, x_ofs = 0, y_ofs = 0 } })

local LOG = "/data/canopus/e2e.log"
local lines = {}
local function log(s) lines[#lines + 1] = s end
local function u32(s, o) return (string.unpack("<I4", s, o + 1)) end
local function s32(v) if v >= 0x80000000 then return v - 0x100000000 end return v end
local request_id = 0

local function exchange(op, payload, reply_size)
    payload = payload or ""
    request_id = request_id + 1
    local request = string.pack("<I4I2I2I2I2I4I4I4I4I4I4", 0x43504332, 36, 1, 2, 0,
        36 + #payload, op, request_id, 0, 0, #payload) .. payload
    local f = (control_open or io.open)("/dev/canopus", "wb")
    if not f then return nil, "open w failed" end
    f:write(request); f:close()
    f = (control_open or io.open)("/dev/canopus", "rb")
    if not f then return nil, "open r failed" end
    local reply = f:read(reply_size); f:close()
    if not reply or #reply < 36 or u32(reply, 0) ~= 0x43504332 then return nil, "bad reply" end
    return reply
end

local function query_module(slot)
    local r = exchange(8, string.pack("<I4", slot), 100)
    if not r or u32(r, 28) ~= 5 or #r ~= 100 then return nil end
    return r
end

local function slot_id_raw(slot)
    local m = query_module(slot)
    if not m then return nil end
    return string.sub(m, 36 + 28 + 1, 36 + 28 + 32)
end

local function trim_nul(s)
    local z = string.find(s, "\0", 1, true)
    return z and string.sub(s, 1, z - 1) or s
end

local function status(tag)
    local d, e = exchange(9, nil, 124)
    if not d then log(tag .. " ERR " .. tostring(e)); return end
    local out = { string.format("err=%d count=%d scan=%08x", s32(u32(d, 36 + 24)), u32(d, 36 + 16), u32(d, 36 + 32)) }
    for slot = 0, 7 do
        local m = query_module(slot)
        if m then
            local name = trim_nul(string.sub(m, 36 + 28 + 1, 36 + 28 + 32))
            out[#out + 1] = string.format("slot%d=%s:state:%d,class:%d,ver:%d,err:%d",
                slot, name, u32(m, 36 + 12), u32(m, 36 + 16), u32(m, 36 + 20), s32(u32(m, 36 + 60)))
        end
    end
    log(tag .. " " .. table.concat(out, " "))
end

local function activate_by_name(target_name)
    for slot = 0, 7 do
        local raw = slot_id_raw(slot)
        if raw and trim_nul(raw) == target_name then
            local r_en = exchange(3, raw, 36)
            log("enable " .. target_name .. " result=" .. (r_en and tostring(u32(r_en, 28)) or "ERR"))
            local r_act = exchange(11, raw, 36)
            log("activate " .. target_name .. " result=" .. (r_act and tostring(u32(r_act, 28)) or "ERR"))
            return true
        end
    end
    log("missing module: " .. target_name)
    return false
end

log("luminkit e2e start")
status("installed")
__ACTIVATE_SEQUENCE__

local f = io.open(LOG, "wb")
if f then f:write(table.concat(lines, "\n") .. "\n"); f:close() end
pcall(function() label:set_text("LuminKit done") end)
"""


def find_bt_port(miragectl, library, device):
    dev_info = run_ctl(miragectl, library, "info", device)
    addr = [l.split()[-1] for l in dev_info.splitlines() if l.startswith("bt addr")][0]
    key = [l.split()[-1] for l in dev_info.splitlines() if l.startswith("bound")][0]
    did = [l.split()[-1] for l in dev_info.splitlines() if l.startswith("id:")][0].split("-")[0].lower()
    for _ in range(30):
        rows = [l for l in run_ctl(miragectl, library, "list").splitlines()
                if (l.lower().startswith(did) or device in l) and "BT :" in l]
        if rows:
            port = rows[0].split("BT :")[1].rstrip(")")
            return addr, key, port
        time.sleep(2)
    raise RuntimeError(f"device {device} never showed a BT port in miragectl list")


def find_exe(env_name, candidates):
    override = os.environ.get(env_name)
    if override:
        return Path(override).expanduser().resolve()
    for p in candidates:
        if Path(p).is_file():
            return Path(p).resolve()
    return Path(candidates[0])


def run_ctl(miragectl, library, *args, check=True, timeout=240):
    env = dict(os.environ, MIRAGE_LIBRARY=str(library))
    res = subprocess.run([str(miragectl), *map(str, args)],
                         capture_output=True, text=True, timeout=timeout, env=env)
    if check and res.returncode != 0:
        raise RuntimeError(f"miragectl {' '.join(map(str, args))}: {res.stderr.strip() or res.stdout.strip()}")
    return res.stdout


def sha256_file(path):
    h = hashlib.sha256()
    with Path(path).open("rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()


def decode_png_rows(path):
    data = Path(path).read_bytes()
    pos, w, h, ct, idat = 8, 0, 0, 0, bytearray()
    while pos < len(data):
        ln = struct.unpack(">I", data[pos:pos + 4])[0]
        ty = data[pos + 4:pos + 8]
        ch = data[pos + 8:pos + 8 + ln]
        pos += 12 + ln
        if ty == b"IHDR":
            w, h, _, ct = struct.unpack(">IIBB", ch[:10])
        elif ty == b"IDAT":
            idat.extend(ch)
    bpp = 4 if ct == 6 else 3
    raw = zlib.decompress(bytes(idat))
    stride = w * bpp
    rows = []
    prev = bytearray(stride)
    for y in range(h):
        f = raw[y * (stride + 1)]
        row = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = row[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if f == 1:
                row[i] = (row[i] + a) & 0xFF
            elif f == 2:
                row[i] = (row[i] + b) & 0xFF
            elif f == 3:
                row[i] = (row[i] + ((a + b) >> 1)) & 0xFF
            elif f == 4:
                pr = a + b - c
                pa, pb, pc = abs(pr - a), abs(pr - b), abs(pr - c)
                row[i] = (row[i] + (a if pa <= pb and pa <= pc else (b if pb <= pc else c))) & 0xFF
        rows.append(row)
        prev = row
    return rows, bpp


def make_preview_png(path, w=212, h=520):
    rows = b"".join(b"\0" + bytes([30, 80, 180]) * w for _ in range(h))
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(rows))
        + chunk(b"IEND", b"")
    )


def stitch_collage_png(grid_paths, out_path, cols, pad=12):
    tiles = []
    max_w = 0
    max_h = 0
    for p in grid_paths:
        rows, bpp = decode_png_rows(p)
        tw = len(rows[0]) // bpp
        th = len(rows)
        tiles.append((tw, th, bpp, rows))
        if tw > max_w:
            max_w = tw
        if th > max_h:
            max_h = th
    if not tiles:
        return
    num_rows = (len(tiles) + cols - 1) // cols
    out_w = cols * max_w + (cols + 1) * pad
    out_h = num_rows * max_h + (num_rows + 1) * pad
    bg = bytes([11, 15, 23])
    canvas = [bytearray(bg * out_w) for _ in range(out_h)]
    for idx, (tw, th, bpp, rows) in enumerate(tiles):
        r_idx = idx // cols
        c_idx = idx % cols
        ox = pad + c_idx * (max_w + pad)
        oy = pad + r_idx * (max_h + pad)
        for y in range(th):
            dst = canvas[oy + y]
            src = rows[y]
            if bpp == 3:
                dst[ox * 3:(ox + tw) * 3] = src
            else:
                for x in range(tw):
                    dst[(ox + x) * 3:(ox + x) * 3 + 3] = src[x * 4:x * 4 + 3]
    raw = b"".join(b"\0" + bytes(r) for r in canvas)
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    out_path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", out_w, out_h, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(raw, level=6))
        + chunk(b"IEND", b"")
    )


def package_face(packager, src_dir, package_id, out_bin):
    make_preview_png(src_dir / "preview.png")
    subprocess.run([
        str(packager), str(src_dir),
        "--name", "Canopus",
        "--package-id", package_id,
        "--width", "212", "--height", "520",
        "-o", str(out_bin),
    ], check=True, capture_output=True)


def run_bridge(bridge_bin, miragectl, library, device, port, key, addr, state_dir, work, *methods):
    proc = subprocess.Popen(
        [str(bridge_bin), str(port), key, str(state_dir), *methods],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
        env=dict(os.environ, MAB_BAND=addr),
    )
    out = None
    if not (Path(state_dir) / "link-keys").exists():
        for delay, pt in [(8, (106, 260))] + [(4, (106, 478))] * 6:
            try:
                out, _ = proc.communicate(timeout=delay)
                break
            except subprocess.TimeoutExpired:
                run_ctl(miragectl, library, "tap", device, pt[0], pt[1], check=False)
    if out is None:
        out, _ = proc.communicate(timeout=300)
    log_path = work / f"bridge-{time.time_ns()}.log"
    log_path.write_text(out, encoding="utf-8")
    if proc.returncode != 0 or '"ok":false' in out:
        raise RuntimeError(f"bridge failed ({log_path}):\n{out[-2500:]}")
    return out


def start_band11_installer(canopus_root, miragectl, library, device, work):
    sys.path.insert(0, str(canopus_root / "scripts/emu"))
    from ui_pages import png_rows

    def classify(path):
        rows, bpp = png_rows(path)
        def rgb(x, y):
            return rows[y][x * bpp:x * bpp + 3]
        if min(rgb(20, 100)) > 60 and min(rgb(20, 237)) > 20 and max(rgb(20, 275)) < 10:
            return "ready"
        if min(rgb(106, 275)) > 8:
            for y in range(80, 400, 3):
                r, _, b = rgb(20, y)
                if b > 150 and b > r + 60:
                    return "log"
        return None

    shot = work / "installer-before.png"
    for attempt in range(4):
        run_ctl(miragectl, library, "screenshot", device, shot)
        page = classify(shot)
        if page == "log":
            return
        if page == "ready":
            run_ctl(miragectl, library, "tap", device, 106, 237)
            return
        if attempt == 0:
            run_ctl(miragectl, library, "tap", device, 106, 260)
        elif attempt < 3:
            run_ctl(miragectl, library, "swipe", device, 5, 260, 202, 260, 300)
        time.sleep(1.5)
    raise RuntimeError(f"Band 11 installer watchface not visible: {shot}")


def test_p67_043(args, miragectl, canopus_root, pkg_main, pkg_demo, work):
    info = TARGETS["043"]
    target_id = info["target_id"]
    firmware = info["firmware"]
    device = f"luminkit-p67-{uuid.uuid4().hex[:8]}"

    # Ensure headless Supervisor for 043 is built
    sup_elf = canopus_root / f"watchfaces/canopus-installer/build/{target_id}/canopus_supervisor.elf"
    driver_lua = canopus_root / "scripts/emu/driver.lua"
    clang = find_exe("CC", ["/opt/homebrew/opt/llvm/bin/clang", "/usr/bin/clang"])
    lld = find_exe("LD", ["/opt/homebrew/bin/ld.lld"])
    subprocess.run(
        ["sh", str(canopus_root / "scripts/build_canopus_supervisor.sh")],
        cwd=canopus_root, check=True, capture_output=True,
        env=dict(os.environ, CC=str(clang), LD=str(lld),
                 CANOPUS_TARGET=target_id,
                 CANOPUS_SUP_EXTRA_DEFINES="-DCANOPUS_SUP_HEADLESS=1"),
    )
    if not sup_elf.is_file():
        raise RuntimeError(f"missing headless Supervisor ELF: {sup_elf}")

    stage = work / "stage"
    stage.mkdir(parents=True, exist_ok=True)
    for label, pkg in (("luminkit", pkg_main), ("luminkit_demo", pkg_demo)):
        dst = stage / label
        dst.mkdir(parents=True, exist_ok=True)
        with tarfile.open(pkg) as tf:
            tf.extractall(dst)

    record = {
        "level": "host/emulator",
        "target_id": target_id,
        "firmware": firmware,
        "device": device,
        "luminkit_package_sha256": sha256_file(pkg_main),
        "demo_package_sha256": sha256_file(pkg_demo),
        "status": "running",
    }

    run_ctl(miragectl, args.library, "create", device, "--firmware", firmware)
    try:
        for d in ("/canopus", "/canopus/inbox", "/canopus/m.luminkit", "/canopus/m.luminkit_demo"):
            run_ctl(miragectl, args.library, "fs", "mkdir", device, "nand_data", d, check=False)

        uploads = [
            (sup_elf, "/canopus/sup.elf"),
            (driver_lua, "/canopus/driver.lua"),
            (stage / f"luminkit/artifacts/{target_id}/module.elf", "/canopus/inbox/luminkit.ko.next"),
            (stage / f"luminkit/receipts/{target_id}.cmi", "/canopus/inbox/luminkit.cmi.next"),
            (stage / f"luminkit_demo/artifacts/{target_id}/module.elf", "/canopus/inbox/luminkit_demo.ko.next"),
            (stage / f"luminkit_demo/receipts/{target_id}.cmi", "/canopus/inbox/luminkit_demo.cmi.next"),
        ]
        i18n_file = stage / "luminkit/resources/common/i18n.bin"
        if i18n_file.is_file():
            uploads.append((i18n_file, "/canopus/m.luminkit/i18n.bin"))
        if args.showcase_walk:
            sc_mode = stage / "showcase.mode"
            sc_mode.write_text("1", encoding="ascii")
            uploads.append((sc_mode, "/canopus/m.luminkit_demo/showcase.mode"))

        for local, remote in uploads:
            run_ctl(miragectl, args.library, "fs", "put", device, "nand_data", local, remote)

        def boot_and_load():
            run_ctl(miragectl, args.library, "boot", device)
            time.sleep(40)
            try:
                run_ctl(miragectl, args.library, "sh", device, "insmod /data/canopus/sup.elf canopus_supervisor")
            except RuntimeError:
                pass
            run_ctl(miragectl, args.library, "tap", device, 168, 240)
            run_ctl(miragectl, args.library, "tap", device, 168, 240)
            time.sleep(8)

        def drv(*dargs):
            out = run_ctl(miragectl, args.library, "sh", device, "lua /data/canopus/driver.lua " + " ".join(dargs))
            lines = [l for l in out.splitlines() if "@@ " in l]
            if not lines:
                raise RuntimeError("driver produced no output: " + out[-400:])
            return lines[-1].split("@@ ", 1)[1]

        boot_and_load()
        record["status_initial"] = drv("status")
        if args.reverse_order:
            record["install_demo"] = drv("install", "luminkit_demo")
            record["install_luminkit"] = drv("install", "luminkit")
        else:
            record["install_luminkit"] = drv("install", "luminkit")
            record["install_demo"] = drv("install", "luminkit_demo")
        record["enable_0"] = drv("cmd", "enable", "0")
        record["enable_1"] = drv("cmd", "enable", "1")
        record["status_installed"] = drv("status")

        # Reboot and restore active modules so both luminkit and luminkit_demo activate cleanly
        run_ctl(miragectl, args.library, "shutdown", device)
        time.sleep(3)
        boot_and_load()

        record["restore"] = drv("cmd", "restore")
        record["status_final"] = record["restore"]

        if args.tile_walk:
            shots = work / "tile-shots"
            shots.mkdir(parents=True, exist_ok=True)
            sys.path.insert(0, str(canopus_root / "scripts/emu"))
            from ui_pages import png_rows

            def take(name):
                p = shots / f"{name}.png"
                run_ctl(miragectl, args.library, "screenshot", device, p)
                return p

            def rgb_at(path, x, y):
                rows, bpp = png_rows(path)
                return list(rows[y][x * bpp:x * bpp + 3])

            # Keep screen awake (still lit from boot_and_load) and swipe RIGHT to open Control Center
            run_ctl(miragectl, args.library, "tap", device, 168, 240, check=False)
            time.sleep(0.8)
            run_ctl(miragectl, args.library, "swipe", device, 20, 240, 300, 240, 300)
            time.sleep(1.8)

            def find_p67_tile_center(path, pred):
                rows, bpp = png_rows(path)
                best = None
                best_hits = 0
                for col_x in (84, 252):
                    # Sample near left interior margin away from centered text & top-right Edit badge
                    xs = (col_x - 54, col_x - 44)
                    ys = [
                        y for y in range(25, len(rows) - 35)
                        if all(pred(rows[y][x * bpp:x * bpp + 3]) for x in xs)
                    ]
                    if len(ys) > best_hits:
                        best_hits = len(ys)
                        best = (col_x, (ys[0] + ys[-1]) // 2)
                return best if best_hits >= 50 else None

            def find_p67_edit_btn_y(path):
                # Edit/Done pill button: centered grey (#222222..#383838) pill spanning x=78..258 (dark gap at x=25,310)
                rows, bpp = png_rows(path)
                ys = [
                    y for y in range(40, len(rows) - 20)
                    if 18 <= max(rows[y][168 * bpp:168 * bpp + 3]) <= 70
                    and abs(rows[y][168 * bpp] - rows[y][168 * bpp + 2]) < 8
                    and max(rows[y][25 * bpp:25 * bpp + 3]) < 12
                    and max(rows[y][310 * bpp:310 * bpp + 3]) < 12
                ]
                return ys[len(ys) // 2] if len(ys) >= 20 else None

            s_init = None
            toggle_pt = None
            action_pt = None
            for _ in range(4):
                run_ctl(miragectl, args.library, "swipe", device, 168, 420, 168, 60, 350)
                time.sleep(1.2)
                s_init = take("tile-01-initial")
                # Initially Toggle is right slot (x=252) and Action ("LK Page") is one row below on left (x=84).
                rows, bpp = png_rows(s_init)
                edit_y = find_p67_edit_btn_y(s_init)
                if edit_y is not None:
                    max_y = edit_y - 25
                    ys_252 = [
                        y for y in range(40, max_y)
                        if 26 <= rows[y][200 * bpp] <= 46
                        and abs(rows[y][200 * bpp] - rows[y][200 * bpp + 2]) < 8
                        and 26 <= rows[y][304 * bpp] <= 46
                    ]
                    if len(ys_252) >= 60:
                        toggle_y = ys_252[-1] - 64
                        ys_84 = [
                            y for y in range(toggle_y + 70, max_y)
                            if 26 <= rows[y][32 * bpp] <= 46
                            and abs(rows[y][32 * bpp] - rows[y][32 * bpp + 2]) < 8
                            and 26 <= rows[y][136 * bpp] <= 46
                        ]
                        if len(ys_84) >= 60:
                            toggle_pt = (252, toggle_y)
                            action_pt = (84, (ys_84[0] + ys_84[-1]) // 2)
                            break

            # Fallback fixed coords inside scrolled-to-bottom active_grid_cont above 编辑 (y~422)
            if toggle_pt is None or action_pt is None:
                toggle_pt = (252, 170)
                action_pt = (84, 310)
            record["tile_toggle_pt"] = list(toggle_pt)
            record["tile_action_pt"] = list(action_pt)

            init_rgb = rgb_at(s_init, toggle_pt[0] - 52, toggle_pt[1] - 35)
            record["tile_init_rgb"] = init_rgb
            if max(init_rgb) > 65 or min(init_rgb) < 15:
                raise RuntimeError(f"p67 Control Center initial tile not visible at {toggle_pt} (rgb={init_rgb}, {s_init})")

            # 1. Single tap Toggle tile -> ON (active blue #277AF7)
            run_ctl(miragectl, args.library, "tap", device, toggle_pt[0], toggle_pt[1])
            time.sleep(1.2)
            s_on = take("tile-02-toggle-on")
            on_rgb = rgb_at(s_on, toggle_pt[0] - 52, toggle_pt[1] - 35)
            record["tile_on_rgb"] = on_rgb
            if on_rgb[2] < 180 or on_rgb[2] <= on_rgb[0] + 80:
                raise RuntimeError(f"p67 toggle tile did not turn blue on click (rgb={on_rgb}, {s_on})")

            # 2. Single tap Toggle tile again -> OFF (dark #222222)
            run_ctl(miragectl, args.library, "tap", device, toggle_pt[0], toggle_pt[1])
            time.sleep(1.2)
            s_off = take("tile-03-toggle-off")
            off_rgb = rgb_at(s_off, toggle_pt[0] - 52, toggle_pt[1] - 35)
            record["tile_off_rgb"] = off_rgb
            if max(off_rgb) > 80:
                raise RuntimeError(f"p67 toggle tile did not return dark on 2nd click (rgb={off_rgb}, {s_off})")

            # 3. Tap ON again, then long press Toggle tile -> opens Flashlight page
            run_ctl(miragectl, args.library, "tap", device, toggle_pt[0], toggle_pt[1])
            time.sleep(1.0)
            run_ctl(miragectl, args.library, "swipe", device, toggle_pt[0], toggle_pt[1], toggle_pt[0], toggle_pt[1], 1200)
            time.sleep(1.8)
            s_lp = take("tile-04-long-press-page")
            lp_rgb = wrgb(s_lp, 168, 240) if "wrgb" in locals() else rgb_at(s_lp, 168, 240)
            record["tile_long_press_rgb"] = lp_rgb
            if min(lp_rgb) < 200:
                raise RuntimeError(f"p67 long press did not open Flashlight page (rgb={lp_rgb}, {s_lp})")

            # 4. Swipe right back to Control Center, then single tap Action tile -> opens Flashlight page
            run_ctl(miragectl, args.library, "swipe", device, 15, 240, 310, 240, 300)
            time.sleep(1.8)
            take("tile-05-back-to-cc")
            run_ctl(miragectl, args.library, "tap", device, action_pt[0], action_pt[1])
            time.sleep(1.8)
            s_act = take("tile-06-action-click-page")
            act_rgb = rgb_at(s_act, 168, 240)
            record["tile_action_click_rgb"] = act_rgb
            if min(act_rgb) < 200:
                raise RuntimeError(f"p67 action tile click did not open Flashlight page (rgb={act_rgb}, {s_act})")

            # 5. Swipe back, enter Edit Mode (below tiles!), verify tiles show '-' badges,
            #    remove Toggle tile to inactive grid ('+' badge), tap Done, verify hidden,
            #    re-enter Edit Mode, re-add Toggle tile, tap Done, verify restored!
            run_ctl(miragectl, args.library, "swipe", device, 15, 240, 310, 240, 300)
            time.sleep(1.5)
            edit_y = find_p67_edit_btn_y(take("tile-06b-before-edit")) or 415
            run_ctl(miragectl, args.library, "tap", device, 168, edit_y)
            time.sleep(1.5)
            run_ctl(miragectl, args.library, "swipe", device, 168, 420, 168, 80, 350)
            time.sleep(1.2)
            def check_p67_corner_badge(path, tile_pt, kind):
                rows, bpp = png_rows(path)
                tx, ty = tile_pt
                x0 = max(0, tx + 35)
                x1 = min(335, tx + 82)
                y0 = max(0, ty - 70)
                y1 = min(479, ty - 20)
                hits = 0
                for yy in range(y0, y1):
                    for xx in range(x0, x1):
                        r, g, b = rows[yy][xx * bpp:xx * bpp + 3]
                        if kind == "delete" and r > 180 and g < 80 and b < 80:
                            hits += 1
                        elif kind == "add" and g > 150 and r < 100:
                            hits += 1
                return hits

            s_edit = take("tile-07-edit-mode")
            blue_edit = find_p67_tile_center(s_edit, lambda c: c[2] >= 180 and c[2] > c[0] + 60)
            if blue_edit is None:
                raise RuntimeError(f"p67 Toggle tile not visible in Edit Mode active grid ({s_edit})")
            del_hits = check_p67_corner_badge(s_edit, blue_edit, "delete")
            record["tile_edit_delete_badge_hits"] = del_hits
            if del_hits < 20:
                raise RuntimeError(f"p67 red '-' Edit badge missing on Toggle tile (hits={del_hits}, {s_edit})")

            # Tap blue Toggle tile in Edit Mode to move it to inactive_grid_cont (shows green '+')
            run_ctl(miragectl, args.library, "tap", device, blue_edit[0], blue_edit[1])
            time.sleep(1.2)
            run_ctl(miragectl, args.library, "swipe", device, 168, 420, 168, 120, 350)
            time.sleep(1.2)
            s_removed_edit = take("tile-07b-removed-in-edit")
            inactive_blue = find_p67_tile_center(s_removed_edit, lambda c: c[2] >= 180 and c[2] > c[0] + 60)
            if inactive_blue is None:
                raise RuntimeError(f"p67 Toggle tile did not move to inactive grid in Edit Mode ({s_removed_edit})")
            add_hits = check_p67_corner_badge(s_removed_edit, inactive_blue, "add")
            record["tile_edit_add_badge_hits"] = add_hits
            if add_hits < 20:
                raise RuntimeError(f"p67 green '+' Edit badge missing on removed Toggle tile (hits={add_hits}, {s_removed_edit})")

            # Scroll back up to "完成" pill button (above divider) and exit Edit Mode -> Toggle tile stays hidden!
            done_y = None
            for _ in range(4):
                s_chk = take("tile-08-find-done")
                done_y = find_p67_edit_btn_y(s_chk)
                if done_y is not None:
                    break
                run_ctl(miragectl, args.library, "swipe", device, 168, 120, 168, 420, 350)
                time.sleep(1.0)
            run_ctl(miragectl, args.library, "tap", device, 168, done_y or 240)
            time.sleep(1.5)
            run_ctl(miragectl, args.library, "swipe", device, 168, 420, 168, 60, 350)
            time.sleep(1.2)
            s_after_remove = take("tile-08b-after-remove-done")
            if find_p67_tile_center(s_after_remove, lambda c: c[2] >= 180 and c[2] > c[0] + 60) is not None:
                raise RuntimeError(f"p67 Toggle tile remained visible after removing in Edit Mode ({s_after_remove})")

            # Re-enter Edit Mode -> scroll down to inactive grid -> tap Toggle tile to restore it -> scroll down to 完成
            edit_y2 = find_p67_edit_btn_y(s_after_remove) or 415
            run_ctl(miragectl, args.library, "tap", device, 168, edit_y2)
            time.sleep(1.5)
            readd_pt = None
            for _ in range(3):
                run_ctl(miragectl, args.library, "swipe", device, 168, 420, 168, 80, 350)
                time.sleep(1.0)
                s_readd = take("tile-08c-find-inactive")
                readd_pt = find_p67_tile_center(s_readd, lambda c: c[2] >= 180 and c[2] > c[0] + 60)
                if readd_pt is not None:
                    break
            if readd_pt is None:
                raise RuntimeError("p67 removed Toggle tile not found in inactive grid upon re-entering Edit Mode")
            run_ctl(miragectl, args.library, "tap", device, readd_pt[0], readd_pt[1])
            time.sleep(1.2)
            # With Toggle moved back to active_grid_cont and inactive_grid empty, 完成 sits at the bottom
            done_y2 = None
            for _ in range(4):
                s_chk2 = take("tile-08d-find-done2")
                done_y2 = find_p67_edit_btn_y(s_chk2)
                if done_y2 is not None:
                    break
                run_ctl(miragectl, args.library, "swipe", device, 168, 420, 168, 80, 350)
                time.sleep(1.0)
            run_ctl(miragectl, args.library, "tap", device, 168, done_y2 or 415)
            time.sleep(1.5)
            run_ctl(miragectl, args.library, "swipe", device, 168, 420, 168, 60, 350)
            time.sleep(1.2)
            s_restored = take("tile-09-after-edit-restored")
            restored_pt = find_p67_tile_center(s_restored, lambda c: c[2] >= 180 and c[2] > c[0] + 60)
            record["tile_restored_pt"] = list(restored_pt) if restored_pt else None
            if restored_pt is None:
                raise RuntimeError(f"p67 LuminKit Toggle tile was not restored above Edit button ({s_restored})")
            if check_p67_corner_badge(s_restored, restored_pt, "delete") >= 20:
                raise RuntimeError(f"p67 Edit Mode did not exit after tapping Done ({s_restored})")
            record["tile_walk"] = "passed"
            record["tile_shots_dir"] = str(shots)
        elif args.widget_walk:
            shots = work / "widget-shots"
            shots.mkdir(parents=True, exist_ok=True)
            sys.path.insert(0, str(canopus_root / "scripts/emu"))
            from ui_pages import png_rows

            def wtake(name):
                p = shots / f"{name}.png"
                run_ctl(miragectl, args.library, "screenshot", device, p)
                return p

            def wrgb(path, x, y):
                rows, bpp = png_rows(path)
                return list(rows[y][x * bpp:x * bpp + 3])

            def find_lk_card_band(rows, bpp, pred, min_y=80):
                ys = [
                    y for y in range(min_y, len(rows) - 30)
                    if pred(rows[y][22 * bpp:22 * bpp + 3])
                    and max(rows[y][34 * bpp:34 * bpp + 3]) < 70
                ]
                if len(ys) < 20:
                    return None
                return ys[len(ys) // 2]

            # Swipe LEFT from Watchface to open Widget Deck, then scroll to bottom for LuminKit cards
            run_ctl(miragectl, args.library, "tap", device, 168, 240, check=False)
            time.sleep(0.8)
            run_ctl(miragectl, args.library, "swipe", device, 300, 240, 20, 240, 300)
            time.sleep(1.8)
            s_init = None
            metric_y = None
            card_y = None
            for _ in range(10):
                run_ctl(miragectl, args.library, "swipe", device, 168, 410, 168, 70, 350)
                time.sleep(1.0)
                s_init = wtake("widget-01-initial")
                rows, bpp = png_rows(s_init)
                metric_y = find_lk_card_band(rows, bpp, lambda c: c[1] >= 140 and c[2] >= 90 and c[0] < 70)
                if metric_y is not None:
                    card_y = find_lk_card_band(rows, bpp, lambda c: c[2] >= 190 and c[1] >= 80 and c[0] < 70,
                                               min_y=metric_y + 60)
                if metric_y is not None and card_y is not None:
                    break
            if metric_y is None or card_y is None:
                raise RuntimeError(f"p67 LuminKit widgets not found after scrolling (metric_y={metric_y}, card_y={card_y}, {s_init})")
            record["p67_metric_y"] = metric_y
            record["p67_card_y"] = card_y

            # 1. Single tap LK Metric -> counter updates 42 -> 43
            run_ctl(miragectl, args.library, "tap", device, 168, metric_y)
            time.sleep(1.2)
            wtake("widget-02-metric-clicked")

            # 2. Long press LK Metric (1200ms) -> opens Flashlight page
            run_ctl(miragectl, args.library, "swipe", device, 168, metric_y, 168, metric_y, 1200)
            time.sleep(1.8)
            s_lp = wtake("widget-03-long-press-page")
            lp_rgb = wrgb(s_lp, 168, 240)
            record["widget_long_press_rgb"] = lp_rgb
            if min(lp_rgb) < 200 or min(wrgb(s_lp, 80, 120)) < 200:
                raise RuntimeError(f"p67 widget long press did not open Flashlight page (rgb={lp_rgb}, {s_lp})")

            # 3. Swipe right back to Widget Deck, then single tap LK Card -> opens Flashlight page
            run_ctl(miragectl, args.library, "swipe", device, 15, 240, 310, 240, 300)
            time.sleep(1.5)
            run_ctl(miragectl, args.library, "tap", device, 168, card_y)
            time.sleep(1.8)
            s_card = wtake("widget-04-card-click-page")
            card_rgb = wrgb(s_card, 168, 240)
            record["widget_card_click_rgb"] = card_rgb
            if min(card_rgb) < 200 or min(wrgb(s_card, 80, 120)) < 200:
                raise RuntimeError(f"p67 widget card click did not open Flashlight page (rgb={card_rgb}, {s_card})")

            # 4. Swipe right back to Widget Deck, scroll down to demo_custom buttons
            run_ctl(miragectl, args.library, "swipe", device, 15, 240, 310, 240, 300)
            time.sleep(1.5)
            btn_y = None
            s_cinit = None
            for _ in range(5):
                s_cinit = wtake("widget-05-custom-initial")
                rows, bpp = png_rows(s_cinit)
                c_ys = [
                    y for y in range(70, len(rows) - 30)
                    if rows[y][36 * bpp + 2] >= 190 and rows[y][36 * bpp + 1] >= 80 and rows[y][36 * bpp] < 80
                    and rows[y][196 * bpp] >= 190 and rows[y][196 * bpp + 1] >= 100 and rows[y][196 * bpp + 2] < 60
                ]
                if len(c_ys) >= 16:
                    btn_y = c_ys[len(c_ys) // 2]
                    break
                run_ctl(miragectl, args.library, "swipe", device, 168, 400, 168, 120, 350)
                time.sleep(1.0)
            if btn_y is None:
                raise RuntimeError(f"p67 demo_custom button row not found after scrolling ({s_cinit})")
            record["p67_custom_btn_y"] = btn_y

            # Tap "+20%" button -> live patches label "60%" -> "80%" and bar 60 -> 80
            run_ctl(miragectl, args.library, "tap", device, 90, btn_y)
            time.sleep(1.2)
            wtake("widget-06-custom-patched")

            # Tap "Open" button -> opens Flashlight page
            run_ctl(miragectl, args.library, "tap", device, 245, btn_y)
            time.sleep(1.8)
            s_cop = wtake("widget-07-custom-open-page")
            cop_rgb = wrgb(s_cop, 168, 240)
            record["widget_custom_open_rgb"] = cop_rgb
            if min(cop_rgb) < 200 or min(wrgb(s_cop, 80, 120)) < 200:
                raise RuntimeError(f"p67 custom widget Open click did not open Flashlight page (rgb={cop_rgb}, {s_cop})")

            record["widget_walk"] = "passed"
            record["widget_shots_dir"] = str(shots)
        elif args.showcase_walk:
            shots = work / "showcase-shots"
            shots.mkdir(parents=True, exist_ok=True)

            def stake(name):
                p = shots / f"{name}.png"
                run_ctl(miragectl, args.library, "screenshot", device, p)
                return p

            def find_p67_pager_btn(path):
                rows, bpp = decode_png_rows(path)
                ys = [
                    y for y in range(40, len(rows) - 20)
                    if rows[y][240 * bpp] >= 190 and rows[y][240 * bpp + 1] >= 100 and rows[y][240 * bpp + 2] < 60
                    and rows[y][40 * bpp] < 55 and rows[y][40 * bpp + 1] < 60 and rows[y][40 * bpp + 2] < 75
                ]
                return ys[len(ys) // 2] if len(ys) >= 10 else None

            run_ctl(miragectl, args.library, "tap", device, 168, 240, check=False)
            time.sleep(0.8)
            run_ctl(miragectl, args.library, "swipe", device, 310, 240, 20, 240, 300)
            time.sleep(1.5)

            pager_y = None
            for k in range(8):
                s_find = stake(f"find-{k}")
                pager_y = find_p67_pager_btn(s_find)
                if pager_y is not None:
                    break
                run_ctl(miragectl, args.library, "swipe", device, 168, 410, 168, 120, 350)
                time.sleep(1.0)
            if pager_y is None:
                raise RuntimeError("p67 showcase pager widget not found after scrolling")

            all_frames = []
            for suite in range(1, 6):
                if pager_y is not None and pager_y > 120:
                    run_ctl(miragectl, args.library, "swipe", device, 168, 360, 168, 250, 280)
                    time.sleep(0.8)
                    pager_y = find_p67_pager_btn(stake(f"suite{suite}-align")) or pager_y
                all_frames.append(stake(f"suite{suite}-p0"))
                run_ctl(miragectl, args.library, "swipe", device, 168, 400, 168, 120, 350)
                time.sleep(1.0)
                all_frames.append(stake(f"suite{suite}-p1"))
                run_ctl(miragectl, args.library, "swipe", device, 168, 400, 168, 110, 350)
                time.sleep(1.0)
                all_frames.append(stake(f"suite{suite}-p2"))
                if suite < 5:
                    btn_y = None
                    for u in range(5):
                        run_ctl(miragectl, args.library, "swipe", device, 168, 120, 168, 410, 350)
                        time.sleep(1.0)
                        s_chk = stake(f"suite{suite}-top-{u}")
                        btn_y = find_p67_pager_btn(s_chk)
                        if btn_y is not None:
                            break
                    if btn_y is None:
                        raise RuntimeError(f"p67 showcase pager disappeared after suite {suite}")
                    run_ctl(miragectl, args.library, "tap", device, 240, btn_y)
                    time.sleep(1.8)
                    pager_y = btn_y

            collage = shots / "p67-all-25-widgets.png"
            stitch_collage_png(all_frames, collage, cols=3, pad=12)
            record["showcase_walk"] = "passed"
            record["showcase_collage"] = str(collage)
            record["showcase_shots_dir"] = str(shots)
        else:
            record["status_final"] = drv("status")

        run_ctl(miragectl, args.library, "shutdown", device)
        time.sleep(2)

        probe = run_ctl(miragectl, args.library, "fs", "get", device, "nand_data",
                        "/canopus/m.luminkit_demo/demo_probe.txt").replace("\r", "")
        record["demo_probe"] = probe.strip()

        expected_mode = "ready" if args.reverse_order else "discover"
        expected = f"PASS 8/8 mode={expected_mode} target={target_id}"
        if expected not in probe:
            raise RuntimeError(f"Expected '{expected}' in demo_probe.txt, got: {probe!r}")
        if args.reverse_order and "WAITING_FOR_LUMINKIT" not in probe:
            raise RuntimeError(f"Expected WAITING_FOR_LUMINKIT before ready event in reverse order: {probe!r}")
        if args.tile_walk:
            for marker in (
                "LIVE_TILES toggle=",
                "TILE_CLICK key=demo_toggle state=1 rc=0",
                "TILE_CLICK key=demo_toggle state=0 rc=0",
                "TILE_LONG_PRESS key=demo_toggle state=1 open_rc=0",
                "TILE_ACTION_CLICK key=demo_page open_rc=0",
            ):
                if marker not in probe:
                    raise RuntimeError(f"Missing tile_walk probe marker '{marker}' in: {probe!r}")
        if args.widget_walk:
            for marker in (
                "LIVE_WIDGETS metric=",
                "WIDGET_ACTION key=demo_metric code=0 count=1 rc=0",
                "WIDGET_ACTION key=demo_metric code=1 open_rc=0",
                "WIDGET_ACTION key=demo_card code=0 open_rc=0",
                "WIDGET_ACTION key=demo_custom code=10 val=80 rc=0",
                "WIDGET_ACTION key=demo_custom code=11 open_rc=0",
            ):
                if marker not in probe:
                    raise RuntimeError(f"Missing widget_walk probe marker '{marker}' in: {probe!r}")
        if args.showcase_walk:
            for s in range(1, 6):
                marker = f"SHOWCASE_SUITE={s} count=5"
                if marker not in probe:
                    raise RuntimeError(f"Missing showcase_walk probe marker '{marker}' in: {probe!r}")
        if "slot0=" not in record["status_final"] or "slot1=" not in record["status_final"]:
            raise RuntimeError(f"Missing active module slots in final status: {record['status_final']}")

        record["status"] = "passed"
        print(f"PASS p67 043 ({expected_mode}): {probe.strip()}")
    except Exception as exc:
        try:
            run_ctl(miragectl, args.library, "shutdown", device, check=False)
            time.sleep(2)
            record["demo_probe"] = run_ctl(miragectl, args.library, "fs", "get", device, "nand_data",
                                           "/canopus/m.luminkit_demo/demo_probe.txt").replace("\r", "").strip()
            print(f"DEBUG demo_probe on failure:\n{record['demo_probe']}")
        except Exception:
            pass
        record["status"] = "failed"
        record["error"] = str(exc)
        raise
    finally:
        run_ctl(miragectl, args.library, "shutdown", device, check=False)
        time.sleep(2)
        if not args.keep_device:
            run_ctl(miragectl, args.library, "delete", device, check=False)
        (work / "run.json").write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")


def test_q66(args, miragectl, bridge_bin, packager, canopus_root, pkg_main, pkg_demo, work):
    info = TARGETS[args.target]
    target_id = info["target_id"]
    firmware = info["firmware"]
    device = f"luminkit-q66-{args.target}-{uuid.uuid4().hex[:8]}"

    clang = find_exe("CC", ["/opt/homebrew/opt/llvm/bin/clang", "/usr/bin/clang"])
    lld = find_exe("LD", ["/opt/homebrew/bin/ld.lld"])
    installer_out = work / "installer"
    installer_out.mkdir(parents=True, exist_ok=True)
    subprocess.run(
        ["sh", str(canopus_root / "scripts/build_canopus_supervisor.sh")],
        cwd=canopus_root, check=True, capture_output=True,
        env=dict(os.environ, CC=str(clang), LD=str(lld),
                 CANOPUS_TARGET=target_id,
                 CANOPUS_BAND11_OUTPUT_DIR=str(installer_out)),
    )

    face_src = work / "face-installer"
    face_src.mkdir(parents=True, exist_ok=True)
    for f in [installer_out / "main.lua", *installer_out.glob("*.bin")]:
        shutil.copy(f, face_src / f.name)
    installer_bin = work / "installer.bin"
    package_face(packager, face_src, "000000000031", installer_bin)

    e2e_src = work / "face-e2e"
    e2e_src.mkdir(parents=True, exist_ok=True)
    if args.reverse_order:
        seq = (
            'activate_by_name("luminkit_demo")\n'
            'status("after-demo")\n'
            'activate_by_name("luminkit")\n'
            'status("after-luminkit")'
        )
    else:
        seq = (
            'activate_by_name("luminkit")\n'
            'status("after-luminkit")\n'
            'activate_by_name("luminkit_demo")\n'
            'status("after-demo")'
        )
    (e2e_src / "main.lua").write_text(
        E2E_LUMINKIT_LUA.lstrip().replace("__ACTIVATE_SEQUENCE__", seq),
        encoding="utf-8",
    )
    e2e_bin = work / "e2e.bin"
    package_face(packager, e2e_src, "000000000032", e2e_bin)

    record = {
        "level": "host/emulator",
        "target_id": target_id,
        "firmware": firmware,
        "device": device,
        "luminkit_package_sha256": sha256_file(pkg_main),
        "demo_package_sha256": sha256_file(pkg_demo),
        "status": "running",
    }

    run_ctl(miragectl, args.library, "create", device, "--firmware", firmware)
    try:
        if args.showcase_walk:
            for d in ("/canopus", "/canopus/m.luminkit_demo"):
                run_ctl(miragectl, args.library, "fs", "mkdir", device, "nand_data", d, check=False)
            sc_tmp = work / "showcase.mode"
            sc_tmp.write_text("1", encoding="ascii")
            run_ctl(miragectl, args.library, "fs", "put", device, "nand_data",
                    sc_tmp, "/canopus/m.luminkit_demo/showcase.mode")
        run_ctl(miragectl, args.library, "boot", device, "--no-shell")
        time.sleep(55)
        addr, key, port = find_bt_port(miragectl, args.library, device)
        ab_state = work / "abstate"

        run_bridge(bridge_bin, miragectl, args.library, device, port, key, addr, ab_state, work,
                   json.dumps({"path": str(installer_bin), "kind": "watchface"}).replace("{", "install={", 1),
                   'setWatchface={"id":"000000000031"}', "watchfaces")
        time.sleep(10)
        start_band11_installer(canopus_root, miragectl, args.library, device, work)
        for _ in range(15):
            time.sleep(3)
            run_ctl(miragectl, args.library, "tap", device, 106, 30)
        run_ctl(miragectl, args.library, "screenshot", device, work / "installer-after.png")

        # Deliver BOTH luminkit and luminkit_demo over encrypted CPC2 Layer 2, then activate both
        run_bridge(bridge_bin, miragectl, args.library, device, port, key, addr, ab_state, work,
                   f'install={json.dumps({"path": str(pkg_main), "kind": "canopus"})}',
                   f'install={json.dumps({"path": str(pkg_demo), "kind": "canopus"})}',
                   f'install={json.dumps({"path": str(e2e_bin), "kind": "watchface"})}',
                   'setWatchface={"id":"000000000032"}',
                   "canopusModules")
        time.sleep(35)

        if args.ui_walk:
            shots = work / "shots"
            shots.mkdir(parents=True, exist_ok=True)
            sys.path.insert(0, str(canopus_root / "scripts/emu"))
            from ui_pages import png_rows

            def take(name):
                p = shots / f"{name}.png"
                run_ctl(miragectl, args.library, "screenshot", device, p)
                return p

            def tap(x, y, settle=1.0):
                run_ctl(miragectl, args.library, "tap", device, x, y)
                time.sleep(settle)

            def swipe(x1, y1, x2, y2, settle=1.0):
                run_ctl(miragectl, args.library, "swipe", device, x1, y1, x2, y2, 300)
                time.sleep(settle)

            # Wake and open launcher -> scroll to bottom -> tap Canopus Manager
            tap(106, 20, 1.0)
            take("01-watchface")
            swipe(106, 500, 106, 100, 2.5)
            for _ in range(25):
                swipe(106, 450, 106, 80, 0.4)
            end_shot = take("02-launcher-end")
            rows, bpp = png_rows(end_shot)
            white = rows[35][106 * bpp:106 * bpp + 3]
            record["ui_manager_icon_rgb"] = list(white)
            if min(white) < 200:
                raise RuntimeError(f"Manager icon not visible at launcher bottom (rgb={list(white)}, {end_shot})")
            tap(106, 75, 4.0)
            take("03-manager-home")
            # Open Modules list -> select first module (luminkit)
            tap(106, 120, 3.5)
            take("04-modules-list")
            tap(106, 120, 3.5)
            take("05-luminkit-detail")
            # Tap Open Interface / LuminKit Settings (3rd row in active module detail)
            tap(106, 325, 3.5)
            page_shot = take("06-luminkit-settings-top")
            if page_shot.stat().st_size < 8000:
                raise RuntimeError(f"LuminKit Settings page looks blank/off ({page_shot.stat().st_size} B)")
            # Scroll down to Capability Gates & Details
            swipe(106, 440, 106, 100, 1.5)
            take("07-luminkit-settings-mid")
            swipe(106, 440, 106, 100, 1.5)
            take("08-luminkit-settings-bottom")
            # Toggle Probe Log switch ON (writes KV persistence), then open Details route
            tap(170, 325, 1.5)
            take("09-luminkit-probe-toggled")
            tap(106, 440, 2.0)
            take("10-luminkit-details-top")
            # Pop Details back to Main via title back, then close
            tap(106, 50, 2.0)
            take("11-luminkit-back-main")
            record["ui_walk"] = "captured"
            record["ui_shots_dir"] = str(shots)

        if args.tile_walk:
            tshots = work / "tile-shots"
            tshots.mkdir(parents=True, exist_ok=True)
            sys.path.insert(0, str(canopus_root / "scripts/emu"))
            from ui_pages import png_rows

            def ttake(name):
                p = tshots / f"{name}.png"
                run_ctl(miragectl, args.library, "screenshot", device, p)
                return p

            def trgb(path, x, y):
                rows, bpp = png_rows(path)
                return list(rows[y][x * bpp:x * bpp + 3])

            run_ctl(miragectl, args.library, "tap", device, 106, 20)
            time.sleep(1.0)
            run_ctl(miragectl, args.library, "swipe", device, 10, 260, 198, 260, 300)
            time.sleep(2.0)
            for _ in range(3):
                run_ctl(miragectl, args.library, "swipe", device, 106, 440, 106, 80, 300)
                time.sleep(0.8)
            ttake("tile-01-initial")

            # 1. Single tap LK OFF at (106, 195) -> ON (blue #277AF7)
            run_ctl(miragectl, args.library, "tap", device, 106, 195)
            time.sleep(1.2)
            s_on = ttake("tile-02-toggle-on")
            on_rgb = trgb(s_on, 106, 160)
            record["tile_on_rgb"] = on_rgb
            if on_rgb[2] < 180 or on_rgb[2] <= on_rgb[0] + 80:
                raise RuntimeError(f"q66 toggle tile did not turn blue on click (rgb={on_rgb}, {s_on})")

            # 2. Single tap LK ON again -> OFF (dark #222222)
            run_ctl(miragectl, args.library, "tap", device, 106, 195)
            time.sleep(1.2)
            s_off = ttake("tile-03-toggle-off")
            off_rgb = trgb(s_off, 106, 160)
            record["tile_off_rgb"] = off_rgb
            if max(off_rgb) > 80:
                raise RuntimeError(f"q66 toggle tile did not return dark on 2nd click (rgb={off_rgb}, {s_off})")

            # 3. Tap ON again, then long press (106, 195) for 1200ms -> opens Flashlight page
            run_ctl(miragectl, args.library, "tap", device, 106, 195)
            time.sleep(1.0)
            run_ctl(miragectl, args.library, "swipe", device, 106, 195, 106, 195, 1200)
            time.sleep(1.8)
            s_lp = ttake("tile-04-long-press-page")
            lp_rgb = trgb(s_lp, 106, 260)
            record["tile_long_press_rgb"] = lp_rgb
            if min(lp_rgb) < 200:
                raise RuntimeError(f"q66 long press did not open Flashlight page (rgb={lp_rgb}, {s_lp})")

            # 4. Swipe right back to Control Center, then single tap LK Page (106, 345) -> opens Flashlight page
            run_ctl(miragectl, args.library, "swipe", device, 10, 260, 198, 260, 300)
            time.sleep(1.8)
            ttake("tile-05-back-to-cc")
            run_ctl(miragectl, args.library, "tap", device, 106, 345)
            time.sleep(1.8)
            s_act = ttake("tile-06-action-click-page")
            act_rgb = trgb(s_act, 106, 260)
            record["tile_action_click_rgb"] = act_rgb
            if min(act_rgb) < 200:
                raise RuntimeError(f"q66 action tile click did not open Flashlight page (rgb={act_rgb}, {s_act})")

            record["tile_walk"] = "passed"
            record["tile_shots_dir"] = str(tshots)

        if args.widget_walk:
            wshots = work / "widget-shots"
            wshots.mkdir(parents=True, exist_ok=True)
            png_rows = decode_png_rows

            def wtake(name):
                p = wshots / f"{name}.png"
                run_ctl(miragectl, args.library, "screenshot", device, p)
                return p

            def wrgb(path, x, y):
                rows, bpp = png_rows(path)
                return list(rows[y][x * bpp:x * bpp + 3])

            # Wake Watchface -> swipe LEFT once (pages[1] = demo_metric full-screen page)
            run_ctl(miragectl, args.library, "tap", device, 106, 20)
            time.sleep(1.0)
            run_ctl(miragectl, args.library, "swipe", device, 198, 260, 10, 260, 300)
            time.sleep(1.8)
            s_winit = wtake("widget-01-initial")
            m_accent = wrgb(s_winit, 106, 52)
            record["widget_metric_accent_rgb"] = m_accent
            if m_accent[1] < 140:
                raise RuntimeError(f"q66 LuminKit Metric page green accent missing (metric={m_accent}, {s_winit})")

            # 1. Single tap LK Metric -> updates counter 42 -> 43
            run_ctl(miragectl, args.library, "tap", device, 106, 260)
            time.sleep(1.2)
            wtake("widget-02-metric-clicked")

            # 2. Long press LK Metric -> opens Flashlight page
            run_ctl(miragectl, args.library, "swipe", device, 106, 260, 106, 260, 1200)
            time.sleep(1.8)
            s_wlp = wtake("widget-03-long-press-page")
            wlp_rgb = wrgb(s_wlp, 106, 260)
            record["widget_long_press_rgb"] = wlp_rgb
            if min(wlp_rgb) < 200:
                raise RuntimeError(f"q66 widget long press did not open Flashlight page (rgb={wlp_rgb}, {s_wlp})")

            # 3. Swipe right back to pages[1], then swipe LEFT to pages[2] (demo_card full-screen page)
            run_ctl(miragectl, args.library, "swipe", device, 10, 260, 198, 260, 300)
            time.sleep(1.5)
            run_ctl(miragectl, args.library, "swipe", device, 198, 260, 10, 260, 300)
            time.sleep(1.8)
            s_w2 = wtake("widget-03b-card-page")
            c_accent = wrgb(s_w2, 106, 52)
            record["widget_card_accent_rgb"] = c_accent
            if c_accent[2] < 180:
                raise RuntimeError(f"q66 LuminKit Card page blue accent missing (card={c_accent}, {s_w2})")

            run_ctl(miragectl, args.library, "tap", device, 106, 260)
            time.sleep(1.8)
            s_wcard = wtake("widget-04-card-click-page")
            wcard_rgb = wrgb(s_wcard, 106, 260)
            record["widget_card_click_rgb"] = wcard_rgb
            if min(wcard_rgb) < 200:
                raise RuntimeError(f"q66 widget card click did not open Flashlight page (rgb={wcard_rgb}, {s_wcard})")

            # 4. Swipe right back to pages[2], then swipe LEFT to pages[3] (demo_custom centered card)
            run_ctl(miragectl, args.library, "swipe", device, 10, 260, 198, 260, 300)
            time.sleep(1.5)
            run_ctl(miragectl, args.library, "swipe", device, 198, 260, 10, 260, 300)
            time.sleep(1.8)
            btn_y = None
            s_cinit = None
            for _ in range(3):
                s_cinit = wtake("widget-05-custom-initial")
                rows, bpp = png_rows(s_cinit)
                c_ys = [
                    y for y in range(180, min(420, len(rows) - 10))
                    if rows[y][28 * bpp + 2] >= 190 and rows[y][28 * bpp + 1] >= 80 and rows[y][28 * bpp] < 80
                    and rows[y][140 * bpp] >= 190 and rows[y][140 * bpp + 1] >= 100 and rows[y][140 * bpp + 2] < 60
                ]
                if len(c_ys) >= 14:
                    btn_y = c_ys[len(c_ys) // 2]
                    break
                mid_rgb = wrgb(s_cinit, 106, 260)
                if max(mid_rgb) < 20:
                    run_ctl(miragectl, args.library, "tap", device, 106, 20, check=False)
                    time.sleep(0.8)
                elif min(mid_rgb) >= 200:
                    run_ctl(miragectl, args.library, "swipe", device, 10, 260, 198, 260, 300)
                    time.sleep(1.5)
                else:
                    time.sleep(1.0)
            if btn_y is None:
                raise RuntimeError(f"q66 demo_custom button row not found ({s_cinit})")
            record["q66_custom_btn_y"] = btn_y

            # Tap "+20%" button -> live patches label "60%" -> "80%" and bar 60 -> 80
            run_ctl(miragectl, args.library, "tap", device, 60, btn_y)
            time.sleep(1.2)
            wtake("widget-06-custom-patched")

            # Tap "Open" button -> opens Flashlight page
            run_ctl(miragectl, args.library, "tap", device, 152, btn_y)
            time.sleep(1.8)
            s_cop = wtake("widget-07-custom-open-page")
            cop_rgb = wrgb(s_cop, 106, 260)
            record["widget_custom_open_rgb"] = cop_rgb
            if min(cop_rgb) < 200 or min(wrgb(s_cop, 60, 160)) < 200:
                raise RuntimeError(f"q66 custom widget Open click did not open Flashlight page (rgb={cop_rgb}, {s_cop})")

            # 5. Return from Flashlight -> pages[3], then 3 right swipes to Watchface + 1 to Control Center
            run_ctl(miragectl, args.library, "swipe", device, 10, 260, 198, 260, 300)
            time.sleep(1.2)
            for _ in range(4):
                run_ctl(miragectl, args.library, "swipe", device, 10, 260, 198, 260, 300)
                time.sleep(1.2)
            s_cc = wtake("widget-08-cc-intact")
            if s_cc.stat().st_size < 4000:
                raise RuntimeError(f"q66 Control Center looks blank after widget injection ({s_cc})")

            record["widget_walk"] = "passed"
            record["widget_shots_dir"] = str(wshots)

        if args.showcase_walk:
            sshots = work / "showcase-shots"
            sshots.mkdir(parents=True, exist_ok=True)

            def qstake(name):
                p = sshots / f"{name}.png"
                run_ctl(miragectl, args.library, "screenshot", device, p)
                return p

            def find_q66_pager_btn(path):
                rows, bpp = decode_png_rows(path)
                ys = [
                    y for y in range(180, min(420, len(rows) - 10))
                    if rows[y][106 * bpp] >= 190 and rows[y][106 * bpp + 1] >= 100 and rows[y][106 * bpp + 2] < 60
                ]
                return ys[len(ys) // 2] if len(ys) >= 16 else None

            run_ctl(miragectl, args.library, "tap", device, 106, 20)
            time.sleep(1.0)
            run_ctl(miragectl, args.library, "swipe", device, 198, 260, 10, 260, 300)
            time.sleep(1.8)

            all_qframes = []
            for suite in range(1, 6):
                n_widgets = 3 if suite == 5 else 5
                s_pg = qstake(f"suite{suite}-pager")
                for wi in range(1, n_widgets + 1):
                    run_ctl(miragectl, args.library, "swipe", device, 198, 260, 10, 260, 300)
                    time.sleep(1.2)
                    all_qframes.append(qstake(f"suite{suite}-w{wi}"))
                if suite < 5:
                    for _ in range(n_widgets):
                        run_ctl(miragectl, args.library, "swipe", device, 10, 260, 198, 260, 300)
                        time.sleep(1.0)
                    s_chk = qstake(f"suite{suite}-back-pager")
                    btn_y = find_q66_pager_btn(s_chk)
                    if btn_y is None:
                        run_ctl(miragectl, args.library, "swipe", device, 10, 260, 198, 260, 300)
                        time.sleep(1.2)
                        s_chk = qstake(f"suite{suite}-back-pager-retry")
                        btn_y = find_q66_pager_btn(s_chk)
                    if btn_y is None:
                        raise RuntimeError(f"q66 full-page showcase pager disappeared after suite {suite} ({s_chk})")
                    run_ctl(miragectl, args.library, "tap", device, 106, btn_y)
                    time.sleep(2.0)

            qcollage = sshots / "q66-all-23-widgets.png"
            stitch_collage_png(all_qframes, qcollage, cols=6, pad=10)
            record["showcase_walk"] = "passed"
            record["showcase_collage"] = str(qcollage)
            record["showcase_shots_dir"] = str(sshots)

        run_ctl(miragectl, args.library, "shutdown", device)
        time.sleep(2)

        bootstrap = run_ctl(miragectl, args.library, "fs", "get", device, "nand_data", "/canopus/bootstrap-result.txt").replace("\r", "")
        e2e_log = run_ctl(miragectl, args.library, "fs", "get", device, "nand_data", "/canopus/e2e.log").replace("\r", "")
        probe = run_ctl(miragectl, args.library, "fs", "get", device, "nand_data", "/canopus/m.luminkit_demo/demo_probe.txt").replace("\r", "")

        record["bootstrap"] = bootstrap.strip()
        record["e2e_log"] = e2e_log.strip()
        record["demo_probe"] = probe.strip()

        expected_mode = "ready" if args.reverse_order else "discover"
        expected = f"PASS 8/8 mode={expected_mode} target={target_id}"
        if "result=0" not in bootstrap:
            raise RuntimeError(f"Band 11 bootstrap failed: {bootstrap}")
        if "activate luminkit result=5" not in e2e_log or "activate luminkit_demo result=5" not in e2e_log:
            raise RuntimeError(f"Module activation failed:\n{e2e_log}")
        if expected not in probe:
            raise RuntimeError(f"Expected '{expected}' in demo_probe.txt, got: {probe!r}")
        if args.reverse_order and "WAITING_FOR_LUMINKIT" not in probe:
            raise RuntimeError(f"Expected WAITING_FOR_LUMINKIT before ready event: {probe!r}")
        if args.tile_walk:
            for marker in (
                "LIVE_TILES toggle=",
                "TILE_CLICK key=demo_toggle state=1 rc=0",
                "TILE_CLICK key=demo_toggle state=0 rc=0",
                "TILE_LONG_PRESS key=demo_toggle state=1 open_rc=0",
                "TILE_ACTION_CLICK key=demo_page open_rc=0",
            ):
                if marker not in probe:
                    raise RuntimeError(f"Missing tile_walk probe marker '{marker}' in: {probe!r}")
        if args.widget_walk:
            for marker in (
                "LIVE_WIDGETS metric=",
                "WIDGET_ACTION key=demo_metric code=0 count=1 rc=0",
                "WIDGET_ACTION key=demo_metric code=1 open_rc=0",
                "WIDGET_ACTION key=demo_card code=0 open_rc=0",
                "WIDGET_ACTION key=demo_custom code=10 val=80 rc=0",
                "WIDGET_ACTION key=demo_custom code=11 open_rc=0",
            ):
                if marker not in probe:
                    raise RuntimeError(f"Missing widget_walk probe marker '{marker}' in: {probe!r}")
        if args.showcase_walk:
            for s in range(1, 6):
                exp_c = 3 if s == 5 else 5
                marker = f"SHOWCASE_SUITE={s} count={exp_c}"
                if marker not in probe:
                    raise RuntimeError(f"Missing showcase_walk probe marker '{marker}' in: {probe!r}")

        record["status"] = "passed"
        print(f"PASS q66 {args.target} ({expected_mode}): {probe.strip()}")
    except Exception as exc:
        try:
            run_ctl(miragectl, args.library, "shutdown", device, check=False)
            time.sleep(2)
            record["demo_probe"] = run_ctl(miragectl, args.library, "fs", "get", device, "nand_data",
                                           "/canopus/m.luminkit_demo/demo_probe.txt").replace("\r", "").strip()
            print(f"DEBUG demo_probe on failure:\n{record['demo_probe']}")
        except Exception:
            pass
        record["status"] = "failed"
        record["error"] = str(exc)
        raise
    finally:
        run_ctl(miragectl, args.library, "shutdown", device, check=False)
        time.sleep(2)
        if not args.keep_device:
            run_ctl(miragectl, args.library, "delete", device, check=False)
        (work / "run.json").write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("target", choices=("043", "211", "230"))
    parser.add_argument("--canopus-root", type=Path, default=DEFAULT_CANOPUS)
    parser.add_argument("--mirage-root", type=Path, default=DEFAULT_MIRAGE)
    parser.add_argument("--library", type=Path, default=DEFAULT_LIBRARY)
    parser.add_argument("--work", type=Path)
    parser.add_argument("--package", type=Path, default=ROOT / "dist/luminkit-0.1.0.canopus")
    parser.add_argument("--demo-package", type=Path, default=ROOT / "demo/luminkit_demo/dist/luminkit_demo-0.1.0.canopus")
    parser.add_argument("--reverse-order", action="store_true",
                        help="Activate luminkit_demo BEFORE luminkit to test async luminkit/ready delivery")
    parser.add_argument("--ui-walk", action="store_true",
                        help="On q66, walk Canopus Manager -> luminkit -> LuminKit Settings and capture screenshots")
    parser.add_argument("--tile-walk", action="store_true",
                        help="Open Control Center and verify Quick Tile toggle, long-press page entry, and action-click page entry")
    parser.add_argument("--widget-walk", action="store_true",
                        help="Open Widget surface/page and verify native Widget rendering, click refresh, and page entry")
    parser.add_argument("--showcase-walk", action="store_true",
                        help="Mount all 25/23 parameterized built-in widget presets across 5 suites and capture collages")
    parser.add_argument("--keep-device", action="store_true")
    args = parser.parse_args()

    args.canopus_root = args.canopus_root.resolve()
    args.mirage_root = args.mirage_root.resolve()
    args.library = args.library.resolve()
    args.package = args.package.resolve()
    args.demo_package = args.demo_package.resolve()

    default_internal = (Path.home() / "Library/Application Support/Mirage").resolve()
    if args.library == default_internal or default_internal in args.library.parents:
        parser.error("--library must not use internal ~/Library/Application Support/Mirage; use external drive")

    work = args.work.resolve() if args.work else (DEFAULT_WORK_ROOT / f"{args.target}-{time.strftime('%Y%m%d-%H%M%S')}")
    work.mkdir(parents=True, exist_ok=True)

    miragectl = find_exe("MIRAGECTL", [
        args.mirage_root / "Packages/MirageKit/.build/debug/miragectl",
        args.mirage_root / "Packages/MirageKit/.build/release/miragectl",
    ])
    bridge_bin = find_exe("MAB_SMOKE", [
        "/Volumes/Yulimfish/tmp/luminkit-bridge/target/smoke",
        args.mirage_root / "AstroBoxBridge/target/smoke",
    ])
    packager = find_exe("FACETORY_PACKAGER", [
        "/Volumes/Yulimfish/tmp/facetory/rust/target/debug/examples/package_lua_watchface",
        "/Volumes/Yulimfish/tmp/facetory/rust/target/release/examples/package_lua_watchface",
        args.canopus_root.parent / "Facetory/rust/target/debug/examples/package_lua_watchface",
    ])

    if not miragectl.is_file():
        print(f"SKIP: missing miragectl at {miragectl}", file=sys.stderr)
        sys.exit(77)
    fw_list = run_ctl(miragectl, args.library, "firmware", "list")
    if TARGETS[args.target]["firmware"] not in fw_list:
        print(f"SKIP: firmware {TARGETS[args.target]['firmware']} not imported in {args.library}", file=sys.stderr)
        sys.exit(77)
    if not args.package.is_file() or not args.demo_package.is_file():
        raise SystemExit("Missing built packages; run `sh scripts/package.sh --with-demo` first")

    if args.target == "043":
        test_p67_043(args, miragectl, args.canopus_root, args.package, args.demo_package, work)
    else:
        if not bridge_bin.is_file() or not packager.is_file():
            print(f"SKIP: Band 11 requires MAB_SMOKE ({bridge_bin}) and FACETORY_PACKAGER ({packager})", file=sys.stderr)
            sys.exit(77)
        test_q66(args, miragectl, bridge_bin, packager, args.canopus_root, args.package, args.demo_package, work)
    print(f"Evidence written to: {work / 'run.json'}")


if __name__ == "__main__":
    main()
