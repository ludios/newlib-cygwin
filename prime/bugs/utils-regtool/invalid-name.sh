# regtool remove KEY/NAME deletes KEY itself if NAME isn't valid in the locale's charset
K=/HKCU/Software/winsup-bugs/utils-regtool; export LC_ALL=en_US.UTF-8
regtool add /HKCU/Software/winsup-bugs; regtool add $K 2>/dev/null; regtool add $K/inv; regtool set $K/inv/keep important
regtool remove $K/inv/$'K\344se'; s=$?
if regtool -q check $K/inv; then echo "ok: the key still exists, exit status of remove $s"
else echo "BUG: remove .../inv/K\\344se: exit status $s, and .../inv is gone; expected an error, and .../inv still there"; fi
regtool add $K/inv; regtool set $K/inv/ default
regtool set $K/inv/str $'K\344se'; s=$?
[ $s != 0 ] && echo ok || echo "BUG: set .../str K\\344se: exit status $s, stores '$(regtool get $K/inv/str)', expected an error"
regtool set $K/inv/$'K\344se' oops; s=$?
[ "$(regtool get $K/inv/)" = default ] && echo ok || echo "BUG: set .../K\\344se oops: exit status $s, default value is now '$(regtool get $K/inv/)', expected 'default'"
