# With -s, each new thread starts at the second byte of its first instruction.
for options in -d "-d -s"; do
	out=$(ssp $options 0x100401000 0x100402000 "./native.exe thread" 2>/dev/null)
	case $out in
	*"thread returned 5"*) echo "ok: ssp $options: the thread returned 5" ;;
	*) echo "BUG: ssp $options: the program crashed in its thread, expected \"the thread returned 5\"" ;;
	esac
done
rm -f trace.ssp
ssp -d -s -t 0x100401000 0x100402000 "./native.exe thread" >/dev/null 2>&1
start=$(nm native.exe | awk '$3 == "simple" {print $1}')
echo "the thread's function begins with:"; objdump -d native.exe | grep -A3 '<simple>:' | tail -3
echo "ssp saw these steps in it:"; grep -A3 -m1 "^$start" trace.ssp
