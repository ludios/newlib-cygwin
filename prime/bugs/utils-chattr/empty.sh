# An empty argument counts as a mode, so that the files after it aren't changed.
rm -f f; echo hi > f
error=$(chattr +h "" f 2>&1)
case $(lsattr f) in ?h*) result=ok;; *) result=BUG;; esac
echo "$result: chattr +h \"\" f printed \"$error\", now $(lsattr f) (expected: an error about the empty name, and f hidden)"
chattr = f; rm -f f
