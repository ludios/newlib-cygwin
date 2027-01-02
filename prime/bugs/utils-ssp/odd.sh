# If high_pc - low_pc is odd, gprof reads all calls from a wrong offset.
lo=0x$(nm native.exe | awk '$3 == "called" {print $1}')
for len in 32 33; do
	ssp -d $lo $(printf 0x%x $((lo + len))) "./native.exe calls1" >/dev/null 2>&1
	out=$(gprof -b -q native.exe gmon.out | grep "400/")
	[ -n "$out" ] && echo "ok: range of $len bytes: $out" || echo "BUG: range of $len bytes: gprof shows no calls of called(), expected 400"
done
