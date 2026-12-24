#!/bin/bash
# The whole check of /home/user/eldennet-engine, about 3 hours; the result is in $EN_S/chain.log and fgall.log. clang-cl first, every error at once; then the whole check and the fake-game cases.
S=${EN_S:?set EN_S to your scratch folder}; cd /home/user/eldennet-engine
G=$S/graceui-pin
{ cmake build-gcc -DEN_GRACEUI_SOURCE=$G -DEN_GRACE_DEV=$G/build/bin/grace-dev && cmake build-cl -DEN_GRACEUI_DIR=$G/build-cl-test/GraceUI -DEN_GRACEUI_SOURCE=$G && cmake build-win && cmake -S . -B $S/build-asan -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_COMPILER=clang-18 -DCMAKE_CXX_COMPILER=clang++-18 "-DEN_SANITIZE=address;undefined"; } > $S/cfg4.log 2>&1 || { echo "configuration failed"; tail -5 $S/cfg4.log; exit 1; }
nice -n 5 cmake --build build-cl -j4 -- -k 0 > $S/cl0.log 2>&1 || { echo "cl build failed"; grep -E "error:" $S/cl0.log | sort -u | head -20; exit 1; }
echo "cl build ok"; $S/next-check4.sh
