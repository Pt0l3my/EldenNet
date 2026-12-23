#!/bin/bash
# After the full check: every GraceUI fake-game case, three lanes, when the ASan stage passed.
S=${EN_S:?set EN_S to your scratch folder}
until grep -q "chain done" $S/chain.log; do sleep 5; done
grep -q "asan stage exit 0" $S/chain.log || { echo "asan did not pass"; tail -3 $S/chain.log; exit 1; }
FG_ALL=2 python3 -I $S/fg19par.py /home/user/eldennet-engine/build-cl 3 > $S/fgall.log 2>&1; echo "fg exit $?"; grep -v "exit 0" $S/fgall.log; tail -2 $S/fgall.log
