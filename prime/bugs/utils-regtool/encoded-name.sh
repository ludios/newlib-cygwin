# regtool doesn't decode the names of /proc/registry
d='/proc/registry/HKEY_CLASSES_ROOT/MIME/Database/Content Type'
n=$(ls "$d" | grep -m 1 -i wav); [ -d "$d/$n" ] || { echo "no such directory"; exit; }
regtool -q check "$d/$n"; s=$?
[ $s = 0 ] && echo ok || echo "BUG: regtool check '$d/$n': exit status $s, expected 0, because the directory exists"
