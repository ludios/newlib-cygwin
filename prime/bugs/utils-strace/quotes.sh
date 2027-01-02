# Double quotes in arguments get lost.
got=$(strace -o /dev/null printf '%s' '{"a": "b  c"}')
[ "$got" = '{"a": "b  c"}' ] && echo "ok: $got" || echo "BUG: strace printf %s '{\"a\": \"b  c\"}' printed $got, expected {\"a\": \"b  c\"}"
