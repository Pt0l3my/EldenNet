S=/tmp/claude-0/s/673202702535/scratchpad; touch $S/verify-77/verify.log; for v in 77; do [ -e $S/c77/seen.$v ] || wc -l < $S/verify-$v/verify.log > $S/c77/seen.$v; done
while true; do for v in 77; do f=$S/verify-$v/verify.log; n=$(cat $S/c77/seen.$v); m=$(wc -l < $f); if [ "$m" -gt "$n" ]; then tail -n +$((n+1)) $f | grep -v "not run" | sed "s/^/[$v] /" | cut -c1-240; echo $m > $S/c77/seen.$v; fi; done
pgrep -f "^bash /tmp.*/c77/(check77|after75)" >/dev/null || { echo "no check is running: $(tail -qn1 $S/verify-77/chain.log 2>/dev/null | tr '\n' ' ')"; break; }
a=$(df -m $S | tail -1 | awk '{print $4}'); [ "$a" -lt 1000 ] && [ ! -e $S/c77/low.txt ] && { echo "disk low: $a MB"; touch $S/c77/low.txt; }; sleep 20; done
