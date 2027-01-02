# The lines about Windows events aren't flushed, so they come late, or get lost if strace is killed.
strace -o /tmp/o ping -n 6 127.0.0.1 > /dev/null & s=$!
sleep 4; a=$(wc -l < /tmp/o); wait; b=$(wc -l < /tmp/o)
[ $a -ge $((b * 2 / 3)) ] && echo "ok: $a of $b" || echo "BUG: after 4 s, the log had $a complete lines, at the end $b, though nearly all events were in the first second"
