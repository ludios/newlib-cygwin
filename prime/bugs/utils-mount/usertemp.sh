# mount -a and mount /tmp fail if a line of the type usertemp was added to fstab. (After second.sh)
: > ${r:?}/etc/fstab
run <<'E'
echo "none /tmp usertemp binary,posix=0 0 0" > /etc/fstab
out=$(mount -a 2>&1); s=$?
[[ $s == 0 ]] && mount | grep -q ' on /tmp ' && echo "ok: /tmp is mounted" ||
	echo "BUG: mount -a with 'none /tmp usertemp binary,posix=0 0 0' prints '$out', status $s, expected /tmp to be mounted"
E
