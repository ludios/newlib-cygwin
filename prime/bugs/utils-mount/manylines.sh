# mount -a crashes if fstab has hundreds of lines. (After second.sh)
: > ${r:?}/etc/fstab
run <<'E'
for ((i = 1; i <= 400; i++)); do echo "$W/one /m$i ntfs binary 0 0"; done > /etc/fstab
out=$(mount /nonexist 2>&1); s=$?
[[ $out == *find* ]] && echo "ok: $out" || echo "BUG: mount /nonexist with 400 lines in fstab: status $s, prints '$out', expected an error message"
E
