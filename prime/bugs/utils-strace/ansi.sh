# Arguments, program names and -o names lose characters that aren't in the ANSI codepage.
export LC_ALL=C.UTF-8
got=$(strace -o /dev/null printf '%s' 日本)
[ "$got" = 日本 ] && echo "ok: $got" || echo "BUG: strace printf %s 日本 printed $got, expected 日本"
strace -o /tmp/日本.txt true; echo "strace -o /tmp/日本.txt true: exit status $?"
