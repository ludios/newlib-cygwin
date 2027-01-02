# cygcheck, strace and mount -a write behind mount_table[255] if fstab has more lines. (After second.sh)
for n in 250 300 1000 3000; do
	for ((i = 1; i <= n; i++)); do echo "$w/one /m$i ntfs binary 0 0"; done > ${r:?}/etc/fstab
	echo "n=$n" > $r/tmp/n
	run <<'E2'
PATH=/bin; . /tmp/n
cygcheck /bin/ls.exe > /dev/null 2>&1; a=$?; strace -o /tmp/t /bin/ls.exe -d / > /dev/null 2>&1; b=$?; mount -a > /dev/null 2>&1; c=$?
[[ $a$b == 00 && $c != 139 ]] && echo -n ok || echo -n BUG
echo ": $n lines: status of cygcheck: $a, strace: $b, mount -a: $c (139 is a segmentation fault; 1 for mount -a is right, as Cygwin has a limit)"
E2
done
