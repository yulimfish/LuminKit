#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SDK=${CANOPUS_ROOT:-"$ROOT/../Canopus"}
CANOPUS_CLI=${CANOPUS_CLI:-"$SDK/target/debug/canopus"}
WITH_DEMO=0

for arg in "$@"; do
    case "$arg" in
        --with-demo) WITH_DEMO=1 ;;
    esac
done

if [ "$WITH_DEMO" = "1" ]; then
    CANOPUS_ROOT="$SDK" sh "$ROOT/scripts/build.sh" all --with-demo
else
    CANOPUS_ROOT="$SDK" sh "$ROOT/scripts/build.sh" all
fi

printf '\n=== Packaging luminkit ===\n'
(cd "$ROOT" && CANOPUS_ROOT="$SDK" "$CANOPUS_CLI" package)
PKG="$ROOT/dist/luminkit-0.1.0.canopus"
CANOPUS_ROOT="$SDK" "$CANOPUS_CLI" package verify "$PKG"
printf 'Verified package: %s\n' "$PKG"

if [ "$WITH_DEMO" = "1" ]; then
    printf '\n=== Packaging luminkit_demo ===\n'
    (cd "$ROOT/demo/luminkit_demo" && CANOPUS_ROOT="$SDK" "$CANOPUS_CLI" package)
    DEMO_PKG="$ROOT/demo/luminkit_demo/dist/luminkit_demo-0.1.0.canopus"
    CANOPUS_ROOT="$SDK" "$CANOPUS_CLI" package verify "$DEMO_PKG"
    printf 'Verified demo package: %s\n' "$DEMO_PKG"
fi
