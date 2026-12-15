#!/bin/sh
set -eu
cd "$(dirname "$0")"
export OPENBLAS_NUM_THREADS=1
for BMS_VERSION in rev36; do
 export BMS_VERSION
 export BMS_CACHE="$PWD/cache-$BMS_VERSION"
 sh run_mesh.sh
 python3 network.py
 python3 field.py
done
