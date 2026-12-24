#!/bin/bash
# One whole round of the Linux tests on copies of the binaries: the tools tests in parts, then the core suite and the rest.
S=${EN_S:?set EN_S to your scratch folder}; B=$S/build-home/src; R=$S/r17; echo 5 > /proc/$$/autogroup
rm -rf $R; mkdir -p $R/bin; cp $B/en-tools/en_tools_tests $B/en-tools/eldennet-engine $B/en-core/en_core_tests $R/bin/
cd $B/en-tools
( $R/bin/en_tools_tests -tc="oracle*" > $R/oracle.txt 2>&1; echo "oracle exit $?" >> $R/oracle.txt ) &
( $R/bin/en_tools_tests -tc="*recorded run every scripted conversation*" > $R/rec.txt 2>&1; echo "rec exit $?" >> $R/rec.txt ) &
( $R/bin/en_tools_tests -tce="oracle*,*recorded run every scripted conversation*" > $R/rest.txt 2>&1; echo "rest exit $?" >> $R/rest.txt ) &
wait
cd $S/lcwt; python3 -I $S/corefiles.py $R/bin/en_core_tests ${W:-4} > $R/core.txt 2>&1; echo "core exit $?" >> $R/core.txt
for t in en-llm/en_llm_tests en-proto/en_proto_tests en-augur/en_augur_tests eldennet/en_shell_tests; do n=$(basename $t); (cd $B/$(dirname $t); ./$n > $R/$n.txt 2>&1; echo "$n exit $?" >> $R/$n.txt); done
echo "round17 done"
