# cygcheck can't follow symlinks on network drives, and doesn't know absolute paths that begin with a backslash. (After second.sh; needs ADMIN=1 for \\localhost\c$)
mkdir ${r:?}/share; for d in share one; do cp /bin/ls.exe $r/$d/prog.exe; CYGWIN=winsymlinks:sys ln -s prog.exe $r/$d/link; done
echo "//localhost/c\$${w#C:}/share /srv ntfs binary 0 0" > $r/etc/fstab; cat $r/etc/fstab
run <<'E2'
/srv/link -d / > /dev/null && echo "/srv/link runs"
for p in /one/link /srv/prog.exe /srv/link '\b\utils-path\bin\ls.exe'; do
	out=$(cygcheck "$p" 2>&1) && echo "ok: cygcheck $p" || echo "BUG: cygcheck $p prints '${out//$'\n'/ }'"
done
E2
