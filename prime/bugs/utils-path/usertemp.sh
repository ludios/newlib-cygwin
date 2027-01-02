# The file system type usertemp in fstab: cygcheck and strace look in a directory "none", and mount -a fails. (After second.sh)
echo "none /tmp usertemp binary,posix=0 0 0" > ${r:?}/etc/fstab
run <<'E2'
mount | grep ' on /tmp '
cp /bin/ls.exe /tmp/prog-$$.exe; /tmp/prog-$$.exe -d / > /dev/null && echo "/tmp/prog-$$.exe runs"
out=$(cygcheck /tmp/prog-$$.exe 2>&1) && echo "ok: cygcheck /tmp/prog-$$.exe" || echo "BUG: cygcheck prints '${out%$'\n'}', expected the list of DLLs"
out=$(strace -o /tmp/trace-$$ /bin/ls.exe -d / 2>&1); [[ -s /tmp/trace-$$ ]] && echo "ok: strace -o /tmp/trace" || echo "BUG: strace -o /tmp/trace-$$ prints '$out', expected a file"
E2
: > $r/etc/fstab
echo "W=$w" > $r/tmp/w
run <<'E2'
. /tmp/w; printf '%s\n' "none /tmp usertemp binary,posix=0 0 0" "$W/one /one2 ntfs binary 0 0" > /etc/fstab
out=$(mount -a 2>&1); s=$?
n=$(mount | grep -cE ' on /(tmp|one2) ')
[[ $s == 0 && $n == 2 ]] && echo "ok: mount -a" || echo "BUG: mount -a prints '$out', status $s, and mounts $n of the 2 lines"
E2
