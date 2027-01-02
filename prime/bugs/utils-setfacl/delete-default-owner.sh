# The documentation lists d:u as an entry that -x can delete.
rm -rf a; mkdir a; setfacl -bk a; chmod 750 a; setfacl -m d:u::r-x,d:u:Guest:rwx a
e=$(setfacl -x d:u a 2>&1); s=$?; d=$(getfacl -c a | grep '^default:user::')
[[ $s == 0 && $d == default:user::rwx ]] && echo "ok: $d" || echo "BUG: setfacl -x d:u exits with $s ($e), $d, expected 0 and default:user::rwx, copied from user::rwx"
