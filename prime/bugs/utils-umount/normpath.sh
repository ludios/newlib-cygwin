# umount only finds a mount point if its path is written exactly as in the mount table, but mount accepts any path
mkdir -p /test/a /q; w=$(cygpath -m /test/a); ln -sfn /q /link
for p in /q//n /q/./n /q/../n /q/n/. ; do
  mount -f "$w" "$p" || continue
  now=$(mount | grep -oE ' on (/q)?/n ')
  out=$(umount "$p" 2>&1); s=$?
  umount /q/n 2>/dev/null; umount /n 2>/dev/null
  [[ $s == 0 ]] && echo "ok: $p" || echo "BUG: mount DIR $p works (it is$now), but umount $p fails: '$out', status $s, expected 0"
done
