# uid 0xff0003e8 is user 1000 of a Samba server ("Unix User" S-1-22-1-1000).
rm -rf a; touch a; setfacl -b a; chmod 640 a; setfacl -m u:Guest:r-- a
setfacl -x u:4278191080 a; s=$?
getfacl -c a | grep -q '^user:Guest:r--' && echo "ok: -x keeps Guest" || echo "BUG: setfacl -x u:4278191080 exits with $s and removes the entry of Guest, expected to keep it"
setfacl -b a; setfacl -m u:Guest:r-- a; setfacl -m u:4278191080:rw- a; s=$?
g=$(getfacl -cn a | grep '^user:[^:]' | tr '\n' ' '); [[ $(wc -w <<< "$g") == 2 ]] && echo "ok: -m: $g" || echo "BUG: setfacl -m u:4278191080:rw- exits with $s and replaces the entry of Guest: only $g, expected 2 entries"
