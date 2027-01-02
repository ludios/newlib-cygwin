# cygcheck -s -p without a REGEXP must print the usage, as cygcheck -p does.
{ out=$(cygcheck -s -p 2>&1); s=$?; } 2> /dev/null
if [[ $s == 139 ]]; then echo "BUG: cygcheck -s -p crashes, status $s"; else echo "ok: status $s"; fi
