# Octal permissions in the file of -f.
rm -rf a; touch a; setfacl -b a; chmod 600 a
e=$(printf 'u::7\ng::5\no::0\n' | setfacl -f - a 2>&1); s=$?; l=$(stat -c %A a)
[[ $s == 0 && $l == -rwxr-x--- ]] && echo "ok: $l" || echo "BUG: setfacl -f - with u::7 etc. exits with $s ($e), mode $l, expected 0 and -rwxr-x---"
