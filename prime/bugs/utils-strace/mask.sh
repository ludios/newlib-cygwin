# Overlapping masks are added, not ORed.
n=$(strace -e -o /tmp/o -m debug true; wc -l < /tmp/o); m=$(strace -e -o /tmp/o -m debug+0x40 true; wc -l < /tmp/o)
[ $((m * 2)) -gt $n ] && echo ok || echo "BUG: -m debug shows $n lines, but -m debug+0x40, the same mask, $m"
