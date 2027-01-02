# The tables of threads have 100 entries, which nobody checks.
out=$(ssp -d 0x100401000 0x100402000 "./native.exe threads" 2>/dev/null)
case $out in
*"create thread"*|*"exit thread"*) echo "BUG: ssp was verbose without -v, because a thread's ID overwrote a variable" ;;
esac
case $out in
*"total cycles"*) echo "ok: ssp worked" ;;
*) echo "BUG: ssp crashed when the program had 120 threads" ;;
esac
echo 'run -d 0x100401000 0x100402000 "./native.exe threads"' > /tmp/g
gdb -q -batch -x /tmp/g ssp 2>&1 | grep -A1 SIGSEGV
