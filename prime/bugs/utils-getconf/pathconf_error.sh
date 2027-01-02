# getconf hides errors of pathconf().
v=$(getconf NAME_MAX /nonexistent 2>/dev/null); s=$?
if [ $s != 0 ] && [ -z "$v" ]; then r=ok; else r=BUG; fi
echo "$r: getconf NAME_MAX /nonexistent printed '$v' and exited with $s, expected nothing on stdout and a status > 0"
