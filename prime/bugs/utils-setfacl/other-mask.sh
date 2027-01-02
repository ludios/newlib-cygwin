# A change of only a default entry recomputes the mask of the directory itself, and the other way round.
rm -rf a; mkdir a; setfacl -bk a; chmod 750 a; setfacl -m u:Guest:rwx,m::r-x a
setfacl -m d:u:Administrator:r-- a
m=$(getfacl -c a | grep '^mask')
[[ $m == mask::r-x ]] && echo "ok: $m" || echo "BUG: setfacl -m d:u:Administrator:r-- changes mask::r-x of the directory itself to $m, so Guest may write, expected mask::r-x"
rm -rf a; mkdir a; setfacl -bk a; chmod 750 a; setfacl -m d:u:Guest:rwx,d:m::r-x a
setfacl -m u:Administrator:r-- a; m=$(getfacl -c a | grep '^default:mask')
[[ $m == default:mask::r-x ]] && echo "ok: $m" || echo "BUG: setfacl -m u:Administrator:r-- changes default:mask::r-x to $m, expected default:mask::r-x"
