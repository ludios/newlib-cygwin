# An error of read() must be reported.
rm -rf re re.cat; mkdir re
err=$(gencat re.cat re 2>&1); st=$?
[ $st != 0 ] && echo "ok: exit status $st: $err" || echo "BUG: gencat re.cat DIRECTORY: exit status $st (expected 1), stderr '$err', writes a catalog of $(stat -c %s re.cat) bytes"
