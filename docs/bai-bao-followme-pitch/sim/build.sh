#!/bin/sh
# Bien dich mo phong. Can: gcc, va header UAVObject da sinh (make fw_omnibusf4v3 hoac make uavobjects_flight).
# Dung: ./build.sh [thu muc ket qua]. Dat UAVO neu header nam o thu muc khac.
set -e
cd "$(dirname "$0")"
ROOT=../../..
OUT=${1:-_build}
UAVO=${UAVO:-$ROOT/build/firmware/uavobjects}
mkdir -p "$OUT/inc"
grep -E '^    data\.' $UAVO/followmesettings.c > "$OUT/defaults.inc"
# ban sao nguyen van; manualcontrol.h that keo theo ca PiOS nen thay bang header rong
cp $ROOT/flight/modules/ManualControl/followmehandler.c "$OUT/"
echo '#include "openpilot.h"' > "$OUT/inc/manualcontrol.h"
gcc -O2 -std=gnu99 -Wall -Wno-unused -Wno-strict-aliasing -include stub/stub.h -I stub -I "$OUT" \
    -idirafter $UAVO -I $ROOT/flight/libraries/math \
    sim.c defaults.c "$OUT/followmehandler.c" -lm -o "$OUT/sim"
cmp $ROOT/flight/modules/ManualControl/followmehandler.c "$OUT/followmehandler.c"
