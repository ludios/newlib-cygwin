# do_mount() writes behind devtmp if the Windows path has many short parts
for n in 1 260 500; do
  s=$(printf "%${n}s" | tr ' ' /); umount /w 2>/dev/null
  timeout 5 mount "C:${s}Windows" /w 2>/dev/null; s=$?; now=$(mount | grep ' on /w ')
  [[ $s == 0 && $now ]] && echo "ok: $n slashes" || echo "BUG: mount C:, $n slashes and Windows, /w: status $s, mounted: '$now', expected 0 and 'C:/Windows on /w'"
done 2>&1 | grep -v 'line [0-9]'
