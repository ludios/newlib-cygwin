# getconf prints unsigned 64-bit maxima as signed numbers.
v=$(getconf ULONG_MAX) w=$(getconf ULLONG_MAX 2>/dev/null)
if [ "$v" = 18446744073709551615 ]; then r=ok; else r=BUG; fi
echo "$r: getconf ULONG_MAX printed '$v', ULLONG_MAX '$w', expected 18446744073709551615"
