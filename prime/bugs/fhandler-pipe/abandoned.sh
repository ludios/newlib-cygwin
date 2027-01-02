out=$( (echo a; sleep 3; echo b) | (timeout 1 cat; cat) 2>&1); [ "$out" = $'a\nb' ] && echo ok || echo "BUG got: $out; expected: a, b"
