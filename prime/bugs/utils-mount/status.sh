# mount POSIXPATH exits with 0 if fstab has no such line
out=$(mount /nonexist 2>&1); s=$?
[[ $s != 0 ]] && echo "ok: status $s" || echo "BUG: mount /nonexist prints '$out', but its status is $s, expected 1 as on Linux"
