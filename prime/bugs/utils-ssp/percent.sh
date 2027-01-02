# The percentages of -l are wrong after 42949672 steps. As that many take hours
# in this VM, gdb adds 50 million to both counters at the end. ssp-symbols.exe is
# ssp.exe with symbols. To make it, in prime/bugs:
#	src=$(readlink -f ../..); build=~/.cache/newlib-cygwin-build/${src//\//%}
#	docker run --rm -v "$src:/src" -v "$build:/build" newlib-cygwin-build make -C /build/x86_64-pc-cygwin/winsup/utils ssp.exe
#	cp "$build/x86_64-pc-cygwin/winsup/utils/ssp.exe" /tmp/ssp-symbols.exe; ./run -p /tmp/ssp-symbols.exe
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
