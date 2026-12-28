S=/tmp/claude-0/s/938000856885/scratchpad; cd /home/user/DataPiler
part() { r=0; for t in $(cat $S/tc/h$1); do timeout 100 python3 -I -m unittest discover -s tests -p "$t" >> $S/logs/dp-h$1.log 2>&1 || { r=1; echo "FAILED $t"; }; done; echo "part $1: $r, $(grep -o "^Ran [0-9]*" $S/logs/dp-h$1.log | awk '{s+=$2} END {print s}') tests"; }
rm -f $S/logs/dp-h?.log; part 1 & part 2 & part 3 & wait
