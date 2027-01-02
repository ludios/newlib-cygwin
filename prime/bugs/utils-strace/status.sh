# strace returns the exit status of the last process, not that of the program.
check () { want=$1; shift; "$@"; got=$?; [ $got = $want ] && echo "ok: $* returned $got" || echo "BUG: $* returned $got, expected $want"; }
check 3 strace -o /dev/null sh -c 'sleep 1 & exit 3'
check 137 strace -o /dev/null sh -c 'kill -9 $$'
check 3 strace -o /dev/null -w sh -c 'exit 3'
