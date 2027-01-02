# A bind mount without other options in /etc/fstab gets the flags of the mount
# that its source is in, also "user" and the internal ones.
r=/tmp/r2; rm -rf $r; mkdir -p $r/bin $r/etc $r/lib $r/one $r/two $r/tmp
cp /bin/cygwin1.dll /bin/mount.exe /bin/umount.exe /bin/bash.exe /bin/cygintl-8.dll /bin/cygiconv-2.dll /bin/cygreadline7.dll /bin/cygncursesw-10.dll $r/bin
w=$(cygpath -m $r)
run () { /cygdrive/c/Windows/System32/cmd.exe /c "$(cygpath -w $r/bin/bash.exe)" /test.sh 2>&1 | tr -d '\r'; }
cat > $r/test.sh <<'E2'
PATH=/bin; mount
for i in /a /b /c /d /e /f; do umount $i && echo "umount $i worked"; done; echo "mount -m:"; mount -m
E2
printf '%s\n' "none /cygdrive cygdrive binary,posix=0,user 0 0" "/one /a none bind 0 0" "/one /b none bind,binary 0 0" "/two /c none bind,user 0 0" "$(cygpath -u ${w:0:1}:/)${w:3}/one /d none bind 0 0" "$w/one /e none binary 0 0" "/two /f none bind,user,exec 0 0" > $r/etc/fstab
cat $r/etc/fstab; echo ----
run
