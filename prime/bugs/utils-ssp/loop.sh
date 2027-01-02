# The counters have 16 bits and wrap around. The program runs a loop of two
# instructions 65636 times. This takes about 2 minutes.
out=$(ssp -d 0x100401000 0x100402000 "./native.exe loop" 2>/dev/null | grep "total cycles")
n=${out##* }
[ $n -ge 131000 ] && echo "ok: $out" || echo "BUG: $out, expected at least 131272 counted cycles"
gprof -b -p native.exe gmon.out | grep -E "name|loop"
