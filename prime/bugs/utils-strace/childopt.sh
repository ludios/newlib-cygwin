# strace -f -p still traces children.
sh -c 'sleep 2; (sleep 1); :' & p=$!
strace -f -p $p -o /tmp/o 2> /dev/null
n=$(grep -a -c '^--- Process [^t]*created' /tmp/o)
[ $n = 1 ] && echo "ok" || echo "BUG: strace -f -p attached to $n processes, expected 1"
