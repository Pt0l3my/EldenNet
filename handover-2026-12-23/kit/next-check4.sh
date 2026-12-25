#!/bin/bash
S=${EN_S:?set EN_S to your scratch folder}
nice -n 5 $S/chain4.sh; cat $S/chain.log
grep -q "chain done" $S/chain.log && ! grep -E " (gcc build|lint|release lint|golden|ctest|win build|cl build|cl rest|wine stage|asan build|asan stage exit) [1-9]" $S/chain.log && $S/after5.sh
