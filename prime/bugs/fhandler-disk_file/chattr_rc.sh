rm -f x; touch x
out=$(chattr +rc x 2>&1); set -- $(lsattr x)
if [[ $1 == r*c* ]]; then echo "ok: chattr +rc x sets $1"; else echo "BUG: chattr +rc x: '$out', lsattr x: $1; expected both flags"; fi
chattr -r x; rm -f x
