# After a bind mount of a directory on a drive, mount -m prints a wrong cygdrive prefix
umount /home2 2>/dev/null
a=$(mount -m | grep ' cygdrive ')
mount -f -o bind /cygdrive/c/Users /home2
mount | grep ' on /home2 '
b=$(mount -m | grep ' cygdrive '); c=$(mount -m | grep -c /home2)
umount /home2
[[ $a == "$b" && $c == 1 ]] && echo "ok: $b" || echo "BUG: mount -m prints '$b' with /home2, and $c lines for /home2, expected '$a' and 1"
