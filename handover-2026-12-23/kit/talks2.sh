#!/bin/bash
# The talk scenarios that have no result yet, then the shouts' routes, the lint and the goldens; one result file.
S=${EN_S:?set EN_S to your scratch folder}; E=$1; cd $S/lcwt; Q=$S/talksq
ls tests/scenarios/talk/*.toml | grep -v "\.mock\.toml$" | while read f; do b=$(basename $f .toml); [ -f ${f%.toml}.mock.toml ] && ! grep -q "^exit" $Q/$b.txt 2>/dev/null && echo $f; done | xargs -r -P 2 -I{} sh -c 'o='$Q'/$(basename {} .toml).txt; timeout 300 '$E' eval {} --llm mock > $o 2>&1; echo "exit $?" >> $o'
echo "talks: ran $(ls $Q | wc -l), exit not 0: $(grep -L "^exit 0" $Q/* | wc -l), failed expectations: $(grep -LE "(^|[ ,])0 expectations failed" $Q/* | wc -l)"
grep -LE "(^|[ ,])0 expectations failed" $Q/* | head -20
$E eval --barks tests/scenarios/barks > $S/barksq.txt 2>&1; echo "barks $? $(tail -1 $S/barksq.txt)"
$E lint --knowledge content/eldenring --states tests/fixtures/flagstates > $S/lintq.txt 2>&1; echo "lint $? $(tail -1 $S/lintq.txt)"
$E golden check --unlock content/eldenring --states tests/fixtures/flagstates --golden tests/knowledge/golden/unlock.txt 2>&1 | tail -1
$E golden check --pick content/eldenring --states tests/fixtures/flagstates --cases tests/knowledge/pick/cases.toml --golden tests/knowledge/golden/pick.txt 2>&1 | tail -1
echo talks2 done
