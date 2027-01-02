# The percentages of -l are wrong after 42949672 steps. As that many take hours
# in this VM, gdb adds 50 million to both counters at the end. ssp-symbols.exe is
# the same ssp.exe with symbols.
cat > /tmp/g <<'X'
break fclose
run -l -d 0x100401000 0x100402000 "./native.exe calls1"
set var *(int *) ((char *) &dll_info + 8) += 50000000
set var *(int *) &opcode_count += 50000000
delete
continue
X
out=$(gdb -q -batch -x /tmp/g ./ssp-symbols.exe 2>&1 | grep "calls1$" | tail -1)
case $out in
*" 99%"*|*100%*) echo "ok: $out" ;;
*) echo "BUG: $out, expected 99%" ;;
esac
