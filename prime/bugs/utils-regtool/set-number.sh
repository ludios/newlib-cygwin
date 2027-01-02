# regtool set stores other numbers than what it got, and reports success
K=/HKCU/Software/winsup-bugs/utils-regtool
regtool add /HKCU/Software/winsup-bugs; regtool add $K 2>/dev/null
t () { regtool $1 set $K/num $2; s=$?; a=$(regtool $3 get $K/num); [ $s != 0 -o "$a" = "$2" ] && echo "ok: $1 $2" || echo "BUG: regtool $1 set KEY $2: exit status $s, stores '$a', expected $4"; }
t -d hello '' 'an error'; t -d 12abc '' 'an error'; t -d 4294967301 '' 'an error'
t -b 0a00000000000000 -b 'an error, as for 0a00000000000001'; t '' 12345678901234567890123 '' 'the string or an error'
regtool -b set $K/num 0a00000000000001
regtool set $K/num 10 20 30; s=$?; a=$(regtool get $K/num | tr '\n' ' ')
[ "$a" = "10 20 30 " ] && echo ok || echo "BUG: regtool set KEY 10 20 30: exit status $s, stores '$a', expected a multi-string '10 20 30'"
