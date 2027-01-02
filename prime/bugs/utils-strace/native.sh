# Arguments of native programs: backslashes before quotes. (After nargs.c)
want=$(./nargs 'C:\Program Files\' 'a\"b c' d); got=$(strace -o /dev/null ./nargs 'C:\Program Files\' 'a\"b c' d)
[ "$got" = "$want" ] && echo "ok: $got" || echo "BUG: under strace, a native program got $got, expected $want"
