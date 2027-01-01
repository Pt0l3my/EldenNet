S=/tmp/claude-0/s/673202702535/scratchpad; touch $S/verify-78/verify.log; for v in 78; do [ -e $S/c78/seen.$v ] || wc -l < $S/verify-$v/verify.log > $S/c78/seen.$v; done
while true; do for v in 78; do f=$S/verify-$v/verify.log; n=$(cat $S/c78/seen.$v); m=$(wc -l < $f); if [ "$m" -gt "$n" ]; then tail -n +$((n+1)) $f | grep -v "not run" | sed "s/^/[$v] /" | cut -c1-240; echo $m > $S/c78/seen.$v; fi; done
pgrep -f "^bash /tmp.*/c78/(check78|after75)" >/dev/null || { echo "no check is running: $(tail -qn1 $S/verify-78/chain.log 2>/dev/null | tr '\n' ' ')"; break; }
a=$(df -m $S | tail -1 | awk '{print $4}'); [ "$a" -lt 1000 ] && [ ! -e $S/c78/low.txt ] && { echo "disk low: $a MB"; touch $S/c78/low.txt; }; sleep 20; done
