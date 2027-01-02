# cygcheck -v mustn't crash if a program is incomplete.
head -c 100000 /bin/ls.exe > t.exe
{ out=$(cygcheck -v ./t.exe 2>&1); s=$?; } 2> /dev/null
if [[ $s == 139 ]]; then echo "BUG: cygcheck -v with the first 100000 bytes of ls.exe crashes, status $s"; else echo "ok: status $s: $out"; fi
