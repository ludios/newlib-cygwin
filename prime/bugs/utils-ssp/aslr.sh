# Windows relocates DLLs, so the addresses that objdump prints match nothing.
for dll in /cygdrive/c/Windows/System32/user32.dll /bin/cygwin1.dll; do
	set -- $(objdump -h $dll | grep " .text ")
	lo=0x$4 hi=$(printf 0x%x $((0x$4 + 0x$3)))
	echo "$dll: .text $lo-$hi according to objdump"
	[ $dll = /bin/cygwin1.dll ] && { grep -i -m1 cygwin1.dll /proc/self/maps; break; }
	out=$(ssp -d -l $lo $hi "./native.exe user32" 2>/dev/null)
	n=$(sed -n 's/.*counted cycles: //p' <<< "$out")
	row=$(grep -i "user32.dll" <<< "$out")
	[ $n -gt 0 ] && echo "ok: counted $n cycles" || echo "BUG: counted cycles: $n, but $(set -- $row; echo $1) steps were in user32.dll: $row"
done
