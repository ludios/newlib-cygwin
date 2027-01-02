# mount -a fails if a path in fstab ends with a slash. (After second.sh)
echo "$w/one /one2/ ntfs binary 0 0" > ${r:?}/etc/fstab
run <<'E'
mount | grep one2
echo "$W/two /two2 ntfs binary 0 0" >> /etc/fstab
out=$(mount -a 2>&1); s=$?
[[ $s == 0 ]] && mount | grep -q ' on /two2 ' && echo "ok: mount -a" ||
	echo "BUG: mount -a with the mounted line 'DIR/one /one2/ ntfs binary 0 0' and a new one for /two2 prints '$out', status $s, expected /two2 to be mounted"
E
