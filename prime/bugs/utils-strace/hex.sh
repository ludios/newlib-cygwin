# strace -H overwrites the times.
strace -H -d -o /tmp/o sleep 1
l=$(grep -a '\[main\]' /tmp/o | tail -n 1)
echo "$l" | grep -q '^0000[0-9a-f]* *[0-9]\{7\} \[main\]' && echo "ok: $l" || echo "BUG: $l, expected a time of 7 digits after the hex number"
