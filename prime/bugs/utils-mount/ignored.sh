# mount -o OPTION POSIXPATH and mount -o OPTION -a ignore the option. (After second.sh)
: > ${r:?}/etc/fstab
run <<'E'
echo "$W/one /one2 ntfs binary 0 0" > /etc/fstab
for a in /one2 -a; do
  out=$(mount -o noacl $a 2>&1); s=$?; now=$(mount | grep ' on /one2 '); umount /one2
  [[ $s != 0 || $now == *noacl* ]] && echo "ok: mount -o noacl $a: status $s, $now" || echo "BUG: mount -o noacl $a: status $s, and /one2 is mounted with (${now#*\(}, expected noacl or an error"
done
E
