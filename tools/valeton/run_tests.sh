#!/bin/sh
# Host tests for the Valeton app-compatibility layer. Needs only a C compiler.
set -eu
cd "$(dirname "$0")/../.."
OUT=${TMPDIR:-/tmp}/valeton-tests
mkdir -p "$OUT"
CC=${CC:-cc}
CFLAGS="-std=c11 -Wall -Wextra -Werror -O2 -Iplatform/nds32/valeton -Iplatform/dsp -Itools/valeton"
SRC="platform/nds32/valeton/valeton_frame.c platform/nds32/valeton/valeton_state.c platform/nds32/valeton/valeton_patch.c \
     platform/nds32/valeton/valeton_app.c"

python3 tools/valeton/gen_fixtures.py

$CC $CFLAGS $SRC tools/valeton/test_frame.c -o "$OUT/test_frame"
"$OUT/test_frame"
$CC $CFLAGS $SRC tools/valeton/test_app.c -o "$OUT/test_app"
"$OUT/test_app"

# the deliverable's own rules: no stubs, no dead code, no assembly in firmware code
python3 tools/audit_clean.py >/dev/null && echo "PASS: cleanliness audit (no markers, no dead code, no firmware assembly)" || {
    echo "FAIL: cleanliness audit"; python3 tools/audit_clean.py; exit 1; }
