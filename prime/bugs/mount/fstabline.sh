# A line of /etc/fstab with less than 4 fields makes Cygwin ignore all lines
# after the next one. Uses a second small Cygwin in /tmp/r2, so that its fstab
# gets read.
r=/tmp/r2; rm -rf $r; mkdir -p $r/bin $r/etc $r/lib $r/one $r/two
cp /bin/cygwin1.dll /bin/mount.exe $r/bin
w=$(cygpath -m $r)
run () { /cygdrive/c/Windows/System32/cmd.exe /c "$(cygpath -w $r/bin/mount.exe)" 2>&1 | tr -d '\r'; }
printf '%s\n' "$w/1 /1 ntfs binary 0 0" "$w/2 /2 ntfs binary 0 0" "$w/3 /3 ntfs binary 0 0" "$w/4 /4 ntfs binary 0 0" > $r/etc/fstab
echo "--- all lines complete:"; run | grep -E ' /[1-4] '
printf '%s\n' "$w/1 /1 ntfs" "$w/2 /2 ntfs binary 0 0" "$w/3 /3 ntfs binary 0 0" "$w/4 /4 ntfs binary 0 0" > $r/etc/fstab
echo "--- line 1 without options:"; out=$(run); echo "$out" | grep -E "fstab| /[1-4] "
case $out in *" /3 "*" /4 "*) echo "ok: /3 and /4 are mounted";; *) echo "BUG: /3 and /4 are not mounted, although their lines are complete, expected only /1 missing";; esac
