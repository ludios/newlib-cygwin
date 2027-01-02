cd /test; rm -f mlink; ln -s /mnt mlink; mount -c /; r=$(readlink mlink 2>&1); s=$(stat mlink 2>&1); rm -f mlink; rm=$?; mount -c /cygdrive
echo "cygdrive prefix /: readlink: '$r', stat: $s, rm: $rm"
[ "$r" = /mnt ] && echo ok || echo "BUG: with the cygdrive prefix /, a symlink to /mnt gives EIO, and rm fails, expected '/mnt'"; rm -f mlink
