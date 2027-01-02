# lsattr calls close () before strerror (errno), and close () can fail, too.
for d in /proc/version /proc/registry; do
  lsattr -d $d
done 2>&1 | tee out
if grep -q 'Permission denied.*/proc/registry' out; then
  echo "BUG: for /proc/registry, lsattr prints the error of close (), not the one of ioctl (), \"Invalid argument\""
else
  echo "ok"
fi
