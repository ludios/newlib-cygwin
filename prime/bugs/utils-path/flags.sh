# cygcheck -s leaves out the mount options dos and ihash, and posix=0 of the cygdrive prefix if fstab doesn't spell it out. (After second.sh)
printf '%s\n' "$w/one /one2 ntfs binary,dos,ihash,noacl 0 0" "none /cygdrive cygdrive binary,user 0 0" > ${r:?}/etc/fstab
run <<'E2'
mount | grep -E " on /(one2|cygdrive/c) "
out=$(cygcheck -s 2>/dev/null | grep -aE " /(one2|cygdrive) "); echo "$out"
[[ $out == *dos* && $out == *ihash* ]] && echo "ok: dos, ihash" || echo "BUG: cygcheck -s doesn't show dos and ihash"
[[ $out == *posix=0* ]] && echo "ok: posix=0" || echo "BUG: cygcheck -s doesn't show posix=0"
E2
