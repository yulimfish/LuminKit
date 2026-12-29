#!/bin/sh
# Merge ordinary ELF sections to stay well within Band 11's custom loader section budget.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
SDK=${CANOPUS_ROOT:-"$ROOT/../Canopus"}
LD_BIN=${LD_LLD:-ld.lld}
exec "$LD_BIN" -T "$SDK/scripts/canopus_supervisor_sections.ld" "$@"
