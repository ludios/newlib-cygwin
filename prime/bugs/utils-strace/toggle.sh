# strace -T always fails.
sleep 10 & p=$!
strace -q -p $p -o /dev/null & sleep 2
strace -T -p $p && echo "ok: strace -T -p $p succeeded" || echo "BUG: strace -T -p $p failed, expected success (Windows pid $(cat /proc/$p/winpid))"
kill $p; wait
