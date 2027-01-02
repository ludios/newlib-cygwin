# cygcheck -s with low integrity, which Windows gives a program whose file has
# the label "Low". The same copy without the label shows that it ends normally.
rm -f /bin/cclow.exe; cp /bin/cygcheck.exe /bin/cclow.exe
ulimit -c 0
run () {
  /bin/cclow.exe -s < /dev/null > /tmp/low.txt 2>&1 & pid=$!
  for ((i = 0; i < $1; i++)); do kill -0 $pid 2>/dev/null || break; sleep 1; done
  if kill -0 $pid 2>/dev/null; then
    cpu=$(awk '{ print int (($14 + $15) / 1000) }' /proc/$pid/stat)
    kill -9 $pid; wait $pid 2>/dev/null; return 1
  fi
  wait $pid
}
run 60 && echo "medium integrity: ended after $i s" || echo "medium integrity: didn't end, the test is useless"
/cygdrive/c/Windows/System32/icacls "$(cygpath -w /bin/cclow.exe)" /setintegritylevel Low > /dev/null
if run 60; then echo "ok: low integrity: ended after $i s"
else echo "BUG: with low integrity, cygcheck -s still runs after $i s, with $cpu s of CPU time, and never ends; expected: it ends, as with medium integrity"; fi
rm -f /bin/cclow.exe
