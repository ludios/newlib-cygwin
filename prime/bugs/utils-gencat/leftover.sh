# A failed run must not leave an empty catalog, or make believes that it is done.
rm -f lo.cat; gencat lo.cat missing.msg 2> /dev/null; st=$?
[ -e lo.cat ] && echo "BUG: exit status $st, but lo.cat exists with $(stat -c %s lo.cat) bytes (expected: no file)" || echo "ok: exit status $st, no lo.cat"
