# -x of an entry that isn't in the ACL, together with -m: grants that user rwx.
rm -rf a; touch a; setfacl -b a; chmod 640 a
setfacl -x u:Guest -m u:Administrator:r-- a; s=$?
g=$(getfacl -c a | grep '^user:Guest'); m=$(getfacl -c a | grep '^mask')
[[ -z $g ]] && echo "ok: Guest has no entry, $m" || echo "BUG: setfacl -x u:Guest -m u:Administrator:r-- exits with $s and adds $g and $m, expected no entry for Guest and mask::r--"
