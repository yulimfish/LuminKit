#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SDK=${CANOPUS_ROOT:-"$ROOT/../Canopus"}
CC=${HOST_CC:-cc}
OUT_DIR="$ROOT/build/host-test"
mkdir -p "$OUT_DIR"

SAN_FLAGS=""
if "$CC" -fsanitize=address,undefined -x c - -o "$OUT_DIR/san_probe" >/dev/null 2>&1 <<'EOF'
int main(void) { return 0; }
EOF
then
    SAN_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
    rm -f "$OUT_DIR/san_probe"
fi

"$CC" -std=c11 -O1 -g -Wall -Wextra -Werror $SAN_FLAGS \
    -DLUMINKIT_HOST_TEST=1 \
    -I"$ROOT/include" \
    -I"$SDK/sdk/c" \
    "$ROOT/src/module.c" \
    "$ROOT/src/core.c" \
    "$ROOT/src/config.c" \
    "$ROOT/src/bus_bridge.c" \
    "$ROOT/src/quickapp_bridge.c" \
    "$ROOT/src/manager_ui.c" \
    "$ROOT/src/target_adapter.c" \
    "$ROOT/src/widget_layout.c" \
    "$ROOT/src/widget_draw.c" \
    "$ROOT/src/focus_backend.c" \
    "$ROOT/src/ipc_mailbox.c" \
    "$SDK/runtime/control/canopus_control.c" \
    "$SDK/runtime/ui/canopus_ui.c" \
    "$ROOT/tests/host/test_luminkit.c" \
    -o "$OUT_DIR/test_luminkit"

"$OUT_DIR/test_luminkit"
