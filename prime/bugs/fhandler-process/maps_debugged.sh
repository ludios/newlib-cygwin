# "cat /proc/PID/maps" while a debugger has stopped PID. On Linux, this works.
sleep 60 & p=$!; sleep 1
cat > /tmp/g.sh <<END
cat /proc/$p/maps > /tmp/maps.out &
c=\$!
i=0
while [ \$i -lt 10 ] && kill -0 \$c 2> /dev/null; do sleep 1; i=\$((i+1)); done
if kill -0 \$c 2> /dev/null; then
  kill -KILL \$c; sleep 3
  ps | grep -q bin/cat && k=", not even SIGKILL ends it"
  echo "BUG: cat has read \$(wc -c < /tmp/maps.out) bytes of /proc/$p/maps after 10 s\$k"
else
  echo "ok: cat has read \$(wc -c < /tmp/maps.out) bytes of /proc/$p/maps"
fi
END
gdb -batch -ex "attach $(cat /proc/$p/winpid)" -ex "shell sh /tmp/g.sh" > /tmp/g.out 2>&1
grep "^BUG\|^ok" /tmp/g.out
kill $p
