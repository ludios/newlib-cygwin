# When a thread ends, ssp moves the later threads in some tables, but not in all.
# The program's second thread calls called() 50 times, then the first thread
# ends, then the second one calls it 50 times again.
ssp -d 0x100401000 0x100402000 "./native.exe late" >/dev/null 2>&1
n=$(python3.12 count.py $(nm native.exe | awk '$3 == "called" {print $1}'))
[ $n = 100 ] && echo "ok: 100 calls" || echo "BUG: ssp counted $n calls, expected 100"
