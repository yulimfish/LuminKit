#!/usr/bin/env python3
"""
make_notify_icon.py — Convert a PNG app icon into LVGL v9 ARGB8888 .bin assets
compatible with Xiaomi Vela normal notifications (post_with_icon) and Focus V2
Super Island notifications (auto-converted to LVGL v8 on Band 9 Pro).

Output:
  <out_dir>/<app_id_underscored>.bin        (96x96 large icon, 36,876 B)
  <out_dir>/<app_id_underscored>_small.bin  (48x48 small icon,  9,228 B)

Usage:
  python3 scripts/make_notify_icon.py --input icon.png --app-id com.example.app --out-dir dist/icons
"""
import argparse
from pathlib import Path
import struct
import sys


def encode_lvgl_v9_argb8888(img):
    w, h = img.size
    rgba = img.convert("RGBA")
    raw = rgba.tobytes("raw", "BGRA")
    # LVGL v9 header: magic=0x19, cf=0x10 (ARGB8888), flags=0, w, h, stride, reserved
    hdr = struct.pack("<BBHHHHH", 0x19, 0x10, 0, w, h, w * 4, 0)
    return hdr + raw


def sanitize_app_id(app_id: str) -> str:
    cleaned = app_id.strip().replace(".", "_")
    if not cleaned or ".." in app_id or "/" in app_id or "\\" in app_id:
        raise ValueError(f"Invalid app_id: {app_id!r}")
    for ch in cleaned:
        if not (ch.isalnum() or ch in ("_", "-")):
            raise ValueError(f"Unsupported character {ch!r} in app_id: {app_id!r}")
    return cleaned


def main() -> int:
    parser = argparse.ArgumentParser(description="Convert PNG to Vela LVGL v9 notification .bin icons")
    parser.add_argument("--input", required=True, help="Source square PNG path (e.g. 192x192 or 512x512)")
    parser.add_argument("--app-id", required=True, help="QuickApp package name or owner_id (e.g. com.example.app)")
    parser.add_argument("--out-dir", default=".", help="Output directory for generated .bin files")
    parser.add_argument("--big-size", type=int, default=96, help="Large icon size in px (default: 96)")
    parser.add_argument("--small-size", type=int, default=48, help="Small icon size in px (default: 48)")
    args = parser.parse_args()

    try:
        from PIL import Image
    except ImportError:
        print("Error: Pillow is required. Install with: pip install Pillow", file=sys.stderr)
        return 1

    safe_name = sanitize_app_id(args.app_id)
    src_path = Path(args.input)
    out_dir = Path(args.out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    img = Image.open(src_path).convert("RGBA")
    big_img = img.resize((args.big_size, args.big_size), Image.Resampling.LANCZOS)
    small_img = img.resize((args.small_size, args.small_size), Image.Resampling.LANCZOS)

    big_path = out_dir / f"{safe_name}.bin"
    small_path = out_dir / f"{safe_name}_small.bin"
    big_bytes = encode_lvgl_v9_argb8888(big_img)
    small_bytes = encode_lvgl_v9_argb8888(small_img)

    big_path.write_bytes(big_bytes)
    small_path.write_bytes(small_bytes)
    print(f"Wrote {big_path} ({len(big_bytes)} bytes, {args.big_size}x{args.big_size})")
    print(f"Wrote {small_path} ({len(small_bytes)} bytes, {args.small_size}x{args.small_size})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
