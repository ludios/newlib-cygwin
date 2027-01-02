# mount -a replaces the user's own cygdrive prefix of /etc/fstab.d/USER with the one of /etc/fstab. (After second.sh)
echo "none /mnt cygdrive binary 0 0" > ${r:?}/etc/fstab
echo "none /cyg cygdrive binary 0 0" > $r/etc/fstab.d/$(id -un)
run <<'E'
a=$(mount -p | { read; read p x; echo $p; }); mount -a; s=$?; b=$(mount -p | { read; read p x; echo $p; })
[[ $a == "$b" ]] && echo "ok: $a" || echo "BUG: the prefix is $a at startup, but $b after mount -a (status $s), expected $a"
E
