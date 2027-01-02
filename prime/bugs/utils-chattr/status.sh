# chattr -R ends with status 0 although it couldn't change a file.
rm -rf d; mkdir d; touch d/f; chmod 000 d/f
chattr +h d/f; direct=$?
chattr -R +h d; status=$?
case $(lsattr -d d/f 2>&1) in *denied*) ;; *) echo "chmod had no effect";; esac
[[ $status != 0 ]] && result=ok || result=BUG
echo "$result: chattr -R +h d couldn't open d/f, and ended with status $status (expected: 1, as chattr +h d/f: $direct)"
lsattr -R d; echo "lsattr -R: status $?"
chmod 600 d/f; rm -rf d
