# The file of -f ends with two spaces and no newline. What the previous line left in the buffer after them gets read.
rm -rf a; touch a; setfacl -b a; chmod 600 a
e=$(printf 'u::rwx\ng::r-x\no::---\n  ' | setfacl -f - a 2>&1); s=$?
[[ $s == 0 ]] && echo "ok" || echo "BUG: setfacl -f - with two spaces at the end exits with $s ($e), expected 0"
setfacl -b a; chmod 600 a
printf 'u::rw-\ng::---\no::---\nm::rwx\n#  u:Guest:rwx\n  ' | setfacl -f - a 2>&1; s=$?
g=$(getfacl -c a | grep ^user:Guest)
[[ $s == 0 && -z $g ]] && echo "ok" || echo "BUG: setfacl -f - exits with $s and sets $g, which is from a comment, expected no entry for Guest"
