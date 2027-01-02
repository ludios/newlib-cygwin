# mount -a stops at the first line that fails. (After second.sh)
: > ${r:?}/etc/fstab
run <<'E'
printf '%s\n' "server:/x /nfs nfs binary 0 0" "$W/two /two2 ntfs binary 0 0" > /etc/fstab
out=$(mount -a 2>&1); s=$?
mount | grep -q ' on /two2 ' && echo "ok: the second line is mounted, status $s" ||
	echo "BUG: mount -a prints '$out', status $s, and doesn't mount /two2 of the next line, expected it to go on"
E
echo "at startup, Cygwin mounts: $(run <<< 'mount | grep two2')"
