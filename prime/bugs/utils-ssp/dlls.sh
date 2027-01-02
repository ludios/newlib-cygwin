# The table of DLLs has 100 entries, which nobody checks or frees.
out=$(ssp -d 0x100401000 0x100402000 "./native.exe dlls" 2>/dev/null)
case $out in
*"total cycles"*) echo "ok: ssp worked" ;;
*) echo "BUG: ssp crashed when the program loaded and unloaded a DLL 120 times" ;;
esac
echo 'run -d 0x100401000 0x100402000 "./native.exe dlls"' > /tmp/g
gdb -q -batch -x /tmp/g ssp 2>&1 | grep -A1 SIGSEGV
