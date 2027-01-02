# cygcheck and strace don't work with letters outside of ASCII: in fstab, in the current directory, in symlinks, in the path of Cygwin's root directory. (After second.sh)
mkdir ${r:?}/ü $r/д; cp /bin/ls.exe $r/ü/prog.exe; cp /bin/ls.exe $r/д/prog.exe
printf '%s\n' "$w/ü /u ntfs binary 0 0" "$w/д /d ntfs binary 0 0" > $r/etc/fstab
run <<'E2'
for p in /u/prog.exe /d/prog.exe; do
	$p -d / > /dev/null && echo "$p runs"
	out=$(cygcheck $p 2>&1) && echo "ok: cygcheck $p" || echo "BUG: cygcheck prints '${out%$'\n'}'"
	out=$(strace -o ${p%.exe}.txt /bin/ls.exe -d / 2>&1); [[ -s ${p%.exe}.txt ]] && echo "ok: strace -o ${p%.exe}.txt" || echo "BUG: strace prints '$out'"
done
cd /д; ./prog.exe -d / > /dev/null && echo "./prog.exe runs in $PWD"
out=$(cygcheck ./prog.exe 2>&1) && echo "ok: cygcheck ./prog.exe" || echo "BUG: cygcheck ./prog.exe prints '${out%$'\n'}'"
out=$(strace -o /tmp/t ./prog.exe -d / 2>&1); [[ $out == / ]] && echo "ok: strace ./prog.exe" || echo "BUG: strace ./prog.exe prints '$out'"
CYGWIN=winsymlinks:sys ln -s /д/prog.exe /tmp/link
out=$(cygcheck /tmp/link 2>&1) && echo "ok: cygcheck /tmp/link" || echo "BUG: cygcheck, for a symlink to /д/prog.exe, prints '${out//$'\n'/ }'"
E2
d=$(mktemp -d /tmp/r.XXXXXX); mkdir $d/д; mv $r $d/д/; r=$d/д/${r##*/}; : > $r/etc/fstab
run <<'E2'
ls /bin/ls.exe; mount | grep ' on / '
echo "cygcheck -s: $(cygcheck -s 2>/dev/null | grep -a ' / ')"
out=$(cygcheck /bin/ls.exe 2>&1) && echo "ok: cygcheck /bin/ls.exe" || echo "BUG: cygcheck prints '${out%$'\n'}'"
E2
