#!/bin/bash
# The whole suite under ASan and UBSan, four jobs at a time: en_tools_tests in three parts of one
# case and the other cases in eight ranges (its temp folders are random, so parts don't meet; the last range is open,
# so a new case is never left out), en_core_tests in four parts by source folder (it took 728 s whole), the probes, and
# the rest in one ctest. Same tests as `ctest -E en_pages_browser`.
S=${EN_S:?set EN_S to your scratch folder}; B=$S/build-asan; O=$S/asan-parts; L=$S/chain.log
rm -rf $O; mkdir -p $O; export ASAN_OPTIONS=detect_leaks=1 B O
T=$B/src/en-tools/en_tools_tests; K=$B/src/en-core/en_core_tests
P1='*recorded run every scripted conversation*'; P2='*world trims around the general*'; P3="*the pre-screen's terms*"
export T K P1 P2 P3
part() {
  case $1 in
    scripted) "$T" -tc="$P1" ;;
    trims) "$T" -tc="$P2" ;;
    screen) "$T" -tc="$P3" ;;
    others*) i=${1#others}; [ "$i" = 7 ] && last=9999 || last=$((i * 9 + 9))
      "$T" -tce="$P1,$P2,$P3" -f=$((i * 9 + 1)) -l=$last ;;
    probes) (cd "$B" && ctest --output-on-failure -R '^en_tools_probes$') ;;
    core-rest) (cd "$B/src/en-core" && "$K" -sfe='*/tests/content/*,*/tests/knowledge/*,*/tests/schedule/*') ;;
    core-*) (cd "$B/src/en-core" && "$K" -sf="*/tests/${1#core-}/*") ;;
    rest) (cd "$B" && ctest --output-on-failure -E '^(en_pages_browser|en_tools_tests|en_tools_probes|en_core_tests)$') ;;
  esac > "$O/$1.log" 2>&1
  echo "$1 $? $SECONDS s" >> "$O/exit.txt"
}
export -f part
cd "$B/src/en-tools" || exit 1
printf '%s\n' core-content core-knowledge core-schedule core-rest scripted probes rest others{0..7} trims screen | xargs -P4 -I{} bash -c 'part {}'
bad=$(awk '$2!=0' $O/exit.txt | wc -l); n=$(wc -l < $O/exit.txt)
cases=$(grep -h 'test cases:' $O/scripted.log $O/trims.log $O/screen.log $O/others*.log | awk -F'[:|]' '{s+=$3} END{print s}')
core=$(grep -h 'test cases:' $O/core-*.log | awk -F'[:|]' '{s+=$3} END{print s}')
echo "$(date +%H:%M:%S) asan stage: $n parts of 17, $bad failed; en_tools_tests cases $cases; en_core_tests cases $core; $(grep -h 'tests passed' $O/*.log | tr '\n' ';')" >> $L
[ $bad -eq 0 ] && [ $n -eq 17 ] && [ "$core" -eq "$("$K" -c | awk '/unskipped/{print $NF}')" ]
