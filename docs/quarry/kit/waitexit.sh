# waitexit.sh LOG SECONDS: 0 only when the log's last line is "exit 0"
for i in $(seq $2); do l=$(tail -1 "$1"); case "$l" in "exit 0") exit 0;; exit*) echo "$l"; exit 1;; esac; sleep 1; done; echo "not done: $l" | cut -c1-150; exit 2
