# mount -c and mount -a drop posix=0, the default of the cygdrive prefix. (After second.sh)
echo "none /mnt cygdrive binary,user 0 0" > ${r:?}/etc/fstab
run <<< 'mount | grep " on /mnt/c " > /good'
good=$(cat $r/good)
: > $r/etc/fstab
run <<'E'
good=$(</good)
mount -c /mnt; now=$(mount | grep ' on /mnt/c ')
[[ $now == "$good" ]] && echo "ok: mount -c" || echo "BUG: mount -c /mnt: '$now', expected '$good' as with 'none /mnt cygdrive binary,user 0 0' in fstab"
mount -c /cygdrive
echo "none /mnt cygdrive binary,user 0 0" > /etc/fstab
mount -a; now=$(mount | grep ' on /mnt/c ')
[[ $now == "$good" ]] && echo "ok: mount -a" || echo "BUG: mount -a: '$now', expected '$good'"
E
