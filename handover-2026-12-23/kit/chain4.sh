#!/bin/bash
# The three-toolchain check, then two heap checks for the exit error: Wine's heap channel on the clang-cl units, and
# the suite under AddressSanitizer with UndefinedBehaviorSanitizer (Clang, Linux).
S=${EN_S:?set EN_S to your scratch folder}; E=/home/user/eldennet-engine; L=$S/chain.log
: > $L; cd $E
say() { echo "$(date +%H:%M:%S) $*" >> $L; }
cmake --build build-gcc -j4 > $S/gcc.log 2>&1; say "gcc build $?"
./build-gcc/src/en-tools/eldennet-engine lint --knowledge content/eldenring --states tests/fixtures/flagstates > $S/lint.log 2>&1; say "lint $? $(tail -1 $S/lint.log)"
./build-gcc/src/en-tools/eldennet-engine lint --knowledge content/eldenring --states tests/fixtures/flagstates --release > $S/lintr.log 2>&1
# A release refuses the seven cards until the owner has read them (O166): only those seven errors are let through here.
all=$(grep -c " error " $S/lintr.log); cards=$(grep -c "^KN10 error archetypes/[a-z_]*\.toml:[0-9]*: review: is still to come" $S/lintr.log)
[ "$all" = 7 ] && [ "$cards" = 7 ]; say "release lint $? cards to come $cards of $all errors; $(tail -1 $S/lintr.log)"
./build-gcc/src/en-tools/eldennet-engine golden check --unlock content/eldenring --states tests/fixtures/flagstates --golden tests/knowledge/golden/unlock.txt > $S/golden.log 2>&1; say "golden $? $(tail -1 $S/golden.log)"
(cd build-gcc && ctest -j4 --output-on-failure > $S/ctest.log 2>&1); say "ctest $? $(grep 'tests passed' $S/ctest.log) skipped: $(grep -oE '[a-z_.A-Z0-9-]+ \(Skipped\)' $S/ctest.log | sort -u | tr '\n' ' ')"
cmake --build build-win -j4 > $S/win.log 2>&1; say "win build $?"
cmake --build build-cl -j4 > $S/cl.log 2>&1; say "cl build $?"
$S/clrest.sh > $S/clrest.log 2>&1; say "cl rest $? $(grep 'tests passed' $S/clrest.log)"
# The Windows units of both trees and Wine's heap channel (every heap call that meets a bad pointer or a damaged block
# says so), in four lanes.
python3 -I $S/winepar.py $E 4 > $S/winepar.log 2>&1; say "wine stage $? $(tail -1 $S/winepar.log)"
# AddressSanitizer and UndefinedBehaviorSanitizer over the whole suite.
[ -f $S/build-asan/CMakeCache.txt ] || cmake -S $E -B $S/build-asan -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_C_COMPILER=clang-18 -DCMAKE_CXX_COMPILER=clang++-18 "-DEN_SANITIZE=address;undefined" > $S/asan-cfg.log 2>&1
cmake --build $S/build-asan -j4 > $S/asan-build.log 2>&1; say "asan build $?"
$S/asan-stage2.sh; say "asan stage exit $?"
say "chain done"
