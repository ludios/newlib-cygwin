# A comment of 300 characters in the file of -f.
rm -rf a; touch a; setfacl -b a; chmod 600 a
e=$({ printf '# %0300d\n' 0; printf 'u::rwx\ng::r-x\no::---\n'; } | setfacl -f - a 2>&1); s=$?
[[ $s == 0 ]] && echo "ok" || echo "BUG: setfacl -f - with a comment of 300 characters exits with $s ($e), expected 0"
