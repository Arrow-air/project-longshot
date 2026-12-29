#!/bin/sh
set -eu
cd "$(dirname "$0")"
bin=$(mktemp -d)
trap 'rm -f "$bin/switch" "$bin/sens" "$bin/fwtest" "$bin/loaded"; rmdir "$bin"' EXIT
gcc -O3 switch.c -o "$bin/switch" -lm
"$bin/switch" >gate_ramp.csv 2>gate.csv
gcc -O3 sensitivity.c -o "$bin/sens" -lm
"$bin/sens" >sensitivity.csv
gcc -O2 -I../../firmware fwtest.c -o "$bin/fwtest" -lm
"$bin/fwtest" >fwtest.csv 2>example.csv
gcc -O2 -I../../firmware loaded_start.c -o "$bin/loaded" -lm
"$bin/loaded" >loaded_start.csv
python3 linear.py
