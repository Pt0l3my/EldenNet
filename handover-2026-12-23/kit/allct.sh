#!/bin/bash
# Every registered test of the Linux build, the core suite aside (corefiles.py runs that); ends "allct done".
S=${EN_S:?set EN_S to your scratch folder}; echo 5 > /proc/$$/autogroup
cmake --build $S/build-home -j4 > $S/bh.log 2>&1; echo "build $?"
cd $S/build-home && ctest -j3 -E "^en_core_tests$" --output-on-failure --timeout 1500 > $S/allct.log 2>&1; echo "ctest $?"
grep -E "tests passed|\*\*\*|Failed" $S/allct.log | tail -12
echo "allct done"
