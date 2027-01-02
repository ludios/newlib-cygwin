# getconf -vSPECIFICATION, without a space.
v=$(getconf -vPOSIX_V7_LP64_OFF64 INT_MAX 2>&1); s=$?
if [ $s = 0 ] && [ "$v" = 2147483647 ]; then r=ok; else r=BUG; fi
echo "$r: getconf -vPOSIX_V7_LP64_OFF64 INT_MAX printed '$(echo $v)' and exited with $s, expected 2147483647 and 0"
