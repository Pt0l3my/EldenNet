#!/bin/bash
# What differs, on a newer head: clang-cl's build and the programs named, then GCC and MinGW whole. tail6.sh HEAD CASES…
S=/tmp/claude-0/s/938000856885/scratchpad; L=$S/logs/r; H=$1; shift
exec 9> $S/w_all6.lock; flock -n 9 || { echo "a run, or a part of one, still holds the lock"; exit 1; }
echo $$ > $L/group
cd /home/user/en-area; unset TMPDIR DISPLAY; export WINEDEBUG=-all
git checkout -q --detach $H || { echo "failed at the checkout" > $L/all.sum; exit 1; }
git rev-parse --short HEAD > $L/head
ninja -k 0 -C build-cl -j4 > $L/cl-build.log 2>&1; echo "cl build $? warnings $(grep -c warning: $L/cl-build.log) $(date +%T)" > $L/cl-build.sum
grep -q "build 0" $L/cl-build.sum || { echo "failed at the build" > $L/all.sum; exit 1; }
(cd build-cl && ctest -R 'dll_checks|imports|lint' --output-on-failure > $L/checks.out 2>&1); echo "source checks $? $(grep 'tests passed' $L/checks.out)" > $L/checks.sum
only=(); for c in "$@" $(cd build-cl && ctest -N | sed -n 's/^ *Test *#[0-9]*: //p' | grep -v "^fakegame\."); do only+=(--only "$c"); done
python3 -I $S/wine_suite.py /home/user/en-area/build-cl $L/cl --lanes 5 "${only[@]}" > $L/cl.out 2>&1; echo "cl part $? $(tail -1 $L/cl.out | cut -c1-300) $(date +%T)" > $L/cl.sum
nice ninja -C build -j3 > $L/gcc-build.log 2>&1; echo "gcc build $? warnings $(grep -c warning: $L/gcc-build.log) $(date +%T)" > $L/gcc-build.sum
(cd build && ctest -j4 --timeout 900 --output-on-failure > $L/gcc.out 2>&1); echo "gcc suite $? $(grep 'tests passed' $L/gcc.out) $(date +%T)" > $L/gcc.sum
nice ninja -C build-win -j4 > $L/win-build.log 2>&1; echo "win build $? warnings $(grep -c warning: $L/win-build.log) $(date +%T)" > $L/win-build.sum
python3 -I $S/wine_suite.py /home/user/en-area/build-win $L/win --lanes 5 > $L/win.out 2>&1; echo "win suite $? $(tail -1 $L/win.out | cut -c1-300) $(date +%T)" > $L/win.sum
echo "done" > $L/all.sum
