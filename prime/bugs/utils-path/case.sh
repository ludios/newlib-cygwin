# cygcheck and strace ignore case when they compare a path with the mount points. (After second.sh)
mkdir ${r:?}/data; cp /bin/ls.exe $r/data/prog.exe
echo "$w/one /Data ntfs binary 0 0" > $r/etc/fstab
run <<'E2'
mount | grep -i " on /data "
/data/prog.exe -d / > /dev/null && echo "/data/prog.exe runs"
out=$(cygcheck /data/prog.exe 2>&1) && echo "ok: cygcheck /data/prog.exe" || echo "BUG: cygcheck /data/prog.exe prints '${out%$'\n'}', expected the list of DLLs"
E2
