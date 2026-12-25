#!/bin/bash
S=${EN_S:?set EN_S to your scratch folder}; B=$S/build-home/src
echo 4 > /proc/$$/autogroup
cd $B/en-overlay; EN_UPDATE_FIXTURES=1 ./en_overlay_tests -tc="space: the fixture states*" > $S/tt/fix.txt 2>&1; echo "fixtures $?"
( cd $B/en-overlay; ./en_overlay_tests > $S/tt/ov.txt 2>&1; echo "overlay $?"; tail -n 3 $S/tt/ov.txt ) &
( cd $B/eldennet; ./en_shell_tests > $S/tt/sh.txt 2>&1; echo "shell $?"; tail -n 3 $S/tt/sh.txt ) &
( cd $B/en-augur; ./en_augur_tests > $S/tt/au.txt 2>&1; echo "augur $?"; tail -n 3 $S/tt/au.txt ) &
wait; echo "ovtests done"
