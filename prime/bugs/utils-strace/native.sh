# Arguments of native programs: backslashes before quotes. Compile nargs.c with
# x86_64-w64-mingw32-gcc first, and put it there with ./run -p
want=$(./nargs 'C:\Program Files\' 'a\"b c' d); got=$(strace -o /dev/null ./nargs 'C:\Program Files\' 'a\"b c' d)
[ "$got" = "$want" ] && echo "ok: $got" || echo "BUG: under strace, a native program got $got, expected $want"
