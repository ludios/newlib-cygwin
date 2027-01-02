# regtool -v check doesn't print the name of the key
K=/HKCU/Software/winsup-bugs/utils-regtool
regtool add /HKCU/Software/winsup-bugs; regtool add $K 2>/dev/null
a=$(regtool -v check $K); [ "$a" = "key $K exists" -o "$a" = "key ${K//\//\\} exists" ] && echo ok || echo "BUG: regtool -v check $K: '$a', expected 'key $K exists'"
