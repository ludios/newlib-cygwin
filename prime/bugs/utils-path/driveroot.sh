# cygcheck and strace: below a mount point of a whole drive ("F:/ /f"), relative paths lose a slash. (After second.sh)
d=/cygdrive/f/utils-path/dir; mkdir -p $d; cp /bin/ls.exe $d/prog.exe
echo "F:/ /f vfat binary 0 0" > ${r:?}/etc/fstab
run <<'E2'
cd /f/utils-path/dir; ./prog.exe -d . > /dev/null && echo "./prog.exe runs in $PWD"
out=$(cygcheck ./prog.exe 2>&1) && echo "ok: cygcheck ./prog.exe" || echo "BUG: cygcheck ./prog.exe prints '${out%$'\n'}', expected the list of DLLs"
out=$(strace -o trace-$$ /bin/ls.exe -d / 2>&1); [[ -s trace-$$ ]] && echo "ok: strace -o trace" || echo "BUG: strace -o trace-$$ prints '$out', expected a file"
E2
# The same cause: a cygdrive prefix with a slash at the end.
echo "none /mnt/ cygdrive binary,posix=0,user 0 0" > $r/etc/fstab
mkdir $r/two; cp /bin/ls.exe $r/two/prog.exe
{ echo "p=$(cygpath -u ${w:0:1}:/ | sed s,^/cygdrive,/mnt,)${w:3}/two/prog.exe"; cat; } <<'E2' | run
ls $p
out=$(cygcheck $p 2>&1) && echo "ok: cygcheck $p" || echo "BUG: cygcheck prints '${out%$'\n'}', expected the list of DLLs"
E2
