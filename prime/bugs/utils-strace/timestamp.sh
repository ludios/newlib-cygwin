# strace -t prints the time since the start of the program, not the time of day.
strace -t -m syscall -o /tmp/o true
now=$(date -u +%H:%M); got=$(grep -a -m1 '\[main\]' /tmp/o | cut -c1-8)
case $got in 00:00:0*) [ "${now%:*}" = 00 ] || echo "BUG: strace -t printed $got, expected about $(date +%H:%M:%S)";; *) echo "ok: $got";; esac
