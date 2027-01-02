# strace -q PROGRAM prints the messages that it should suppress.
n=$(strace -q -o /dev/null true 2>&1 | grep -c tached); m=$(strace -o /dev/null true 2>&1 | grep -c tached)
[ $n = 0 ] && echo ok || echo "BUG: with -q, strace true printed $n messages about attaching, without -q $m, expected 0 with -q"
