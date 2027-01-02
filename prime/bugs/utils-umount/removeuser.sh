# umount -U removes no user mount at all, but exits with status 0
mkdir -p /test/a; w=$(cygpath -m /test/a)
mount -f "$w" /u1; mount -f "$w" /u2
mount | grep -E ' on /u[12] '
out=$(umount -U 2>&1); s=$?
n=$(mount | grep -cE ' on /u[12] ')
umount /u1 2>/dev/null; umount /u2 2>/dev/null
[[ $n == 0 ]] && echo "ok: umount -U removed both user mounts" ||
	echo "BUG: after umount -U (status $s, output '$out'), $n of 2 user mounts are still there, expected 0"
