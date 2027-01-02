# The header of a subdirectory names its parent directory. Linux prints
# "top/a:" here, then the attributes of top/a/x.
rm -rf top; mkdir -p top/a; touch top/a/x
header=$(lsattr -R top | grep ':$')
if [ "$header" = "top/a:" ]; then
  echo "ok: the header above the contents of top/a is \"$header\""
else
  echo "BUG: the header above the contents of top/a is \"$header\", expected \"top/a:\""
fi
