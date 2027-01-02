# needs ADMIN=1
K=/HKCU/Software/winsup-bugs/utils-regtool
regtool add /HKCU/Software/winsup-bugs; regtool add $K 2>/dev/null; regtool add $K/r 2>/dev/null; regtool set $K/r/a 1; rm -f hive; regtool -v save $K/r hive; regtool unset $K/r/a
a=$(regtool -v restore $K/r hive); regtool get $K/r/a
case $a in *saved*) echo "BUG: regtool -v restore KEY hive: '$a', expected 'key restored from ...'";; *) echo "ok: $a";; esac
