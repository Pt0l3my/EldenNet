#!/bin/bash
# The whole Linux round on the tree as it stands: round17, then every registered test but the suites it ran.
S=${EN_S:?set EN_S to your scratch folder}; echo 5 > /proc/$$/autogroup
W=3 $S/round17.sh > $S/round.out 2>&1
cmake --build $S/build-home -j4 > $S/bh.log 2>&1; echo "build $?"
cd $S/build-home && ctest -j3 -E "^(en_core_tests|en_tools_tests|en_llm_tests|en_proto_tests|en_augur_tests|en_shell_tests)$" --output-on-failure --timeout 1500 > $S/allct.log 2>&1; echo "ctest $?"
grep -hE " exit " $S/r17/*.txt; grep -E "tests passed|\(Failed\)" $S/allct.log
echo "both done"
