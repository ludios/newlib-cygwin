# A write error must be reported.
printf '$set 1\n1 hello\n' > df.msg
err=$(gencat - df.msg 2>&1 > /dev/full); st=$?
[ $st != 0 ] && echo "ok: exit status $st" || echo "BUG: gencat - df.msg > /dev/full: exit status $st (expected 1), stderr '$err'"
