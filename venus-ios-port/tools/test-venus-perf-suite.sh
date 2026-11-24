#!/bin/bash
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
TMP=$(mktemp -d "${TMPDIR:-/tmp}/venus-perf-test.XXXXXX")
trap 'rm -rf "$TMP"' EXIT

python3 "$ROOT/tools/xnu-series-file.py" "$TMP" \
    iokit/Kernel/arm/hid/SweetTouchGeometry.h \
    bsd/dev/venus_cpufreq.h \
    bsd/dev/venus_cpufreq.c

cc -std=c11 -Wall -Wextra -Werror -fsanitize=address,undefined -DVENUS_CPUFREQ_HOST_TEST \
    -I"$TMP" -I"$ROOT/tools/tests/venus-cpufreq" \
    "$ROOT/tools/tests/venus-perf/test_perf.c" -o "$TMP/test_perf"
"$TMP/test_perf"
