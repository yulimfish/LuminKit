#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SDK=${CANOPUS_ROOT:-"$ROOT/../Canopus"}
TARGET_ID="all"
WITH_DEMO=0

while [ "$#" -gt 0 ]; do
    case "$1" in
        --with-demo) WITH_DEMO=1 ;;
        -h|--help)
            printf 'usage: build.sh [target-id|all] [--with-demo]\n'
            printf 'targets: xiaomi-band-10-pro-3.101.043 | xiaomi-band-11-4.100.211 | xiaomi-band-11-4.100.230 | xiaomi-band-10-3.1.33 | xiaomi-band-10-3.1.28 | xiaomi-band-9-pro-3.1.190 | all\n'
            exit 0
            ;;
        *) TARGET_ID="$1" ;;
    esac
    shift
done

CLANG=${CLANG:-/opt/homebrew/opt/llvm/bin/clang}
if [ ! -x "$CLANG" ]; then CLANG=clang; fi
LD_LLD=${LD_LLD:-ld.lld}
CANOPUS_CLI=${CANOPUS_CLI:-"$SDK/target/debug/canopus"}

[ -f "$SDK/sdk/c/canopus_abi.h" ] || { printf 'error: CANOPUS_ROOT (%s) missing sdk/c/canopus_abi.h\n' "$SDK" >&2; exit 1; }
[ -x "$CANOPUS_CLI" ] || { printf 'error: missing canopus CLI at %s (build with: cargo build -p canopus-cli in Canopus)\n' "$CANOPUS_CLI" >&2; exit 1; }

if [ "$TARGET_ID" = "all" ]; then
    TARGETS="xiaomi-band-10-pro-3.101.043 xiaomi-band-11-4.100.211 xiaomi-band-11-4.100.230 xiaomi-band-10-3.1.33 xiaomi-band-10-3.1.28 xiaomi-band-9-pro-3.1.190"
else
    TARGETS="$TARGET_ID"
fi

# 1. Run host tests first.
CANOPUS_ROOT="$SDK" sh "$ROOT/scripts/test-host.sh"

# 2. Verify pinned target identities against Canopus target packs before compiling.
python3 - "$ROOT" "$SDK" $TARGETS <<'PY'
from pathlib import Path
import re
import sys
import tomllib

PINNED = {
    "xiaomi-band-10-pro-3.101.043": "519307675665e4866d722a8119a98589c397b614ac3294cb87bfc86de45756ec",
    "xiaomi-band-11-4.100.211": "88b17bc5b6f7942985b59421ff0521ca37d14d51b388f0d8ad1ec2932e61126b",
    "xiaomi-band-11-4.100.230": "44388c5afac1381767abd2c5e72605cb78b3697d9a812233d8f89369953c5f7c",
    "xiaomi-band-10-3.1.33": "f8d5e314c6297e43d24078c5dc1f3b7205612d9a49f8d29d2ec45a2f959b9df7",
    "xiaomi-band-10-3.1.28": "fb726472416e99ba11d1c20ce8f0d4f0831a6e9a673d63bb5918e2c3921d8845",
    "xiaomi-band-9-pro-3.1.190": "3e264bc267431ec71843cc7c2e4acd928b9280ea39ee1cd888636adcebabf82f",
}

root, sdk, *targets = sys.argv[1:]
for t in targets:
    if t not in PINNED:
        raise SystemExit(f"Unsupported LuminKit target: {t}")
    pack = Path(sdk) / "targets" / t
    meta = tomllib.loads((pack / "target.toml").read_text(encoding="utf-8"))
    hdr = (pack / "generated/canopus_target_config.h").read_text(encoding="utf-8")
    m_id = re.search(r'^#define CANOPUS_TARGET_ID "([^"]+)"$', hdr, re.M)
    m_sha = re.search(r'#define CANOPUS_SUP_FIRMWARE_SHA256_BYTES\s+\\\s*\{([^}]+)\}', hdr)
    hdr_sha = "".join(re.findall(r'0x([0-9a-fA-F]{2})\b', m_sha[1])).lower() if m_sha else ""
    if meta.get("target_id") != t or meta.get("firmware_sha256") != PINNED[t] or not m_id or m_id[1] != t or hdr_sha != PINNED[t]:
        raise SystemExit(f"Target identity mismatch for {t}")
    adapter_src = (Path(root) / "targets" / t / "adapter.c").read_text(encoding="utf-8")
    if PINNED[t] not in adapter_src:
        raise SystemExit(f"Adapter SHA mismatch in targets/{t}/adapter.c")
    print(f"Verified pinned target identity: {t} ({PINNED[t][:12]}...)")
PY

chmod +x "$ROOT/scripts/canopus-cc.py" "$ROOT/scripts/canopus-ld.sh"

for t in $TARGETS; do
    printf '\n=== Building luminkit for %s ===\n' "$t"
    CANOPUS_ROOT="$SDK" CANOPUS_WERROR=1 \
        CC="$ROOT/scripts/canopus-cc.py" CLANG="$CLANG" \
        LD="$ROOT/scripts/canopus-ld.sh" LD_LLD="$LD_LLD" \
        "$CANOPUS_CLI" build --manifest "$ROOT/Canopus.toml" --target "$t"

    CANOPUS_ROOT="$SDK" "$CANOPUS_CLI" verify "$ROOT/build/$t/luminkit.elf" --target "$t"

    if [ "$WITH_DEMO" = "1" ]; then
        printf '\n=== Building luminkit_demo for %s ===\n' "$t"
        CANOPUS_ROOT="$SDK" CANOPUS_WERROR=1 \
            CC="$ROOT/scripts/canopus-cc.py" CLANG="$CLANG" \
            LD="$ROOT/scripts/canopus-ld.sh" LD_LLD="$LD_LLD" \
            "$CANOPUS_CLI" build --manifest "$ROOT/demo/luminkit_demo/Canopus.toml" --target "$t"

        CANOPUS_ROOT="$SDK" "$CANOPUS_CLI" verify "$ROOT/demo/luminkit_demo/build/$t/luminkit_demo.elf" --target "$t"
    fi
done
