# cygcheck and strace ignore lines of fstab with the options sparse or bind. (After second.sh)
mkdir $r/two; cp /bin/ls.exe $r/two/prog.exe
printf '%s\n' "none /mnt cygdrive posix=1,sparse 0 0" "$w/two /data/sparse ntfs binary,sparse 0 0" "/two /data/bind none bind 0 0" > $r/etc/fstab; cat $r/etc/fstab
run <<'E2'
for p in /mnt/c/b/utils-path/bin/ls.exe /data/sparse/prog.exe /data/bind/prog.exe; do
	ls $p > /dev/null && echo "$p exists"
	out=$(cygcheck $p 2>&1) && echo "ok: cygcheck $p" || echo "BUG: cygcheck prints '${out%$'\n'}', expected the list of DLLs"
done
E2
