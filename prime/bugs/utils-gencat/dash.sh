# "-" means stdin for each msgfile.
rm -f da.cat; printf '$set 1\n1 one\n' > da.msg
err=$(printf '$set 2\n1 two\n' | gencat da.cat da.msg - 2>&1); st=$?
grep -aq two da.cat && echo "ok" || echo "BUG: gencat da.cat da.msg -: exit status $st (expected 0): $err"
rm -f da.cat
err=$(printf '$set 2\n1 two\n' | gencat da.cat - da.msg 2>&1); st=$?
grep -aq two da.cat && echo "ok" || echo "BUG: gencat da.cat - da.msg: exit status $st (expected 0): $err"
