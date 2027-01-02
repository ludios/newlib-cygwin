# cygcheck and strace ignore an fstab that has only one line and no newline at its end. (After second.sh)
for nl in '\n' ''; do
printf "none /mnt cygdrive binary,posix=0,user 0 0$nl" > ${r:?}/etc/fstab
run <<'E2'
echo "mount: $(mount | grep ^C:.on)"
out=$(cygcheck -s 2>/dev/null | grep -a "^cygdrive prefix")
[[ $out == *" /mnt "* ]] && echo "ok: $out" || echo "BUG: cygcheck -s prints '$out', expected /mnt"
E2
done
