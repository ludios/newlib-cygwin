# With 62 or more mounts in /etc/fstab, Cygwin silently leaves out /usr/lib, and
# with 63, /usr/bin, too. Uses a second small Cygwin in /tmp/r2.
r=/tmp/r2; rm -rf $r; mkdir -p $r/bin $r/etc $r/lib $r/one
cp /bin/cygwin1.dll /bin/mount.exe $r/bin
w=$(cygpath -m $r)
for n in 61 62 63; do
  for ((i = 1; i <= n; i++)); do echo "$w/one /m$i ntfs binary 0 0"; done > $r/etc/fstab
  out=$(/cygdrive/c/Windows/System32/cmd.exe /c "$(cygpath -w $r/bin/mount.exe)" 2>&1)
  m=$(grep -cE ' on /usr/(bin|lib) ' <<< "$out")
  if [[ $m == 2 ]]; then echo -n ok; else echo -n BUG; fi
  echo ": $n lines: $(grep -c ' on /m' <<< "$out") of them, and $m of /usr/bin and /usr/lib are mounted, expected 2; messages: $(grep -v ' on ' <<< "$out")"
done
