#!/bin/bash
# wakes at the first failure in a whole round, else when the part named has its result
S=/tmp/claude-0/s/938000856885/scratchpad; L=$S/logs/r; F=$1; seen=${2:-0}
until [ -e $L/$F ] || [ -e $L/all.sum ]; do
  n=$(cat $L/cl.out $L/win.out 2>/dev/null | grep -c "^FAIL"); [ "$n" -gt "$seen" ] && { echo "a failure"; break; }
  sleep 10
done
cat $L/*.sum 2>/dev/null; grep -h "^FAIL" $L/cl.out $L/win.out 2>/dev/null | cut -c1-200; date -u +%H:%M
