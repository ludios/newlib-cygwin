# Lines of 1024 bytes or more must arrive completely.
rm -f ll.cat; x=$(printf 'a%.0s' $(seq 1500))
printf '$set 1\n1 start\\\n%s\n' "$x" > ll.msg
err=$(gencat ll.cat ll.msg 2>&1); st=$?
n=$(tail -c +45 ll.cat | tr -d '\0' | wc -c)
[ $st = 0 ] && [ $n = 1505 ] && echo "ok: message has $n bytes" || echo "BUG: message has $n bytes (expected 1505), exit status $st, stderr '$err'"
rm -f ll.cat; printf '$set 1\n1 %s\n' "$x" > ll.msg
gencat ll.cat ll.msg 2> /dev/null; st=$?
n=$(tail -c +45 ll.cat | tr -d '\0' | wc -c)
[ $st = 0 ] && [ $n = 1500 ] && echo "ok: message has $n bytes" || echo "BUG: message on one line has $n bytes in the catalog (expected 1500), exit status $st"
