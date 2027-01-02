# strace -b with 2 MB or more overflows the stack.
strace -b 4194304 -o /tmp/o true; s=$?
[ $s = 0 ] && echo "ok" || echo "BUG: strace -b 4194304 crashed (exit status $s, $(wc -l < /tmp/o) lines of output), expected exit status 0"
