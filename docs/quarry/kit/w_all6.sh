#!/bin/bash
# The whole suites, clang-cl first, then GCC and MinGW; what fails at the source checks stops it at once.
S=/tmp/claude-0/s/938000856885/scratchpad; L=$S/logs/r
# One run at a time, the parts of one that was stopped included: they hold the lock too. To stop a run: kill -- -$(cat $L/group)
exec 9> $S/w_all6.lock; flock -n 9 || { echo "a run, or a part of one, still holds the lock"; exit 1; }
echo $$ > $L/group
cd /home/user/en-area; unset TMPDIR DISPLAY; export WINEDEBUG=-all
git rev-parse --short HEAD > $L/head
ninja -k 0 -C build-cl -j4 > $L/cl-build.log 2>&1; echo "cl build $? warnings $(grep -c warning: $L/cl-build.log) $(date +%T)" > $L/cl-build.sum
grep -q "build 0" $L/cl-build.sum || { echo "failed at the build" > $L/all.sum; exit 1; }
(cd build-cl && ctest -R 'dll_checks|imports|lint' --output-on-failure > $L/checks.out 2>&1); echo "source checks $? $(grep 'tests passed' $L/checks.out)" > $L/checks.sum
grep -q "checks 0" $L/checks.sum || { echo "failed at the source checks" > $L/all.sum; exit 1; }
(nice ninja -C build -j2 > $L/gcc-build.log 2>&1; echo "gcc build $? warnings $(grep -c warning: $L/gcc-build.log) $(date +%T)" > $L/gcc-build.sum
 nice ninja -C build-win -j3 > $L/win-build.log 2>&1; echo "win build $? warnings $(grep -c warning: $L/win-build.log) $(date +%T)" > $L/win-build.sum) &
python3 -I $S/wine_suite.py /home/user/en-area/build-cl $L/cl --lanes 5 > $L/cl.out 2>&1; echo "cl suite $? $(tail -1 $L/cl.out | cut -c1-300) $(date +%T)" > $L/cl.sum
wait
(cd build && ctest -j4 --timeout 900 --output-on-failure > $L/gcc.out 2>&1); echo "gcc suite $? $(grep 'tests passed' $L/gcc.out) $(date +%T)" > $L/gcc.sum
python3 -I $S/wine_suite.py /home/user/en-area/build-win $L/win --lanes 5 > $L/win.out 2>&1; echo "win suite $? $(tail -1 $L/win.out | cut -c1-300) $(date +%T)" > $L/win.sum
echo "done" > $L/all.sum
