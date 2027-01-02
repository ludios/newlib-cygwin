# mktemp creates a file with mode 0600, in a directory with a default ACL.
rm -rf a; mkdir a; setfacl -bk a; chmod 770 a; setfacl -m d:u:Guest:rwx,d:m::rwx a
f=$(mktemp -p a); l=$(stat -c %A $f); getfacl -c $f; setfacl -b $f; l2=$(stat -c %A $f)
[[ $l2 == $l ]] && echo "ok: $l2" || echo "BUG: setfacl -b changes the mode from $l to $l2, expected $l"
