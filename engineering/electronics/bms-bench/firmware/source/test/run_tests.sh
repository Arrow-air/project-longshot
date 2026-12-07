#!/bin/sh
# Host tests for the Longshot BMS.
#  1. LTC6813 driver against a register-level emulator (needs gcc)
#  2. LispBM script scenarios in the LispBM REPL. Build the REPL once:
#       cd main/lispBM/repl && make FEATURES=64   (needs libreadline-dev, libpng-dev)
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
LS="$HERE/.."
REPL="$LS/../../lispBM/repl/repl"
TMP=${TMPDIR:-/tmp}
cd "$HERE"

gcc -Wall -Wextra -Wno-unused-parameter -I mocks -I "$LS" test_ltc.c -lm -o "$TMP/ls_test_ltc"
"$TMP/ls_test_ltc"

if [ -x "$REPL" ]; then
	sed '/^(start-bms)$/d' "$LS/longshot_bms.lisp" > "$TMP/ls_script_nostart.lisp"
	OUT=$("$REPL" -H 200000 -s sim_stubs.lisp -s "$TMP/ls_script_nostart.lisp" -s sim_tests.lisp --terminate 2>&1)
	echo "$OUT" | grep -E "FAIL|Error|Reason|RESULT" || true
	echo "$OUT" | grep -q "RESULT: .* 0 failed" || exit 1
else
	echo "LispBM REPL not built, skipping Lisp tests ($REPL)"
fi
