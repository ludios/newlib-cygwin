# regtool loses what the locale's charset can't represent, and reports success
K=/HKCU/Software/winsup-bugs/utils-regtool; export LC_ALL=en_US.UTF-8
regtool add /HKCU/Software/winsup-bugs; regtool add $K 2>/dev/null; regtool add $K/loc; regtool set $K/loc/price 'costs 5 €'; regtool set $K/loc/€ x
a=$(LC_ALL=C regtool get $K/loc/price); s=$?
[ $s != 0 -o -n "$a" ] && echo ok || echo "BUG: LC_ALL=C regtool get: exit status $s, prints '$a', expected 'costs 5 ?' or an error"
LC_ALL=C regtool list $K/loc | od -c
