# ssp crashes at the end if it can't create gmon.out.
mkdir -p ro; chmod 555 ro; cd ro
out=$(ssp -l -d 0x100401000 0x100402000 "../native.exe calls1" 2>/dev/null)
case $out in
*"DLL Name"*) echo "ok: ssp printed the table of DLLs" ;;
*) echo "BUG: ssp crashed before it printed the table of DLLs, without a message" ;;
esac
echo 'run -l -d 0x100401000 0x100402000 "../native.exe calls1"' > /tmp/g
gdb -q -batch -x /tmp/g ssp 2>&1 | grep -A1 SIGSEGV
cd ..; rmdir ro
