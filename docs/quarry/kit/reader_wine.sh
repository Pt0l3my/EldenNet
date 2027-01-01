S=/tmp/claude-0/s/938000856885/scratchpad; cd /home/user/en-area; unset TMPDIR DISPLAY; export WINEDEBUG=-all
(cd build-cl/devkit && WINEPREFIX=$S/lane-q0 timeout 900 /usr/lib/wine/wine64 en_devkit_tests.exe > $S/logs/dkr-tests.out 2>&1; echo "exit $?" >> $S/logs/dkr-tests.out) &
(WINEPREFIX=$S/lane-q1 python3 -I devkit/tests/library_test.py --library build-cl/devkit/en-dk-tested.dll --checker build-cl/devkit/en_devkit_library_check.exe --work $S/tc/lib/wwr --wine /usr/lib/wine/wine64 --oodle $PWD/build-cl/devkit/standin/oo2core_6_win64.dll --only-checker > $S/logs/dkr-lib.out 2>&1; echo "exit $?" >> $S/logs/dkr-lib.out) &
(WINEPREFIX=$S/lane-q2 timeout 900 python3 -I devkit/tests/child_test.py --child build-cl/devkit/eldennet-devkit.exe --work $S/tc/sp/wr --wine /usr/lib/wine/wine64 --oodle $PWD/build-cl/devkit/standin/oo2core_6_win64.dll > $S/logs/dkr-child.out 2>&1; echo "exit $?" >> $S/logs/dkr-child.out) &
wait; tail -n 2 $S/logs/dkr-tests.out $S/logs/dkr-lib.out $S/logs/dkr-child.out > $S/logs/dkr-wine.out; echo "exit 0" >> $S/logs/dkr-wine.out

grep -h "^exit" $S/logs/dkr-tests.out $S/logs/dkr-lib.out $S/logs/dkr-child.out | tr "\n" " " > $S/logs/r/reader.sum
