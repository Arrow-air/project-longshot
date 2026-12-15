#!/bin/sh
set -eu
cd "$(dirname "$0")"
export OPENBLAS_NUM_THREADS=1
python3 mesh.py .25 base
python3 mesh.py .20 fine
python3 mesh.py .35 coarse
python3 mesh.py .25 front '{"contact":"front"}'
python3 mesh.py .25 back '{"contact":"back"}'
python3 mesh.py .25 thin '{"plating":0.015,"thickness":0.060}'
