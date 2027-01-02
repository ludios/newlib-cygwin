# regtool -e get expands into a buffer of half the size
K=/HKCU/Software/winsup-bugs/utils-regtool
regtool add /HKCU/Software/winsup-bugs; regtool add $K 2>/dev/null
for v in 'x' 'system32\drivers\etc\hosts' "$(printf 'abcdefghij%.0s' {1..200})"; do
regtool -e set $K/exp "%SystemRoot%\\$v"; a=$(regtool -e get $K/exp); s=$?; e="$(cygpath -w "$SYSTEMROOT")\\$v"
[ "${a,,}" = "${e,,}" ] && echo ok || echo "BUG: regtool -e get: exit status $s, ${#a} characters, '${a:0:60}', expected ${#e} characters, '${e:0:60}'"
done
