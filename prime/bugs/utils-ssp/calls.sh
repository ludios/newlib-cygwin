# ssp compares each step with the last one, even if that was in another thread.
for mode in calls1 calls; do
	ssp -d 0x100401000 0x100402000 "./native.exe $mode" >/dev/null 2>&1
	n=$(python3.12 count.py $(nm native.exe | awk '$3 == "called" {print $1}'))
	case $mode in calls1) who="one thread" ;; *) who="two threads" ;; esac
	[ $n = 400 ] && echo "ok: $who: 400 calls" || echo "BUG: $who: ssp counted $n calls, expected 400"
done
