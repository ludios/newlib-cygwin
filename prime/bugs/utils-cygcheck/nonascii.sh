# cygcheck must find programs whose path has letters outside of ASCII. The ANSI code page of the VM (1252) has š, but not д.
for n in š д; do
	mkdir -p "$n"; cp /bin/ls.exe "$n/"
	"$n/ls.exe" -d "$n" > /dev/null && echo "$n/ls.exe runs"
	out=$(cygcheck "$n/ls.exe" 2>&1); s=$?
	if [[ $s == 0 ]]; then echo "ok: cygcheck $n/ls.exe"; else echo "BUG: cygcheck $n/ls.exe: status $s: $(head -1 <<< "$out" | iconv -f cp1252 -t utf-8)"; fi
done
