# regtool get prints nothing for types that it doesn't know, and reports success
V='/HKLM/HARDWARE/DESCRIPTION/System/Configuration Data' # REG_FULL_RESOURCE_DESCRIPTOR
regtool get "$V" > out; s=$?; a=$(stat -c %s out); b=$(regtool -n get "$V" | wc -c)
[ $s != 0 -o $a != 0 ] && echo ok || echo "BUG: regtool get '$V': exit status $s, prints $a bytes, expected $b bytes or an error"
