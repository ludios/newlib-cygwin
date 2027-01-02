# -x of an entry that is in the ACL, together with -m of a new one.
rm -rf a; touch a; setfacl -b a; chmod 640 a; setfacl -m u:Guest:r-- a
e=$(setfacl -x u:Guest -m u:Administrator:r-- a 2>&1); s=$?
g=$(getfacl -c a | grep '^user:[^:]')
[[ $s == 0 && $g == user:Administrator:r-- ]] && echo "ok: $g" || echo "BUG: setfacl -x u:Guest -m u:Administrator:r-- exits with $s ($e), ACL has $g, expected 0 and user:Administrator:r--"
