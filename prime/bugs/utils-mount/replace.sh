# mount without -f replaces an existing user mount, instead of failing with "Device or resource busy"
mkdir -p /test/a /test/b; w=$(cygpath -m /test); umount /x 2>/dev/null
mount "$w/a" /x 2>/dev/null
out=$(mount "$w/b" /x 2>&1); s=$?
now=$(mount | grep ' on /x ')
[[ $s != 0 && $now == "$w/a "* ]] && echo "ok: the second mount failed: $out" ||
	echo "BUG: mount DIR/b /x after mount DIR/a /x: status $s, prints '$out', /x is now '$now', expected status 1, 'Device or resource busy' and DIR/a"
umount /x
