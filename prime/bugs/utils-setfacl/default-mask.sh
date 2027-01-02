# The first default entry of a directory: the default mask lacks the group's permissions.
rm -rf a; mkdir a; setfacl -bk a; chmod 770 a
setfacl -m d:u:Guest:r-- a
m=$(getfacl -c a | grep '^default:mask')
touch a/f; l=$(stat -c %A a/f)
[[ $m == default:mask::rwx ]] && echo "ok: $m, new file has $l" || echo "BUG: setfacl -m d:u:Guest:r-- sets $m, so a new file has $l, expected default:mask::rwx (the group has rwx) and -rw-rw----"
