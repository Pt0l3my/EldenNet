#!/bin/bash
# the cases that need a GraceUI test build and that the whole check leaves out: grace.sh LANE OF [names...]  (B: a built tree; its sources' folder is R)
S=/tmp/claude-0/s/673202702535/scratchpad; R=${R:-$S/c78/wt}; B=${B:-$R/build-v-rel}; G=${G:-/home/user/pt0l3my/graceui/build-cl-test/GraceUI/graceui.dll}
k=$1; of=$2; shift 2; unset TMPDIR; p=$S/c78/pfx$k; w=$S/c78/g$k; mkdir -p $w $S/c78/glog; [ -d $p ] || cp -a $S/pfx/base $p
T=$R/tests/fakegame; SET=(--set engine=$B/src/en-tools/eldennet-engine.exe --set leads=$T/derive-leads.toml --set galtest=$B/tests/galtest/galtest.dll --set gallayout=$T/gal-layout.toml.in --set launcher=$B/src/en-launcher/eldennet-launcher.exe --set eldennet=$B/src/eldennet/eldennet.dll --set eldennet_probe=$B/src/eldennet/probe/eldennet.dll --set graceui=$G)
add() { local f=$(find $B -name "$2" -not -path "*/CMakeFiles/*" | head -1); [ -n "$f" ] && { SET+=(--set $1=$f); HAVE="$HAVE,$1"; }; }
HAVE=eldennet,eldennet_probe,engine,launcher,galtest,gallayout,leads,pictures,graceui
add loader fakeloader.exe; add devkit_child eldennet-devkit.exe; add reader_check eldennet_reader_check.exe; add dashboard eldennet-dashboard.exe; add off_game_host eldennet_off_game_host.exe; add hand_writer eldennet-hand.dll
f=$(find $B -path "*hand/eldennet.dll" | head -1); [ -n "$f" ] && { SET+=(--set eldennet_hand=$f); HAVE="$HAVE,eldennet_hand"; }
f=$(find $B -path "*fake-graceui/graceui.dll" | head -1); [ -n "$f" ] && { SET+=(--set fake_graceui=$f); HAVE="$HAVE,fake_graceui"; }
cd $R; HV=$(grep -m1 "^HAVE = " tools/verify/verify.py | cut -d'"' -f2); L=("$@"); H="python3 -B tests/fakegame/harness.py list --toolchain clang-cl --have"
[ ${#L[@]} -gt 0 ] || mapfile -t L < <(comm -23 <($H "$HAVE" | sort) <($H "$HV" | sort))
[ -n "$LIST" ] && { printf "%s\n" "${L[@]}"; exit 0; }
n=0; for c in "${L[@]}"; do n=$((n+1)); [ $((n % of)) = $((k % of)) ] || continue; grep -qx "$c PASS" $S/c78/grace.txt 2>/dev/null && continue
  timeout 900 nice python3 -B $T/harness.py run --toolchain clang-cl --wine /usr/lib/wine/wine64 --xvfb-run /usr/bin/xvfb-run --prefix $p --work $w "${SET[@]}" --exe $B/tests/fakegame/fakegame.exe --vehprobe $B/tests/vehprobe/vehprobe.dll $c > $S/c78/glog/$c.log 2>&1 && echo "$c PASS" >> $S/c78/grace.txt || echo "$c FAILED $(grep -m1 FAIL $S/c78/glog/$c.log | cut -c1-200)" >> $S/c78/grace.txt
done; echo "lane $k done" >> $S/c78/grace.txt
