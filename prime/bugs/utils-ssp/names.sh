# Some DLLs have no name in the output of -v and -l.
out=$(ssp -d -v 0x100401000 0x100402000 "./native.exe unc" 2>/dev/null | grep "^load dll")
for name in version.dll winmm.dll; do
	grep -qi "$name" <<< "$out" && echo "ok: $name has its name" || echo "BUG: $name has no name: $(grep ': $' <<< "$out" | tr '\n' ' ')"
done
# Names that are less than 1024 bytes before the end of readable memory
for i in $(seq 15); do
	ssp -d -v 0x100401000 0x100402000 "echo hi" 2>/dev/null | grep "^load dll.*: $"
done | sort | uniq -c
