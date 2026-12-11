#!/bin/sh
# Custom Combo Architect automated tests (host machine, no game data needed).
#   1. router simulation: builds the real CustomComboArchitect.cpp against a
#      simulated Leonardo and plays W / S strings frame by frame (60 fps)
#   2. optional: move table vs. motion data dumped from YOUR retail TMNT.DAT
#      (pass the dump_chr_params.py JSON as $1; it is never committed)
set -e
cd "$(dirname "$0")"
SRC=../../../src
${CXX:-g++} -std=gnu++14 -O1 -Wall -Wno-unused -DTMNT2_DEBUG_TOOLS -include stub/prelude.hpp -Istub -I$SRC \
    host_test.cpp $SRC/Game/Component/CustomComboArchitect/CustomComboArchitect.cpp -o /tmp/cca_host_test
(cd "$(mktemp -d)" && /tmp/cca_host_test)   # fresh folder: no TMNT2_combos.ini from an earlier run
if [ "$#" -gt 0 ]; then
    python3 -I verify_move_table.py $SRC/Game/Component/CustomComboArchitect/CustomComboArchitect.cpp "$@"
fi
