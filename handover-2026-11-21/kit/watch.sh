S=/tmp/claude-0/s/673202702535/scratchpad; touch $S/verify-76/verify.log; for v in 76; do [ -e $S/p76/seen.$v ] || wc -l < $S/verify-$v/verify.log > $S/p76/seen.$v; done
while true; do for v in 76; do f=$S/verify-$v/verify.log; n=$(cat $S/p76/seen.$v); m=$(wc -l < $f); if [ "$m" -gt "$n" ]; then tail -n +$((n+1)) $f | grep -v "not run" | sed "s/^/[$v] /" | cut -c1-240; echo $m > $S/p76/seen.$v; fi; done
pgrep -f "^bash /tmp.*/p76/(check76|after75)" >/dev/null || { echo "no check is running: $(tail -qn1 $S/verify-76/chain.log 2>/dev/null | tr '\n' ' ')"; break; }
a=$(df -m $S | tail -1 | awk '{print $4}'); [ "$a" -lt 1000 ] && [ ! -e $S/p76/low.txt ] && { echo "disk low: $a MB"; touch $S/p76/low.txt; }; sleep 20; done
